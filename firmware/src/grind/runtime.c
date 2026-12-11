/* SPDX-License-Identifier: GPL-3.0-only */
/* The Grind controller on the native sequencer: the main loop generates a candidate into a RAM stage, the audio ISR
 * publishes it at the native cue boundary with a bounded copy. Built only with GRIND_NATIVE; included once, after
 * seq.c (cue, song, tracks), the amalgam and seq_adapter.c.
 *
 * Main loop: gm_runtime_submit / gm_runtime_poll / gm_touch / gm_runtime_cancel. Every shared transition runs with the
 * IRQ off (fm1_irq_off, the guard the cue already uses), the generator and the conversion run with it on.
 * Audio ISR: gm_runtime_commit (from cue_switch), gm_runtime_stop (from cue_stop), gm_touch_isr (live recording). No
 * generation, no flash, no loops over the generator there: one memcpy per track. */
#ifndef GRIND_RUNTIME_C
#define GRIND_RUNTIME_C

#ifndef GM_UNDO_RACE_HOOK
#define GM_UNDO_RACE_HOOK() ((void)0)   /* the undo's check-to-swap window: a host test may put code here */
#endif

/* BRUTAL EVOLUTION hooks (be_runtime.c, included at the end of this file) */
static gm_result gm_runtime_base(void);
static void be_reset(void);
static void be_context_reset(void);
static void be_commit_hook(void);
static void be_post_commit(void);
static void be_undo_hook(void);
static gm_result be_build(const gm_request *r);

/* What the ISR copies: the native steps and the timing bytes of every track. */
typedef struct {
    step_t st[NTRK][NSTEP];
    uint8_t len[NTRK], div[NTRK], swing[NTRK], src[NTRK];
} gm_native_stage;
typedef char gm_stage_fits_the_pattern[sizeof(gm_native_stage) <= sizeof(gm_pattern) ? 1 : -1];

/* `base` (what the candidate is made from) is only used while a stage is WRITING, the native stage only while it is
 * READY or READING; the controller never has both, so they share the bytes. */
static struct {
    gm_controller ctl;
    uint32_t next_rev;
    uint8_t lock[GM_LOCK_BYTES];                          /* KEEP: the cells the generator leaves as they are */
    gm_native_stage undo;                                 /* the pattern before the last GRIND publish (or, after an UNDO, the one it undid) */
    uint8_t undo_ok, undo_was_undo;
    uint8_t scratch;                                      /* the web editor's session import holds gmrt.out (editor_be.c): no generator or preview writes it */
    uint32_t sc_e, sc_r, sc_nrev;                         /* ... the owner: the session token it began on and the request counter then */
    uint32_t undo_id;                                     /* which snapshot undo_ok speaks of: advanced by every publish, edit and reset */
    gm_pattern out;
    union {
        gm_pattern base;
        gm_native_stage n;
    } u;
} gmrt;

/* What the last commit published, for the screen's feedback (PIXEL FORGE, pixel_ui.c): written once at the end of
 * gm_runtime_commit in its guard (a few scalars: no loop, no compare), read by the main loop, which checks it against
 * the live identity (native_revision, undo_id, undo_ok) before it believes it. RAM only; cleared with the recipes. */
static struct {
    uint32_t commits, native_revision, undo_id;
    uint16_t bpm;                                         /* the tempo the request was made at (a layer commit restores the earlier config) */
    uint8_t kind, track, layers, valid;
} gm_note;

/* GRIND gives up the cue queue (a request replaced or dropped, STOP, an invalidating edit): the boundary it asked for goes with
 * it. cue.now is the boundary of whoever owns the queue: a native slot or variation cue keeps its own. IRQ off or in the ISR. */
static void gm_cue_release_isr(void)
{
    cue.q_gm = 0;
    if (!cue.q_slot && !cue.q_var)
        cue.now = 0;
}

/* A native slot or variation cue is being queued (project.c cue_queue, the IRQ off): one owner of the queue. A GRIND request
 * staged for a boundary is the older one: it is dropped, visibly (NOT APPLIED, as a native cue that comes while a request is
 * built), with its boundary; the native cue is admitted with its own. */
static void gm_cue_native_wins_isr(void)
{
    if (!cue.q_gm)
        return;
    gm_ctl_cancel(&gmrt.ctl);
    gmrt.ctl.status = GM_STALE;
    gm_cue_release_isr();                                 /* (the native cue is not queued yet: cue.now goes with the request) */
}

static void gm_runtime_reset(void)
{
    memset(&gm_note, 0, sizeof gm_note);
    gm_config c;
    memset(&gmrt, 0, sizeof gmrt);
    memset(&c, 0, sizeof c);
    if (gm_factory_config(1, &c) != GM_OK)             /* (style ids start at 1; 0 is none and left c unset) */
        memset(&c, 0, sizeof c);
    gm_ctl_init(&gmrt.ctl, &c);
    be_reset();
    cue.q_gm = 0;
}
static uint32_t gm_runtime_commits(void) { return gmrt.ctl.commits; }
static gm_result gm_runtime_status(void) { return gmrt.ctl.status; }
static void gm_runtime_ack_status(void) { gmrt.ctl.status = GM_OK; }   /* (shown: said once) */

/* The live pattern is another one for the controller (a KEEP changed, an undo swapped): any candidate made from the old
 * pattern is dropped. The undo snapshot is not touched: KEEP is not a pattern byte, and an undo keeps its own. */
static void gm_stage_touch_isr(void)
{
    gm_ctl_native_edit(&gmrt.ctl);
    if (gmrt.ctl.stage_state != GM_STAGE_READY && gmrt.ctl.stage_state != GM_STAGE_READING)
        gm_cue_release_isr();
}
/* A native write of a step happened (or is about to): a candidate made from the old pattern is dropped, and so is the
 * undo, which would put back bytes the edit has replaced (a recorded hit, a manual step stand). One invalidation per
 * edit, in the same guard as the edit. */
static void gm_touch_isr(void)
{
    gmrt.undo_ok = 0;
    gmrt.undo_id++;
    gm_stage_touch_isr();
}
static void gm_touch(void)
{
    fm1_irq_off();
    gm_touch_isr();
    fm1_irq_on();
}

/* The pattern in the tracks is another one (a load, a cue's pattern switch): its KEEPs and its UNDO are not this one's. */
static void gm_context_isr(void)
{
    memset(gmrt.lock, 0, sizeof gmrt.lock);
    gmrt.undo_ok = 0;
    be_context_reset();                               /* (the recipes belong to the pattern that is gone; the layer locks stay) */
    gm_touch_isr();
}

/* STOP (seq_stop -> cue_stop) and a load or context reset: nothing pending, nothing waiting for a boundary. */
static void gm_runtime_stop(void)
{
    gmrt.scratch = 0;                                     /* (STOP / CUT ends a session import too: its next DATA or COMMIT is refused; one byte, ISR or main loop) */
    gm_ctl_cancel(&gmrt.ctl);
    gm_cue_release_isr();
}
static void gm_runtime_cancel(void)
{
    fm1_irq_off();
    gm_runtime_stop();
    fm1_irq_on();
}

/* The boundary (cue_switch, the ISR; or the main loop with the IRQ off while stopped): the stage goes live, once and
 * all or nothing. 0, or CUE_E_SAME when there is no valid stage any more (a stale one is a silent no-op). */
static int gm_runtime_commit(void)
{
    uint32_t k, rev = gmrt.ctl.stage_req.revision;
    int sx_chg = 0;                                       /* BE05 T14: the exported session really differs after the swap */
    if (!gm_ctl_consume(&gmrt.ctl, rev))
        return CUE_E_SAME;
    for (k = 0; k < NTRK; k++) {
        memcpy(gmrt.undo.st[k], trk[k].step, sizeof trk[k].step);       /* (what UNDO brings back) */
        gmrt.undo.len[k] = (uint8_t)trk[k].p[P_SLEN];
        gmrt.undo.div[k] = (uint8_t)trk[k].p[P_SDIV];
        gmrt.undo.swing[k] = (uint8_t)trk[k].p[P_SSWING];
        gmrt.undo.src[k] = (uint8_t)trk[k].p[P_SRC];
        sx_chg |= memcmp(trk[k].step, gmrt.u.n.st[k], sizeof trk[k].step) != 0 ||
                  trk[k].p[P_SLEN] != gmrt.u.n.len[k] || trk[k].p[P_SDIV] != gmrt.u.n.div[k] ||
                  trk[k].p[P_SSWING] != gmrt.u.n.swing[k] || trk[k].p[P_SRC] != gmrt.u.n.src[k];
        memcpy(trk[k].step, gmrt.u.n.st[k], sizeof trk[k].step);
        trk[k].p[P_SLEN] = gmrt.u.n.len[k];
        trk[k].p[P_SDIV] = gmrt.u.n.div[k];
        trk[k].p[P_SSWING] = gmrt.u.n.swing[k];
        trk[k].p[P_SRC] = gmrt.u.n.src[k];
    }
    be_commit_hook();
    sx_chg |= be_sx_recipes_differ();    /* (be_commit_hook kept the recipes it replaced in be_undo) */
    if (sx_chg)
        be_sx_bump_isr();                                 /* BE05 T14: the pattern, its timing or a recipe differs (an identical commit moves nothing) */
    gmrt.undo_ok = 1;
    gmrt.undo_id++;                                       /* (a new snapshot: an undo that observed the old one must refuse) */
    gmrt.undo_was_undo = 0;
    gm_ctl_commit(&gmrt.ctl, rev);
    be_post_commit();                                     /* (also writes gm_note: the commit's mark, be_runtime.c) */
    return 0;
}

/* UNDO / REDO (main loop): the tracks swap with the pattern kept before the last publish, so a second one undoes the
 * first. Whatever waits for a boundary is dropped. 1 done, 0 nothing kept yet, -1 a song runs. The IRQ is off for
 * the swap: the audio ISR sees the old pattern or the new one, never a mix. */
static int gm_runtime_undo(void)
{
    uint32_t k, wanted;
    int observed, sx_chg = 0;                         /* (BE05 T14: the swap brings other bytes back) */
    step_t tmp[NSTEP];
    fm1_irq_off();
    wanted = gmrt.undo_id;                            /* the snapshot this call is about to swap, observed in a guard */
    observed = gmrt.undo_ok;
    fm1_irq_on();
    if (chain.running)
        return -1;
    if (!observed)
        return 0;
    GM_UNDO_RACE_HOOK();                              /* (host tests only: real code runs in this window) */
    fm1_irq_off();
    if (chain.running || !gmrt.undo_ok || gmrt.undo_id != wanted) {   /* an edit or a publish took the snapshot meanwhile */
        int rc = chain.running ? -1 : 0;
        fm1_irq_on();
        return rc;
    }
    gm_runtime_stop();
    for (k = 0; k < NTRK; k++) {
        uint8_t t8;
        sx_chg |= memcmp(trk[k].step, gmrt.undo.st[k], sizeof tmp) != 0 ||
                  trk[k].p[P_SLEN] != gmrt.undo.len[k] || trk[k].p[P_SDIV] != gmrt.undo.div[k] ||
                  trk[k].p[P_SSWING] != gmrt.undo.swing[k] || trk[k].p[P_SRC] != gmrt.undo.src[k];
        memcpy(tmp, trk[k].step, sizeof tmp);
        memcpy(trk[k].step, gmrt.undo.st[k], sizeof tmp);
        memcpy(gmrt.undo.st[k], tmp, sizeof tmp);
        t8 = (uint8_t)trk[k].p[P_SLEN]; trk[k].p[P_SLEN] = gmrt.undo.len[k]; gmrt.undo.len[k] = t8;
        t8 = (uint8_t)trk[k].p[P_SDIV]; trk[k].p[P_SDIV] = gmrt.undo.div[k]; gmrt.undo.div[k] = t8;
        t8 = (uint8_t)trk[k].p[P_SSWING]; trk[k].p[P_SSWING] = gmrt.undo.swing[k]; gmrt.undo.swing[k] = t8;
        t8 = (uint8_t)trk[k].p[P_SRC]; trk[k].p[P_SRC] = gmrt.undo.src[k]; gmrt.undo.src[k] = t8;
    }
    be_undo_hook();
    sx_chg |= be_sx_recipes_differ();    /* (after the swap the two differ exactly when the recipes did) */
    if (sx_chg)
        be_sx_bump_isr();                                 /* BE05 T14: the swap brings another pattern, timing or recipe back */
    gmrt.undo_was_undo ^= 1u;
    gmrt.undo_id++;                                   /* (its own snapshot stays valid for the REDO, as a new identity) */
    gm_stage_touch_isr();                             /* the live pattern is another one: a revision (the browser's cached preview, a stage) */
    fm1_irq_on();
    return 1;
}

/* KEEP (main loop only: the ISR never reads the mask) */
static int gm_keep_get(uint32_t t, uint32_t s)
{
    uint32_t i = t * NSTEP + s;
    return (gmrt.lock[i >> 3] >> (i & 7u)) & 1u;
}
static int gm_keep_bit(uint32_t t, uint32_t s, int on)
{
    uint32_t i = t * NSTEP + s;
    if (gm_keep_get(t, s) == !!on)
        return 0;
    if (on)
        gmrt.lock[i >> 3] |= (uint8_t)(1u << (i & 7u));
    else
        gmrt.lock[i >> 3] &= (uint8_t)~(1u << (i & 7u));
    return 1;
}
/* Call with IRQs disabled so the old candidate cannot publish during a mask change. */
static void gm_keep_set(uint32_t t, uint32_t s, int on)
{
    if (gm_keep_bit(t, s, on)) {
        be_sx_bump_isr();                                 /* BE05 T14: KEEP is part of the exported session, a bit really changed */
        gm_stage_touch_isr();
    }
}
static uint32_t gm_keep_count(uint32_t t)
{
    uint32_t s, n = 0;
    for (s = 0; s < NSTEP; s++)
        n += (uint32_t)gm_keep_get(t, s);
    return n;
}
static void gm_keep_track(uint32_t t, int on)             /* the steps the track has: the core refuses a keep past its length */
{
    uint32_t s, n = (uint32_t)trk[t].p[P_SLEN];
    int changed = 0;
    for (s = 0; s < NSTEP; s++)
        changed |= gm_keep_bit(t, s, on && s < n);
    if (changed) {
        be_sx_bump_isr();                                 /* BE05 T14 */
        gm_stage_touch_isr();
    }
}
static void gm_keep_free(void)
{
    uint32_t i;
    for (i = 0; i < sizeof gmrt.lock; i++)
        if (gmrt.lock[i]) {
            memset(gmrt.lock, 0, sizeof gmrt.lock);
            be_sx_bump_isr();                             /* BE05 T14 (only when a bit was set) */
            gm_stage_touch_isr();
            break;
        }
}


/* Main loop: one request, the latest wins. A running song and a bar boundary are refused, not queued. */
static gm_result gm_runtime_submit(const gm_config *c, gm_boundary at, gm_request_kind kind)
{
    gm_request r;
    gm_result v;
    if (chain.running || (at != GM_BOUNDARY_STEP && at != GM_BOUNDARY_PATTERN))
        return GM_UNSUPPORTED;
    gmrt.scratch = 0;                                     /* (admission policy: the player's hand wins; a session import under way ends, its next DATA / COMMIT says ORDER) */
    memset(&r, 0, sizeof r);
    if (!++gmrt.next_rev)
        ++gmrt.next_rev;                                  /* (0 is no request) */
    r.revision = gmrt.next_rev;
    r.at = at;
    r.kind = kind;
    r.follow_live = 1;
    r.config = *c;
    fm1_irq_off();
    v = gm_ctl_submit(&gmrt.ctl, &r);
    if (v == GM_OK && gmrt.ctl.stage_state == GM_STAGE_FREE)
        gm_cue_release_isr();                             /* (the older stage is gone: nothing waits for a boundary, nor for its next step) */
    fm1_irq_on();
    return v;
}

/* The candidate for a config from the live pattern: its export as the base, the KEEP mask (steps past a LEN turned down
 * are not kept), the generator. Main loop only, and only while no stage is in use (the base shares the stage's bytes):
 * the result is in gmrt.out. The preview of the style browser and a submitted request are made by this one routine, so
 * what is shown is what would be published. */
static gm_result gm_runtime_base(void)
{
    gm_result res = gm_native_export(&gmrt.u.base);
    uint32_t k;
    if (res != GM_OK)
        return res;
    memcpy(gmrt.u.base.lock, gmrt.lock, sizeof gmrt.lock);
    for (k = 0; k < NTRK; k++) {                          /* (a LEN turned down since: the steps past it are not kept) */
        uint32_t s;
        for (s = gmrt.u.base.timing[k].length; s < NSTEP; s++)
            gmrt.u.base.lock[(k * NSTEP + s) >> 3] &= (uint8_t)~(1u << ((k * NSTEP + s) & 7u));
    }
    return GM_OK;
}
/* The import that owns gmrt.out is over when the session it began on is gone (a project load, a cue's pattern, any edit) or a
 * request was submitted since: it is released here, before the generator or a preview would meet it. Main loop, outside a
 * guard (be_sx_current takes one). 1: it is owned and still valid (the bytes are not free). */
static int gm_scratch_live(void)
{
    if (gmrt.scratch && !(be_sx_current(gmrt.sc_e, gmrt.sc_r) && gmrt.next_rev == gmrt.sc_nrev))
        gmrt.scratch = 0;
    return gmrt.scratch;
}
static gm_result gm_runtime_make(const gm_config *cfg)
{
    gm_result res = gm_scratch_live() ? GM_STALE : gm_runtime_base();   /* (an import under way: a request waits, NOT APPLIED) */
    return res == GM_OK ? gm_generate(cfg, &gmrt.u.base, &gmrt.out) : res;
}

/* Main loop, every frame: take the pending request, make the candidate outside the IRQ, publish it. */
static void gm_runtime_poll(void)
{
    gm_request r;
    gm_result res;
    uint32_t k;
    fm1_irq_off();
    gm_ctl_reconcile(&gmrt.ctl);
    if (cue.q_slot || cue.q_var) {                        /* a native cue owns the boundary: the request waits */
        fm1_irq_on();
        return;
    }
    res = gm_ctl_begin(&gmrt.ctl, &r);
    fm1_irq_on();
    if (res != GM_OK)
        return;
    if (r.kind == GM_REQUEST_BE_LAYER) {
        res = be_build(&r);                               /* (fills the native stage itself: one track's fields, the rest as it is) */
    } else {
    res = gm_runtime_make(&r.config);
    if (res == GM_OK)
        res = gm_native_check(&gmrt.out);
    if (res == GM_OK) {                                   /* (base is dead now: the native stage takes its bytes) */
        for (k = 0; k < NTRK; k++) {
            uint32_t s;
            uint8_t id;
            for (s = 0; s < NSTEP; s++)
                gm_to_native(&gmrt.u.n.st[k][s], gmrt.out.cell[k][s]);
            gm_native_division(gmrt.out.timing[k].division, &id);
            gmrt.u.n.len[k] = gmrt.out.timing[k].length;
            gmrt.u.n.div[k] = id;
            gmrt.u.n.swing[k] = gmrt.out.timing[k].swing;
            gmrt.u.n.src[k] = gmrt.out.timing[k].source;
        }
    }
    }
    fm1_irq_off();
    res = gm_ctl_finish(&gmrt.ctl, r.revision, res);
    if (res == GM_OK) {
        if (cue.q_slot || cue.q_var) {                    /* a native cue came meanwhile: it wins, visibly */
            gm_ctl_cancel(&gmrt.ctl);
            gmrt.ctl.status = GM_STALE;
        } else if (song.playing) {
            cue.q_gm = 1;
            cue.now = (r.at == GM_BOUNDARY_STEP) ? 1u : 0u;   /* (the boundary of THIS request: a replaced STEP request leaves none behind) */
        } else {
            gm_runtime_commit();                          /* stopped: nothing to wait for, under the guard */
        }
    }
    fm1_irq_on();
}

#include "be_runtime.c"

#endif
