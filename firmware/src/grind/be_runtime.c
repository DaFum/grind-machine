/* SPDX-License-Identifier: GPL-3.0-only */
/* BRUTAL EVOLUTION on the native runtime: one track's named layers (RHY, TIME) mutated from a fixed base and published
 * through the same controller, stage and boundary as every other Grind request. Included at the end of runtime.c (it
 * needs gmrt), so it is one translation unit with the sequencer, and only under GRIND_NATIVE.
 *
 * What a request changes is named, not "the pattern": the stage is the live native bytes as they are (the dormant steps
 * past LEN, the other tracks, every padding bit), with only the selected track's rhythm fields (RHY) or micro (TIME)
 * written into its playable steps. Nothing is converted through the portable pattern and back. */

static be_recipe be_act[NTRK];        /* the recipes of the live pattern */
static be_recipe be_undo[NTRK];       /* the recipes that belong to gmrt.undo (swapped with it) */
static be_patch be_pend, be_stage;    /* the one request's scope (main loop writes both), and what its stage publishes */
static gm_config be_undo_cfg;         /* the generator config that belongs to gmrt.undo (swapped with it) */
static uint64_t be_events_seen;       /* the steps of the selected track the pending mutation already protects as events */
static uint8_t be_last_was_be;          /* the last commit the hook saw was a layer mutation (what the panel says about it) */
static uint8_t be_commit_was_be;       /* the commit being made is a layer mutation (hook to post-hook) */
static uint8_t be_events_known;       /* be_events_seen is the mask the candidate was made with (set by be_build) */
static uint8_t be_cfg_known, be_undo_known;   /* active_config (be_undo_cfg) made the live (undo) pattern; else it is only a boot or load default */

/* The timbre contour at the actual FM hit. A sequenced step opens a context around its drum_play (be_hit_ctx), fm_trigger
 * asks be_fm_params for its knobs, and the context closes. The step's offset is latched per track (be_lat) when the
 * step fires, so its ratchet repeats play the same timbre however the pattern moves meanwhile; a hit with no context
 * (a pad, MIDI note) is a plain hit. Nothing here writes a knob: the track's own array, its LFO's set value, the motion
 * and lock banks are never touched, so what a player or automation set is exactly what it was. */
static struct { int8_t delta; uint8_t track, target, on; } be_hit;
static int8_t be_lat[NTRK];
static uint8_t be_lat_target[NTRK];                    /* the knob the latched offset belongs to */

/* BE05 SOUND MORPH (session RAM, like MODE / BRUT: no saved format): per track two captured endpoints, a POS 0..100 and ON.
 * A hit asks for the knobs through be_fm_params / be_fm_brutal, which interpolate at the moment of the trigger and nothing
 * else: no knob, motion or lock byte is written, and the voice keeps what it latched. A sequenced step latches the POS of its
 * first hit (be_mlat, 0xFF = plain) like it latches its contour, so a roll cannot change sound while it repeats. All
 * writers hold the IRQ guard; the audio side only reads. */
static be_endpoint be_ep[NTRK][2];
static uint8_t be_mpos[NTRK], be_mon[NTRK];
static uint8_t be_mlat[NTRK];
static uint8_t be_mctx;                                /* 1 + the track whose step is playing now (0: a hit with no context) */
/* BE06 T15 MOVE: one session-wide 0..200 (100 neutral) that scales the approved LFO contributions (lfo.c lfo_move_ok) and the
 * TIMBRE contour at the FM hit; nothing it scales is stored. The main loop writes it under the IRQ guard, the audio side reads
 * the one byte. Not in the session export yet (T16): every context reset (boot, INIT, a load, a cue's switch) brings 100. */
static uint8_t be_move = 100;

/* BE05 T14 part 2: the session revision. A host exports the session in several frames; the pair (epoch, revision) says whether
 * what it read is still what the device holds. The revision advances exactly when a byte the export reads really changes
 * (a writer compares before and after; a same-value store, an LFO / motion transient, the playhead and a read-only preview do
 * not move it) and is separate from the native dependency revision (gmrt.ctl): a live POS turn must not cancel a staged
 * mutation. The epoch advances when the context is replaced (project load, cue switch, INIT ALL) and when the revision wraps,
 * so a token from before either is stale. Bumps run with the IRQs off or in the ISR, so a token read under the guard sees a
 * writer's whole change or none of it. The exporter runs in the main loop: a main-loop writer cannot interleave with it. */
static uint32_t be_sx_epoch, be_sx_rev;

static void be_sx_bump_isr(void)
{
    if (++be_sx_rev == 0)
        be_sx_epoch++;                                     /* (a wrap: a token from the last lap must not match) */
}

static void be_sx_bump(void)
{
    fm1_irq_off();
    be_sx_bump_isr();
    fm1_irq_on();
}

static void be_sx_context_isr(void)
{
    be_sx_epoch++;                                         /* (the revision runs on: only the epoch is compared first, and a lone increment cannot race a bump into a lost one) */
}

static uint32_t be_sx_epoch_isr(void) { return be_sx_epoch; }
static int be_sx_is_isr(uint32_t epoch, uint32_t rev) { return epoch == be_sx_epoch && rev == be_sx_rev; }
static void be_sx_token_isr(uint32_t *epoch, uint32_t *rev)
{
    *epoch = be_sx_epoch;
    *rev = be_sx_rev;
}

/* the token, both halves read under one guard */
static void be_sx_token(uint32_t *epoch, uint32_t *rev)
{
    fm1_irq_off();
    *epoch = be_sx_epoch;
    *rev = be_sx_rev;
    fm1_irq_on();
}

/* 1: the state is still the one the token was taken at */
static int be_sx_current(uint32_t epoch, uint32_t rev)
{
    int ok;
    fm1_irq_off();
    ok = epoch == be_sx_epoch && rev == be_sx_rev;
    fm1_irq_on();
    return ok;
}

static int be_sx_recipes_differ(void) { return memcmp(be_act, be_undo, sizeof be_act) != 0; }

/* What track k's sound export reads, as bytes: the resting knobs (never an LFO's or a lock's transient), the recipe with its
 * layer locks, the morph endpoints, POS and ON, the preset the sound is a copy of and whether it was edited. A copy and a
 * byte compare, not a hash: for the compound writers (a model, a preset, a recipe) that touch many bytes. The recipe and the
 * endpoints are held as bytes and moved by memcpy (no object is read through another type). */
_Static_assert(sizeof(be_recipe) == 20 && sizeof(be_endpoint) == 20, "be_sx_snap_t holds a recipe and two endpoints as 20 bytes each");
static void be_sx_snap_take(be_sx_snap_t *o, uint32_t k)
{
    uint32_t i;
    memset(o, 0, sizeof *o);                              /* (the padding is the same bytes every time) */
    for (i = 0; i < P_COUNT; i++)
        o->rest[i] = be_sx_rest(k, i);
    memcpy(o->act, &be_act[k], sizeof o->act);
    memcpy(o->ep[0], &be_ep[k][0], sizeof o->ep[0]);
    memcpy(o->ep[1], &be_ep[k][1], sizeof o->ep[1]);
    o->pos = be_mpos[k];
    o->on = be_mon[k];
    o->pre_lo = (uint8_t)(trk[k].pre & 0xFFu);
    o->pre_hi = (uint8_t)(trk[k].pre >> 8);
    o->pre_ed = trk[k].pre_ed;
}
static int be_sx_snap_differs(const be_sx_snap_t *o, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        if (o->rest[i] != be_sx_rest(k, i))
            return 1;
    return memcmp(o->act, &be_act[k], sizeof o->act) != 0 || memcmp(o->ep[0], &be_ep[k][0], sizeof o->ep[0]) != 0 ||
           memcmp(o->ep[1], &be_ep[k][1], sizeof o->ep[1]) != 0 || o->pos != be_mpos[k] || o->on != be_mon[k] ||
           o->pre_lo != (uint8_t)(trk[k].pre & 0xFFu) || o->pre_hi != (uint8_t)(trk[k].pre >> 8) || o->pre_ed != trk[k].pre_ed;
}

static const uint8_t BE_TARGET_PID[BE_TARGET_N] = {P_E2, P_E4, P_E6};   /* INDEX, MDEC, FBK of the generic FM model */

static void be_hit_ctx(track_t *t, int first)
{
    uint32_t k = (uint32_t)(t - trk);
    const be_recipe *r;
    be_hit.on = 0;
    be_mctx = 0;
    if (k >= NTRK)
        return;
    be_mctx = (uint8_t)(k + 1u);
    if (first)
        be_mlat[k] = be_mon[k] ? be_mpos[k] : 0xFFu;   /* (the POS this step, and its roll, plays) */
    r = &be_act[k];                                    /* (formed after the track check) */
    if (first) {
        int32_t d = 0;
        if (t->p[P_MODEL] == DM_FM && (r->flags & BE_FLAG_TIMBRE) && r->target < BE_TARGET_N)
            d = be_contour(r, (uint8_t)k, (uint8_t)t->seq_idx);   /* (latched whoever owns the knob now: ownership is read per hit below, it can end mid-roll) */
        be_lat[k] = (int8_t)d;
        be_lat_target[k] = r->target;
    }
    if (!be_lat[k] || be_lat_target[k] >= BE_TARGET_N || motion_moved(k, BE_TARGET_PID[be_lat_target[k]]) || lock_held(k, BE_TARGET_PID[be_lat_target[k]]))
        return;                                            /* (the raw offset stays latched; automation that took the knob since, e.g. at an early roll's boundary, owns it) */
    be_hit.track = (uint8_t)k;
    be_hit.target = be_lat_target[k];
    be_hit.delta = be_lat[k];
    be_hit.on = 1;
}

static void be_hit_end(void) { be_hit.on = 0; be_mctx = 0; }

static int be_morph_ready(uint32_t k);
static int be_morph_auditioning(uint32_t k);               /* ui_preset.c: a PRESETS audition holds the track's knobs (the harness without a UI: 0) */

/* The POS this hit plays: the step's latched one inside a sequenced context, else the live one; -1 = no morph. */
static int be_morph_hit_pos(uint32_t k)
{
    if (k >= NTRK || be_morph_auditioning(k))
        return -1;                                         /* (an audition plays the preset's own knobs; the morph is back when it ends) */
    if (be_mctx == k + 1u)                                 /* (a latched POS meets a pair that stopped matching since: plain knobs for the rest of the roll) */
        return be_mlat[k] == 0xFFu || !be_morph_ready(k) ? -1 : (int)be_mlat[k];
    return be_mon[k] ? (int)be_mpos[k] : -1;
}

/* FM knobs for the hit being started: t->p[P_E0..] itself, or a copy. Order, per knob: the set value (the morph's value at
 * POS when morph is on and no automation owns the knob, else the knob), then BE02's contour on the targeted knob, clamped,
 * then the LFO's contribution kept unclamped (lfo.c), clamped again. A knob that MOTION or a lock owns keeps its value. */
static const int16_t *be_fm_params(const track_t *t, int16_t *buf)
{
    uint32_t k = (uint32_t)(t - trk), pid, i;
    const param_desc_t *d;
    int32_t base;
    int mp = be_morph_hit_pos(k);
    int ctx = be_hit.on && k == be_hit.track && be_hit.target < BE_TARGET_N;
    if (mp < 0 && !ctx)
        return &t->p[P_E0];
    memcpy(buf, &t->p[P_E0], 8u * sizeof buf[0]);
    if (mp >= 0) {
        int16_t res[8];
        uint8_t br;
        be_morph_resolve(&be_ep[k][0], &be_ep[k][1], (unsigned)mp, res, &br);
        for (i = 0; i < 8u; i++) {
            pid = P_E0 + i;
            if (motion_moved(k, pid) || lock_held(k, pid))
                continue;                                  /* (automation owns it, even when its value equals the old base) */
            d = track_desc(t, pid);
            base = res[i];
            if (ctx && pid == BE_TARGET_PID[be_hit.target])
                base = clamp(base + be_scale_delta(be_hit.delta, be_move), d->min, d->max);   /* (BE06: MOVE scales the contour once) */
            buf[i] = (int16_t)clamp(base + lfo_delta_unclamped(t, pid), d->min, d->max);
        }
        return buf;
    }
    pid = BE_TARGET_PID[be_hit.target];
    d = track_desc(t, pid);
    base = t->p[pid];
    for (i = 0; i < t->lnum; i++)
        if (t->lpid[i] == pid)
            base = t->lsave[i];                          /* the set value the LFO moves around */
    base = clamp(base + be_scale_delta(be_hit.delta, be_move), d->min, d->max);   /* (BE06: MOVE scales the contour once) */
    buf[pid - P_E0] = (int16_t)clamp(base + lfo_delta_unclamped(t, pid), d->min, d->max);
    return buf;
}

_Static_assert(BE_METAL == 1 && BE_GROWL == 2 && BE_CHAOS == 3 && BE_NOISE == 4, "dm_fm.c BRUT_* mirror be.h");

/* BE03: the track's BRUTAL MODE / BRUT as fm_trigger latches them into the voice; OFF or BRUT 0 is the legacy voice (0). */
static uint32_t be_fm_brutal(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk);
    const be_recipe *r;
    if (k >= NTRK)
        return 0;
    r = &be_act[k];
    {
        int mp = be_morph_hit_pos(k);
        uint8_t mode = r->mode, brutal = r->brutal;
        if (mp >= 0) {                                     /* BE05: the endpoints' MODE (the same at both ends) and the interpolated BRUT */
            int16_t res[8];
            be_morph_resolve(&be_ep[k][0], &be_ep[k][1], (unsigned)mp, res, &brutal);
            mode = be_ep[k][0].mode;
        }
        if (mode == BE_OFF || mode >= BE_MODE_N || brutal == 0)
            return 0;
        return 0x10000u | (uint32_t)mode << 8 | (brutal > BE_BRUTAL_MAX ? BE_BRUTAL_MAX : brutal);
    }
}

/* ---- BE05 SOUND MORPH state API. Main loop; every writer holds the IRQ guard (the audio side reads be_ep / be_mon / be_mpos). */
static int be_morph_ready(uint32_t k)                    /* two compatible endpoints of the current FM voice */
{
    return k < NTRK && trk[k].p[P_MODEL] == DM_FM && be_morph_compatible(&be_ep[k][0], &be_ep[k][1]) &&
           be_ep[k][0].model == DM_FM;
}

/* Clear one track's endpoints and ON (a model that is not the FM voice, a new context). */
static void be_morph_clear(uint32_t k)
{
    if (k >= NTRK)
        return;
    memset(be_ep[k], 0, sizeof be_ep[k]);
    be_mon[k] = 0;
    be_mpos[k] = 0;
    be_mlat[k] = 0xFFu;
}

/* ON/OFF. ON needs two valid, compatible endpoints on the FM voice; refused (nothing changes) otherwise. OFF always works. */
static int be_morph_set_on(uint32_t k, int on)
{
    if (k >= NTRK)
        return GM_INVALID;
    fm1_irq_off();
    if (on && !be_morph_ready(k)) {
        fm1_irq_on();
        return GM_UNSUPPORTED;
    }
    if (be_mon[k] != (uint8_t)(on != 0))
        be_sx_bump_isr();                                  /* BE05 T14: ON really changes */
    be_mon[k] = (uint8_t)(on != 0);
    fm1_irq_on();
    return GM_OK;
}

/* BE06 T15: MOVE 0..200 (above is 200). Main loop; the session revision moves only when the value really changes. */
static void be_move_set(uint32_t v)
{
    uint8_t nv = (uint8_t)(v > 200u ? 200u : v);
    fm1_irq_off();
    if (be_move != nv)
        be_sx_bump_isr();
    be_move = nv;
    fm1_irq_on();
}

static void be_morph_set_pos(uint32_t k, uint32_t pos)
{
    if (k >= NTRK)
        return;
    fm1_irq_off();
    if (be_mpos[k] != (uint8_t)(pos > BE_POS_MAX ? BE_POS_MAX : pos))
        be_sx_bump_isr();                                  /* BE05 T14: POS really changes (a live POS turn never touches the native revision) */
    be_mpos[k] = (uint8_t)(pos > BE_POS_MAX ? BE_POS_MAX : pos);
    fm1_irq_on();
}

/* CAP: endpoint slot (0 = A, 1 = B) takes the track's resting FM knobs (motion's base, a lock's value under it, an LFO's set
 * value, never a transient), its model and its base BRUTAL MODE / BRUT, in one guarded bounded copy; the valid flag is set only
 * when the whole endpoint validates, else nothing changes. A re-capture that leaves the pair incompatible turns ON off. */
static int be_morph_capture(uint32_t k, uint32_t slot)
{
    be_endpoint e;
    uint32_t i;
    if (k >= NTRK || slot > 1u)
        return GM_INVALID;
    fm1_irq_off();
    if (trk[k].p[P_MODEL] != DM_FM) {
        fm1_irq_on();
        return GM_UNSUPPORTED;
    }
    memset(&e, 0, sizeof e);
    for (i = 0; i < 8u; i++)
        e.p[i] = motion_rest(k, P_E0 + i);
    e.model = (uint8_t)trk[k].p[P_MODEL];
    e.mode = be_act[k].mode;
    e.brutal = be_act[k].brutal;
    e.flags = BE_EP_VALID;
    if (!be_endpoint_valid(&e)) {
        fm1_irq_on();
        return GM_INVALID;
    }
    if (memcmp(&be_ep[k][slot], &e, sizeof e))
        be_sx_bump_isr();                                  /* BE05 T14: a CAP of the endpoint it already holds moves nothing */
    be_ep[k][slot] = e;
    if (!be_morph_compatible(&be_ep[k][0], &be_ep[k][1])) {
        if (be_mon[k])
            be_sx_bump_isr();                              /* (ON goes off with the pair) */
        be_mon[k] = 0;
        be_mlat[k] = 0xFFu;                                /* (a roll's latched POS dies with the pair it was latched for: a later compatible capture must not revive it) */
    }
    fm1_irq_on();
    return GM_OK;
}

/* What the MORPH page says about one track: not an FM voice, nothing / one end captured, two compatible ends, two that no longer
 * match (a model, RATIO or BRUTAL MODE changed one end), or ON. Display and the ON refusal's reason only. */
enum { BM_NOFM, BM_EMPTY, BM_A_ONLY, BM_B_ONLY, BM_READY, BM_MISMATCH, BM_ON };
static uint32_t be_morph_state(uint32_t k)
{
    int a, b;
    if (k >= NTRK || trk[k].p[P_MODEL] != DM_FM)
        return BM_NOFM;
    a = be_ep[k][0].flags & BE_EP_VALID;
    b = be_ep[k][1].flags & BE_EP_VALID;
    if (!a || !b)
        return a ? BM_A_ONLY : b ? BM_B_ONLY : BM_EMPTY;
    if (!be_morph_ready(k))
        return BM_MISMATCH;
    return be_mon[k] ? BM_ON : BM_READY;
}

/* A manual edit of the base sound (a morphed knob, the BRUTAL page, a committed preset): ON would hide it, so ON goes off; the
 * endpoints stay for the next ON. The caller names the knob: an unrelated parameter changes nothing. No IRQ guard of its own:
 * callers inside an IRQ-off update (editor SET, MIDI CC, preset load) must not re-enable the IRQs. */
static void be_morph_base_edited(uint32_t k, uint32_t id)
{
    if (k >= NTRK || !be_mon[k] || (id != P_MODEL && (id < P_E0 || id > P_E7)))
        return;
    be_mon[k] = 0;                                         /* (the session revision: every caller brackets its whole write with the track's fingerprint, ON included) */                                         /* (one byte store: the editor, MIDI and preset callers hold the IRQ guard already, a bare caller needs none) */
}

/* the recipe fields the TIMBRE page and a TMBR commit own; the keys (RHY / TIME / TMBR) and the locks are not part of it */
static void be_group_copy(be_recipe *d, const be_recipe *s)
{
    d->curve = s->curve;
    d->target = s->target;
    d->amount = s->amount;
    d->flags = s->flags;
    d->span = s->span;
    d->mode = s->mode;
    d->brutal = s->brutal;
}

static void be_drop_pending(uint8_t track, uint8_t layers);
static int be_candidate_valid(uint8_t track, uint8_t layers);

/* drum_set_model (every MODEL change: the panel, the editor, a preset, a kit): a model without the timbre recipe has none, and
 * what was queued for it is wrong. A recipe that was on the track does not come back when the model does. The callers hold the
 * IRQ guard already (model_step, the editor, G_INITSND, gm_kit_roles; a boot's kit runs before the IRQs are on): this adds none,
 * so it cannot enable the IRQs inside their update. */
static void be_model_changed(track_t *t, uint32_t model)
{
    uint32_t k = (uint32_t)(t - trk);
    be_recipe nr;
    if (k >= NTRK || model == DM_FM)
        return;
    be_morph_clear(k);                                     /* (BE05: the endpoints are of the FM voice: an incompatible model drops them, ON with them) */
    be_recipe_init(&nr, 0, (uint8_t)k);                    /* (only its field defaults are used) */
    be_lat[k] = 0;                                         /* a roll that is under way (rat_due) must not play the old voice's contour on the new one */
    be_group_copy(&be_act[k], &nr);
    be_group_copy(&be_undo[k], &nr);
    be_drop_pending((uint8_t)k, BE_TMBR);
}

/* BE03: MODE and BRUT belong to the session, not to a preset: every committed preset load (also FM to FM, which
 * be_model_changed leaves alone) starts them OFF / 0. Nothing else of the recipe is touched. */
static void be_brutal_reset(track_t *t)
{
    uint32_t k = (uint32_t)(t - trk);
    if (k >= NTRK)
        return;
    be_act[k].mode = be_undo[k].mode = BE_OFF;
    be_act[k].brutal = be_undo[k].brutal = 0;
    be_morph_base_edited(k, P_E0);                         /* (BE05: a committed load replaced the base knobs: ON would hide them) */
}

static void be_reset(void)
{
    uint32_t k;
    memset(be_lat, 0, sizeof be_lat);
    memset(be_lat_target, 0, sizeof be_lat_target);
    memset(be_ep, 0, sizeof be_ep);                        /* (BE05: the session's morph belongs to the context that is gone) */
    memset(be_mpos, 0, sizeof be_mpos);
    memset(be_mon, 0, sizeof be_mon);
    memset(be_mlat, 0xFF, sizeof be_mlat);
    be_move = 100;                                         /* (BE06: MOVE is neutral in a new context) */
    be_mctx = 0;
    be_hit.on = 0;
    be_sx_context_isr();                                   /* BE05 T14: a new context (a project, a cue's pattern, INIT ALL, boot): every older token is stale */
    for (k = 0; k < NTRK; k++)
        be_recipe_init(&be_act[k], gmrt.ctl.active_config.seed, (uint8_t)k);
    memcpy(be_undo, be_act, sizeof be_undo);
    be_undo_cfg = gmrt.ctl.active_config;
    be_cfg_known = be_undo_known = 0;
    memset(&be_pend, 0, sizeof be_pend);
    memset(&be_stage, 0, sizeof be_stage);
}

/* A project load or a cue's pattern switch: the recipes belong to the pattern that is gone, the layer locks are the
 * player's setting and stay. */
static void be_context_reset(void)
{
    uint8_t lk[NTRK];
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        lk[k] = be_act[k].locks;
    be_reset();
    gm_note.valid = 0;                                    /* the pattern the notice speaks of is gone */
    for (k = 0; k < NTRK; k++)
        be_act[k].locks = be_undo[k].locks = lk[k];
}

/* Main loop. The layers the track does not lock, from a fixed base: a candidate made from a changed pattern is dropped,
 * never rebased. GM_NO_CHANGE: every asked layer is locked. GM_UNSUPPORTED: only the timbre layer was asked of a track
 * that is not on the generic FM model, or a song runs. */
static gm_result be_submit_cfg(uint8_t track, uint8_t layers, const gm_config *panel)
{
    gm_request r;
    gm_result v;
    if (track >= NTRK || (layers & ~BE_ALL) || gm_validate_config(panel) != GM_OK)
        return GM_INVALID;
    layers &= (uint8_t)~be_act[track].locks;
    if (!layers)
        return GM_NO_CHANGE;
    if (trk[track].p[P_MODEL] != DM_FM)
        layers &= (uint8_t)~BE_TMBR;                      /* (the timbre recipe drives the generic FM model only) */
    if (!layers || chain.running)
        return GM_UNSUPPORTED;
    gmrt.scratch = 0;                                     /* (admission policy: the player's hand wins; a session import under way ends, its next DATA / COMMIT says ORDER) */
    memset(&r, 0, sizeof r);
    if (!++gmrt.next_rev)
        ++gmrt.next_rev;                                  /* (0 is no request) */
    r.revision = gmrt.next_rev;
    r.at = GM_BOUNDARY_PATTERN;                           /* (while playing: the END of the longest pattern) */
    r.kind = GM_REQUEST_BE_LAYER;
    r.follow_live = 0;
    fm1_irq_off();
    r.base_revision = gmrt.ctl.native_revision;
    r.config = be_cfg_known ? gmrt.ctl.active_config : *panel;   /* (the live pattern's config, else the panel's; chosen with the revision, in one guard: a context switch cannot come between) */
    r.config.bpm = panel->bpm;                            /* (the micro timing scales with the player's tempo now, not the one of the last generation) */
    v = gm_ctl_submit(&gmrt.ctl, &r);
    if (v == GM_OK) {
        memset(&be_pend, 0, sizeof be_pend);
        be_pend.request = r.revision;
        be_pend.base_revision = r.base_revision;
        be_pend.track = track;
        be_events_known = 0;                              /* (the build has not read the events yet: it will see any new one) */
        be_pend.layers = layers;
        if (gmrt.ctl.stage_state == GM_STAGE_FREE) {
            cue.q_gm = 0;                                 /* (the older stage is gone: nothing waits for a boundary) */
            if (!cue.q_slot && !cue.q_var)
                cue.now = 0;                              /* (nor for the next step a replaced STEP request asked for) */
        }
    }
    fm1_irq_on();
    return v;
}

/* The portable base of ONE track: its own playable steps, timing and KEEP cells. The other tracks are inert filler (a
 * valid empty timing, no cells, no KEEP): their grids and KEEPs are none of this mutation's business and must neither
 * block it nor be validated by it. A track that plays another source (GRIDS) is not mutated. */
static gm_result be_base_track(unsigned tr, const gm_config *cfg, const gm_rule_masks *rules)   /* rules: NULL when only TIME runs */
{
    uint32_t t, s, len = (uint32_t)clamp(trk[tr].p[P_SLEN], 1, NSTEP);
    uint8_t mus;
    gm_result res;
    if (trk[tr].p[P_SRC] != 0)
        return GM_UNSUPPORTED;
    res = gm_musical_division((uint8_t)trk[tr].p[P_SDIV], &mus);
    if (res != GM_OK)
        return res;
    memset(&gmrt.u.base, 0, sizeof gmrt.u.base);
    for (t = 0; t < NTRK; t++)
        gmrt.u.base.timing[t] = (gm_timing){rules ? rules->length[t] : 16u, cfg->grid.division, 0, 0};   /* (what the rules expect: valid, empty) */
    gmrt.u.base.timing[tr] = (gm_timing){(uint8_t)len, mus, (uint8_t)trk[tr].p[P_SSWING], 0};
    for (s = 0; s < len; s++) {
        gmrt.u.base.cell[tr][s] = gm_from_native(&trk[tr].step[s]);
        if (gm_keep_get(tr, s))
            gmrt.u.base.lock[(tr * NSTEP + s) >> 3] |= (uint8_t)(1u << ((tr * NSTEP + s) & 7u));
    }
    return GM_OK;
}

/* The steps of track tr that carry a parameter lock or a motion event: whole cells, protected as KEEP is. Read with the
 * IRQ off (the lock bank is written by the recorder). */
static uint64_t be_event_mask(unsigned tr, uint32_t len)
{
    uint64_t m = 0;
    uint32_t s;
    fm1_irq_off();
    for (s = 0; s < len; s++) {
        uint32_t i = lk_seek(&mo.b, tr, s);
        if (i < mo.b.count && (uint32_t)(mo.b.key[i] >> 7) == (tr << 6 | s))
            m |= UINT64_C(1) << s;
    }
    fm1_irq_on();
    return m;
}

/* Main loop, outside the IRQ: the native stage for the request. The base is the selected track as the core sees it
 * (gmrt.u.base); once it is no longer needed the same bytes become the native stage (gmrt.u.n). A native edit meanwhile
 * bumps the controller's revision, gm_ctl_finish then drops this candidate. */
#define BE_RETRIES 4u   /* further keys tried when one generates what the track already has (the recipe keys are not saved: after a restart the first one repeats the saved mutation) */
static gm_result be_build(const gm_request *r)
{
    be_patch p = be_pend;
    gm_config cfg = r->config, cfg0;
    uint32_t attempt;
    gm_cell merged[GM_STEPS];
    gm_rule_masks rules;
    uint64_t paired = 0, events;
    uint32_t k, s, len, changed = 0;
    uint8_t swing;
    unsigned tr, layers, timbre;
    gm_result res;
    if (gm_scratch_live() || p.request != r->revision || p.track >= NTRK)
        return GM_STALE;                                  /* (a session import holds gmrt.out: the request is dropped, NOT APPLIED) */
    tr = p.track;
    layers = p.layers & (BE_RHY | BE_TIME);
    timbre = trk[tr].p[P_MODEL] == DM_FM ? p.layers & BE_TMBR : 0u;   /* (the model may have changed since the submit) */
    p.layers &= (uint8_t)~(BE_TMBR & ~timbre);
    if (!p.layers)
        return GM_UNSUPPORTED;
    p.next = be_act[tr];
    len = 0;
    if (timbre) {                                         /* (the timbre recipe: metadata only, no cell and no grid is read) */
        be_recipe t;
        res = be_timbre_mutate(&be_act[tr], &t);
        if (res != GM_OK && !layers)
            return res;                                   /* (GM_NO_CHANGE: no key picked anything new) */
        if (res == GM_OK) {
            p.next.key[2] = t.key[2];
            p.next.curve = t.curve;
            p.next.target = t.target;
            p.next.amount = t.amount;
            p.next.flags = t.flags;
        } else {
            timbre = 0;
            p.layers &= (uint8_t)~BE_TMBR;                /* (nothing new for the timbre: the notice must not claim it) */
        }
    }
    if (layers & BE_RHY)
        p.next.key[0] = be_key_next(p.next.key[0]);
    if (layers & BE_TIME)
        p.next.key[1] = be_key_next(p.next.key[1]);
    if (layers & BE_RHY) {                                /* (TIME alone retimes this track's own grid: no rule pass) */
        res = gm_rules_build(&cfg, &rules);
        if (res != GM_OK)
            return res;
    }
    if (layers) {
        res = be_base_track(tr, &cfg, (layers & BE_RHY) ? &rules : NULL);
        if (res != GM_OK)
            return res;
    }
    cfg0 = cfg;
    for (attempt = 0; layers; attempt++) {                       /* (a key that changes nothing is followed by the next, a few times) */
        cfg = cfg0;
        paired = 0;
        changed = 0;
        if (layers & BE_RHY) {                                /* the rhythm: the generator, keyed by the RHY layer alone */
            cfg.mutation = p.next.key[0];
            res = gm_generate(&cfg, &gmrt.u.base, &gmrt.out);
            if (res != GM_OK)
                return res;
            if (gmrt.out.timing[tr].length != gmrt.u.base.timing[tr].length ||
                gmrt.out.timing[tr].division != gmrt.u.base.timing[tr].division)
                return GM_UNSUPPORTED;                        /* the rules would change this track's grid: not converted */
            if (tr == GM_KICK || tr == GM_SNARE)
                paired = rules.paired;                        /* (kick and snare share these hits: this track alone must not split them) */
        }
        len = gmrt.u.base.timing[tr].length;
        swing = gmrt.u.base.timing[tr].swing;
        events = be_event_mask(tr, len);
        be_events_seen = events;
        be_events_known = 1;
        cfg.grid.division = gmrt.u.base.timing[tr].division;  /* (the micro span follows the grid the track really has) */
        for (s = 0; s < len; s++) {
            int pairedstep = (int)((paired >> s) & 1u);       /* kick and snare share this hit: its presence is not ours to change */
            unsigned lay = pairedstep ? (layers & ~BE_RHY) : layers;
            gm_cell b = gmrt.u.base.cell[tr][s], c = (lay & BE_RHY) ? gmrt.out.cell[tr][s] : b;
            int prot = gm_is_locked(&gmrt.u.base, tr, s) || ((events >> s) & 1u);
            if ((lay & BE_TIME) && (c.flags & GM_ON))         /* (the timing of a hit the merged rhythm keeps; TIME still moves a paired one) */
                c.micro = be_time_micro(&cfg, p.next.key[1], tr, s, swing);
            else
                c.micro = b.micro;                            /* (a step that does not play keeps its dormant timing) */
            res = be_merge_cell(b, c, lay, prot, &merged[s]);
            if (res != GM_OK)
                return res;
            changed |= memcmp(&b, &merged[s], sizeof b) != 0;
        }
        if (changed || attempt >= BE_RETRIES)
            break;
        if (layers & BE_RHY)
            p.next.key[0] = be_key_next(p.next.key[0]);
        if (layers & BE_TIME)
            p.next.key[1] = be_key_next(p.next.key[1]);
    }
    if (!changed && !timbre)
        return GM_NO_CHANGE;                              /* (a new key alone is not a change: it is not published) */
    for (k = 0; k < NTRK; k++) {                          /* the base is dead: the live bytes, exactly, become the stage */
        memcpy(gmrt.u.n.st[k], trk[k].step, sizeof trk[k].step);
        gmrt.u.n.len[k] = (uint8_t)trk[k].p[P_SLEN];
        gmrt.u.n.div[k] = (uint8_t)trk[k].p[P_SDIV];
        gmrt.u.n.swing[k] = (uint8_t)trk[k].p[P_SSWING];
        gmrt.u.n.src[k] = (uint8_t)trk[k].p[P_SRC];
    }
    for (s = 0; s < len; s++) {                           /* only the named fields of the playable steps */
        step_t *n = &gmrt.u.n.st[tr][s];
        gm_cell m = merged[s];
        if (layers & BE_RHY) {
            n->on = m.flags & 1u;
            n->acc = (m.flags >> 1) & 1u;
            n->slide = (m.flags >> 2) & 1u;
            n->tie = (m.flags >> 3) & 1u;
            n->rat = (m.flags >> GM_RAT_SHIFT) & 3u;
            n->cond = m.cond;
            n->nt = m.note;
        }
        if (layers & BE_TIME)
            n->micro = m.micro;
    }
    p.changed = 1;
    be_stage = p;
    return GM_OK;
}

/* The boundary (ISR, or the main loop with the IRQ off), after the swap: what UNDO brings back is the recipes the
 * pattern had, and the new ones belong to the new bytes. */
static void be_commit_hook(void)
{
    memcpy(be_undo, be_act, sizeof be_undo);
    be_undo_cfg = gmrt.ctl.active_config;                 /* (the commit that follows replaces it) */
    be_undo_known = be_cfg_known;
    be_last_was_be = gmrt.ctl.stage_req.kind == GM_REQUEST_BE_LAYER;
    if (be_last_was_be) {
        be_commit_was_be = 1;                             /* (a track's layers are not a style: the live config and its known bit stay, see be_post_commit) */
        if (be_stage.request == gmrt.ctl.stage_req.revision && be_stage.track < NTRK) {
            be_recipe *a = &be_act[be_stage.track];           /* (only the fields the request's layers own: a lock or a TIMBRE knob set while the
                                                               * candidate waited is the player's, not the patch's) */
            const be_recipe *n = &be_stage.next;
            if (be_stage.layers & BE_RHY)
                a->key[0] = n->key[0];
            if (be_stage.layers & BE_TIME)
                a->key[1] = n->key[1];
            if ((be_stage.layers & BE_TMBR) && trk[be_stage.track].p[P_MODEL] == DM_FM) {   /* (a model change after the build: nothing to publish) */
                a->key[2] = n->key[2];
                a->curve = n->curve;
                a->target = n->target;
                a->amount = n->amount;
                a->flags = n->flags;
            }
        }
        return;
    }
    be_commit_was_be = 0;
    be_cfg_known = 1;                                     /* a whole pattern was generated from stage_req.config */
    if (gmrt.ctl.stage_req.kind == GM_REQUEST_STYLE ||    /* a new style is a new pattern: the recipe history starts over (the locks stay) */
        gmrt.ctl.stage_req.config.algorithm != gmrt.ctl.active_config.algorithm ||    /* (also when a WHEN turn replaced the queued STYLE request with a MORPH of the new style) */
        gmrt.ctl.stage_req.config.seed != gmrt.ctl.active_config.seed ||
        gmrt.ctl.stage_req.config.grid.num != gmrt.ctl.active_config.grid.num ||    /* (TECH and MATH share an algorithm and a seed: the grid tells them apart) */
        gmrt.ctl.stage_req.config.grid.den != gmrt.ctl.active_config.grid.den ||
        gmrt.ctl.stage_req.config.grid.division != gmrt.ctl.active_config.grid.division ||
        gmrt.ctl.stage_req.config.grid.bars != gmrt.ctl.active_config.grid.bars) {
        uint32_t k;
        for (k = 0; k < NTRK; k++) {
            uint8_t locks = be_act[k].locks;
            be_recipe_init(&be_act[k], gmrt.ctl.stage_req.config.seed, (uint8_t)k);
            be_act[k].locks = locks;
        }
    }
}

/* After gm_ctl_commit (same guard): a layer mutation does not change which generator made the pattern. */
static void be_post_commit(void)
{
    gm_note.commits = gmrt.ctl.commits;                   /* the commit just made: its identity after the revision bump */
    gm_note.native_revision = gmrt.ctl.native_revision;
    gm_note.undo_id = gmrt.undo_id;
    gm_note.kind = (uint8_t)gmrt.ctl.stage_req.kind;
    gm_note.bpm = gmrt.ctl.stage_req.config.bpm;         /* (before a layer commit restores be_undo_cfg below) */
    gm_note.track = be_last_was_be && be_stage.track < NTRK ? be_stage.track : 0xFFu;
    gm_note.layers = be_last_was_be ? be_stage.layers : (uint8_t)(BE_RHY | BE_TIME);
    gm_note.valid = 1;
    if (be_commit_was_be) {
        gmrt.ctl.active_config = be_undo_cfg;
        be_commit_was_be = 0;
    }
}

/* UNDO / REDO (IRQ off): the recipes swap with the bytes, so a second one undoes the first. */
static void be_undo_hook(void)
{
    be_recipe tmp[NTRK];
    gm_config cfg = gmrt.ctl.active_config;
    uint8_t known = be_cfg_known;
    uint32_t k;
    gmrt.ctl.active_config = be_undo_cfg;                 /* the generator config goes with the pattern it made */
    be_undo_cfg = cfg;
    be_cfg_known = be_undo_known;
    be_undo_known = known;
    memcpy(tmp, be_act, sizeof tmp);
    memcpy(be_act, be_undo, sizeof tmp);
    memcpy(be_undo, tmp, sizeof tmp);
    for (k = 0; k < NTRK; k++) {                          /* the locks are the player's setting, not part of the pattern's history */
        be_act[k].locks = tmp[k].locks;
        be_undo[k].locks = tmp[k].locks;
    }
}

/* The one rule for a candidate that is not live yet: is there a BE request (pending, being made, or waiting for the
 * END) for this track that carries one of these layers? Everything that makes such a candidate wrong asks this under the
 * IRQ guard of the change (a layer lock, a new event) and drops it with be_drop_pending. Native edits, KEEP changes,
 * project switches, undo and STOP are caught by the controller's revision and gm_runtime_stop instead. */
static int be_candidate_valid(uint8_t track, uint8_t layers)
{
    return be_pend.track == track && (be_pend.layers & layers) &&
           ((gmrt.ctl.has_pending && gmrt.ctl.pending.kind == GM_REQUEST_BE_LAYER && gmrt.ctl.pending.revision == be_pend.request) ||
            ((gmrt.ctl.stage_state == GM_STAGE_WRITING || gmrt.ctl.stage_state == GM_STAGE_READY) &&
             gmrt.ctl.stage_req.kind == GM_REQUEST_BE_LAYER && gmrt.ctl.stage_req.revision == be_pend.request));
}

/* A change made the candidate wrong: it is dropped and the player is told (NOT APPLIED); they ask again. IRQ off. */
static void be_drop_pending(uint8_t track, uint8_t layers)
{
    if (be_candidate_valid(track, layers)) {
        gm_runtime_stop();
        gmrt.ctl.status = GM_STALE;
    }
}

/* A parameter lock or motion event was written to step s of a track (IRQ off). Only the FIRST event of a step changes
 * what a queued mutation must protect: the candidate already keeps every step in be_events_seen whole, so a new value on
 * such a step is safe, and a step that had no event would be silenced. */
static void be_events_changed_isr(uint32_t track, uint32_t step)
{
    if (track >= NTRK || step >= (uint32_t)clamp(trk[track].p[P_SLEN], 1, NSTEP))
        return;                                       /* (a dormant step: the candidate never touches its bytes) */
    if (track == be_pend.track && (!be_events_known || ((be_events_seen >> step) & 1u)))
        return;                                       /* (not read yet: the build sees it; already protected whole) */
    be_drop_pending((uint8_t)track, BE_ALL);
}

static void be_lock_set(uint8_t track, uint8_t bit, int on)
{
    if (track >= NTRK)
        return;
    fm1_irq_off();
    be_sx_fp_decl(be_fp, track);                           /* BE05 T14: a lock set the way it is moves nothing */
    if (on) {
        be_act[track].locks |= bit;
        be_drop_pending(track, bit);
    } else {
        be_act[track].locks &= (uint8_t)~bit;
    }
    be_sx_fp_chk_isr(be_fp, track);
    fm1_irq_on();
}

/* The TIMBRE page's knobs: a deliberate change of one track's recipe, live at once (the contour of the next hit follows it).
 * It is the player's setting like a lock: a mutation never undoes it, and a queued timbre candidate (made from the old
 * recipe, it would put that back at the boundary) is dropped. AMT above 0 makes the recipe live, AMT 0 is neutral again.
 * Only the generic FM model has a timbre recipe: another model keeps no metadata. Nothing here touches a step byte. */
/* BE03: the BRUTAL page's MODE and BRUT are the same kind of setting, latched by the next FM hit (a ringing voice keeps its
 * own). No candidate depends on them (a TMBR commit copies only its own fields), so nothing queued is dropped. */
enum { BE_SET_CURVE, BE_SET_AMOUNT, BE_SET_SPAN, BE_SET_TARGET, BE_SET_MODE, BE_SET_BRUTAL };
static gm_result be_recipe_set(uint8_t track, uint8_t field, uint8_t value)
{
    be_recipe n;
    if (track >= NTRK || field > BE_SET_BRUTAL)
        return GM_INVALID;
    fm1_irq_off();                                        /* read, check and write in one guard: a commit at the END cannot come between */
    be_sx_fp_decl(be_fp, track);                          /* BE05 T14: the session revision: the recipe, ON (the base MODE / BRUT ends it) */
    n = be_act[track];
    switch (field) {
    case BE_SET_CURVE:
        n.curve = value;
        break;
    case BE_SET_AMOUNT:
        n.amount = value;
        n.flags = (uint8_t)(value ? n.flags | BE_FLAG_TIMBRE : n.flags & ~BE_FLAG_TIMBRE);
        break;
    case BE_SET_SPAN:
        n.span = value;
        break;
    case BE_SET_MODE:
        n.mode = value;
        break;
    case BE_SET_BRUTAL:
        n.brutal = value;
        break;
    default:
        n.target = value;
        break;
    }
    if (!be_recipe_valid(&n)) {
        fm1_irq_on();
        return GM_INVALID;
    }
    if (trk[track].p[P_MODEL] != DM_FM) {
        fm1_irq_on();
        return GM_UNSUPPORTED;
    }
    if (field >= BE_SET_MODE) {
        if (n.mode != be_act[track].mode || n.brutal != be_act[track].brutal)
            be_morph_base_edited(track, P_E0);            /* (BE05: the base MODE / BRUT is what ON replaces; the same value replaces nothing) */
        be_act[track] = n;
        be_undo[track].mode = n.mode;                     /* the player's, like a TIMBRE knob: undo and redo leave it */
        be_undo[track].brutal = n.brutal;
    } else if (memcmp(&n, &be_act[track], sizeof n)) {    /* (no change: a queued candidate and the undo snapshot are still right) */
        be_act[track] = n;
        be_group_copy(&be_undo[track], &n);               /* the edit is the player's: undo and redo leave it (the snapshot follows it) */
        be_undo[track].key[2] = n.key[2];                 /* (with its CHAOTIC key: that is part of what the contour sounds like) */
        be_drop_pending(track, BE_TMBR);
    }
    be_sx_fp_chk_isr(be_fp, track);
    fm1_irq_on();
    return GM_OK;
}
