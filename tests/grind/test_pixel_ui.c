/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE on the native UI: the snapshot reads what is really committed, the peak sampler is the one place a track's
 * peak is taken, and none of it writes to the music. Built for GRIND_NATIVE 0 and 1. */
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

#if GRIND_NATIVE
static void settle(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        gm_runtime_poll();
}
static void fresh(void)
{
    gm_pattern p;
    ui_host_init();
    song.g[G_BPM] = 120;
    gm_runtime_reset();
    assert(gm_factory_pattern(1, &p) == GM_OK);
    assert(gm_native_publish(&p) == GM_OK);
    gm_runtime_reset();
    pf_ui_reset(1000u);
}
/* a style, by UI index, published through the real request path (stopped: at once) */
static int commit_style(uint32_t ui_idx)
{
    gm_config c;
    uint32_t before = gm_runtime_commits();
    if (gm_ui_style_config(ui_idx, &c) != GM_OK)
        return 0;
    if (gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) != GM_OK)
        return 0;
    settle();
    return gm_runtime_commits() == before + 1u && be_cfg_known;
}

static void snapshot_origin(void)
{
    pf_snapshot s;
    uint32_t ok = 1;
    fresh();
    pf_ui_snapshot(&s, 100u);
    ok &= !s.origin_known && s.algorithm == 0u && s.now_ms == 100u;
    ok &= commit_style(9);                              /* BRUT: UI index 9 is the core id 10 */
    pf_ui_snapshot(&s, 150u);
    ok &= s.origin_known && s.algorithm == 10u && s.commits == 1u && s.bpm == 120u;
    ok &= gm_runtime_undo() == 1;
    pf_ui_snapshot(&s, 200u);
    ok &= !s.origin_known && s.algorithm == 0u;         /* back to the pattern that no style made */
    check("snapshot: the origin is the committed style, and unknown again after UNDO", ok);
}

static void tech_vs_math(void)
{
    pf_snapshot a, b;
    uint32_t ok = 1;
    fresh();
    ok &= commit_style(8);                              /* TECH: algorithm 9, grid 4/4 */
    pf_ui_snapshot(&a, 10u);
    ok &= commit_style(22);                             /* MATH: algorithm 9, grid 7/4 */
    pf_ui_snapshot(&b, 20u);
    ok &= a.algorithm == 9u && b.algorithm == 9u && a.grid_num == 4u && b.grid_num == 7u && b.grid_den == 4u;
    ok &= b.commits == a.commits + 1u && b.native_revision != a.native_revision;
    check("snapshot: TECH and MATH share algorithm 9 and differ by the grid", ok);
}

static void queued_waits_for_the_commit(void)
{
    pf_snapshot s;
    gm_config c;
    uint32_t ok = 1;
    uint8_t want;
    fresh();
    ok &= commit_style(9);                              /* BRUT is live */
    song.playing = 1;
    ok &= gm_ui_style_config(19, &c) == GM_OK;          /* a WHEN style queues for the END of the pattern */
    want = c.algorithm;
    ok &= gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    pf_ui_snapshot(&s, 100u);
    ok &= s.origin_known && s.algorithm == 10u;         /* still BRUT: nothing published */
    gm_runtime_cancel();
    pf_ui_snapshot(&s, 110u);
    ok &= s.algorithm == 10u;
    ok &= gm_ui_style_config(19, &c) == GM_OK && gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    gm_runtime_poll();
    ok &= gm_runtime_commit() == 0;                     /* the boundary: the ISR's publish */
    pf_ui_snapshot(&s, 120u);
    ok &= s.algorithm == want && want != 10u;
    song.playing = 0;
    check("snapshot: a queued style changes it only at the commit; cancel keeps the live one", ok);
}

static void manual_edit_and_context(void)
{
    pf_snapshot a, b;
    uint32_t ok = 1;
    fresh();
    ok &= commit_style(9);
    pf_ui_snapshot(&a, 10u);
    fm1_irq_off();
    gm_touch();                                         /* a manual edit: a new revision, the origin is still said */
    fm1_irq_on();
    pf_ui_snapshot(&b, 20u);
    ok &= b.native_revision != a.native_revision && b.origin_known && b.algorithm == 10u;
    be_context_reset();                                 /* a project load / cue switch: no origin */
    pf_ui_snapshot(&b, 30u);
    ok &= !b.origin_known && b.algorithm == 0u;
    check("snapshot: a manual edit moves the revision; a context switch forgets the origin", ok);
}

static void lengths_and_transport(void)
{
    pf_snapshot s;
    uint32_t ok = 1, k;
    fresh();
    trk[2].p[P_SLEN] = 7;
    trk[3].p[P_SLEN] = 0;                               /* an invalid length is clamped, never 0 */
    trk[4].seq_cnt = 70000u;
    trk[4].seq_idx = 3;
    song.playing = 1;
    song.cpu_q8 = 300u;
    song.sheds = 4u;
    pf_ui_snapshot(&s, 5u);
    for (k = 0; k < PF_ROLES; k++)
        ok &= s.length[k] >= 1u;
    ok &= s.length[2] == 7u && s.step_count[4] == 70000u && s.playing && s.cpu_q8 == 300u && s.sheds == 4u;
    song.playing = 0;
    check("snapshot: lengths clamp, counters and load are copied", ok);
}

static void peaks(void)
{
    pf_snapshot s;
    uint32_t ok = 1;
    fresh();
    trk[1].peak = 20000;
    trk[2].peak = 20000;
    trk[2].p[P_MUTE] = 1;
    trk[3].peak = 20000;
    trk[3].p[P_LEVEL] = 0;
    pf_ui_sample_peaks(0);
    pf_ui_snapshot(&s, 10u);
    ok &= s.peak[1] > 0 && s.peak[2] == 0 && s.peak[3] == 0 && s.peak[0] == 0;
    ok &= trk[1].peak == 20000;                         /* a read that does not consume leaves the audio's value */
    pf_ui_snapshot(&s, 11u);
    ok &= s.peak[1] > 0;                                /* and the snapshot itself never takes anything */
    pf_ui_sample_peaks(1);
    ok &= trk[1].peak == 0;                             /* the visualizer is the one consumer when it owns the page */
    pf_ui_snapshot(&s, 12u);
    ok &= s.peak[1] > 0;                                /* the latched sample stays for this tick's draws */
    pf_ui_sample_peaks(1);
    pf_ui_snapshot(&s, 13u);
    ok &= s.peak[1] == 0;                               /* the next tick without new audio: nothing stale */
    check("peaks: normalised, muted and level 0 are silent, consumed exactly once", ok);
}

static void nothing_written(void)
{
    static uint8_t steps[NTRK][sizeof trk[0].step];
    int16_t p[NTRK][P_COUNT], g[G_COUNT];
    pf_snapshot s;
    uint32_t k, ok = 1, rev, undo;
    fresh();
    ok &= commit_style(9);
    for (k = 0; k < NTRK; k++) {
        memcpy(steps[k], trk[k].step, sizeof trk[k].step);
        memcpy(p[k], trk[k].p, sizeof p[k]);
    }
    memcpy(g, song.g, sizeof g);
    rev = gmrt.ctl.native_revision;
    undo = gmrt.undo_id;
    trk[0].peak = 9000;
    pf_ui_sample_peaks(0);
    pf_ui_snapshot(&s, 77u);
    pf_ui_tick(99u, 0);
    pf_ui_tick(200u, 1);
    for (k = 0; k < NTRK; k++)
        ok &= !memcmp(steps[k], trk[k].step, sizeof trk[k].step) && !memcmp(p[k], trk[k].p, sizeof p[k]);
    ok &= !memcmp(g, song.g, sizeof g) && gmrt.ctl.native_revision == rev && gmrt.undo_id == undo && be_cfg_known;
    check("sampling the snapshot, the peaks and the scene writes nothing musical", ok);
}

static void tick_makes_the_scene(void)
{
    const pf_scene *a, *b;
    uint32_t ok = 1, seed;
    uint8_t phase;
    fresh();
    pf_ui_tick(1000u, 0);
    a = pf_ui_scene();
    ok &= a->form == PF_VOID_RINGS && a->palette == PF_NEUTRAL && a->quality == PF_FULL;   /* unknown origin */
    seed = a->visual_seed;
    ok &= commit_style(9);
    pf_ui_tick(1100u, 0);
    b = pf_ui_scene();
    ok &= b->form == PF_FRACTURE && b->palette == PF_BLOOD && b->visual_seed != seed;   /* BRUT */
    phase = b->phase;
    pf_ui_tick(1100u + 500u, 0);
    ok &= pf_ui_scene()->phase == (uint8_t)((1600u / 250u) & 15u) && phase == (uint8_t)((1100u / 250u) & 15u);   /* STOP: the
                                                         * quiet phase follows the UI time */
    pf_ui_tick(3000u, 1);                               /* blocked: the scene is still made, no optional budget */
    ok &= !pf_budget_take(&pfu.bud, 1u);
    if (!ok)
        printf("dbg form %u pal %u q %u seed %x/%x phase %u\n", b->form, b->palette, b->quality, b->visual_seed, seed, b->phase);
    check("tick: one scene per call from the real style; a modal blocks the budget", ok);
}
#endif

int main(void)
{
#if GRIND_NATIVE
    snapshot_origin();
    tech_vs_math();
    queued_waits_for_the_commit();
    manual_edit_and_context();
    lengths_and_transport();
    peaks();
    nothing_written();
    tick_makes_the_scene();
#else
    check("native off: no PIXEL FORGE page, the stock page list is unchanged (38)", NPAGES == 38u);
#endif
    printf(fails ? "pixel_ui: %d FAILED\n" : "pixel_ui: all passed\n", fails);
    return fails ? 1 : 0;
}
