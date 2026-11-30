/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE on the native UI: the adapter between the firmware's state and the portable core (pixel.h). Built only
 * with GRIND_NATIVE; included once, after the UI files it reads (view_len, view_idx, meter_px, trk_silent) and the
 * Grind runtime. Everything here runs in the main loop: the snapshot copies a few scalars under the same short IRQ guard
 * the Grind runtime uses and does the rest outside it; no loop over steps, no drawing, no allocation, and not one write
 * to the pattern, the settings or the rhythm engine's random. */
#ifndef GRIND_PIXEL_UI_C
#define GRIND_PIXEL_UI_C

static uint32_t view_len(const track_t *t);
static uint32_t view_idx(const track_t *t);
static int32_t meter_px(int32_t a);

/* the whole PIXEL FORGE state: a motion envelope, the budget (which holds the requested and effective profile, RAM only),
 * the scene of this tick, the peaks latched for it and the session seed */
static struct {
    pf_motion mo;
    pf_budget bud;
    pf_scene scene;
    uint8_t peak[PF_ROLES];
    uint32_t seed;
} pfu;

/* power-on / cold reset: FULL requested, a fresh motion, the session seed from the UI time read once */
static void pf_ui_reset(uint32_t now_ms)
{
    uint32_t i;
    pf_motion_reset(&pfu.mo);
    pf_budget_reset(&pfu.bud, now_ms, song.sheds);
    for (i = 0; i < PF_ROLES; i++)
        pfu.peak[i] = 0;
    pfu.seed = now_ms;
    pfu.scene.visual_seed = 0;
    pfu.scene.form = PF_VOID_RINGS;
    pfu.scene.palette = PF_NEUTRAL;
    pfu.scene.phase = pfu.scene.energy = pfu.scene.density = pfu.scene.chaos = 0;
    pfu.scene.quality = PF_FULL;
    pfu.scene.accent_role = 0xffu;
}

/* the peaks a visible tick shows, latched once (the roles are the tracks 1..8): a muted or silent track has none. consume:
 * the visualizer owns the page and is the only reader, so it takes the audio's value (as TRACKS / PADS do on theirs); any
 * other caller only looks. A later draw in the same tick reads the latch, not the track */
static void pf_ui_sample_peaks(int consume)
{
    uint32_t k;
    for (k = 0; k < PF_ROLES && k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t lvl = (uint32_t)t->p[P_LEVEL] & 127u, mute = !lvl || trk_silent(t);
        int32_t px = mute ? 0 : meter_px(t->peak);
        pfu.peak[k] = (uint8_t)(px * (int32_t)PF_LEVEL_MAX / (int32_t)MX_LW);
        if (consume)
            t->peak = 0;
    }
}

/* what is committed and playing, as the core's input. Never the panel's style knobs: the origin is the live config, and only
 * when be_cfg_known says a style made the pattern (else NEUTRAL) */
static void pf_ui_snapshot(pf_snapshot *out, uint32_t now_ms)
{
    gm_config cfg;
    uint32_t cnt[PF_ROLES], rev, commits, sheds, cpu, k;
    uint8_t known, playing;
    int32_t bpm;

    fm1_irq_off();                                       /* a few scalar copies: the cue's ISR changes them together */
    known = be_cfg_known;
    cfg = gmrt.ctl.active_config;
    rev = gmrt.ctl.native_revision;
    commits = gmrt.ctl.commits;
    playing = song.playing;
    bpm = song.g[G_BPM];
    cpu = song.cpu_q8;
    sheds = song.sheds;
    for (k = 0; k < PF_ROLES; k++) {
        cnt[k] = trk[k].seq_cnt;
    }
    fm1_irq_on();

    out->now_ms = now_ms;
    out->origin_known = known;
    out->origin_seed = known ? cfg.seed : 0u;
    out->mutation = known ? cfg.mutation : 0u;
    out->algorithm = known ? cfg.algorithm : 0u;
    out->grid_num = known ? cfg.grid.num : 0u;
    out->grid_den = known ? cfg.grid.den : 0u;
    out->aggression = known ? cfg.aggression : 0u;
    out->density = known ? cfg.density : 0u;
    out->chaos = known ? cfg.chaos : 0u;
    out->native_revision = rev;
    out->commits = commits;
    out->bpm = (uint16_t)clamp(bpm, 40, 350);
    out->cpu_q8 = (uint16_t)(cpu > 0xffffu ? 0xffffu : cpu);
    out->sheds = sheds;
    out->playing = playing;
    for (k = 0; k < PF_ROLES; k++) {
        uint32_t i = view_idx(&trk[k]);
        out->peak[k] = pfu.peak[k];
        out->step[k] = (uint8_t)(i > 255u ? 255u : i);
        out->length[k] = (uint8_t)view_len(&trk[k]);
        out->step_count[k] = cnt[k];
    }
}

/* once per ordinary UI update: the load and the sheds into the budget, then one scene. blocked: a modal view is up (no
 * optional budget, the scene is still kept current). No LCD work here */
static void pf_ui_tick(uint32_t now_ms, int blocked)
{
    pf_snapshot s;
    pf_ui_snapshot(&s, now_ms);
    pf_budget_tick(&pfu.bud, now_ms, s.cpu_q8, s.sheds, blocked ? 1u : 0u);
    pf_scene_sample(&pfu.mo, &s, pfu.seed, pfu.bud.effective, &pfu.scene);
}
static const pf_scene *pf_ui_scene(void) { return &pfu.scene; }

/* the session's requested profile (MENU > MOTION): RAM only, never stored. The effective one can only be lower */
static uint8_t pf_ui_profile(void) { return pfu.bud.requested; }
static void pf_ui_request(uint8_t profile) { pf_budget_request(&pfu.bud, profile); }
#endif
