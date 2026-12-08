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

int main(void)
{
    recorded_hit_survives();
    queued_mutation_honours_new_locks();
    queued_mutation_honours_new_events();
    editing_an_existing_event_keeps_the_mutation();
    commit_records_the_config_that_made_it();
    layer_locks_survive_a_context_change();
    morph_state_is_session_owned();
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
