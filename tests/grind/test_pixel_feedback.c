/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE commit feedback: one revision-bound event per real commit, never for a request that did not publish, an
 * undone, edited or reset pattern. Built for GRIND_NATIVE 0 and 1. */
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
#define SEL 2u
#define CK(x) do { uint32_t c_ = (x) ? 1u : 0u; if (!c_) printf("  line %d\n", __LINE__); ok &= c_; } while (0)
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
static gm_result submit_style(uint32_t ui_idx, gm_boundary at)
{
    gm_config c;
    gm_result r = gm_ui_style_config(ui_idx, &c);
    return r != GM_OK ? r : gm_runtime_submit(&c, at, GM_REQUEST_STYLE);
}
static uint32_t sample(uint32_t now)                  /* one UI frame's look; the events seen so far */
{
    pf_ui_feedback_poll(now);
    return pfn.id;
}

static void pattern_commit(void)
{
    uint32_t ok = 1, id0, k, any = 0;
    fresh();
    id0 = sample(10u);
    ok &= id0 == 0u && !pfn.active;                    /* nothing committed: nothing to show */
    ok &= submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();                                          /* stopped: published at once */
    ok &= gm_runtime_commits() == 1u;
    ok &= sample(20u) == id0 + 1u && pfn.active && pfn.kind == GM_REQUEST_STYLE;
    ok &= (pfn.layers & (BE_RHY | BE_TIME)) != 0u;
    for (k = 0; k < NTRK; k++)
        any |= pfn.mask[k];
    ok &= any != 0u;                                   /* the changed steps of the visible bank */
    ok &= sample(30u) == id0 + 1u && pfn.t0 == 20u;    /* the same commit is not shown twice */
    ok &= sample(5000u) == id0 + 1u;
    check("feedback: one event per real commit, with the layers and the changed steps, never twice", ok);
}

static void queued_and_dropped(void)
{
    uint32_t ok = 1, id0;
    fresh();
    CK(submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK);
    settle();
    id0 = sample(10u);
    song.playing = 1;                                  /* queued for the END of the pattern */
    CK(submit_style(19, GM_BOUNDARY_PATTERN) == GM_OK);
    gm_runtime_poll();
    CK(gmrt.ctl.stage_state == GM_STAGE_READY);
    CK(sample(20000u) == id0 && !pfn.active);        /* nothing before the commit (the first mark has expired) */
    gm_runtime_cancel();                               /* STOP / cancel */
    CK(sample(30000u) == id0);
    CK(submit_style(19, GM_BOUNDARY_PATTERN) == GM_OK);
    gm_runtime_poll();
    fm1_irq_off();
    gm_touch();                                        /* an edit drops the candidate */
    fm1_irq_on();
    CK(gm_runtime_commit() != 0);                    /* the boundary finds nothing valid */
    CK(sample(40000u) == id0 && !pfn.active);
    CK(submit_style(19, GM_BOUNDARY_PATTERN) == GM_OK);   /* a newer request supersedes the older one */
    gm_runtime_poll();
    CK(submit_style(12, GM_BOUNDARY_PATTERN) == GM_OK);
    gm_runtime_poll();
    CK(gm_runtime_commit() == 0);
    CK(sample(50000u) == id0 + 1u && pfn.active);    /* exactly one, for the one that published */
    song.playing = 0;
    check("feedback: a queued, cancelled, edited or superseded request shows nothing; the one that publishes shows once", ok);
}

static void stale_identity(void)
{
    uint32_t ok = 1, id0;
    fresh();
    id0 = sample(10u);
    ok &= submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    fm1_irq_off();
    gm_touch();                                        /* a manual edit before the UI looked: the base is another one */
    fm1_irq_on();
    ok &= sample(20u) == id0 && !pfn.active;
    ok &= submit_style(12, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    ok &= gm_runtime_undo() == 1;                      /* undone before the UI looked */
    ok &= sample(30u) == id0 && !pfn.active;
    ok &= gm_runtime_undo() == 1;                      /* REDO is not a commit either */
    ok &= sample(40u) == id0 && !pfn.active;
    check("feedback: an edit or an undo between the commit and the look cancels the event; undo / redo make none", ok);
}

static void coalescing_and_reset(void)
{
    uint32_t ok = 1, id0;
    fresh();
    id0 = sample(10u);
    CK(submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK);
    settle();
    CK(submit_style(12, GM_BOUNDARY_PATTERN) == GM_OK);
    settle();
    CK(gm_runtime_commits() == 2u);
    sample(20u);
    CK(pfn.id == id0 + 1u && pfn.active);        /* two commits before one look: the latest, once */
    be_context_reset();                                 /* a project load or a cue's pattern: the notice is gone */
    CK(sample(30u) == id0 + 1u && !pfn.active);         /* the same event id, and the mark no longer active */
    pf_ui_feedback_poll(30u);
    CK(sample(40u) == id0 + 1u);
    gm_runtime_reset();                                 /* a whole reset */
    CK(sample(50u) == id0 + 1u && !pfn.active);
    check("feedback: two commits before one look give the latest only; a reset forgets the notice", ok);
}

static void counter_wrap(void)
{
    uint32_t ok = 1, id0;
    fresh();
    gmrt.ctl.commits = 0xFFFFFFFFu;                      /* the commit counter wraps: equality, not order */
    pf_ui_feedback_poll(5u);
    id0 = pfn.id;
    CK(submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK);
    settle();
    CK(gmrt.ctl.commits == 0u);
    CK(sample(20u) == id0 + 1u && pfn.active);
    check("feedback: the commit counter may wrap", ok);
}

static void layers(void)
{
    uint32_t ok = 1, id0, k;
    fresh();
    ok &= submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    id0 = sample(10u);
    ok &= be_submit_cfg(SEL, BE_RHY, &gmrt.ctl.active_config) == GM_OK;
    settle();
    ok &= sample(20u) == id0 + 1u && pfn.active && pfn.kind == GM_REQUEST_BE_LAYER && pfn.track == SEL;
    ok &= pfn.layers == BE_RHY;                          /* only what really changed */
    for (k = 0; k < NTRK; k++)
        ok &= k == SEL || pfn.mask[k] == 0u;             /* a track's layers touch that track */
    be_lock_set(SEL, BE_RHY, 1);                         /* a locked layer: nothing is asked, nothing shows */
    ok &= be_submit_cfg(SEL, BE_RHY, &gmrt.ctl.active_config) == GM_NO_CHANGE;
    ok &= sample(30u) == id0 + 1u;
    ok &= be_submit_cfg(SEL, BE_TMBR, &gmrt.ctl.active_config) == GM_UNSUPPORTED;   /* TMBR alone: refused, no pulse */
    ok &= sample(40u) == id0 + 1u;
    be_lock_set(SEL, BE_RHY, 0);
    ok &= be_submit_cfg(SEL, BE_RHY | BE_TMBR, &gmrt.ctl.active_config) == GM_OK;   /* mixed: TMBR is not carried */
    settle();
    ok &= sample(50u) == id0 + 2u && (pfn.layers & BE_TMBR) == 0u && (pfn.layers & BE_RHY) != 0u;
    ok &= be_cfg_known;                                  /* the style stays the live one */
    check("feedback: a layer commit shows only the layer that changed, only its track; locked or unsupported ones show nothing", ok);
}

static void timbre_commit(void)
{
    uint32_t ok = 1, id0, k;
    uint8_t steps[NTRK][sizeof trk[0].step];
    fresh();
    CK(submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK);
    settle();
    drum_set_model(&trk[SEL], DM_FM);
    song.sel = SEL;
    id0 = sample(10u);
    ok &= be_recipe_set(SEL, BE_SET_AMOUNT, 40) == GM_OK;      /* a knob edit is the player's own change: no commit, no mark */
    CK(sample(15u) == id0);
    for (k = 0; k < NTRK; k++)
        memcpy(steps[k], trk[k].step, sizeof steps[k]);
    CK(be_submit_cfg(SEL, BE_TMBR, &gmrt.ctl.active_config) == GM_OK);
    settle();
    CK(sample(20u) == id0 + 1u && pfn.active && pfn.kind == GM_REQUEST_BE_LAYER && pfn.track == SEL);
    ok &= pfn.layers == BE_TMBR;                         /* no step byte changed: only the timbre layer shows */
    for (k = 0; k < NTRK; k++)
        CK(!memcmp(steps[k], trk[k].step, sizeof steps[k]) && pfn.mask[k] == 0u);
    fm1_ms = 20u;
    CK(pf_fx_on() && pf_fx_timbre() && pf_fx_lock(SEL, 2u) && !pf_fx_lock(SEL, 0u) && !pf_fx_lock(SEL, 1u));
    ok &= !pf_fx_lock(SEL + 1u, 2u);                     /* only the track the commit touched */
    song.sel = SEL + 1u;
    ok &= !pf_fx_timbre();                               /* the TIMBRE page of another track shows nothing */
    song.sel = SEL;
    ok &= gm_runtime_undo() == 1;                        /* the identity is gone: the mark with it */
    CK(!pf_fx_timbre() && !pf_fx_lock(SEL, 2u));
    check("feedback: a TMBR-only commit marks the timbre layer on its track (LOCKS and TIMBRE), not a knob edit, not another track", ok);

    fresh();
    ok = submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    drum_set_model(&trk[SEL], DM_FM);
    id0 = sample(10u);
    CK(be_submit_cfg(SEL, BE_RHY | BE_TMBR, &gmrt.ctl.active_config) == GM_OK);
    settle();
    CK(sample(20u) == id0 + 1u && (pfn.layers & BE_RHY) && (pfn.layers & BE_TMBR));
    check("feedback: a mixed RHY and TMBR commit marks both layers", ok);
}

static void no_fresh_commit(void)
{
    uint32_t ok = 1, id0;
    fresh();
    ok &= submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    ok &= be_submit_cfg(SEL, BE_RHY, &gmrt.ctl.active_config) == GM_OK;
    settle();
    id0 = sample(10u);
    ok &= be_last_was_be == 1u;
    ok &= sample(20u) == id0 && sample(30u) == id0;    /* the old "last was a layer" flag makes no event */
    pfn.active = 0;
    ok &= sample(40u) == id0 && !pfn.active;
    check("feedback: stale commit metadata without a fresh commit makes no event", ok);
}

static void nothing_written(void)
{
    static uint8_t steps[NTRK][sizeof trk[0].step];
    uint32_t ok = 1, k, rev, undo;
    fresh();
    ok &= submit_style(9, GM_BOUNDARY_PATTERN) == GM_OK;
    settle();
    for (k = 0; k < NTRK; k++)
        memcpy(steps[k], trk[k].step, sizeof steps[k]);
    rev = gmrt.ctl.native_revision;
    undo = gmrt.undo_id;
    sample(10u);
    sample(20u);
    for (k = 0; k < NTRK; k++)
        ok &= !memcmp(steps[k], trk[k].step, sizeof steps[k]);
    ok &= gmrt.ctl.native_revision == rev && gmrt.undo_id == undo && gmrt.undo_ok == 1u && be_cfg_known;
    check("feedback: the look writes nothing: steps, revision and undo are as the commit left them", ok);
}
#endif

int main(void)
{
#if GRIND_NATIVE
    pattern_commit();
    queued_and_dropped();
    stale_identity();
    coalescing_and_reset();
    counter_wrap();
    layers();
    timbre_commit();
    no_fresh_commit();
    nothing_written();
#else
    check("native off: no feedback state", NPAGES == 38u);
#endif
    printf(fails ? "pixel_feedback: %d FAILED\n" : "pixel_feedback: all passed\n", fails);
    return fails ? 1 : 0;
}
