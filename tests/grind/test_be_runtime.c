/* SPDX-License-Identifier: GPL-3.0-only */
/* BE01 T02: scoped (per track, per layer) mutation published on the real native runtime and sequencer. */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
/* The window between "undo observed a valid snapshot" and "undo takes the guard": a test runs real code in it. */
static void (*race_hook)(void);
#define GM_UNDO_RACE_HOOK() do { if (race_hook) race_hook(); } while (0)
#include "../drum_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

typedef struct {
    step_t st[NTRK][NSTEP];
    int16_t len[NTRK], div[NTRK], swing[NTRK], src[NTRK];
} snap_t;

static void take(snap_t *s)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        memcpy(s->st[k], trk[k].step, sizeof s->st[k]);
        s->len[k] = trk[k].p[P_SLEN];
        s->div[k] = trk[k].p[P_SDIV];
        s->swing[k] = trk[k].p[P_SSWING];
        s->src[k] = trk[k].p[P_SRC];
    }
}
static int track_same(const snap_t *s, uint32_t k)
{
    return !memcmp(s->st[k], trk[k].step, sizeof s->st[k]) && s->len[k] == trk[k].p[P_SLEN] &&
           s->div[k] == trk[k].p[P_SDIV] && s->swing[k] == trk[k].p[P_SSWING] && s->src[k] == trk[k].p[P_SRC];
}
static int others_same(const snap_t *s, uint32_t except)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (k != except && !track_same(s, k))
            return 0;
    return 1;
}

#define SEL 2u
/* a layer mutation from the live config (no panel in this harness) */
static gm_result submit_live(uint8_t track, uint8_t layers) { return be_submit_cfg(track, layers, &gmrt.ctl.active_config); }
static void fresh(void)
{
    gm_pattern p;
    host_init();
    song.g[G_BPM] = 120;
    gm_runtime_reset();
    assert(gm_factory_pattern(1, &p) == GM_OK);
    assert(gm_native_publish(&p) == GM_OK);
    memset(&trk[SEL].step[NSTEP - 1], 0xA7, sizeof(step_t));     /* a dormant native byte pattern past LEN (if LEN < 64) */
    gm_runtime_reset();
}
static void settle(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        gm_runtime_poll();
}

static void rhythm_only(void)
{
    snap_t before;
    uint32_t s, ok = 1, changed = 0, len;
    be_recipe old;
    fresh();
    take(&before);
    len = (uint32_t)trk[SEL].p[P_SLEN];
    old = be_act[SEL];
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    ok &= others_same(&before, SEL);                              /* no other track moves */
    ok &= trk[SEL].p[P_SLEN] == before.len[SEL] && trk[SEL].p[P_SDIV] == before.div[SEL] &&
          trk[SEL].p[P_SSWING] == before.swing[SEL] && trk[SEL].p[P_SRC] == before.src[SEL];
    for (s = 0; s < len; s++) {
        const step_t *a = &before.st[SEL][s], *b = &trk[SEL].step[s];
        ok &= a->micro == b->micro;                               /* RHY alone never touches the timing */
        changed |= a->on != b->on || a->acc != b->acc || a->slide != b->slide || a->tie != b->tie || a->rat != b->rat ||
                   a->cond != b->cond || a->nt != b->nt;
    }
    ok &= changed != 0u;                                          /* the rhythm really changed */
    ok &= len == NSTEP || !memcmp(&before.st[SEL][len], &trk[SEL].step[len], (NSTEP - len) * sizeof(step_t));   /* dormant bytes */
    ok &= be_act[SEL].key[0] == be_key_next(old.key[0]) && be_act[SEL].key[1] == old.key[1] &&
          be_act[SEL].key[2] == old.key[2];
    check("RHY only: only the selected track's rhythm fields change, timing and dormant bytes stay, only its key advances", ok);
}

static void time_only(void)
{
    snap_t before;
    uint32_t s, ok = 1, moved = 0, len;
    fresh();
    take(&before);
    len = (uint32_t)trk[SEL].p[P_SLEN];
    ok &= submit_live(SEL, BE_TIME) == GM_OK;
    settle();
    ok &= others_same(&before, SEL);
    for (s = 0; s < len; s++) {
        const step_t *a = &before.st[SEL][s], *b = &trk[SEL].step[s];
        ok &= a->on == b->on && a->acc == b->acc && a->slide == b->slide && a->tie == b->tie && a->rat == b->rat &&
              a->cond == b->cond && a->nt == b->nt;
        if (!a->on)
            ok &= a->micro == b->micro;                           /* an OFF cell keeps its dormant timing */
        moved |= a->micro != b->micro;
    }
    ok &= moved != 0u;
    ok &= len == NSTEP || !memcmp(&before.st[SEL][len], &trk[SEL].step[len], (NSTEP - len) * sizeof(step_t));
    check("TIME only: only the micro of the selected track's hits changes", ok);
}

static void locks_and_keep(void)
{
    snap_t before;
    uint32_t ok = 1, s;
    fresh();
    take(&before);
    be_act[SEL].locks = BE_ALL;
    ok &= submit_live(SEL, BE_ALL) == GM_NO_CHANGE;                 /* every layer locked: nothing to do, nothing queued */
    settle();
    ok &= others_same(&before, NTRK) && track_same(&before, SEL) && !gmrt.ctl.has_pending;
    be_act[SEL].locks = BE_RHY;                                   /* RHY locked, TIME free */
    ok &= submit_live(SEL, BE_ALL) == GM_OK;
    settle();
    for (s = 0; s < (uint32_t)before.len[SEL]; s++) {
        const step_t *a = &before.st[SEL][s], *b = &trk[SEL].step[s];
        ok &= a->on == b->on && a->nt == b->nt && a->cond == b->cond;   /* the locked layer is not touched */
    }
    check("a locked layer is not mutated; all layers locked is NO_CHANGE with nothing pending", ok);

    fresh();
    take(&before);
    fm1_irq_off();
    gm_keep_set(SEL, 3, 1);
    fm1_irq_on();
    ok = submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= !memcmp(&before.st[SEL][3], &trk[SEL].step[3], sizeof(step_t));
    check("a KEEP cell stays exactly as it was through RHY and TIME", ok);
}

static void refusals_and_stale(void)
{
    snap_t before;
    uint32_t ok = 1;
    uint32_t key0;
    fresh();
    take(&before);
    key0 = be_act[SEL].key[0];
    ok &= submit_live(NTRK, BE_RHY) == GM_INVALID && submit_live(SEL, 8u) == GM_INVALID;
    ok &= submit_live(SEL, BE_TMBR) == GM_UNSUPPORTED;              /* the timbre layer on a track that is not on the generic FM model */
    ok &= !gmrt.ctl.has_pending;
    check("an invalid track or mask, and the timbre layer of a model that is not FM, are refused and queue nothing", ok);

    ok = submit_live(SEL, BE_RHY) == GM_OK;
    gm_touch();                                                   /* a native edit between the request and its candidate */
    settle();
    ok &= track_same(&before, SEL) && others_same(&before, SEL) && be_act[SEL].key[0] == key0;
    check("a request whose base moved is dropped: no byte, no key changes", ok);

    fresh();
    take(&before);
    key0 = be_act[SEL].key[0];
    trk[SEL].p[P_SDIV] = 3;                                       /* the track is on 1/32 while the grid is 1/16 */
    take(&before);
    ok = submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    ok &= track_same(&before, SEL) && others_same(&before, SEL) && be_act[SEL].key[0] == key0 &&
          gm_runtime_status() == GM_UNSUPPORTED;
    check("RHY on a grid the rules cannot reproduce is refused, nothing converted", ok);
}

static void undo_restores(void)
{
    snap_t before;
    uint32_t ok = 1;
    be_recipe old;
    fresh();
    take(&before);
    old = be_act[SEL];
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= !track_same(&before, SEL) && gm_runtime_commits() == 1u;
    ok &= gm_runtime_undo() == 1;
    ok &= track_same(&before, SEL) && others_same(&before, SEL);
    ok &= !memcmp(&be_act[SEL], &old, sizeof old);                /* the recipe comes back with the pattern */
    ok &= gm_runtime_undo() == 1 && !track_same(&before, SEL);   /* and REDO brings the mutation (and its keys) back */
    ok &= be_act[SEL].key[0] == be_key_next(old.key[0]);
    check("UNDO restores the bytes and the recipe together, REDO returns both", ok);
}

static void hook_edit(void) { gm_touch(); }               /* a native edit (what REC and every manual step write do) */
static void hook_replace(void)                                 /* a real replacement commit by another request */
{
    assert(submit_live(SEL, BE_TIME) == GM_OK);
    settle();
}

static void undo_is_atomic(void)
{
    snap_t a, b;
    uint32_t ok = 1;
    fresh();
    take(&a);
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    take(&b);
    ok &= !track_same(&a, SEL);
    gm_touch();                                                   /* a manual edit after the publish: nothing to undo */
    ok &= gm_runtime_undo() == 0 && track_same(&b, SEL);
    check("an edit after a publish ends the undo: it refuses and changes nothing", ok);

    fresh();
    take(&a);
    ok = submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    take(&b);
    race_hook = hook_edit;                                        /* the edit lands between the observation and the swap */
    ok &= gm_runtime_undo() == 0;
    race_hook = NULL;
    ok &= track_same(&b, SEL) && others_same(&b, SEL);
    check("an edit between the undo's check and its swap stops the swap (the recorded hit stands)", ok);

    fresh();
    take(&a);
    ok = submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    take(&b);
    race_hook = hook_replace;                                     /* another publish replaces the snapshot meanwhile */
    ok &= gm_runtime_undo() == 0;
    race_hook = NULL;
    {
        snap_t c;
        take(&c);
        ok &= !track_same(&b, SEL);                               /* B's own commit is live, untouched by the old undo */
        ok &= gm_runtime_undo() == 1 && track_same(&b, SEL);      /* a fresh undo restores B's predecessor */
    }
    check("a snapshot replaced between check and swap is refused; a fresh undo restores the replacement's predecessor", ok);

    fresh();
    take(&a);
    ok = submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    fm1_irq_off();
    gm_keep_set(SEL, 4, 1);                                       /* a KEEP is not a pattern byte: undo stays */
    fm1_irq_on();
    ok &= gm_runtime_undo() == 1 && track_same(&a, SEL);
    check("a KEEP change does not end the undo", ok);
}

static snap_t hooked;
static void hook_rec(void)                                      /* the real recorder: a hit written into the playing step */
{
    (void)rec_hit(&trk[SEL], 100);
    take(&hooked);
}
static void recorded_hit_survives(void)
{
    uint32_t ok = 1;
    fresh();
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    race_hook = hook_rec;
    ok &= gm_runtime_undo() == 0;                                 /* the recording took the snapshot: no swap */
    race_hook = NULL;
    ok &= gmrt.undo_ok == 0 && track_same(&hooked, SEL) && others_same(&hooked, SEL);
    check("a hit recorded by the real rec_hit between the undo's check and its swap stands", ok);
}

static void queued_mutation_honours_new_locks(void)
{
    uint32_t ok = 1;
    fresh();
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;                                             /* playing: the candidate waits for the END */
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    be_lock_set(SEL + 1u, BE_RHY, 1);                             /* another track's lock does not touch it */
    be_lock_set(SEL, BE_TMBR, 1);                                 /* neither does a layer it does not carry */
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    be_lock_set(SEL, BE_RHY, 1);                                  /* a layer it would change: it must not publish */
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && cue.q_gm == 0;
    song.playing = 0;
    check("locking a layer a queued mutation carries drops it; other locks leave it", ok);
}

static void queued_mutation_honours_new_events(void)
{
    uint32_t ok = 1;
    fresh();
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    lock_set(SEL + 1u, 3, P_E1, 20);                              /* another track's new lock leaves it queued */
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    lock_set(SEL, 3, P_E1, 20);                                   /* this track gains a locked step: the candidate is stale */
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && cue.q_gm == 0;
    song.playing = 0;
    check("a parameter lock added while a mutation waits for the END drops it (other tracks' locks do not)", ok);
}

static void editing_an_existing_event_keeps_the_mutation(void)
{
    uint32_t ok = 1;
    fresh();
    lock_set(SEL, 3, P_E1, 20);                                   /* step 3 already carries an event */
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    lock_set(SEL, 3, P_E1, 40);                                   /* a new value on a step the candidate keeps whole */
    lock_set(SEL, 3, P_E2, 40);                                   /* another knob of the same step */
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    lock_set(SEL, 5, P_E1, 20);                                   /* the first event of another step: the candidate is stale */
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && cue.q_gm == 0;
    song.playing = 0;
    check("editing a step that already had an event keeps a queued mutation; the first event of another step drops it", ok);
}

static void commit_records_the_config_that_made_it(void)
{
    gm_config c, live;
    uint32_t ok = 1;
    fresh();
    assert(gm_factory_config(5, &c) == GM_OK);
    live = gmrt.ctl.active_config;
    ok &= !be_cfg_known && be_submit_cfg(SEL, BE_RHY | BE_TIME, &c) == GM_OK;   /* no known config: the panel's one generates */
    settle();
    ok &= gm_runtime_commits() == 1u && !be_cfg_known && !memcmp(&gmrt.ctl.active_config, &live, sizeof live);   /* ... and claims nothing */
    ok &= gm_runtime_undo() == 1 && !be_cfg_known && !memcmp(&gmrt.ctl.active_config, &live, sizeof live);
    ok &= gm_runtime_undo() == 1 && !be_cfg_known && !memcmp(&gmrt.ctl.active_config, &live, sizeof live);
    check("a layer mutation of a pattern of unknown origin does not make a config known (nor does its UNDO/REDO)", ok);

    fresh();
    ok = 1;
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= be_cfg_known;                                           /* a whole-pattern commit makes it known */
    live = gmrt.ctl.active_config;
    ok &= be_submit_cfg(SEL, BE_TIME, &c) == GM_OK;               /* a panel style that differs: the live config wins */
    ok &= gmrt.ctl.pending.config.algorithm == live.algorithm && gmrt.ctl.pending.config.seed == live.seed &&
          gmrt.ctl.pending.config.grid.num == live.grid.num && gmrt.ctl.pending.config.algorithm != c.algorithm;
    settle();
    ok &= gm_runtime_commits() == 2u && be_cfg_known && !memcmp(&gmrt.ctl.active_config, &live, sizeof live);
    check("with a known live config a different panel config neither generates nor replaces it", ok);
}

static void layer_locks_survive_a_context_change(void)
{
    be_recipe fresh_r;
    uint32_t ok = 1, key;
    fresh();
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= be_cfg_known;
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 2u && be_cfg_known && gmrt.undo_ok;   /* a pattern with an advanced recipe, a known config and an undo */
    key = be_act[SEL].key[0];
    be_recipe_init(&fresh_r, gmrt.ctl.active_config.seed, SEL);
    ok &= key != fresh_r.key[0];
    be_lock_set(SEL, BE_RHY, 1);
    be_lock_set(SEL + 1u, BE_TIME, 1);
    fm1_irq_off();
    gm_context_isr();                                             /* a project load or a cue's pattern switch */
    fm1_irq_on();
    ok &= be_act[SEL].locks == BE_RHY && be_act[SEL + 1u].locks == BE_TIME;   /* the player's locks stay */
    ok &= !be_cfg_known && !gmrt.undo_ok && be_act[SEL].key[0] != key;        /* the recipe, the config and the undo do not */
    ok &= gm_runtime_undo() == 0 && be_act[SEL].locks == BE_RHY;
    check("layer locks survive a project or pattern switch, the recipes and the known config do not", ok);
}

/* BE05 T13: SOUND MORPH is the session's own state: no pattern commit and no undo touches it (the patch carries the TIMBRE
 * group only), and a project load or a cue's pattern switch (the base sound it was captured from is gone) clears it. */
static void morph_state_is_session_owned(void)
{
    uint32_t ok = 1;
    fresh();
    drum_set_model(&trk[SEL], DM_FM);
    trk[SEL].p[P_E2] = 20;
    ok &= be_morph_capture(SEL, 0) == GM_OK;
    trk[SEL].p[P_E2] = 100;
    ok &= be_morph_capture(SEL, 1) == GM_OK;
    be_morph_set_pos(SEL, 64);
    ok &= be_morph_set_on(SEL, 1) == GM_OK;
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= submit_live(SEL, BE_RHY | BE_TIME | BE_TMBR) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 2u && be_mon[SEL] == 1 && be_mpos[SEL] == 64 && be_ep[SEL][0].p[2] == 20 && be_ep[SEL][1].p[2] == 100;
    ok &= gm_runtime_undo() == 1;                                 /* (1: done) */
    ok &= be_mon[SEL] == 1 && be_mpos[SEL] == 64 && be_ep[SEL][1].p[2] == 100;   /* undo swaps the pattern and the recipe, not the morph */
    fm1_irq_off();
    gm_context_isr();                                             /* a project load or a cue's pattern switch */
    fm1_irq_on();
    ok &= be_mon[SEL] == 0 && be_mpos[SEL] == 0 && !(be_ep[SEL][0].flags & BE_EP_VALID) && !(be_ep[SEL][1].flags & BE_EP_VALID);
    check("SOUND MORPH is session state: commits and undo keep it, a project load or pattern switch clears it", ok);
}

/* FM endpoints A (INDEX 20) and B (INDEX 100) captured on SEL and ON: a valid, compatible morph pair */
static uint32_t morph_on(void)
{
    uint32_t ok = 1;
    drum_set_model(&trk[SEL], DM_FM);
    trk[SEL].p[P_E2] = 20;
    ok &= be_morph_capture(SEL, 0) == GM_OK;
    trk[SEL].p[P_E2] = 100;
    ok &= be_morph_capture(SEL, 1) == GM_OK;
    ok &= be_morph_set_on(SEL, 1) == GM_OK && be_mon[SEL] == 1;
    return ok;
}

/* the queued candidate crosses the END of the longest pattern (cue_tick, the real boundary) */
static uint32_t commit_at_end(void)
{
    uint32_t k, len = 0, longest = 0, commits = gm_runtime_commits();
    for (k = 0; k < NTRK; k++) {
        trk[k].seq_pos = trk[k].seq_idx = trk[k].seq_rem = trk[k].seq_cnt = 0;
        if ((uint32_t)trk[k].p[P_SLEN] > len) {
            len = (uint32_t)trk[k].p[P_SLEN];
            longest = k;
        }
    }
    trk[longest].seq_idx = len - 1u;
    cue_tick(64, 1u << 20, 0);
    song.playing = 0;
    return gm_runtime_commits() == commits + 1u && cue.q_gm == 0;
}

/* BE06 integration: POS and MOVE are live session controls. Turned while a mutation is READY they neither drop it nor
 * are overwritten when it publishes: after the commit POS is the turned 80 and MOVE the last value (100, after 0). */
static void live_controls_survive_a_pending_commit(void)
{
    uint32_t ok, pos0, move0;
    fresh();
    ok = morph_on();
    pos0 = be_mpos[SEL];
    move0 = be_move;
    ok &= pos0 != 80u && move0 != 0u;
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    be_morph_set_pos(SEL, 80);
    be_move_set(0);
    ok &= be_mpos[SEL] == 80 && be_move == 0 && gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    be_move_set(100);                                             /* later: MOVE back up */
    ok &= be_move == 100 && gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    ok &= commit_at_end();
    ok &= be_mpos[SEL] == 80 && be_move == 100 && be_mon[SEL] == 1;
    check("POS and MOVE turned while a mutation is READY: it still commits, POS stays 80 and MOVE the last value", ok);
}

/* BE06 integration: a context switch (a project load or a cue's pattern switch: gm_context_isr) resets every session
 * control that belonged to the old context, keeps the player's layer locks and starts a new token epoch; an ordinary STOP is
 * not a context switch and keeps a valid UNDO. */
static void context_switch_resets_the_session_but_stop_keeps_undo(void)
{
    be_recipe d;
    snap_t before;
    uint32_t ok, e0, r0, e1, r1;
    fresh();
    drum_set_model(&trk[SEL], DM_FM);                             /* (the timbre recipe drives the FM model) */
    ok = gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= be_cfg_known;                                           /* a known config: the identity of what made the pattern */
    ok &= be_recipe_set(SEL, BE_SET_CURVE, BE_ALTERNATE) == GM_OK && be_recipe_set(SEL, BE_SET_AMOUNT, 20) == GM_OK;
    ok &= morph_on();
    be_morph_set_pos(SEL, 70);
    be_move_set(150);
    be_lock_set(SEL, BE_TMBR, 1);
    be_lock_set(SEL + 1u, BE_TIME, 1);
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;   /* a pending candidate */
    be_recipe_init(&d, gmrt.ctl.active_config.seed, SEL);
    d.locks = BE_TMBR;
    ok &= memcmp(&be_act[SEL], &d, sizeof d) != 0 && be_cfg_known;   /* (set: the values to see go away) */
    ok &= be_mon[SEL] == 1 && be_mpos[SEL] == 70 && be_move == 150 && (be_ep[SEL][0].flags & BE_EP_VALID) &&
          (be_ep[SEL][1].flags & BE_EP_VALID);
    be_sx_token(&e0, &r0);
    fm1_irq_off();
    gm_context_isr();                                             /* a project load or a cue's pattern switch */
    fm1_irq_on();
    song.playing = 0;
    be_sx_token(&e1, &r1);
    ok &= !(be_ep[SEL][0].flags & BE_EP_VALID) && !(be_ep[SEL][1].flags & BE_EP_VALID) && be_mpos[SEL] == 0 && be_mon[SEL] == 0;
    ok &= !memcmp(&be_act[SEL], &d, sizeof d) && !memcmp(&be_undo[SEL], &d, sizeof d) && !be_cfg_known;
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && cue.q_gm == 0;   /* the candidate is cancelled */
    ok &= be_move == 100;
    ok &= be_act[SEL].locks == BE_TMBR && be_act[SEL + 1u].locks == BE_TIME;
    ok &= e1 != e0;
    check("a context switch resets endpoints, POS, ON, recipe, identity and MOVE, cancels the candidate, keeps the locks, new epoch", ok);

    fresh();
    take(&before);
    ok = submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 1u && gmrt.undo_ok && !track_same(&before, SEL);   /* a commit with a valid UNDO */
    song.playing = 1;
    seq_stop();                                                   /* an ordinary STOP: not a context switch */
    ok &= !song.playing && gmrt.undo_ok;
    ok &= gm_runtime_undo() == 1 && track_same(&before, SEL);
    check("an ordinary STOP keeps a valid UNDO, and the UNDO still restores the pattern", ok);
}

static void dropped_candidate_says_not_applied(void)
{
    uint32_t ok = 1;
    fresh();
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    be_lock_set(SEL, BE_TIME, 1);
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && gm_runtime_status() == GM_STALE;
    gm_runtime_ack_status();
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    gm_runtime_poll();                                            /* a request that is replaced on purpose says nothing */
    ok &= submit_live(SEL, BE_RHY) == GM_OK && gm_runtime_status() == GM_OK;
    gm_runtime_poll();
    ok &= gm_runtime_status() == GM_OK;
    song.playing = 0;
    check("a candidate dropped by a lock or event says NOT APPLIED (stale); a superseded one does not", ok);
}

static void song_start_between_submit_and_commit(void)
{
    uint32_t ok = 1, before;
    fresh();
    before = gm_runtime_commits();
    ok &= submit_live(SEL, BE_TIME) == GM_OK;
    song.playing = 1;                                             /* PLAY lands before the main loop made the candidate */
    gm_runtime_poll();
    ok &= gm_runtime_commits() == before && cue.q_gm == 1;        /* it waits for the END instead of cutting in */
    song.playing = 0;
    check("a song that starts between submit and commit makes the mutation wait for the END", ok);
}

static void tempo_follows_the_panel(void)
{
    gm_config c, live;
    uint32_t ok = 1, commits;
    fresh();
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= be_cfg_known;
    live = gmrt.ctl.active_config;
    commits = gm_runtime_commits();
    c = gmrt.ctl.active_config;
    c.bpm = (uint16_t)(c.bpm == 240u ? 100u : 240u);              /* the tempo changed without a generation */
    ok &= be_submit_cfg(SEL, BE_TIME, &c) == GM_OK;
    ok &= gmrt.ctl.pending.config.bpm == c.bpm;                   /* the request scales the micro timing with it */
    settle();
    ok &= gm_runtime_commits() == commits + 1u;                   /* the mutation went out (a dropped one would pass the rest) */
    ok &= !memcmp(&gmrt.ctl.active_config, &live, sizeof live) && gmrt.ctl.active_config.bpm != c.bpm;   /* the live config is untouched */
    check("a layer mutation uses the panel's current tempo, the known config's style and controls", ok);
}

/* A TIME mutation after the tempo moved without a generation: the live config says live_bpm (and HUMAN 100), the panel says
 * panel_bpm. Every playing step of SEL starts at +12 (outside any span). Returns the values the mutation left:
 * *maxabs the largest |micro|, *first_neg 1 if step 0 went negative, *n the playing steps, *left12 steps still at +12,
 * *span the bound gm_micro_timing gives for panel_bpm on this track's division. */
static uint32_t time_after_tempo_change(uint16_t live_bpm, uint16_t panel_bpm, int *maxabs, int *first_neg, uint32_t *n,
                                        uint32_t *left12, uint32_t *span)
{
    gm_config live, panel;
    uint8_t mus = 0;
    uint32_t s, len, commits, ok = 1;
    fresh();
    live = gmrt.ctl.active_config;
    live.bpm = live_bpm;
    live.humanize = 100;
    ok &= gm_runtime_submit(&live, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= be_cfg_known && gmrt.ctl.active_config.bpm == live_bpm && gmrt.ctl.active_config.humanize == 100u;
    ok &= gm_musical_division((uint8_t)trk[SEL].p[P_SDIV], &mus) == GM_OK;
    trk[SEL].p[P_SSWING] = 0;
    len = (uint32_t)clamp(trk[SEL].p[P_SLEN], 1, NSTEP);
    *n = 0;
    for (s = 0; s < len; s++)
        if (trk[SEL].step[s].on) {
            trk[SEL].step[s].micro = 12;
            (*n)++;
        }
    panel = gmrt.ctl.active_config;
    panel.bpm = panel_bpm;                                        /* the tempo changed without a generation */
    commits = gm_runtime_commits();
    ok &= be_submit_cfg(SEL, BE_TIME, &panel) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == commits + 1u;
    *span = 600u * panel_bpm * mus / 240000u;
    if (*span > 12u)
        *span = 12u;
    *maxabs = 0;
    *first_neg = 0;
    *left12 = 0;
    for (s = 0; s < len; s++)
        if (trk[SEL].step[s].on) {
            int m = trk[SEL].step[s].micro;
            *maxabs = (m < 0 ? -m : m) > *maxabs ? (m < 0 ? -m : m) : *maxabs;
            *left12 += m == 12;
            if (s == 0 && m < 0)
                *first_neg = 1;
        }
    return ok;
}

static void time_values_follow_the_panel_tempo(void)
{
    int maxabs, first_neg;
    uint32_t n, left12, span, ok;
    ok = time_after_tempo_change(240, 40, &maxabs, &first_neg, &n, &left12, &span);
    check("TIME after a tempo drop 240 -> 40: published, enough playing steps and a span of at least 1 to tell", ok && n >= 4u && span >= 1u);
    check("TIME after a tempo drop 240 -> 40: every playing step is inside the panel tempo's span, none is left at +12",
          maxabs <= (int)span && left12 == 0u);
    check("TIME after a tempo drop 240 -> 40: step 0 is never negative", !first_neg);
    ok = time_after_tempo_change(240, 240, &maxabs, &first_neg, &n, &left12, &span);
    check("control: at 240 -> 240 the same setup reaches beyond 40's span (the check above can fail)", ok && span >= 2u && maxabs > 1);
}

static void mutation_publishes_at_the_pattern_end(void)
{
    uint32_t ok = 1, before, commits, k, len = 0, longest = 0;
    fresh();
    for (k = 0; k < NTRK; k++)
        if ((uint32_t)trk[k].p[P_SLEN] > len) {
            len = (uint32_t)trk[k].p[P_SLEN];
            longest = k;
        }
    before = gm_runtime_commits();
    ok &= submit_live(SEL, BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    for (k = 0; k < NTRK; k++) {
        trk[k].seq_pos = 0;
        trk[k].seq_idx = 0;
        trk[k].seq_rem = 0;
        trk[k].seq_cnt = 0;
    }
    cue_tick(64, 1u << 20, 0);                                    /* mid-pattern: the boundary is not here */
    ok &= gm_runtime_commits() == before && cue.q_gm == 1;
    trk[longest].seq_idx = len - 1u;                              /* the last step of the longest pattern */
    commits = gm_runtime_commits();
    cue_tick(64, 1u << 20, 0);
    ok &= gm_runtime_commits() == commits + 1u && cue.q_gm == 0;  /* published at the END, once */
    song.playing = 0;
    (void)before;
    check("a queued mutation publishes at the END of the longest pattern, not before", ok);
}

static void events_before_the_build_and_past_len(void)
{
    step_t s3, s5;
    uint32_t ok = 1;
    fresh();
    lock_set(SEL, 3, P_E1, 20);                                   /* step 3 already carries an event */
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    lock_set(SEL, 3, P_E1, 40);                                   /* a new value before the candidate is made: the build reads it */
    lock_set(SEL, 5, P_E1, 40);                                   /* a first event too: the build will protect it */
    lock_set(SEL, 40, P_E1, 40);                                  /* a dormant step (past LEN): the candidate never touches it */
    ok &= gmrt.ctl.has_pending && gm_runtime_status() != GM_STALE;
    s3 = trk[SEL].step[3];
    s5 = trk[SEL].step[5];
    settle();
    ok &= gm_runtime_commits() == 1u;
    ok &= !memcmp(&s3, &trk[SEL].step[3], sizeof s3) && !memcmp(&s5, &trk[SEL].step[5], sizeof s5);   /* both steps with events stand */
    check("events written before the candidate is built, or on a dormant step, do not drop the request", ok);

    fresh();
    ok = 1;
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    lock_set(SEL, 40, P_E1, 40);                                  /* a dormant step after the build: still no reason to drop */
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    song.playing = 0;
    check("an event on a dormant step leaves a ready candidate queued", ok);
}

static void a_new_style_starts_the_recipe_history(void)
{
    be_recipe fresh_r;
    uint32_t ok = 1, advanced;
    fresh();
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    advanced = be_act[SEL].key[0];
    be_recipe_init(&fresh_r, gmrt.ctl.active_config.seed, SEL);
    ok &= advanced != fresh_r.key[0];                             /* a mutation advanced the recipe */
    be_lock_set(SEL, BE_TIME, 1);
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= be_act[SEL].key[0] == advanced;                         /* a knob turn (MORPH) keeps the history */
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= be_act[SEL].key[0] == fresh_r.key[0] && be_act[SEL].locks == BE_TIME;   /* a new style starts it over; the lock stays */
    ok &= gm_runtime_undo() == 1 && be_act[SEL].key[0] == advanced;               /* UNDO brings the history back */
    check("a STYLE commit starts the recipe history over (locks stay), a knob turn keeps it, UNDO restores it", ok);
}

static void a_queued_style_replaced_by_when_still_starts_over(void)
{
    be_recipe fresh_r;
    gm_config b;
    uint32_t ok = 1, advanced;
    fresh();
    ok &= gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    advanced = be_act[SEL].key[0];                                /* style A with an advanced recipe */
    assert(gm_factory_config(5, &b) == GM_OK);
    be_recipe_init(&fresh_r, b.seed, SEL);
    ok &= advanced != fresh_r.key[0];
    song.playing = 1;
    ok &= gm_runtime_submit(&b, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;   /* style B waits for the END ... */
    ok &= gm_runtime_submit(&b, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;   /* ... and a WHEN turn replaces it with a MORPH of B */
    song.playing = 0;
    settle();
    ok &= gmrt.ctl.active_config.algorithm == b.algorithm && be_act[SEL].key[0] == fresh_r.key[0];   /* B starts over all the same */
    check("a queued style replaced by a WHEN turn still starts the recipe history over", ok);
}

static void a_queued_style_with_only_another_grid_starts_over(void)
{
    be_recipe fresh_r;
    gm_config b;
    uint32_t ok = 1, advanced, tr;
    fresh();
    assert(gm_factory_config(9, &b) == GM_OK);                    /* TECH */
    ok &= gm_runtime_submit(&b, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    for (tr = 0; tr < NTRK && gm_runtime_commits() < 2u; tr++) {   /* the first track whose mutation changes something */
        if (submit_live((uint8_t)tr, BE_RHY | BE_TIME) == GM_OK)
            settle();
        gm_runtime_ack_status();
    }
    tr--;
    ok &= gm_runtime_commits() == 2u;
    advanced = be_act[tr].key[0];
    b.grid = (gm_grid){7, 4, 16, 1};                               /* the same algorithm and seed (TECH / MATH): only the grid differs */
    ok &= gm_validate_config(&b) == GM_OK && b.grid.num != gmrt.ctl.active_config.grid.num &&
          b.algorithm == gmrt.ctl.active_config.algorithm && b.seed == gmrt.ctl.active_config.seed;
    be_recipe_init(&fresh_r, b.seed, (uint8_t)tr);
    ok &= advanced != fresh_r.key[0];
    ok &= gm_runtime_submit(&b, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    ok &= gm_runtime_submit(&b, GM_BOUNDARY_PATTERN, GM_REQUEST_MORPH) == GM_OK;
    settle();
    ok &= be_act[tr].key[0] == fresh_r.key[0];
    check("a queued style that differs only in its grid starts the recipe history over after a WHEN turn", ok);
}

static void chain_between_submit_and_commit(void)
{
    uint32_t ok = 1, before, run, k, len, longest;
    for (run = 0; run < 2; run++) {                               /* run 0: no chain (the control: the END publishes); run 1: a chain */
        fresh();
        len = 0;
        longest = 0;
        before = gm_runtime_commits();
        ok &= submit_live(SEL, BE_TIME) == GM_OK;
        chain.running = (int)run;                                 /* a chain starts before the main loop made the candidate (it plays) */
        song.playing = 1;
        gm_runtime_poll();
        for (k = 0; k < NTRK; k++) {
            trk[k].seq_pos = 0;
            trk[k].seq_idx = 0;
            trk[k].seq_rem = 0;
            trk[k].seq_cnt = 0;
            if ((uint32_t)trk[k].p[P_SLEN] > len) {
                len = (uint32_t)trk[k].p[P_SLEN];
                longest = k;
            }
        }
        trk[longest].seq_idx = len - 1u;                          /* the last step of the longest pattern: the END */
        cue_tick(64, 1u << 20, 0);
        ok &= run ? gm_runtime_commits() == before                /* nothing is published under a running chain */
                  : gm_runtime_commits() == before + 1u;          /* ... while without one the same END does publish */
        chain.running = 0;
        song.playing = 0;
    }
    check("a chain that starts between submit and commit publishes nothing (the same END publishes without one)", ok);
}

static void undo_restores_the_generator_config(void)
{
    gm_config c0, c1;
    uint32_t ok = 1;
    fresh();
    c0 = gmrt.ctl.active_config;
    assert(gm_factory_config(5, &c1) == GM_OK);
    ok &= gm_runtime_submit(&c1, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= memcmp(&gmrt.ctl.active_config, &c0, sizeof c0) != 0;   /* the style change moved the config */
    ok &= gm_runtime_undo() == 1 && !memcmp(&gmrt.ctl.active_config, &c0, sizeof c0);
    ok &= gm_runtime_undo() == 1 && !memcmp(&gmrt.ctl.active_config, &c1, sizeof c1);   /* REDO brings it back too */
    check("UNDO and REDO swap the generator config together with the pattern", ok);
}

static void parameter_locks_protect_cells(void)
{
    snap_t before;
    uint32_t ok = 1, s, len, moved = 0;
    fresh();
    take(&before);
    len = (uint32_t)trk[SEL].p[P_SLEN];
    for (s = 0; s < len; s++)
        lock_set(SEL, s, P_E1, 20);                               /* every playable step carries a parameter lock */
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= track_same(&before, SEL) && gm_runtime_status() == GM_NO_CHANGE;   /* nothing may change under a lock */
    check("a step with a parameter lock is protected as a whole", ok);

    fresh();
    take(&before);
    lock_set(SEL, 3, P_E1, 20);
    ok = submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= !memcmp(&before.st[SEL][3], &trk[SEL].step[3], sizeof(step_t));
    for (s = 0; s < len; s++)
        moved |= memcmp(&before.st[SEL][s], &trk[SEL].step[s], sizeof(step_t)) != 0;
    ok &= moved != 0u;                                            /* the other steps do change */
    check("only the locked step is protected: the rest of the track still mutates", ok);
}

static void paired_hits_stay_paired(void)
{
    snap_t before;
    gm_config h;
    gm_rule_masks m;
    uint32_t ok = 1, s, len;
    fresh();
    assert(gm_factory_config(2, &h) == GM_OK);                    /* HAMMER: kick and snare share their optional hits */
    ok &= gm_runtime_submit(&h, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= gm_rules_build(&gmrt.ctl.active_config, &m) == GM_OK && m.paired != 0u;
    take(&before);
    len = (uint32_t)trk[GM_KICK].p[P_SLEN];
    ok &= submit_live(GM_KICK, BE_RHY) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 2u;                             /* the style and the mutation both went out (a refused one splits nothing) */
    for (s = 0; s < len; s++)
        if ((m.paired >> s) & 1u)
            ok &= !memcmp(&before.st[GM_KICK][s], &trk[GM_KICK].step[s], sizeof(step_t));   /* a pair is not split */
    check("RHY on the kick leaves the steps it shares with the snare as they are", ok);
}

static void paired_hits_keep_presence_but_retime(void)
{
    snap_t before;
    gm_config h;
    gm_rule_masks m;
    uint32_t ok = 1, s, len, moved = 0, on_paired = 0;
    fresh();
    assert(gm_factory_config(2, &h) == GM_OK);
    ok &= gm_runtime_submit(&h, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    settle();
    ok &= gm_rules_build(&gmrt.ctl.active_config, &m) == GM_OK && m.paired != 0u;
    take(&before);
    len = (uint32_t)trk[GM_KICK].p[P_SLEN];
    ok &= submit_live(GM_KICK, BE_RHY | BE_TIME) == GM_OK;          /* both layers free: the LOCKS page's MUT */
    settle();
    for (s = 0; s < len; s++)
        if ((m.paired >> s) & 1u) {
            const step_t *a = &before.st[GM_KICK][s], *b = &trk[GM_KICK].step[s];
            ok &= a->on == b->on && a->acc == b->acc && a->slide == b->slide && a->tie == b->tie && a->rat == b->rat &&
                  a->cond == b->cond && a->nt == b->nt;           /* the pair is not split: presence and attributes stay */
            if (a->on) {
                on_paired++;
                moved |= a->micro != b->micro;                    /* but its timing is the TIME layer's to move */
            }
        }
    ok &= on_paired > 0u && moved != 0u;
    check("RHY and TIME on the kick: paired hits keep their presence, their micro-timing still mutates", ok);
}

static void unrelated_tracks_do_not_block(void)
{
    snap_t before;
    uint32_t ok = 1;
    fresh();
    trk[5].p[P_SDIV] = 4;                                         /* another track on a grid Grind cannot export */
    trk[5].p[P_SLEN] = 7;
    fm1_irq_off();
    gm_keep_set(5, 2, 1);                                         /* and a KEEP there that the generator would refuse */
    fm1_irq_on();
    take(&before);
    ok &= submit_live(SEL, BE_RHY | BE_TIME) == GM_OK;
    settle();
    ok &= !track_same(&before, SEL) && others_same(&before, SEL) && gm_runtime_commits() == 1u;
    check("another track's grid or KEEP does not block a mutation of the selected track", ok);
}

static void superseded_step_request_clears_now(void)
{
    gm_config c;
    uint32_t ok = 1;
    fresh();
    song.playing = 1;
    assert(gm_factory_config(5, &c) == GM_OK);
    ok &= gm_runtime_submit(&c, GM_BOUNDARY_STEP, GM_REQUEST_STYLE) == GM_OK;
    gm_runtime_poll();
    ok &= cue.now == 1 && cue.q_gm == 1;                          /* a STEP request waits for the next step */
    ok &= submit_live(SEL, BE_TIME) == GM_OK;                       /* ... and a BE request (at the END) replaces it */
    ok &= cue.now == 0 && cue.q_gm == 0;
    song.playing = 0;
    check("a BE request that replaces a ready STEP request does not inherit its next-step boundary", ok);
}

/* BE02 T05: the timbre layer. It is metadata only: no step byte and no timing moves. */
static void timbre_only(void)
{
    snap_t before;
    uint32_t ok = 1, k;
    be_recipe old, want;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    take(&before);
    old = be_act[SEL];
    ok &= be_timbre_mutate(&old, &want) == GM_OK;
    ok &= submit_live(SEL, BE_TMBR) == GM_OK;
    settle();
    for (k = 0; k < NTRK; k++)
        ok &= track_same(&before, k);                             /* all 512 step bytes and every timing field stay */
    ok &= gm_runtime_commits() == 1u;                              /* but a commit happened: the recipe is published */
    ok &= !memcmp(&be_act[SEL], &want, sizeof want);              /* exactly the pure mutation of the old recipe */
    ok &= be_act[SEL].key[0] == old.key[0] && be_act[SEL].key[1] == old.key[1] && be_act[SEL].key[2] != old.key[2];
    ok &= (be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].amount >= 1u && be_recipe_valid(&be_act[SEL]);
    check("TMBR only: step bytes and timing stay, the track's recipe takes exactly the pure timbre mutation", ok);

    ok = gm_runtime_undo() == 1;
    ok &= !memcmp(&be_act[SEL], &old, sizeof old);                /* UNDO brings the old recipe back ... */
    ok &= gm_runtime_undo() == 1 && !memcmp(&be_act[SEL], &want, sizeof want);   /* ... REDO the new one */
    check("UNDO restores the timbre recipe, REDO returns it", ok);
}

static void timbre_needs_no_grid(void)
{
    snap_t before;
    uint32_t ok = 1;
    be_recipe old;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL].p[P_SDIV] = 3;                                       /* a grid the rules cannot reproduce: RHY refuses it ... */
    take(&before);
    old = be_act[SEL];
    ok &= submit_live(SEL, BE_TMBR) == GM_OK;                     /* ... TIMBRE does not need a grid */
    settle();
    ok &= track_same(&before, SEL) && others_same(&before, SEL) && be_act[SEL].key[2] != old.key[2];
    check("TMBR needs no grid: an unsupported division does not refuse it", ok);
}

static void timbre_with_rhythm(void)
{
    snap_t before;
    uint32_t ok = 1, s, changed = 0, len;
    be_recipe old;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    take(&before);
    old = be_act[SEL];
    len = (uint32_t)trk[SEL].p[P_SLEN];
    ok &= submit_live(SEL, BE_RHY | BE_TMBR) == GM_OK;
    settle();
    for (s = 0; s < len; s++)
        changed |= memcmp(&before.st[SEL][s], &trk[SEL].step[s], sizeof(step_t)) != 0;
    ok &= changed != 0u && others_same(&before, SEL);
    ok &= be_act[SEL].key[0] == be_key_next(old.key[0]) && be_act[SEL].key[2] != old.key[2];
    check("RHY and TMBR together: both layers publish in one commit", ok);
}

static void timbre_refusals(void)
{
    snap_t before;
    uint32_t ok = 1;
    be_recipe old;
    fresh();
    trk[SEL].p[P_MODEL] = DM_K808;                                /* not the generic FM model */
    take(&before);
    old = be_act[SEL];
    ok &= submit_live(SEL, BE_TMBR) == GM_UNSUPPORTED && !gmrt.ctl.has_pending;
    ok &= !memcmp(&be_act[SEL], &old, sizeof old) && others_same(&before, SEL) && track_same(&before, SEL);
    trk[SEL].p[P_MODEL] = DM_FM;
    be_lock_set(SEL, BE_TMBR, 1);
    ok &= submit_live(SEL, BE_TMBR) == GM_NO_CHANGE && !gmrt.ctl.has_pending;   /* TMBR locked: nothing to do */
    ok &= !memcmp(&be_act[SEL].key[2], &old.key[2], sizeof old.key[2]);
    be_lock_set(SEL, BE_TMBR, 0);
    ok &= submit_live(SEL, BE_RHY) == GM_OK;                      /* a rhythm request leaves the timbre recipe alone */
    settle();
    ok &= be_act[SEL].key[2] == old.key[2] && be_act[SEL].amount == old.amount && be_act[SEL].curve == old.curve &&
          be_act[SEL].target == old.target && !(be_act[SEL].flags & BE_FLAG_TIMBRE);
    check("TMBR refused on a non-FM model, a locked TMBR does nothing, RHY leaves the timbre recipe alone", ok);
}

/* BE02 T07: a deliberate change of the recipe (the TIMBRE page's knobs) is live at once and makes a queued timbre
 * candidate wrong (it would restore the old recipe at the boundary); an unrelated change and a refused one do not. */
static void manual_recipe_edit(void)
{
    snap_t before;
    uint32_t ok = 1;
    be_recipe old;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    take(&before);
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 30) == GM_OK && be_act[SEL].amount == 30 && (be_act[SEL].flags & BE_FLAG_TIMBRE);
    ok &= be_recipe_set(SEL, BE_SET_CURVE, BE_PULSE) == GM_OK && be_recipe_set(SEL, BE_SET_SPAN, 7) == GM_OK &&
          be_recipe_set(SEL, BE_SET_TARGET, BE_FBK) == GM_OK;
    ok &= be_act[SEL].curve == BE_PULSE && be_act[SEL].span == 7 && be_act[SEL].target == BE_FBK && be_recipe_valid(&be_act[SEL]);
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 101) == GM_INVALID && be_recipe_set(SEL, BE_SET_SPAN, 0) == GM_INVALID &&
          be_recipe_set(SEL, BE_SET_SPAN, 65) == GM_INVALID && be_recipe_set(SEL, BE_SET_CURVE, BE_CURVE_N) == GM_INVALID &&
          be_recipe_set(SEL, BE_SET_TARGET, BE_TARGET_N) == GM_INVALID && be_recipe_set(NTRK, BE_SET_AMOUNT, 1) == GM_INVALID &&
          be_recipe_set(SEL, 9, 1) == GM_INVALID;
    ok &= be_act[SEL].amount == 30 && be_act[SEL].span == 7;       /* a refused value changes nothing */
    ok &= others_same(&before, SEL) && track_same(&before, SEL);   /* no step byte, no other track */
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 0) == GM_OK && !(be_act[SEL].flags & BE_FLAG_TIMBRE);
    trk[SEL].p[P_MODEL] = DM_K808;
    old = be_act[SEL];
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 50) == GM_UNSUPPORTED && !memcmp(&be_act[SEL], &old, sizeof old);
    check("a manual recipe edit is bounded, live, leaves the steps alone and refuses a non-FM model", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL + 1u].p[P_MODEL] = DM_FM;
    ok = submit_live(SEL, BE_TMBR) == GM_OK && gmrt.ctl.has_pending;
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 0) == GM_OK;           /* no change: the candidate stays */
    ok &= gmrt.ctl.has_pending && be_candidate_valid(SEL, BE_TMBR);
    ok &= be_recipe_set((uint8_t)(SEL + 1u), BE_SET_AMOUNT, 20) == GM_OK;   /* another track's recipe: not this candidate's business */
    ok &= be_candidate_valid(SEL, BE_TMBR);
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 20) == GM_OK;          /* a deliberate change on this track drops it */
    ok &= !be_candidate_valid(SEL, BE_TMBR) && gm_runtime_status() == GM_STALE;
    settle();
    ok &= be_act[SEL].amount == 20;                                /* ...and the recipe is the player's, not the candidate's */
    check("a manual recipe edit drops this track's pending timbre candidate, an unrelated one does not", ok);
}

/* A rhythm mutation queued for the END must not put back a recipe the player changed while it waited, and a timbre request
 * whose track left the FM model publishes no timbre metadata. */
static void queued_rhythm_keeps_a_manual_timbre_edit(void)
{
    uint32_t ok = 1;
    be_recipe before;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 40) == GM_OK && be_recipe_set(SEL, BE_SET_CURVE, BE_PULSE) == GM_OK;
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;                 /* (the rhythm candidate is not the recipe's business) */
    before = be_act[SEL];
    {
        uint32_t k, len = 0, longest = 0;
        for (k = 0; k < NTRK; k++) {
            trk[k].seq_pos = trk[k].seq_idx = trk[k].seq_rem = trk[k].seq_cnt = 0;
            if ((uint32_t)trk[k].p[P_SLEN] > len) {
                len = (uint32_t)trk[k].p[P_SLEN];
                longest = k;
            }
        }
        trk[longest].seq_idx = len - 1u;                          /* the END of the longest pattern */
        cue_tick(64, 1u << 20, 0);
    }
    song.playing = 0;
    ok &= gm_runtime_commits() == 1u && be_act[SEL].key[0] != before.key[0];   /* it went out ... */
    ok &= be_act[SEL].amount == 40 && be_act[SEL].curve == BE_PULSE && be_act[SEL].span == before.span &&
          (be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].key[2] == before.key[2];   /* ... and the recipe is the player's */
    check("a queued RHY mutation keeps a TIMBRE edit made while it waited", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok = submit_live(SEL, BE_TMBR) == GM_OK;
    before = be_act[SEL];
    trk[SEL].p[P_MODEL] = DM_K808;                                /* the model changed between the submit and the build */
    settle();
    ok &= gm_runtime_commits() == 0u && !memcmp(&be_act[SEL], &before, sizeof before);
    check("a timbre request for a track that left the FM model publishes nothing", ok);
}

/* UNDO / REDO swap what a commit changed, not the player's later TIMBRE settings; a model without the recipe has none. */
static void undo_keeps_manual_timbre_and_model_resets(void)
{
    uint32_t ok = 1;
    be_recipe other;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL + 1u].p[P_MODEL] = DM_FM;
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 1u;
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 40) == GM_OK && be_recipe_set(SEL + 1u, BE_SET_AMOUNT, 25) == GM_OK;
    other = be_act[SEL + 1u];
    ok &= gm_runtime_undo() == 1;                                 /* the rhythm goes back, the timbre settings stay */
    ok &= be_act[SEL].amount == 40 && (be_act[SEL].flags & BE_FLAG_TIMBRE) && !memcmp(&be_act[SEL + 1u], &other, sizeof other);
    ok &= gm_runtime_undo() == 1;                                 /* ... and REDO too */
    ok &= be_act[SEL].amount == 40 && be_act[SEL + 1u].amount == 25;
    check("UNDO / REDO of a rhythm mutation leave the player's later TIMBRE edits (this track and others)", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok = submit_live(SEL, BE_TMBR) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 1u && be_act[SEL].amount >= 1u;
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 7) == GM_OK;          /* an edit of a field the TMBR snapshot owned */
    ok &= gm_runtime_undo() == 1 && be_act[SEL].amount == 7;      /* the edit is not undone by the older commit's UNDO */
    check("a manual edit of a field a TMBR commit owned is not reverted by that commit's UNDO", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok = be_recipe_set(SEL, BE_SET_AMOUNT, 30) == GM_OK && be_recipe_set(SEL, BE_SET_CURVE, BE_PULSE) == GM_OK;
    drum_set_model(&trk[SEL], DM_K808);
    ok &= be_act[SEL].amount == 0 && !(be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].curve == BE_ASCEND;
    drum_set_model(&trk[SEL], DM_FM);
    ok &= be_act[SEL].amount == 0 && !(be_act[SEL].flags & BE_FLAG_TIMBRE);   /* the recipe does not come back with FM */
    be_lock_set(SEL, BE_TMBR, 1);
    ok &= be_act[SEL].locks == BE_TMBR;
    drum_set_model(&trk[SEL], DM_K808);
    ok &= be_act[SEL].locks == BE_TMBR;                           /* the player's locks stay */
    check("a MODEL change to a model without the timbre recipe resets it (locks stay); FM again does not resurrect it", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok = be_recipe_set(SEL, BE_SET_CURVE, BE_PULSE) == GM_OK && be_recipe_set(SEL, BE_SET_SPAN, 7) == GM_OK && be_recipe_set(SEL, BE_SET_TARGET, BE_FBK) == GM_OK;
    ok &= be_act[SEL].amount == 0 && !(be_act[SEL].flags & BE_FLAG_TIMBRE);   /* (the knobs CURV, SPAN, TARG alone: AMT still 0) */
    drum_set_model(&trk[SEL], DM_K808);
    drum_set_model(&trk[SEL], DM_FM);
    ok &= be_act[SEL].curve == BE_ASCEND && be_act[SEL].span == 16 && be_act[SEL].target == BE_INDEX;
    check("a MODEL change resets CURV, SPAN and TARG too, not only a live recipe (AMT 0)", ok);

    fresh();                                                       /* a committed PRESET load is a model change too; an audition is not */
    {
        preset_t pk, pf;
        uint32_t idk = preset_first_of(DM_K808), idf = preset_first_of(DM_FM);
        int16_t kn[8 + SENV_N];
        uint32_t i, pre, ed;
        be_recipe keep;
        ok = idk != PRE_NONE && idf != PRE_NONE && preset_get(idk, &pk) && preset_get(idf, &pf);
        trk[SEL].p[P_MODEL] = DM_FM;
        trk[SEL].model = DM_FM;
        ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 40) == GM_OK && be_recipe_set(SEL, BE_SET_CURVE, BE_PULSE) == GM_OK;
        keep = be_act[SEL];
        for (i = 0; i < 8u; i++)
            kn[i] = trk[SEL].p[P_E0 + i];
        for (i = 0; i < SENV_N; i++)
            kn[8u + i] = trk[SEL].p[P_SATK + i];
        pre = trk[SEL].pre;
        ed = trk[SEL].pre_ed;
        preset_apply(&trk[SEL], &pk, idk);                         /* the audition: the voice is K808 for now */
        ok &= trk[SEL].p[P_MODEL] == DM_K808 && !memcmp(&be_act[SEL], &keep, sizeof keep);
        preset_put(&trk[SEL], DM_FM, kn, pre, ed, 0, 0);              /* ... cancelled: the track and its recipe are as they were */
        ok &= trk[SEL].p[P_MODEL] == DM_FM && !memcmp(&be_act[SEL], &keep, sizeof keep) && be_act[SEL].amount == 40;
        ok &= preset_load(&trk[SEL], idk) == 0;                    /* committed: K808 */
        ok &= be_act[SEL].amount == 0 && !(be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].curve == BE_ASCEND;
        ok &= preset_load(&trk[SEL], idf) == 0 && trk[SEL].p[P_MODEL] == DM_FM;
        ok &= be_act[SEL].amount == 0 && !(be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].curve == BE_ASCEND;   /* no resurrection */
    }
    check("a committed preset load of another voice resets the timbre recipe (FM again does not bring it back); an audition and its cancel keep it", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL].model = DM_FM;
    ok = submit_live(SEL, BE_TMBR) == GM_OK && gmrt.ctl.has_pending && be_candidate_valid(SEL, BE_TMBR);
    ok &= preset_load(&trk[SEL], preset_first_of(DM_K808)) == 0;
    ok &= !be_candidate_valid(SEL, BE_TMBR) && gm_runtime_status() == GM_STALE;
    settle();
    ok &= be_act[SEL].amount == 0 && gm_runtime_commits() == 0u;   /* nothing of the old candidate crossed the END */
    check("a committed preset load of another voice drops a pending timbre candidate", ok);

    fresh();                                                       /* UNDO must not change the contour of a newer manual CHAOTIC edit */
    trk[SEL].p[P_MODEL] = DM_FM;
    {
        be_recipe before;
        int8_t c0[64], c1[64], c2[64];
        uint32_t i;
        before = be_act[SEL];
        ok = submit_live(SEL, BE_TMBR) == GM_OK;
        settle();
        ok &= gm_runtime_commits() == 1u && be_act[SEL].key[2] != before.key[2];   /* the mutation moved the CHAOTIC key */
        ok &= be_recipe_set(SEL, BE_SET_CURVE, BE_CHAOTIC) == GM_OK && be_recipe_set(SEL, BE_SET_AMOUNT, 60) == GM_OK;
        for (i = 0; i < be_act[SEL].span; i++)
            c0[i] = (int8_t)be_contour(&be_act[SEL], SEL, i);
        ok &= gm_runtime_undo() == 1;
        for (i = 0; i < be_act[SEL].span; i++)
            c1[i] = (int8_t)be_contour(&be_act[SEL], SEL, i);
        ok &= gm_runtime_undo() == 1;                              /* REDO */
        for (i = 0; i < be_act[SEL].span; i++)
            c2[i] = (int8_t)be_contour(&be_act[SEL], SEL, i);
        ok &= !memcmp(c0, c1, be_act[SEL].span) && !memcmp(c0, c2, be_act[SEL].span);   /* the whole per-step vector, not AMT only */
    }
    check("UNDO and REDO keep the whole contour of a newer manual CHAOTIC edit (the key follows the edit)", ok);

    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    ok = submit_live(SEL, BE_TMBR) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    drum_set_model(&trk[SEL], DM_K808);                           /* the candidate is READY when the model changes */
    ok &= gmrt.ctl.stage_state != GM_STAGE_READY && cue.q_gm == 0;
    song.playing = 0;
    check("a model change drops a READY timbre candidate before it can cross the END", ok);
}

/* BE03: MODE / BRUT are session state in RAM (no saved format). Every context that replaces the pattern or the voice resets them. */
static void brutal_session_state_resets(void)
{
    uint32_t ok = 1;
    preset_t pk;
    uint32_t idk = preset_first_of(DM_K808), idf = preset_first_of(DM_FM);
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL].model = DM_FM;
    ok &= be_recipe_set(SEL, BE_SET_MODE, BE_CHAOS) == GM_OK && be_recipe_set(SEL, BE_SET_BRUTAL, 77) == GM_OK;
    ok &= be_act[SEL].mode == BE_CHAOS && be_act[SEL].brutal == 77;                   /* (set: the values to see go away) */
    fm1_irq_off();
    gm_context_isr();                                              /* a project load, a slot or a variation switch */
    fm1_irq_on();
    ok &= be_act[SEL].mode == BE_OFF && be_act[SEL].brutal == 0 && be_undo[SEL].mode == BE_OFF;
    check("BRUTAL: a project / slot / variation switch resets MODE and BRUT", ok);

    ok = 1;
    ok &= be_recipe_set(SEL, BE_SET_MODE, BE_NOISE) == GM_OK && be_recipe_set(SEL, BE_SET_BRUTAL, 50) == GM_OK;
    drum_set_model(&trk[SEL], DM_FM);                              /* FM again: the same model keeps its recipe */
    ok &= be_act[SEL].mode == BE_NOISE && be_act[SEL].brutal == 50;
    drum_set_model(&trk[SEL], DM_K808);
    ok &= be_act[SEL].mode == BE_OFF && be_act[SEL].brutal == 0;
    drum_set_model(&trk[SEL], DM_FM);
    ok &= be_act[SEL].mode == BE_OFF && be_act[SEL].brutal == 0;   /* no resurrection */
    check("BRUTAL: a model change to another voice resets MODE and BRUT, FM again does not bring them back", ok);

    ok = idk != PRE_NONE && idf != PRE_NONE && preset_get(idk, &pk);
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL].model = DM_FM;
    ok &= be_recipe_set(SEL, BE_SET_MODE, BE_METAL) == GM_OK && be_recipe_set(SEL, BE_SET_BRUTAL, 90) == GM_OK;
    preset_apply(&trk[SEL], &pk, idk);                             /* the audition alone keeps them */
    ok &= be_act[SEL].mode == BE_METAL && be_act[SEL].brutal == 90;
    ok &= preset_load(&trk[SEL], idk) == 0;                        /* committed: another voice */
    ok &= be_act[SEL].mode == BE_OFF && be_act[SEL].brutal == 0;
    drum_set_model(&trk[SEL], DM_FM);                              /* (the setters are FM only) */
    ok &= be_recipe_set(SEL, BE_SET_MODE, BE_GROWL) == GM_OK && be_recipe_set(SEL, BE_SET_BRUTAL, 33) == GM_OK;
    ok &= be_act[SEL].mode == BE_GROWL && be_act[SEL].brutal == 33;
    ok &= preset_load(&trk[SEL], idf) == 0 && trk[SEL].p[P_MODEL] == DM_FM;   /* an FM preset onto an FM track: no model change, MODE / BRUT still start OFF */
    ok &= be_act[SEL].mode == BE_OFF && be_act[SEL].brutal == 0 && be_undo[SEL].mode == BE_OFF;
    check("BRUTAL: every committed preset load (another voice, and FM to FM) resets MODE and BRUT (an audition keeps them)", ok);
}

/* ---- BE06 T17 integrated regression. Every expected value is the state recorded before the action, or worked out by hand. */

/* What the FM voice gets for INDEX / MDEC / FBK at each playable step: the sequencer's own hit path (be_hit_ctx around the
 * trigger, be_fm_params inside it), one first hit per step. */
static void fm_hits(int16_t out[][3], uint32_t len)
{
    track_t *t = &trk[SEL];
    int16_t buf[8];
    const int16_t *p;
    uint32_t s, idx = t->seq_idx;
    for (s = 0; s < len; s++) {
        t->seq_idx = (uint16_t)s;
        be_hit_ctx(t, 1);
        p = be_fm_params(t, buf);
        out[s][0] = p[2];
        out[s][1] = p[4];
        out[s][2] = p[6];
        be_hit_end();
    }
    t->seq_idx = (uint16_t)idx;
}

static int all_same(const snap_t *s) { return others_same(s, NTRK); }

static void play_to_the_end(void)
{
    uint32_t k, len = 0, longest = 0;
    for (k = 0; k < NTRK; k++) {
        trk[k].seq_pos = trk[k].seq_idx = trk[k].seq_rem = trk[k].seq_cnt = 0;
        if ((uint32_t)trk[k].p[P_SLEN] > len) {
            len = (uint32_t)trk[k].p[P_SLEN];
            longest = k;
        }
    }
    trk[longest].seq_idx = len - 1u;                              /* the END of the longest pattern */
    cue_tick(64, 1u << 20, 0);
}

#define DORMANT 48u
/* A valid generated pattern (factory 1) on the FM voice, the selected track cut to LEN 16 with a full note at Step48. */
static void dormant_fixture(void)
{
    step_t *d;
    fresh();
    trk[SEL].p[P_MODEL] = DM_FM;
    trk[SEL].model = DM_FM;
    trk[SEL].p[P_SLEN] = 16;
    d = &trk[SEL].step[DORMANT];
    memset(d, 0, sizeof *d);
    d->on = 1;
    d->acc = 1;
    d->rat = 2;
    d->cond = 7;
    d->nt = -5;
    d->micro = -20;
    gm_runtime_reset();
}

static void timbre_publish_keeps_every_native_cell(void)
{
    snap_t before;
    int16_t h0[16][3], h1[16][3], hm[16][3];
    be_recipe old, cur;
    gm_config cfg;
    uint32_t ok = 1, commits, s;
    dormant_fixture();
    be_lock_set(SEL, BE_RHY, 1);
    be_lock_set(SEL, BE_TIME, 1);                                 /* RHY and TIME locked, TMBR free */
    take(&before);
    old = be_act[SEL];
    cfg = gmrt.ctl.active_config;
    fm_hits(h0, 16);
    for (s = 0; s < 16u; s++)                                     /* no recipe yet: every hit plays the set knobs */
        ok &= h0[s][0] == trk[SEL].p[P_E2] && h0[s][1] == trk[SEL].p[P_E4] && h0[s][2] == trk[SEL].p[P_E6];
    ok &= submit_live(SEL, BE_ALL) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    commits = gm_runtime_commits();
    {
        uint32_t k;
        for (k = 0; k < NTRK; k++)
            trk[k].seq_pos = trk[k].seq_idx = trk[k].seq_rem = trk[k].seq_cnt = 0;
    }
    cue_tick(64, 1u << 20, 0);                                    /* mid-pattern: nothing publishes */
    fm_hits(hm, 16);
    ok &= gm_runtime_commits() == commits && cue.q_gm == 1 && !memcmp(&be_act[SEL], &old, sizeof old) && !memcmp(hm, h0, sizeof h0);
    check("T17 dormant: a TMBR mutation requested while playing waits for the END (no recipe, no sound change before)", ok);

    play_to_the_end();
    song.playing = 0;
    fm_hits(h1, 16);
    ok = gm_runtime_commits() == commits + 1u && cue.q_gm == 0;
    ok &= all_same(&before);                                      /* all 512 native cells and every timing byte */
    ok &= be_act[SEL].key[0] == old.key[0] && be_act[SEL].key[1] == old.key[1] && be_act[SEL].key[2] != old.key[2] &&
          (be_act[SEL].flags & BE_FLAG_TIMBRE) && be_act[SEL].locks == (BE_RHY | BE_TIME);
    ok &= memcmp(h1, h0, sizeof h0) != 0;                         /* the FM hits' INDEX / MDEC / FBK really changed */
    check("T17 dormant: only the END publishes; INDEX/MDEC/FBK change while all 512 cells and the timing stay byte-identical", ok);

    cur = be_act[SEL];
    ok = gm_runtime_undo() == 1;                                  /* one call: recipe, pattern and generator identity together */
    fm_hits(hm, 16);
    ok &= !memcmp(&be_act[SEL], &old, sizeof old) && all_same(&before) && !memcmp(&gmrt.ctl.active_config, &cfg, sizeof cfg) &&
          !memcmp(hm, h0, sizeof h0);
    ok &= gm_runtime_undo() == 1;                                 /* REDO */
    fm_hits(hm, 16);
    ok &= !memcmp(&be_act[SEL], &cur, sizeof cur) && all_same(&before) && !memcmp(&gmrt.ctl.active_config, &cfg, sizeof cfg) &&
          !memcmp(hm, h1, sizeof h1);
    check("T17 dormant: UNDO and REDO each restore recipe, pattern and identity at once", ok);

    trk[SEL].p[P_SLEN] = 64;                                      /* LEN 64: a native edit */
    gm_touch();
    {
        const step_t *d = &trk[SEL].step[DORMANT];
        ok = !memcmp(d, &before.st[SEL][DORMANT], sizeof *d) && d->on == 1 && d->acc == 1 && d->rat == 2 && d->cond == 7 &&
             d->nt == -5 && d->micro == -20;
    }
    ok &= gm_runtime_undo() == 0 && !memcmp(&be_act[SEL], &cur, sizeof cur) && trk[SEL].p[P_SLEN] == 64;
    check("T17 dormant: LEN 64 brings Step48 back whole; the LEN edit expired the UNDO", ok);
}

static void recorded_hit_ends_a_fresh_undo(void)
{
    snap_t post, rec;
    be_recipe act;
    uint32_t ok = 1, s, len;
    fresh();
    ok &= submit_live(SEL, BE_RHY) == GM_OK;
    settle();
    ok &= gm_runtime_commits() == 1u && gmrt.undo_ok;
    take(&post);
    act = be_act[SEL];
    len = (uint32_t)trk[SEL].p[P_SLEN];
    for (s = 0; s < len && trk[SEL].step[s].on; s++)
        ;
    ok &= s < len;                                                /* an empty step to record into */
    trk[SEL].seq_idx = (uint16_t)s;
    trk[SEL].seq_pos = trk[SEL].seq_rem = trk[SEL].seq_cnt = 0;
    (void)rec_hit(&trk[SEL], 100);                                /* the real recorder */
    take(&rec);
    ok &= !track_same(&post, SEL) && others_same(&post, SEL);
    ok &= gm_runtime_undo() == 0 && track_same(&rec, SEL) && others_same(&rec, SEL) && !memcmp(&be_act[SEL], &act, sizeof act);
    check("T17: a new mutation then a REC hit: UNDO refuses, the hit and the recipe stand", ok);
}

/* T15's gap: a lock or a MOTION event on INDEX, which an LFO modulates, on a step with a nonzero TIMBRE contour. The event
 * owns the knob (no contour), the LFO still adds around the event's value, scaled by MOVE. LFO 1 +30, LFO 2 -10 on a 0..127
 * knob at DEPTH 64 (test_be_move.c's outputs): event 40 -> MOVE 0 40, 100 40 + 20 = 60, 200 40 + 40 = 80. */
static void route_index(track_t *t)
{
    uint32_t l;
    t->p[P_LSRC1] = 0;
    t->p[P_LSRC2] = 1;
    t->p[P_LFO1 + LF_DEST] = t->p[P_LFO2 + LF_DEST] = 3;          /* INDEX */
    t->p[P_LFO1 + LF_DEPTH] = t->p[P_LFO2 + LF_DEPTH] = 64;
    t->p[P_LS3DEST] = t->p[P_LS4DEST] = 0;
    for (l = 0; l < 2u; l++) {
        t->p[(l ? P_LFO2 : P_LFO1) + LF_WAVE] = LW_SH;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_MORPH] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_PHASE] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_TRIG] = LT_FREE;
        memset(&t->lfo[l], 0, sizeof t->lfo[l]);
        t->lfo[l].to = t->lfo[l].out = (int16_t)(l ? -2581 : 7741);
    }
    t->lon = 3;
}

/* one sequenced hit of step s at MOVE mv: the block's LFO, the step's events, the hit context, the FM knobs; then undone */
static int32_t event_hit(uint32_t s, uint32_t mv)
{
    track_t *t = &trk[SEL];
    int16_t buf[8];
    int32_t v;
    be_move_set(mv);
    song.lfo_in = 1;
    t->lnum = 0;
    lfo_track(t, 0);                                              /* the block: the LFO holds INDEX around its set value */
    fm1_irq_off();
    motion_step(t, s, MS_ALL);                                    /* the step's lock / motion, the LFO again from it */
    fm1_irq_on();
    t->seq_idx = (uint16_t)s;
    be_hit_ctx(t, 1);
    v = be_fm_params(t, buf)[2];
    be_hit_end();
    fm1_irq_off();
    lock_release(SEL);
    motion_restore(SEL);
    fm1_irq_on();
    lfo_restore_track(t);
    song.lfo_in = 0;
    return v;
}

static void event_owns_an_lfo_modulated_knob(void)
{
    char m[160];
    uint32_t s, len, kind, ok;
    for (kind = 0; kind < 2u; kind++) {
        int32_t free100, v0, v100, v200;
        fresh();
        drum_set_model(&trk[SEL], DM_FM);
        ok = be_recipe_set(SEL, BE_SET_TARGET, BE_INDEX) == GM_OK && be_recipe_set(SEL, BE_SET_AMOUNT, 100) == GM_OK;
        len = (uint32_t)trk[SEL].p[P_SLEN];
        for (s = 1; s < len && !(trk[SEL].step[s].on && be_contour(&be_act[SEL], SEL, (uint8_t)s) != 0); s++)
            ;
        ok &= s < len;                                            /* a played step (not 0) with a contour */
        trk[SEL].p[P_E2] = 60;
        route_index(&trk[SEL]);
        free100 = event_hit(s, 100);                              /* no event: the contour plays on top of 60 + 20 */
        ok &= free100 != 80 && trk[SEL].p[P_E2] == 60;
        if (kind == 0) {
            lock_set(SEL, s, P_E2, 40);
        } else {
            fm1_irq_off();
            motion_add(SEL, s, P_E2, 40);
            fm1_irq_on();
        }
        v0 = event_hit(s, 0);
        v100 = event_hit(s, 100);
        v200 = event_hit(s, 200);
        ok &= v0 == 40 && v100 == 60 && v200 == 80 && trk[SEL].p[P_E2] == 60;
        snprintf(m, sizeof m, "T17 %s on an LFO-modulated INDEX: no contour, MOVE 0/100/200 -> %ld/%ld/%ld (want 40/60/80; free %ld)",
                 kind ? "MOTION" : "P-LOCK", (long)v0, (long)v100, (long)v200, (long)free100);
        check(m, ok);
    }
    be_move_set(100);
}

/* T17 roll: the FM voices of track SEL that started since the last scan, oldest first: the INDEX fm_trigger resolved */
static int16_t roll_idx[40];
static uint32_t roll_n, roll_age;
static void roll_scan(void)
{
    for (;;) {
        dvoice_t *best = 0;
        uint32_t i;
        for (i = 0; i < NDV; i++) {
            dvoice_t *v = &trk[SEL].v[i];
            if (v->active && v->age > roll_age && (!best || v->age < best->age))
                best = v;
        }
        if (!best)
            return;
        roll_age = best->age;
        if (roll_n < 40u)
            roll_idx[roll_n++] = (int16_t)best->x[0];
    }
}

/* ALTERNATE AMT 20 SPAN 16 on INDEX 60, VEL 0 (test_be_sound.c's independent model: raw -25 on even steps, +25 on odd ones,
 * so Step8 35 and Step9 85). Step9 rolls (4 hits) 50 % early, over 1.5 steps: hits at -0.5, -0.125, +0.25, +0.625 of a step,
 * two of them before the Step8/9 boundary (while the sequencer still plays Step8), two after. Right
 * after that first hit MOVE goes to 200 and a direct MIDI note (ROUTE TRACK, channel SEL) plays. The roll keeps Step9's raw
 * +25, now scaled per hit (60 + 50 = 110); the MIDI hit gets no contour at all (60); Step10 (raw -25) plays 60 - 50 = 10. */
static void early_roll_keeps_its_step_and_a_midi_hit_stays_plain(void)
{
    uint32_t i, b, sent = 0, plain = 0, rolled = 0, ok;
    fresh();
    song.g[G_BPM] = 240;
    drum_set_model(&trk[SEL], DM_FM);
    for (i = 0; i < 16u; i++) {
        trk[SEL].step[i].on = 1;
        trk[SEL].step[i].rat = 0;
        trk[SEL].step[i].micro = 0;
        trk[SEL].step[i].cond = 0;
    }
    trk[SEL].p[P_SLEN] = 16;
    trk[SEL].p[P_E2] = 60;
    trk[SEL].p[P_E7] = 0;
    trk[SEL].step[9].rat = 3;
    trk[SEL].step[9].micro = -50;
    song.g[G_ROUTE] = RT_TRACK;
    ok = be_recipe_set(SEL, BE_SET_CURVE, BE_ALTERNATE) == GM_OK && be_recipe_set(SEL, BE_SET_SPAN, 16) == GM_OK &&
         be_recipe_set(SEL, BE_SET_TARGET, BE_INDEX) == GM_OK && be_recipe_set(SEL, BE_SET_AMOUNT, 20) == GM_OK;
    for (i = 0; i < NTRK; i++)
        if (i != SEL)
            trk[i].p[P_MUTE] = 1;
    roll_n = roll_age = 0;
    transport_req = 1;
    for (b = 0; b < 1500u && roll_n < 15u; b++) {
        render_mix(0, 0, CTL);
        roll_scan();
        if (!sent && roll_n >= 10u) {                             /* Step9's first (early) hit has played */
            be_move_set(200);
            midi_in_event(0x09u | (0x90u | SEL) << 8 | 60u << 16 | 100u << 24);
            sent = 1;
        }
    }
    song.playing = 0;
    for (i = 0; i < 9u; i++)
        ok &= roll_idx[i] == ((i & 1u) ? 85 : 35);               /* Steps 0..8 at MOVE 100 (Step8: 35) */
    ok &= roll_n >= 15u && roll_idx[9] == 85;                     /* Step9's first hit, before the boundary */
    for (i = 10; i < 14u; i++) {
        plain += roll_idx[i] == 60;
        rolled += roll_idx[i] == 110;
    }
    ok &= plain == 1u && rolled == 3u && roll_idx[14] == 10;
    check("T17 early roll: all four Step9 hits keep Step9's raw latch across the boundary (MOVE scales it per hit); a MIDI hit in the roll plays plain", ok);
    be_move_set(100);
}

int main(void)
{
    early_roll_keeps_its_step_and_a_midi_hit_stays_plain();
    timbre_publish_keeps_every_native_cell();
    recorded_hit_ends_a_fresh_undo();
    event_owns_an_lfo_modulated_knob();
    recorded_hit_survives();
    queued_mutation_honours_new_locks();
    queued_mutation_honours_new_events();
    editing_an_existing_event_keeps_the_mutation();
    commit_records_the_config_that_made_it();
    layer_locks_survive_a_context_change();
    morph_state_is_session_owned();
    live_controls_survive_a_pending_commit();
    context_switch_resets_the_session_but_stop_keeps_undo();
    dropped_candidate_says_not_applied();
    song_start_between_submit_and_commit();
    tempo_follows_the_panel();
    time_values_follow_the_panel_tempo();
    events_before_the_build_and_past_len();
    a_new_style_starts_the_recipe_history();
    a_queued_style_replaced_by_when_still_starts_over();
    a_queued_style_with_only_another_grid_starts_over();
    chain_between_submit_and_commit();
    mutation_publishes_at_the_pattern_end();
    undo_restores_the_generator_config();
    parameter_locks_protect_cells();
    paired_hits_stay_paired();
    paired_hits_keep_presence_but_retime();
    unrelated_tracks_do_not_block();
    superseded_step_request_clears_now();
    rhythm_only();
    time_only();
    locks_and_keep();
    refusals_and_stale();
    undo_restores();
    undo_is_atomic();
    timbre_only();
    timbre_needs_no_grid();
    timbre_with_rhythm();
    timbre_refusals();
    manual_recipe_edit();
    queued_rhythm_keeps_a_manual_timbre_edit();
    undo_keeps_manual_timbre_and_model_resets();
    brutal_session_state_resets();
    printf(fails ? "test_be_runtime: %d FAILED\n" : "test_be_runtime: all passed\n", fails);
    return fails != 0;
}
