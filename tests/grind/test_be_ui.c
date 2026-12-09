/* SPDX-License-Identifier: GPL-3.0-only */
/* BE01 T04: the LOCKS page through the real UI (panel buttons, encoders, frames): per-track layer locks and MUT. */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
#include "../ui_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

static void tap(uint32_t b)
{
    press(b);
    ui_frame();
    release_all();
    ui_frame();
}
static void frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        ui_frame();
}
static void fresh(void)
{
    gm_pattern p;
    ui_host_init();
    gm_runtime_reset();
    gm_v[GU_STYLE] = 0;                                           /* (screen state outlives a test: start from style 1's panel) */
    gm_v[GU_AGGR] = 75;
    gm_v[GU_DENS] = 65;
    gm_v[GU_CHAOS] = 20;
    gm_v[GU_HUMAN] = 25;
    gm_v[GU_MUT] = 0;
    song.g[G_BPM] = 240;
    assert(gm_factory_pattern(1, &p) == GM_OK && gm_native_publish(&p) == GM_OK);
    gm_runtime_reset();
}
static int on_locks(void)
{
    return cur_page()->scope == SC_GRIND && cur_page()->id[0] == GU_LRHY;
}
static void open_locks(void)
{
    uint32_t i;
    for (i = 0; i < 12u && !on_locks(); i++)
        tap(B_ARP);
}
static uint32_t track_sig(uint32_t k)
{
    uint32_t h = 2166136261u, s;
    const uint8_t *b = (const uint8_t *)trk[k].step;
    for (s = 0; s < sizeof trk[k].step; s++)
        h = (h ^ b[s]) * 16777619u;
    return h;
}

static void navigation(void)
{
    static const uint32_t OLD[5] = { GU_STYLE, GU_HUMAN, GU_KEEP, GU_SINK, GU_BROWSE };
    uint32_t ok = 1, i;
    fresh();
    for (i = 0; i < 12u && !(cur_page()->scope == SC_GRIND); i++)
        tap(B_ARP);
    for (i = 0; i < 5u; i++) {                                    /* the old pages, in the old order */
        ok &= cur_page()->scope == SC_GRIND && cur_page()->id[0] == OLD[i];
        tap(B_ARP);
    }
    ok &= on_locks() && cur_page()->id[1] == GU_LTIME && cur_page()->id[2] == GU_LTMBR && cur_page()->id[3] == GU_LMUT;
    check("ui: the LOCKS page (RHY TIME TMBR MUT) comes after the five old GRIND pages, which keep their order", ok);
}

static void locks_are_per_track(void)
{
    uint32_t ok = 1;
    fresh();
    song.sel = 2;
    open_locks();
    frames(2);
    ok &= on_locks() && gm_v[GU_LRHY] == 0;
    turn(EN_K1, 1);
    frames(2);
    ok &= be_act[2].locks == BE_RHY && be_act[3].locks == 0 && be_act[0].locks == 0 && gm_v[GU_LRHY] == 1;
    song.sel = 3;
    frames(2);
    ok &= gm_v[GU_LRHY] == 0 && be_act[3].locks == 0;             /* the page shows the selected track's own locks */
    turn(EN_K2, 1);
    frames(2);
    ok &= be_act[3].locks == BE_TIME && be_act[2].locks == BE_RHY;
    song.sel = 2;
    frames(2);
    ok &= gm_v[GU_LRHY] == 1 && gm_v[GU_LTIME] == 0;
    turn(EN_K1, -1);
    frames(2);
    ok &= be_act[2].locks == 0;
    check("ui: a layer lock belongs to the selected track; the page follows the selection", ok);
}

static void mut_runs_the_free_layers(void)
{
    uint32_t ok = 1, before, others[NTRK], k, commits;
    fresh();
    song.sel = 2;
    open_locks();
    frames(2);
    for (k = 0; k < NTRK; k++)
        others[k] = track_sig(k);
    before = track_sig(2);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);                                               /* MUT: right detent only */
    frames(4);
    ok &= gm_runtime_commits() == commits + 1u && track_sig(2) != before && gm_v[GU_LMUT] == 0;
    for (k = 0; k < NTRK; k++)
        if (k != 2u)
            ok &= track_sig(k) == others[k];
    ok &= str_eq(ui.msg, "MUTATED");
    commits = gm_runtime_commits();
    before = track_sig(2);
    turn(EN_K4, -1);                                              /* the left detent is no action */
    frames(4);
    ok &= gm_runtime_commits() == commits && track_sig(2) == before;
    check("ui: MUT mutates only the selected track's free layers (right detent); the left detent does nothing", ok);
}

static void all_locked_and_unavailable_timbre(void)
{
    uint32_t ok = 1, before, commits;
    fresh();
    song.sel = 2;
    open_locks();
    frames(2);
    turn(EN_K1, 1);
    turn(EN_K2, 1);
    turn(EN_K3, 1);
    frames(2);
    ok &= be_act[2].locks == BE_ALL;
    before = track_sig(2);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(4);
    ok &= str_eq(ui.msg, "LOCKED") && !gmrt.ctl.has_pending && gm_runtime_commits() == commits && track_sig(2) == before;
    check("ui: all layers locked says LOCKED and queues nothing", ok);

    be_act[2].locks = BE_RHY | BE_TIME;                           /* only the timbre layer is free: it is not there yet */
    frames(2);
    turn(EN_K4, 1);
    frames(4);
    ok = !str_eq(ui.msg, "MUTATED") && !gmrt.ctl.has_pending && gm_runtime_commits() == commits && track_sig(2) == before;
    check("ui: only the (not yet available) timbre layer free: no request, no false success", ok);
}

static void held_step_never_runs_mut(void)
{
    uint32_t ok = 1, commits, before;
    fresh();
    song.sel = 2;
    open_locks();
    frames(2);
    commits = gm_runtime_commits();
    before = track_sig(2);
    ui.env = 1;                                                   /* STEPS: the white keys are the selected track's steps */
    keys(1u << STEP_KEY[2]);                                      /* a step is held: the knobs belong to its locks */
    frames(1);
    turn(EN_K4, 1);
    for (uint32_t i = 0; i < STEP_HOLD_MS + 60u; i++)             /* a long hold (on a GRIND page: KEEP), never a tap that toggles the step */
        ui_frame();
    keys(0);
    frames(2);
    ok &= gm_runtime_commits() == commits && !gmrt.ctl.has_pending && track_sig(2) == before && gm_v[GU_LMUT] == 0;
    check("ui: a turn with a step held never invokes MUT", ok);
}

static void mutation_works_straight_after_boot(void)
{
    gm_pattern p;
    uint32_t ok = 1, before;
    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);                                /* power-on: the runtime has never been reset */
    drum_boot_init();
    assert(gm_factory_pattern(1, &p) == GM_OK && gm_native_publish(&p) == GM_OK);
    before = track_sig(2);
    ok &= be_submit_cfg(2, BE_TIME, &gmrt.ctl.active_config) == GM_OK;                         /* the config MUT sends is a valid one, not all zeros */
    gm_runtime_poll();
    ok &= gm_runtime_commits() == 1u && track_sig(2) != before;
    check("MUT works right after power-on, before any other GRIND request", ok);
}

/* a MUT whose build says nothing changed, or that the track does not fit, says so: both used to read GRIND ? */
static void mutation_says_why_it_did_nothing(void)
{
    gm_config c;
    gm_pattern p;
    uint32_t ok = 1, before, commits;
    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();                                             /* a restart on MATH: the kick has nothing the rhythm layer can move */
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;
    assert(gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &c) == GM_OK && gm_generate(&c, NULL, &p) == GM_OK &&
           gm_native_publish(&p) == GM_OK);
    song.sel = 0;
    open_locks();
    frames(2);
    be_lock_set(0, BE_TIME, 1);
    be_lock_set(0, BE_TMBR, 1);
    before = track_sig(0);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(6);
    ok &= gm_runtime_commits() == commits && track_sig(0) == before && gm_last_result == GM_NO_CHANGE;   /* (it did nothing...) */
    ok &= str_eq(ui.msg, "NO CHANGE");                            /* ...and says that, not GRIND ? */
    check("MUT that changes nothing says NO CHANGE", ok);

    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();
    assert(gm_factory_pattern(1, &p) == GM_OK && gm_native_publish(&p) == GM_OK);
    song.sel = 2;
    trk[2].p[P_SRC] = 1;                                          /* this track plays another source: the build says UNSUPPORTED */
    open_locks();
    frames(2);
    before = track_sig(2);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(6);
    ok = gm_runtime_commits() == commits && track_sig(2) == before && gm_last_result == GM_UNSUPPORTED;
    ok &= str_eq(ui.msg, "TRACK DIFFERS");
    check("MUT on a track the build cannot take says TRACK DIFFERS", ok);

    ui_host_init();                                               /* a whole-pattern turn with a track on a triplet (16T: id 5) */
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();
    assert(gm_factory_pattern(1, &p) == GM_OK && gm_native_publish(&p) == GM_OK);
    trk[0].p[P_SDIV] = 5;                                         /* the portable core knows 1/8 1/16 1/32 only */
    before = track_sig(0);
    commits = gm_runtime_commits();
    gm_v[GU_AGGR] = 90;
    gm_ui_changed(GU_AGGR);
    frames(6);
    ok = gm_runtime_commits() == commits && track_sig(0) == before && gm_last_result == GM_UNSUPPORTED;
    ok &= str_eq(ui.msg, "TRACK DIFFERS");
    check("a whole-pattern change refused for a triplet track says TRACK DIFFERS, not GRIND ?", ok);
}

/* The recipe keys are not saved: after a restart the first RHY key is the one the saved mutation already used, which
 * generates what is in the project. The build tries a few more keys before it calls that no change. */
static void first_mutation_after_a_restart_still_changes_something(void)
{
    static track_t saved[NTRK];
    gm_config c;
    gm_pattern p;
    uint32_t ok = 1, before, commits;
    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;                 /* MATH */
    assert(gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &c) == GM_OK && gm_generate(&c, NULL, &p) == GM_OK &&
           gm_native_publish(&p) == GM_OK);
    song.sel = 3;                                                 /* (the track whose rhythm MATH lets a layer mutation move) */
    open_locks();
    frames(2);
    be_lock_set(3, BE_TIME, 1);
    be_lock_set(3, BE_TMBR, 1);
    before = track_sig(3);
    turn(EN_K4, 1);
    frames(6);
    ok &= gm_runtime_commits() == 1u && track_sig(3) != before;   /* the first mutation worked */
    check("setup: the first MUT on MATH's track 4 changes it", ok);
    ok = 1;
    memcpy(saved, trk, sizeof saved);                             /* saved with the project */
    ui_host_init();                                               /* restart: the recipe keys start over */
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();
    memcpy(trk, saved, sizeof saved);
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;
    song.sel = 3;
    open_locks();
    frames(2);
    be_lock_set(3, BE_TIME, 1);
    be_lock_set(3, BE_TMBR, 1);
    before = track_sig(3);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(6);
    ok &= gm_runtime_commits() == commits + 1u && track_sig(3) != before;   /* the first mutation after the restart changes it too */
    check("the first MUT after a restart does not repeat the saved mutation", ok);

    ui_host_init();                                               /* a track with nothing for the rhythm layer to move: still no change */
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;
    assert(gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &c) == GM_OK && gm_generate(&c, NULL, &p) == GM_OK &&
           gm_native_publish(&p) == GM_OK);
    song.sel = 0;
    open_locks();
    frames(2);
    be_lock_set(0, BE_TIME, 1);
    be_lock_set(0, BE_TMBR, 1);
    before = track_sig(0);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(6);
    check("a track the rhythm layer cannot move still reports no change (the retries are bounded)",
          gm_runtime_commits() == commits && track_sig(0) == before && gm_last_result == GM_NO_CHANGE);
}

static void mutation_follows_the_panel_style(void)
{
    gm_config c;
    gm_pattern p;
    uint32_t ok = 1, before;
    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();                                             /* power-on: the controller holds style 1's config */
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;                 /* the restored panel style: MATH, 7/4 over 28 steps */
    assert(gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &c) == GM_OK && gm_generate(&c, NULL, &p) == GM_OK &&
           gm_native_publish(&p) == GM_OK);                       /* a restored project on that grid */
    song.sel = 0;                                                 /* the kick: MATH has no hi-hat to mutate */
    open_locks();
    frames(2);
    before = track_sig(0);
    turn(EN_K4, 1);
    frames(4);
    ok &= gm_runtime_commits() == 1u && track_sig(0) != before;   /* MUT uses the style the panel shows, not style 1 */
    check("MUT after a reboot with a non-default STYLE follows the panel's style", ok);
}

static void mutation_after_undone_style(void)
{
    uint32_t ok = 1, before, commits, len_a;
    fresh();
    song.sel = 0;
    gm_v[GU_STYLE] = 3;                                           /* a style of its own: its config is now the live pattern's */
    gm_ui_changed(GU_STYLE);
    frames(3);
    len_a = (uint32_t)trk[0].p[P_SLEN];
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;                 /* MATH: 7/4 over 28 steps */
    gm_ui_changed(GU_STYLE);
    frames(3);
    ok &= gm_runtime_commits() == 2u && trk[0].p[P_SLEN] == 28;
    gm_v[GU_UNDO] = 1;
    gm_ui_changed(GU_UNDO);                                       /* the second style undone: the first one's pattern is live again */
    frames(2);
    ok &= (uint32_t)trk[0].p[P_SLEN] == len_a && gm_v[GU_STYLE] == 3;   /* the panel shows the style that is live */
    open_locks();
    frames(2);
    before = track_sig(0);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(4);
    ok &= gm_runtime_commits() == commits + 1u && track_sig(0) != before && (uint32_t)trk[0].p[P_SLEN] == len_a;
    check("MUT after an undone STYLE change mutates on the restored grid", ok);
}

static void undo_of_a_mutation_counter_alone(void)
{
    uint32_t ok = 1;
    fresh();
    gm_v[GU_MUT] = 3;
    gm_ui_changed(GU_MUT);                                        /* config A: mutation 3 */
    frames(3);
    gm_v[GU_MUT] = 5;
    gm_ui_changed(GU_MUT);                                        /* config B differs from A in the counter alone */
    frames(3);
    ok &= gmrt.ctl.active_config.mutation == 5u && gm_runtime_commits() == 2u;
    gm_v[GU_UNDO] = 1;
    gm_ui_changed(GU_UNDO);
    ok &= gm_v[GU_MUT] == 3;                                      /* the panel shows the counter of the live pattern */
    check("undoing a change of the MUT counter alone restores the counter on the panel", ok);
}

static void editor_undo_puts_a_cancelled_style_back(void)
{
    uint32_t ok = 1;
    fresh();
    song.sel = 0;
    gm_v[GU_STYLE] = 3;
    gm_ui_changed(GU_STYLE);                                      /* style A is live and known */
    frames(3);
    open_locks();
    frames(2);
    turn(EN_K4, 1);                                               /* a mutation under A: the undo has a snapshot of A's config */
    frames(4);
    ok &= gm_runtime_commits() == 2u && be_cfg_known;
    song.playing = 1;                                             /* B is turned while playing: it waits for the END */
    gm_v[GU_STYLE] = 5;
    gm_ui_changed(GU_STYLE);
    ok &= gm_v[GU_STYLE] == 5;
    gm_save_t = 0;
    ok &= gm_ui_undo() == 1;                                      /* what the panel's UNDO and the USB editor's UNDO both call */
    ok &= gm_v[GU_STYLE] == 3 && gm_save_t != 0;                  /* the style that never played is put back and remembered */
    song.playing = 0;
    check("UNDO puts a style turn that never played back on the panel (shared by the panel and the USB editor)", ok);
}

static void mutation_clears_a_stale_result(void)
{
    uint32_t ok = 1, commits;
    fresh();
    song.sel = 0;
    open_locks();
    frames(2);
    gm_last_result = GM_STALE;                                    /* an earlier request was dropped: the USB editor still says NOT APPLIED */
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(4);
    ok &= gm_runtime_commits() == commits + 1u && gm_last_result == GM_OK;
    check("a MUT that goes out clears a stale NOT APPLIED for the USB editor", ok);
}

static void a_drop_not_yet_said_does_not_outlive_the_next_mutation(void)
{
    uint32_t ok = 1;
    fresh();
    song.sel = 0;
    open_locks();
    frames(2);
    song.playing = 1;
    ok &= be_submit_cfg(0, BE_RHY | BE_TIME, &gmrt.ctl.active_config) == GM_OK;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    be_lock_set(0, BE_RHY, 1);                                    /* drops the candidate: STALE, not said yet */
    ok &= gm_runtime_status() == GM_STALE;
    turn(EN_K4, 1);                                               /* the player asks again before a frame says it (the turn acts in the next frame) */
    frames(3);
    ok &= str_eq(ui.msg, "PENDING END") && gm_last_result == GM_OK;   /* the request's message, not the dropped one's */
    song.playing = 0;
    check("a NOT APPLIED not said yet is not said after the player asked again", ok);
}

static void commit_message_names_the_commit_not_the_next_stage(void)
{
    uint32_t ok = 1;
    fresh();
    song.sel = 0;
    frames(1);
    gm_v[GU_STYLE] = 3;
    gm_ui_changed(GU_STYLE);
    gm_runtime_poll();
    gm_runtime_poll();
    gm_runtime_poll();
    ok &= gm_runtime_commits() != 0u;                             /* the style went out; the frame has not said so yet */
    song.playing = 1;
    ok &= be_submit_cfg(0, BE_TIME, &gmrt.ctl.active_config) == GM_OK;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_req.kind == GM_REQUEST_BE_LAYER;         /* a layer mutation waits for the END now */
    ui_frame();
    ok &= !str_eq(ui.msg, "MUTATED") && str_eq(ui.msg, gm_ui_style_name(3));
    song.playing = 0;
    check("the commit message is the one of the commit that went out, not of the stage made after it", ok);
}

static void undo_to_an_unknown_config_keeps_the_panel(void)
{
    gm_pattern p;
    gm_config c;
    uint32_t ok = 1, before;
    ui_host_init();
    memset(&gmrt, 0, sizeof gmrt);
    drum_boot_init();                                             /* power-on: the controller holds style 1's config, which made nothing */
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;                 /* the restored panel style (MATH) and a project on its grid */
    assert(gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &c) == GM_OK && gm_generate(&c, NULL, &p) == GM_OK &&
           gm_native_publish(&p) == GM_OK);
    gm_v[GU_AGGR] = 80;
    gm_ui_changed(GU_AGGR);                                       /* a MORPH commits: the config is known from here */
    frames(3);
    ok &= gm_runtime_commits() == 1u;
    gm_save_t = 0;
    gm_v[GU_UNDO] = 1;
    gm_ui_changed(GU_UNDO);                                       /* back to the loaded pattern, whose config nobody knows */
    ok &= gm_v[GU_STYLE] == (int16_t)GM_ALGORITHM_COUNT && gm_save_t == 0;   /* the panel and the saved style stay */
    song.sel = 0;
    open_locks();
    frames(2);
    before = track_sig(0);
    turn(EN_K4, 1);
    frames(4);
    ok &= gm_runtime_commits() == 2u && track_sig(0) != before;   /* MUT still follows the panel: the loaded 28-step grid */
    check("UNDO to a pattern of unknown origin leaves the panel and the saved style alone; MUT follows the panel", ok);
}

static void live_config_beats_an_uncommitted_panel(void)
{
    uint32_t ok = 1, before, commits;
    fresh();
    song.sel = 0;
    gm_v[GU_STYLE] = 3;
    gm_ui_changed(GU_STYLE);
    frames(3);
    gm_v[GU_STYLE] = (int16_t)GM_ALGORITHM_COUNT;                 /* a panel style that was never applied (a rejected turn) */
    open_locks();
    frames(2);
    before = track_sig(0);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(4);
    ok &= gm_runtime_commits() == commits + 1u && track_sig(0) != before && trk[0].p[P_SLEN] != 28;   /* the live pattern's style made it */
    ok &= gmrt.ctl.active_config.grid.num != 7u;
    check("MUT uses the live pattern's config, not an uncommitted panel style", ok);
}

static void undo_restores_counter_and_saves_style(void)
{
    uint32_t ok = 1;
    fresh();
    gm_v[GU_MUT] = 3;
    gm_ui_changed(GU_MUT);                                        /* the generator config now carries mutation 3 */
    frames(3);
    ok &= gmrt.ctl.active_config.mutation == 3u;
    gm_v[GU_STYLE] = 4;
    gm_ui_changed(GU_STYLE);                                      /* a style change resets the counter */
    frames(3);
    ok &= gm_v[GU_MUT] == 0;
    gm_save_t = 0;
    gm_v[GU_UNDO] = 1;
    gm_ui_changed(GU_UNDO);
    ok &= gm_v[GU_STYLE] == 0 && gm_v[GU_MUT] == 3;               /* the undone panel: style and counter of the live pattern */
    ok &= gm_save_t != 0;                                         /* and the style that is live again gets written */
    check("undoing a style change restores the panel's MUT counter and schedules the style save", ok);
}

/* ---- BE02 T07: the TIMBRE page and the scoped timbre-only mutation ---- */
static int on_timbre(void)
{
    return cur_page()->scope == SC_GRIND && cur_page()->id[0] == GU_TCURV;
}
static void open_timbre(void)
{
    uint32_t i;
    for (i = 0; i < 14u && !on_timbre(); i++)
        tap(B_ARP);
}
/* what the real FM trigger would be given on each of the track's 16 steps: INDEX, MDEC and FBK as fm_trigger reads them */
static void hit_vec(uint32_t k, int16_t out[48])
{
    uint32_t s;
    for (s = 0; s < 16u; s++) {
        int16_t buf[8];
        const int16_t *p;
        trk[k].seq_idx = (uint16_t)s;
        be_hit_ctx(&trk[k], 1);
        p = be_fm_params(&trk[k], buf);
        out[s * 3u] = p[2];
        out[s * 3u + 1u] = p[4];
        out[s * 3u + 2u] = p[6];
        be_hit_end();
    }
}
static int vec_eq(const int16_t *a, const int16_t *b) { return memcmp(a, b, 48u * sizeof a[0]) == 0; }
static void fm_track(uint32_t k)
{
    drum_set_model(&trk[k], DM_FM);
    trk[k].p[P_E2] = 60;
    trk[k].p[P_E4] = 40;
    trk[k].p[P_E6] = 20;
}

static void timbre_page_navigation(void)
{
    uint32_t ok = 1;
    fresh();
    open_locks();
    ok &= on_locks();
    tap(B_ARP);
    ok &= on_timbre() && cur_page()->id[1] == GU_TAMT && cur_page()->id[2] == GU_TSPAN && cur_page()->id[3] == GU_TTARG;
    ok &= cur_page()->graph == GR_GTM;
    tap(B_ARP);
    ok &= cur_page()->graph == GR_GBRUTAL && cur_page()->id[0] == GU_BMODE && cur_page()->id[1] == GU_BBRUT &&
          cur_page()->id[2] == GU_BTUNE && cur_page()->id[3] == GU_BDEC;
    tap(B_ARP);
    ok &= cur_page()->graph == GR_GMORPH && cur_page()->id[0] == GU_MPOS && cur_page()->id[1] == GU_MCAPA &&
          cur_page()->id[2] == GU_MCAPB && cur_page()->id[3] == GU_MON;
    tap(B_ARP);
    ok &= cur_page()->graph == GR_PIXEL;                          /* PIXEL FORGE stays the last page of the family */
    check("ui: TIMBRE (CURV AMT SPAN TARG), BRUTAL (MODE BRUT TUNE DEC), then MORPH (POS CAP A CAP B MORPH) follow LOCKS, PIXEL FORGE stays last", ok);
}

static void timbre_knobs_edit_the_selected_track(void)
{
    uint32_t ok = 1, k;
    be_recipe before[NTRK];
    fresh();
    fm_track(2);
    song.sel = 2;
    open_timbre();
    frames(2);
    memcpy(before, be_act, sizeof before);
    ok &= on_timbre() && gm_v[GU_TAMT] == 0 && gm_v[GU_TSPAN] == 16 && gm_v[GU_TCURV] == BE_ASCEND && gm_v[GU_TTARG] == BE_INDEX;
    turn(EN_K1, 3);
    turn(EN_K2, 7);
    turn(EN_K3, -4);
    turn(EN_K4, 2);
    frames(2);
    ok &= be_act[2].curve == BE_CHAOTIC && be_act[2].amount == 7 && be_act[2].span == 12 && be_act[2].target == BE_FBK;
    ok &= (be_act[2].flags & BE_FLAG_TIMBRE) != 0;              /* an AMT above 0 makes the recipe live */
    for (k = 0; k < NTRK; k++)
        if (k != 2u)
            ok &= memcmp(&be_act[k], &before[k], sizeof before[k]) == 0;
    ok &= memcmp(be_act[2].key, before[2].key, sizeof before[2].key) == 0 && be_act[2].locks == before[2].locks;
    check("ui: CURV AMT SPAN TARG edit the selected track's recipe only (key and locks untouched)", ok);

    turn(EN_K1, 40);
    turn(EN_K2, 500);
    turn(EN_K3, -500);
    turn(EN_K4, 40);
    frames(2);
    ok = be_act[2].curve == BE_PULSE && be_act[2].amount == 100 && be_act[2].span == 1 && be_act[2].target == BE_FBK;
    turn(EN_K1, -40);
    turn(EN_K2, -500);
    turn(EN_K3, 500);
    turn(EN_K4, -40);
    frames(2);
    ok &= be_act[2].curve == BE_ASCEND && be_act[2].amount == 0 && be_act[2].span == 64 && be_act[2].target == BE_INDEX;
    ok &= (be_act[2].flags & BE_FLAG_TIMBRE) == 0 && be_recipe_valid(&be_act[2]);   /* AMT 0 is neutral again */
    check("ui: every knob stops at its bound, the recipe stays valid and AMT 0 is neutral", ok);

    song.sel = 5;
    frames(2);
    ok = gm_v[GU_TAMT] == be_act[5].amount && be_act[5].amount == 0;
    check("ui: the page follows the selected track", ok);
}

static void timbre_is_unavailable_on_other_models(void)
{
    uint32_t ok = 1;
    be_recipe before;
    fresh();
    drum_set_model(&trk[2], DM_K808);
    song.sel = 2;
    open_timbre();
    frames(2);
    before = be_act[2];
    turn(EN_K2, 9);
    turn(EN_K1, 2);
    frames(2);
    ok &= memcmp(&be_act[2], &before, sizeof before) == 0 && gm_v[GU_TAMT] == 0 && str_eq(ui.msg, "FM ONLY");
    check("ui: a track that is not on the FM model refuses the knobs, says FM ONLY and keeps no metadata", ok);
}

static void timbre_lock_is_functional(void)
{
    uint32_t ok = 1, before, others[NTRK], k, commits;
    int16_t v0[48], v1[48];
    fresh();
    fm_track(2);
    song.sel = 2;
    be_act[2].locks = BE_RHY | BE_TIME;
    open_locks();
    frames(2);
    hit_vec(2, v0);
    for (k = 0; k < NTRK; k++)
        others[k] = track_sig(k);
    before = track_sig(2);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);                                               /* MUT: RHY and TIME locked, TMBR free */
    frames(6);
    hit_vec(2, v1);
    ok &= gm_runtime_commits() == commits + 1u && str_eq(ui.msg, "MUTATED");
    ok &= track_sig(2) == before;                                 /* all step and timing bytes: metadata only */
    for (k = 0; k < NTRK; k++)
        ok &= track_sig(k) == others[k];
    ok &= (be_act[2].flags & BE_FLAG_TIMBRE) != 0 && be_act[2].amount >= 1 && be_act[2].locks == (BE_RHY | BE_TIME);
    ok &= !vec_eq(v0, v1);                                        /* the hit the FM trigger would get changed, not just a display */
    check("ui: RHY and TIME locked, TMBR free: MUT changes the timbre recipe and the resolved hit, no step or timing byte", ok);

    be_act[2].locks = BE_TMBR;                                    /* the timbre layer locked: a rhythm mutation leaves it alone */
    {
        be_recipe rec = be_act[2];
        before = track_sig(2);
        commits = gm_runtime_commits();
        frames(2);
        turn(EN_K4, 1);
        frames(6);
        ok = gm_runtime_commits() == commits + 1u && track_sig(2) != before;
        ok &= be_act[2].curve == rec.curve && be_act[2].amount == rec.amount && be_act[2].span == rec.span &&
              be_act[2].target == rec.target && be_act[2].key[2] == rec.key[2] && be_act[2].key[0] != rec.key[0];
    }
    check("ui: a locked TMBR is untouched by a rhythm mutation", ok);
}

static void timbre_all_locked_or_not_fm_does_nothing(void)
{
    uint32_t ok = 1, commits, before;
    be_recipe rec;
    fresh();
    fm_track(2);
    song.sel = 2;
    be_act[2].locks = BE_ALL;
    open_locks();
    frames(2);
    rec = be_act[2];
    before = track_sig(2);
    commits = gm_runtime_commits();
    turn(EN_K4, 1);
    frames(6);
    ok &= gm_runtime_commits() == commits && track_sig(2) == before && memcmp(&be_act[2], &rec, sizeof rec) == 0;
    ok &= str_eq(ui.msg, "LOCKED");
    check("ui: all layers locked: no request, the recipe and its key stay", ok);

    drum_set_model(&trk[2], DM_K808);
    be_act[2].locks = BE_RHY | BE_TIME;                           /* only TMBR free, and the model is not FM */
    frames(2);
    rec = be_act[2];
    turn(EN_K4, 1);
    frames(6);
    ok = gm_runtime_commits() == commits && track_sig(2) == before && memcmp(&be_act[2], &rec, sizeof rec) == 0;
    ok &= str_eq(ui.msg, "FM ONLY");
    check("ui: only TMBR free on a non-FM track says FM ONLY, nothing changes", ok);
}

static void selection_refreshes_the_knob_values_at_once(void)
{
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    fm_track(3);
    be_act[2].amount = 20;
    be_act[3].amount = 80;
    song.sel = 2;
    open_timbre();
    frames(2);
    ok &= gm_v[GU_TAMT] == 20;
    track_select(3);                                   /* (a track key and a knob in one poll: the knob starts from track 3's value) */
    ok &= gm_v[GU_TAMT] == 80;
    turn(EN_K2, 1);
    frames(2);
    ok &= be_act[3].amount == 81 && be_act[2].amount == 20;
    check("ui: a selection change refreshes the TIMBRE values before the knobs read them", ok);
}

/* ---- BE03 T09: the BRUTAL page ---- */
static void open_brutal(void)
{
    uint32_t i;
    for (i = 0; i < 16u && cur_page()->graph != GR_GBRUTAL; i++)
        tap(B_ARP);
}
/* what the real FM trigger latches into a voice (dm_fm.c fm_trigger: v->k[2]) */
static uint32_t fm_hit_k2(uint32_t k)
{
    uint32_t i;
    uint8_t was[NDV];
    for (i = 0; i < NDV; i++)
        was[i] = trk[k].v[i].active != 0;
    drum_play(&trk[k], 100, 60);
    for (i = 0; i < NDV; i++)
        if (trk[k].v[i].active && !was[i])
            return trk[k].v[i].k[2];
    return 0xFFFFFFFFu;
}

static void brutal_knobs_edit_the_selected_track(void)
{
    uint32_t ok = 1, k;
    be_recipe before[NTRK];
    int16_t p0[NTRK][P_COUNT], tune, dec;
    fresh();
    fm_track(2);
    fm_track(5);
    song.sel = 2;
    open_brutal();
    frames(2);
    memcpy(before, be_act, sizeof before);
    for (k = 0; k < NTRK; k++)
        memcpy(p0[k], trk[k].p, sizeof p0[k]);
    ok &= cur_page()->graph == GR_GBRUTAL && before[2].mode == BE_OFF && before[2].brutal == 0;
    turn(EN_K1, 2);
    turn(EN_K2, 9);
    frames(2);
    ok &= be_act[2].mode == BE_GROWL && be_act[2].brutal == 9 && gm_v[GU_BMODE] == BE_GROWL && gm_v[GU_BBRUT] == 9;
    before[2].mode = BE_GROWL;                                    /* (everything else of the recipe, every other track: as it was) */
    before[2].brutal = 9;
    for (k = 0; k < NTRK; k++)
        ok &= memcmp(&be_act[k], &before[k], sizeof before[k]) == 0 && memcmp(trk[k].p, p0[k], sizeof p0[k]) == 0;
    check("ui: MODE and BRUT write the selected track's mode / brutal only (no knob, no other track)", ok);

    tune = p0[2][P_E0];
    dec = p0[2][P_E1];
    turn(EN_K3, 3);
    turn(EN_K4, -2);
    frames(2);
    ok = trk[2].p[P_E0] == tune + 3 && trk[2].p[P_E1] == dec - 2 && gm_v[GU_BTUNE] == 0 && gm_v[GU_BDEC] == 0;
    ok &= memcmp(&be_act[2], &before[2], sizeof before[2]) == 0;
    for (k = 0; k < NTRK; k++)
        if (k != 2u)
            ok &= memcmp(trk[k].p, p0[k], sizeof p0[k]) == 0;
    check("ui: TUNE and DEC edit the selected track's own P_E0 / P_E1 (no copy, no recipe field)", ok);

    song.sel = 5;
    frames(2);
    ok = gm_v[GU_BMODE] == BE_OFF && gm_v[GU_BBRUT] == 0;
    turn(EN_K2, 4);
    frames(2);
    ok &= be_act[5].brutal == 4 && be_act[2].brutal == 9;
    check("ui: the BRUTAL page follows the selected track", ok);
}

static void brutal_tune_with_a_held_step_is_a_lock(void)
{
    uint32_t ok = 1;
    int16_t base, v = 0;
    be_recipe before;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_brutal();
    frames(2);
    base = trk[2].p[P_E0];
    before = be_act[2];
    ok &= !lock_get(2, 2, P_E0, &v);
    ui.env = 1;                                                   /* STEPS: the white keys are the selected track's steps */
    keys(1u << STEP_KEY[2]);
    frames(1);
    {
        uint32_t ha = 2166136261u, hb = 2166136261u, i, y;
        turn(EN_K3, 4);                                           /* TUNE with step 3 held: its lock, as on the EDIT page */
        frames(2);
        for (y = 17; y < 60; y++)                                 /* the TUNE column (K3), top strip */
            for (i = 120; i < 180; i++)
                ha = (ha ^ fb[y * 240u + i]) * 16777619u;
        turn(EN_K3, 5);                                           /* the lock is now 9, the base still the same */
        frames(2);
        for (y = 17; y < 60; y++)
            for (i = 120; i < 180; i++)
                hb = (hb ^ fb[y * 240u + i]) * 16777619u;
        ok &= ha != hb;                                           /* the column shows the lock it edits (4, then 9), not the unchanged base */
    }
    frames(1);
    turn(EN_K1, 1);                                               /* MODE with the step held: no lock, no recipe write */
    turn(EN_K2, 5);
    frames(1);
    keys(0);
    frames(2);
    ok &= lock_get(2, 2, P_E0, &v) && v == base + 9 && trk[2].p[P_E0] == base;
    ok &= memcmp(&be_act[2], &before, sizeof before) == 0;
    check("ui: BRUTAL TUNE with a held step is that step's lock (base kept); MODE / BRUT do nothing while it is held", ok);
}

/* A committed preset load (PRESETS encoder) and a BRUT / MODE turn counted in the same poll: the knob must start from the
 * reset recipe, not from the proxy synchronised before the load. FM to FM, so the model does not change. */
static void brutal_edit_after_a_preset_load_in_one_poll(void)
{
    uint32_t ok = 1, i, id = PRE_NONE;
    preset_t a, b;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_brutal();
    for (i = 0; i < PRE_NID && id == PRE_NONE; i++) {              /* an FM preset whose next one is an FM preset too */
        uint32_t n = preset_step(&trk[2], i, 1);
        if (n != i && preset_get(i, &a) && a.model == DM_FM && preset_get(n, &b) && b.model == DM_FM)
            id = i;
    }
    ok &= id != PRE_NONE;
    trk[2].pre = (uint16_t)id;
    be_act[2].mode = BE_METAL;
    be_act[2].brutal = 90;
    frames(2);
    ok &= gm_v[GU_BBRUT] == 90 && gm_v[GU_BMODE] == BE_METAL;      /* (the proxies hold the old recipe) */
    turn(EN_PRESET, 1);                                            /* the load ... */
    turn(EN_K2, 1);                                                /* ... and one BRUT detent, counted in the same poll */
    ui_input();
    ok &= trk[2].p[P_MODEL] == DM_FM && trk[2].pre != (uint16_t)id;   /* the preset was loaded (FM to FM) */
    ok &= be_act[2].mode == BE_OFF;                                /* the reset ran */
    ok &= be_act[2].brutal == 1;                                   /* 0 + 1, not 90 + 1 */
    frames(2);
    ok &= gm_v[GU_BBRUT] == 1 && gm_v[GU_BMODE] == BE_OFF;
    check("ui: a preset load and a BRUT turn in one poll: the turn starts from the reset (1, not 91)", ok);
}

static void brutal_is_unavailable_on_other_models(void)
{
    uint32_t ok = 1;
    be_recipe before;
    fresh();
    drum_set_model(&trk[2], DM_K808);
    song.sel = 2;
    open_brutal();
    frames(2);
    before = be_act[2];
    ui.msg[0] = 0;
    turn(EN_K1, 3);
    turn(EN_K2, 50);
    frames(2);
    ok &= be_act[2].mode == BE_OFF && be_act[2].brutal == 0 && memcmp(&be_act[2], &before, sizeof before) == 0;
    ok &= gm_v[GU_BMODE] == BE_OFF && gm_v[GU_BBRUT] == 0 && str_eq(ui.msg, "FM ONLY");
    check("ui: BRUTAL on a track that is not on the FM model: FM ONLY, no state written", ok);
}

static void brutal_mode_changes_the_next_hit_only(void)
{
    uint32_t ok = 1, first, second, i;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_brutal();
    frames(2);
    turn(EN_K1, 1);                                               /* METAL */
    turn(EN_K2, 30);
    frames(2);
    first = fm_hit_k2(2);
    ok &= first == (0x10000u | (uint32_t)BE_METAL << 8 | 30u);
    turn(EN_K1, 3);                                               /* NOISE, while the first voice rings */
    frames(1);
    for (i = 0; i < NDV; i++)
        if (trk[2].v[i].active)
            ok &= trk[2].v[i].k[2] == first;                      /* the ringing voice keeps what it latched */
    second = fm_hit_k2(2);
    ok &= second == (0x10000u | (uint32_t)BE_NOISE << 8 | 30u) && second != first;
    check("ui: a MODE change leaves a ringing voice's latch alone, the next hit takes the new mode", ok);
}

static void tmbr_commit_keeps_newer_brutal(void)
{
    uint32_t ok = 1, commits, i;
    gm_config c;
    fresh();
    fm_track(2);
    song.sel = 2;
    be_act[2].locks = BE_RHY | BE_TIME;
    tap(B_PLAY);                                                  /* playing: the candidate waits for the END */
    ok &= song.playing;
    commits = gm_runtime_commits();
    ok &= gm_ui_config(&c) == GM_OK && be_submit_cfg(2, BE_TMBR, &c) == GM_OK;
    gm_runtime_poll();                                            /* the candidate is made (from MODE OFF, BRUT 0) */
    ok &= be_stage.next.mode == BE_OFF && be_stage.next.brutal == 0 && gm_runtime_commits() == commits;
    ok &= be_recipe_set(2, BE_SET_MODE, BE_CHAOS) == GM_OK && be_recipe_set(2, BE_SET_BRUTAL, 77) == GM_OK;
    for (i = 0; i < 4000u && gm_runtime_commits() == commits; i++)
        ui_frame();
    ok &= gm_runtime_commits() == commits + 1u && (be_act[2].flags & BE_FLAG_TIMBRE) != 0;
    ok &= be_act[2].mode == BE_CHAOS && be_act[2].brutal == 77;
    check("ui: a TMBR commit made before a manual MODE / BRUT change keeps the newer MODE / BRUT", ok);
}

static void model_change_resets_brutal(void)
{
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    fm_track(3);
    ok &= be_recipe_set(2, BE_SET_MODE, BE_METAL) == GM_OK && be_recipe_set(2, BE_SET_BRUTAL, 99) == GM_OK;
    ok &= be_recipe_set(3, BE_SET_MODE, BE_GROWL) == GM_OK && be_recipe_set(3, BE_SET_BRUTAL, 50) == GM_OK;
    ok &= be_act[2].brutal == 99 && be_act[3].brutal == 50;
    fm1_irq_off();
    drum_set_model(&trk[2], DM_K808);
    fm1_irq_on();
    ok &= be_act[2].mode == BE_OFF && be_act[2].brutal == 0 && be_undo[2].mode == BE_OFF && be_undo[2].brutal == 0;
    ok &= be_act[3].mode == BE_GROWL && be_act[3].brutal == 50;   /* (another track keeps its own) */
    drum_set_model(&trk[2], DM_FM);
    ok &= be_act[2].mode == BE_OFF && be_act[2].brutal == 0;      /* (it does not come back with the model) */
    ok &= be_recipe_set(3, BE_SET_BRUTAL, 51) == GM_OK && be_act[3].brutal == 51;
    ok &= preset_load(&trk[3], preset_first_of(DM_K808)) == 0;    /* a committed preset load onto another model */
    ok &= be_act[3].mode == BE_OFF && be_act[3].brutal == 0;
    check("ui: a model change resets that track's MODE / BRUT only, and they do not come back", ok);
}

/* ---- BE05 T13: the MORPH page (POS, CAP A, CAP B, MORPH) and the session-owned live fields ---- */
static void open_morph(void)
{
    uint32_t i;
    for (i = 0; i < 16u && cur_page()->graph != GR_GMORPH; i++)
        tap(B_ARP);
}
static int16_t morph_index(uint32_t k, uint32_t pos)          /* the INDEX the real FM trigger resolves for a plain hit at this POS */
{
    int16_t buf[8];
    uint8_t keep = be_mpos[k];
    const int16_t *p;
    be_mpos[k] = (uint8_t)pos;
    p = be_fm_params(&trk[k], buf);
    be_mpos[k] = keep;
    return p[2];
}

static void morph_page_state_and_capture(void)
{
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_morph();
    frames(2);
    ok &= cur_page()->graph == GR_GMORPH && be_morph_state(2) == BM_EMPTY;
    turn(EN_K4, 1);                                               /* MORPH ON with nothing captured: refused, said, the knob goes back */
    frames(2);
    ok &= be_mon[2] == 0 && gm_v[GU_MON] == 0 && str_eq(ui.msg, "CAP A AND B");
    turn(EN_K1 + 1, -1);                                          /* the left detent of CAP A is nothing */
    frames(2);
    ok &= !(be_ep[2][0].flags & BE_EP_VALID);
    trk[2].p[P_E2] = 20;
    turn(EN_K1 + 1, 1);                                           /* the right detent captures ... */
    frames(2);
    ok &= (be_ep[2][0].flags & BE_EP_VALID) && be_ep[2][0].p[2] == 20 && gm_v[GU_MCAPA] == 0 && str_eq(ui.msg, "CAPTURED A");   /* ... and the knob rests at "--" */
    ok &= be_morph_state(2) == BM_A_ONLY;
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 0 && str_eq(ui.msg, "CAP A AND B");        /* one end is not enough */
    trk[2].p[P_E2] = 100;
    turn(EN_K1 + 2, 1);                                           /* CAP B */
    frames(2);
    ok &= (be_ep[2][1].flags & BE_EP_VALID) && be_ep[2][1].p[2] == 100 && str_eq(ui.msg, "CAPTURED B") && be_morph_state(2) == BM_READY;
    turn(EN_K1, 37);
    frames(2);
    ok &= be_mpos[2] == 37 && gm_v[GU_MPOS] == 37;
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 1 && gm_v[GU_MON] == 1 && be_morph_state(2) == BM_ON;
    ok &= morph_index(2, be_mpos[2]) == 50 && morph_index(2, 0) == 20 && morph_index(2, 100) == 100;   /* the real resolver at POS 37 / 0 / 100 */
    turn(EN_K4, -1);
    frames(2);
    ok &= be_mon[2] == 0 && be_ep[2][0].flags && be_ep[2][1].flags && be_morph_state(2) == BM_READY;   /* OFF keeps the endpoints */
    check("ui: MORPH: CAP A / CAP B act on the right detent and rest at --, ON needs both ends, POS is the next hit's position", ok);
}

static void morph_state_is_per_track(void)
{
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    fm_track(3);
    song.sel = 2;
    open_morph();
    frames(2);
    trk[2].p[P_E2] = 20;
    turn(EN_K1 + 1, 1);
    frames(2);
    trk[2].p[P_E2] = 100;
    turn(EN_K1 + 2, 1);
    frames(2);
    turn(EN_K1, 40);
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 1 && be_mpos[2] == 40 && be_ep[2][0].p[2] == 20 && be_ep[2][1].p[2] == 100;
    song.sel = 3;                                                 /* the page follows the selection: track 3's own state */
    frames(2);
    ok &= gm_v[GU_MPOS] == 0 && gm_v[GU_MON] == 0 && be_morph_state(3) == BM_EMPTY && be_mon[2] == 1;
    ok &= !(be_ep[3][0].flags & BE_EP_VALID) && (be_ep[2][0].flags & BE_EP_VALID);
    song.sel = 2;
    frames(2);
    ok &= gm_v[GU_MPOS] == 40 && gm_v[GU_MON] == 1;
    drum_set_model(&trk[4], DM_K808);
    song.sel = 4;
    frames(2);
    ok &= be_morph_state(4) == BM_NOFM;
    turn(EN_K1 + 1, 1);
    frames(2);
    ok &= !(be_ep[4][0].flags & BE_EP_VALID) && str_eq(ui.msg, "FM ONLY");
    check("ui: MORPH state belongs to the selected track; a track off the FM model says FM ONLY and captures nothing", ok);
}

static void morph_mismatch_is_said(void)
{
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_morph();
    frames(2);
    trk[2].p[P_E3] = 2;
    turn(EN_K1 + 1, 1);
    frames(2);
    trk[2].p[P_E3] = 9;                                           /* another RATIO: an enum is never interpolated */
    turn(EN_K1 + 2, 1);
    frames(2);
    frames(2);
    ok &= be_morph_state(2) == BM_MISMATCH;
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 0 && str_eq(ui.msg, "MODEL MISMATCH");
    trk[2].p[P_E3] = 2;
    turn(EN_K1 + 2, 1);                                           /* captured again with the same RATIO: ready */
    frames(2);
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 1 && be_morph_state(2) == BM_ON;
    trk[2].p[P_E3] = 9;
    turn(EN_K1 + 2, 1);                                           /* a re-capture that no longer matches turns ON off, visibly */
    frames(2);
    ok &= be_mon[2] == 0 && str_eq(ui.msg, "MODEL MISMATCH") && be_morph_state(2) == BM_MISMATCH;
    check("ui: MORPH says MODEL MISMATCH and will not turn ON for ends that do not match; a mismatching re-capture turns ON off", ok);
}

static void morph_manual_edit_turns_on_off(void)
{
    uint32_t ok = 1;
    int16_t tune;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_morph();
    frames(2);
    trk[2].p[P_E2] = 20;
    turn(EN_K1 + 1, 1);
    frames(2);
    trk[2].p[P_E2] = 100;
    turn(EN_K1 + 2, 1);
    frames(2);
    turn(EN_K4, 1);
    frames(2);
    ok &= be_mon[2] == 1 && be_ep[2][0].p[2] == 20 && be_ep[2][1].p[2] == 100;
    tap(B_ARP);                                                   /* the next page is PIXEL FORGE; BRUTAL's TUNE is the base knob a hit would hide */
    open_brutal();
    frames(2);
    trk[2].p[P_E0] = (int16_t)track_desc(&trk[2], P_E0)->max;
    turn(EN_K3, 2);                                               /* a turn at the limit changes nothing: ON stays */
    frames(2);
    ok &= trk[2].p[P_E0] == track_desc(&trk[2], P_E0)->max && be_mon[2] == 1;
    trk[2].p[P_E0] = 0;
    tune = trk[2].p[P_E0];
    turn(EN_K3, 2);                                               /* TUNE of the track itself */
    frames(2);
    ok &= trk[2].p[P_E0] == tune + 2 && be_mon[2] == 0;           /* a manual edit of a morphed knob ends ON ... */
    ok &= (be_ep[2][0].flags & BE_EP_VALID) && (be_ep[2][1].flags & BE_EP_VALID);   /* ... the endpoints stay */
    open_morph();
    frames(2);
    ok &= gm_v[GU_MON] == 0 && be_morph_state(2) == BM_READY;
    trk[2].p[P_E2] = 60;
    turn(EN_K1 + 1, 1);                                           /* A and B are still available after the edit */
    frames(2);
    ok &= be_ep[2][0].p[2] == 60 && str_eq(ui.msg, "CAPTURED A");
    check("ui: a manual edit of a morphed base knob ends ON; the endpoints stay and CAP still works", ok);
}

static int pl_restore_seen;
static void restore_boundary_hit(void)
{
    int16_t b[8];
    pl_restore_seen = be_fm_params(&trk[2], b)[2];
}

static void morph_is_suspended_during_a_preset_audition(void)
{
    int16_t buf[8];
    const int16_t *q;
    uint32_t ok = 1;
    fresh();
    fm_track(2);
    song.sel = 2;
    trk[2].p[P_E2] = 10;
    be_morph_capture(2, 0);
    trk[2].p[P_E2] = 30;
    be_morph_capture(2, 1);
    be_morph_set_pos(2, 50);
    ok &= be_morph_set_on(2, 1) == 0;
    trk[2].p[P_E2] = 77;
    q = be_fm_params(&trk[2], buf);
    ok &= q[2] == 20;                                             /* morph on: the knob is not what a hit plays */
    preset_list_open();
    pl_audition(0u, 0u);
    ok &= ui.pr.pv == 1u;
    trk[2].p[P_E2] = 60;                                          /* what the auditioned preset sets */
    q = be_fm_params(&trk[2], buf);
    check("ui: a preset audition plays the preset's own knobs, not the morph", ok && be_mon[2] == 1 && q[2] == 60);
    pl_restore_seen = -1;
    host_irq_off_hook = restore_boundary_hit;                     /* the audio IRQ firing just before the restore masks it */
    pl_restore();
    host_irq_off_hook = 0;
    q = be_fm_params(&trk[2], buf);
    check("ui: a hit at the restore boundary still sees the audition (its own INDEX 60, no morph on the audition's knobs)", pl_restore_seen == 60);
    check("ui: when the audition ends the morph is back (ON kept, POS 50 resolves INDEX 20; the first hit after the restore morphs)", be_mon[2] == 1 && q[2] == 20 && trk[2].p[P_E2] == 77);
}

static void morph_ends_with_init_sound(void)
{
    uint32_t ok = 1, k;
    fresh();
    fm_track(2);
    song.sel = 2;
    trk[2].p[P_E2] = 10;
    be_morph_capture(2, 0);
    trk[2].p[P_E2] = 30;
    be_morph_capture(2, 1);
    be_morph_set_pos(2, 50);
    ok &= be_morph_set_on(2, 1) == 0;
    for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, "TOOLS")); k++)
        tap(B_SAVE);
    turn(EN_K1 + 1, 1);                                           /* INIT SOUND: one detent arms, */
    frames(2);
    turn(EN_K1 + 1, 1);                                           /* a second acts */
    frames(2);
    check("ui: INIT SOUND replaces the FM base: ON ends, the endpoints stay", ok && str_eq(ui.msg, "SOUND INIT") && be_mon[2] == 0 &&
          (be_ep[2][0].flags & BE_EP_VALID) && (be_ep[2][1].flags & BE_EP_VALID));
}

static void morph_with_a_held_step_makes_no_lock(void)
{
    uint32_t ok = 1, id;
    int16_t v = 0;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_morph();
    frames(2);
    ui.env = 1;                                                   /* STEPS: the white keys are the selected track's steps */
    keys(1u << STEP_KEY[2]);
    frames(1);
    turn(EN_K1, 7);
    turn(EN_K1 + 1, 1);
    turn(EN_K1 + 2, 1);
    turn(EN_K4, 1);
    frames(2);
    keys(0);
    frames(2);
    for (id = P_E0; id <= P_E7; id++)
        ok &= !lock_get(2, 2, id, &v);                            /* no step lock for any FM knob */
    ok &= !lock_get(2, 2, P_LEVEL, &v) && !lock_get(2, 2, P_PAN, &v);
    ok &= be_mpos[2] == 0 && !(be_ep[2][0].flags & BE_EP_VALID) && !(be_ep[2][1].flags & BE_EP_VALID) && be_mon[2] == 0;   /* and nothing acted: a held step is a step edit */
    check("ui: MORPH knobs with a step held neither write a lock nor act (no fall-through to the step)", ok);
}

static void tmbr_commit_keeps_newer_morph_and_undo_swaps_only_its_own(void)
{
    uint32_t ok = 1, commits, i;
    gm_config c;
    fresh();
    fm_track(2);
    song.sel = 2;
    trk[2].p[P_E2] = 20;
    be_morph_capture(2, 0);
    trk[2].p[P_E2] = 100;
    be_morph_capture(2, 1);
    be_morph_set_pos(2, 20);
    ok &= be_morph_set_on(2, 1) == GM_OK;
    be_act[2].locks = BE_RHY | BE_TIME;
    tap(B_PLAY);                                                  /* playing: the candidate waits for the END */
    ok &= song.playing;
    commits = gm_runtime_commits();
    ok &= gm_ui_config(&c) == GM_OK && be_submit_cfg(2, BE_TMBR, &c) == GM_OK;
    gm_runtime_poll();                                            /* the candidate is made with POS 20 */
    ok &= gm_runtime_commits() == commits;
    be_morph_set_pos(2, 80);                                      /* the player moves POS and turns it OFF and ON meanwhile */
    ok &= be_morph_set_on(2, 0) == GM_OK && be_morph_set_on(2, 1) == GM_OK;
    for (i = 0; i < 4000u && gm_runtime_commits() == commits; i++)
        ui_frame();
    ok &= gm_runtime_commits() == commits + 1u && (be_act[2].flags & BE_FLAG_TIMBRE) != 0;   /* the eligible candidate still commits */
    ok &= be_mpos[2] == 80 && be_mon[2] == 1 && be_ep[2][0].p[2] == 20 && be_ep[2][1].p[2] == 100;   /* the newer values remain */
    be_morph_set_pos(2, 90);
    gm_v[GU_UNDO] = 1;
    gm_ui_changed(GU_UNDO);                                       /* undo swaps the mutation's own fields only ... */
    ok &= be_mpos[2] == 90 && be_mon[2] == 1 && be_ep[2][0].p[2] == 20 && be_ep[2][1].p[2] == 100;   /* ... and does not restore an old POS */
    check("ui: a TMBR commit made before a POS / ON change keeps the newer values; undo does not restore an old POS", ok);
}

static uint32_t region_hash(uint32_t y0, uint32_t y1)
{
    uint32_t h = 2166136261u, x, y;
    for (y = y0; y < y1; y++)
        for (x = 0; x < 240u; x++)
            h = (h ^ fb[y * 240u + x]) * 16777619u;
    return h;
}
static void morph_page_draws_its_state(void)
{
    /* the graph window below the knob columns (rows 56..159 of the frame): a changed graph dissolves in over several frames */
    uint32_t ok = 1, empty, ready, on, pos0, pos60, nofm;
    fresh();
    fm_track(2);
    song.sel = 2;
    open_morph();
    frames(40);
    empty = region_hash(56, 160);
    trk[2].p[P_E2] = 20;
    turn(EN_K1 + 1, 1);
    frames(3);
    trk[2].p[P_E2] = 100;
    turn(EN_K1 + 2, 1);
    frames(40);
    ready = region_hash(56, 160);
    ok &= ready != empty;                                         /* EMPTY -> READY changes the words */
    turn(EN_K4, 1);
    frames(40);
    on = region_hash(56, 160);
    ok &= on != ready;                                            /* READY -> ON too (words and the marker's colour) */
    pos0 = on;
    turn(EN_K1, 60);
    frames(40);
    pos60 = region_hash(56, 160);
    ok &= pos60 != pos0;                                          /* POS moves the marker */
    drum_set_model(&trk[3], DM_K808);
    song.sel = 3;
    frames(40);
    nofm = region_hash(56, 160);
    ok &= nofm != empty && nofm != on && nofm != pos60;           /* FM ONLY: its own line and no bar */
    check("ui: the MORPH page draws its state line (EMPTY / READY / ON / FM ONLY) and the A..B marker follows POS", ok);
}

/* BE06 T16: the LIVE page's fourth knob is MOVE, a proxy of the session-wide be_move (be_move_set the one writer) */
static int on_live(void)
{
    return cur_page()->scope == SC_GRIND && cur_page()->id[0] == GU_SINK;
}
static void live_move_knob_is_a_proxy(void)
{
    uint32_t ok = 1, i, e0, r0, e1, r1, id;
    int16_t v = 0;
    fresh();
    for (i = 0; i < 16u && !on_live(); i++)
        tap(B_ARP);
    ok &= on_live() && cur_page()->id[1] == GU_SWELL && cur_page()->id[2] == GU_CUT && cur_page()->id[3] == GU_MOVE;
    ok &= be_move == 100u && gm_v[GU_MOVE] == 100;
    gm_v[GU_SINK] = 30;
    gm_v[GU_SWELL] = 40;
    gm_ui_changed(GU_SINK);
    be_sx_token(&e0, &r0);
    turn(EN_K4, -20);
    frames(2);
    be_sx_token(&e1, &r1);
    ok &= be_move == 80u && gm_v[GU_MOVE] == 80 && e1 == e0 && r1 != r0;              /* the knob wrote be_move, the revision moved */
    ok &= gm_v[GU_SINK] == 30 && gm_v[GU_SWELL] == 40 && gm_sink == 30u && gm_swell == 40u && song.playing == 0;
    check("ui: LIVE's fourth knob MOVE writes the session MOVE (80), SINK/SWELL/CUT stay as they were", ok);

    ok = 1;
    turn(EN_K4, 500);
    frames(2);
    ok &= be_move == 200u && gm_v[GU_MOVE] == 200;
    turn(EN_K4, -500);
    frames(2);
    ok &= be_move == 0u && gm_v[GU_MOVE] == 0;
    be_move_set(140);                                             /* another writer (the editor's import): the knob follows */
    frames(1);
    ok &= gm_v[GU_MOVE] == 140;
    check("ui: MOVE spans 0..200 and the knob shows be_move, not a copy of its own", ok);

    ok = 1;
    ui.env = 1;                                                   /* a held step: a step edit, never MOVE nor a lock */
    keys(1u << STEP_KEY[2]);
    frames(1);
    turn(EN_K4, -30);
    frames(2);
    keys(0);
    frames(2);
    for (id = 0; id < P_COUNT; id++)
        ok &= !lock_get(song.sel, 2, id, &v);
    ok &= be_move == 140u && gm_v[GU_MOVE] == 140 && gm_keep_count(song.sel) == 0;
    check("ui: MOVE with a step held neither acts nor writes a lock or KEEP", ok);

    ok = 1;
    gm_macros_reset();                                            /* TOOLS INIT of the macros: MOVE is not one of them */
    ok &= be_move == 140u && gm_v[GU_SINK] == 0;
    be_sx_token(&e0, &r0);
    be_reset();                                                   /* a new context (project load, cue, INIT ALL) */
    frames(1);
    be_sx_token(&e1, &r1);
    ok &= be_move == 100u && gm_v[GU_MOVE] == 100 && e1 != e0;
    check("ui: the macros' reset keeps MOVE; a new context brings MOVE 100 and a new session token", ok);
}

int main(void)
{
    live_move_knob_is_a_proxy();
    mutation_follows_the_panel_style();
    mutation_after_undone_style();
    undo_restores_counter_and_saves_style();
    undo_of_a_mutation_counter_alone();
    editor_undo_puts_a_cancelled_style_back();
    mutation_clears_a_stale_result();
    a_drop_not_yet_said_does_not_outlive_the_next_mutation();
    commit_message_names_the_commit_not_the_next_stage();
    undo_to_an_unknown_config_keeps_the_panel();
    live_config_beats_an_uncommitted_panel();
    mutation_says_why_it_did_nothing();
    first_mutation_after_a_restart_still_changes_something();
    mutation_works_straight_after_boot();
    navigation();
    locks_are_per_track();
    mut_runs_the_free_layers();
    all_locked_and_unavailable_timbre();
    held_step_never_runs_mut();
    timbre_page_navigation();
    timbre_knobs_edit_the_selected_track();
    timbre_is_unavailable_on_other_models();
    timbre_lock_is_functional();
    timbre_all_locked_or_not_fm_does_nothing();
    selection_refreshes_the_knob_values_at_once();
    brutal_knobs_edit_the_selected_track();
    brutal_tune_with_a_held_step_is_a_lock();
    brutal_is_unavailable_on_other_models();
    brutal_edit_after_a_preset_load_in_one_poll();
    brutal_mode_changes_the_next_hit_only();
    tmbr_commit_keeps_newer_brutal();
    model_change_resets_brutal();
    morph_page_state_and_capture();
    morph_state_is_per_track();
    morph_mismatch_is_said();
    morph_manual_edit_turns_on_off();
    morph_is_suspended_during_a_preset_audition();
    morph_ends_with_init_sound();
    morph_with_a_held_step_makes_no_lock();
    tmbr_commit_keeps_newer_morph_and_undo_swaps_only_its_own();
    morph_page_draws_its_state();
    printf(fails ? "test_be_ui: %d FAILED\n" : "test_be_ui: all passed\n", fails);
    return fails != 0;
}
