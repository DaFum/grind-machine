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

/* ---- the art: 128 x 80 px at (PF_ROI_X, PF_ROI_Y) of the graph strip, 16 x 16 logical cells of 8 x 5 px, drawn as 8 x 5
 * tiles of 16 x 16 px (256 px: the unit of the budget) through the existing LCD windows (rg_*, cv_*): no second frame
 * buffer, no queue. A sweep paints tile 0..39 of one scene, frozen when it starts, and a tile counts as done only after
 * its transfer; a spent budget leaves the sweep where it is. The page's static drawing (graph_pixel) comes first and is
 * never delayed; anything that repainted the strip, a popup, a modal or a quality change restarts the sweep from the
 * current scene (no old tiles are replayed). A still scene sends nothing. */
#define PF_TILES 40u
static struct {
    pf_scene sweep;              /* the scene being painted (the last finished one once the sweep is done) */
    uint32_t sig_seen;           /* the strip's signature as the art last saw it */
    uint32_t shown;              /* the scene identity the finished sweep shows */
    uint8_t tile, sweeping, stale, art;
} pfr;

static uint32_t pf_scene_id(const pf_scene *s)
{
    uint32_t h = s->visual_seed ^ 0x5046u;
    h = pf_visual_hash(h ^ ((uint32_t)s->form | (uint32_t)s->palette << 8 | (uint32_t)s->phase << 16 | (uint32_t)s->quality << 24));
    return pf_visual_hash(h ^ ((uint32_t)s->energy | (uint32_t)s->density << 8 | (uint32_t)s->chaos << 16 |
                               (uint32_t)s->accent_role << 24));
}

/* tile t of scene s: the cells under its 16 x 16 px, in the windows round whatever popup is up */
static void pf_tile(const pf_scene *s, uint32_t t)
{
    uint32_t tx = (t % 8u) * 16u, ty = (t / 8u) * 16u, i, cx, cy;
    int32_t px = (int32_t)(PF_ROI_X + tx), py = (int32_t)(Y_GRAPH + PF_ROI_Y + ty);
    rg_region(px, py, 16, 16);
    rg_whole();
    for (i = 0; i < rg.n; i++) {
        rg_win(i, (uint32_t)py, C_BG);
        cv_oy = 0;
        for (cy = ty / 5u; cy <= (ty + 15u) / 5u && cy < PF_GRID; cy++)
            for (cx = tx / 8u; cx <= (tx + 15u) / 8u && cx < PF_GRID; cx++) {
                uint8_t v = pf_cell(s, (uint8_t)cx, (uint8_t)cy);
                if (v)
                    cv_rect((int32_t)(cx * 8u) - (int32_t)tx, (int32_t)(cy * 5u) - (int32_t)ty, 8, 5,
                            pf_palette_color(s->palette, v, C_BG));
            }
        cv_blit((uint32_t)px, (uint32_t)py);
    }
}

/* OFF: the art goes at once, once (a static repair, not an animation) */
static void pf_art_clear(void)
{
    uint32_t i;
    rg_region(PF_ROI_X, Y_GRAPH + PF_ROI_Y, PF_ROI_W, PF_ROI_H);
    rg_whole();
    for (i = 0; i < rg.n; i++)
        lcd_fill((uint32_t)(PF_ROI_X + rg.win[i].x), (uint32_t)(Y_GRAPH + PF_ROI_Y + rg.win[i].y), (uint32_t)rg.win[i].w,
                 (uint32_t)rg.win[i].h, C_BG);
}

/* optional drawing yields to the user: any encoder detent waiting at the draw (the input of this frame comes first) holds the
 * tiles, and a tick whose tiles took more than PF_DRAW_TICKS (3 ms of the 24 MHz tick) lowers the quality. The clock is the UI
 * loop's own (fm1_ticks); a host fixture injects its own (PF_NOW_TICKS), never a wall clock */
#ifndef PF_NOW_TICKS
#define PF_NOW_TICKS() fm1_ticks()
#endif
#define PF_DRAW_TICKS (3u * 1000u * FM1_TICKS_PER_US)
static int pf_input_pending(void)
{
    uint32_t e;
    for (e = 0; e < 7u; e++)
        if (enc_pending(e))
            return 1;
    return 0;
}

/* once per drawn frame, after the page (ui_draw.c). On any other page only the load and the sheds are kept current for the
 * budget, so a return finds no stale count */
static void pf_ui_frame(void)
{
    const pf_scene *sc;
    uint32_t id, t0;
    int active;
    if (!pf_visualizer_active()) {
        pf_budget_tick(&pfu.bud, fm1_ms, (uint16_t)(song.cpu_q8 > 0xffffu ? 0xffffu : song.cpu_q8), song.sheds, 1u);
        pfr.stale = 1;
        return;
    }
    pf_ui_sample_peaks(1);                              /* the page owns the peaks: one take a frame */
    active = !ui.msg_t && !ui.bpm_t && !(ui.hot_t && settings.zoom) && !pp_on() && !gx_trans;   /* (the page's dissolve repaints the
                                                         * strip each step: the art waits for it) */
    pf_ui_tick(fm1_ms, !active);                        /* a popup or message over the page: no optional drawing */
    if (!active) {
        pfr.stale = 1;                                  /* (its repair repaints the strip: start again afterwards) */
        return;
    }
    if (ui.force || ui.graph_sig != pfr.sig_seen || rg.dmg.w)
        pfr.stale = 1;
    pfr.sig_seen = ui.graph_sig;
    sc = pf_ui_scene();
    if (pfu.bud.effective == PF_OFF) {
        if (pfr.art || pfr.sweeping)
            pf_art_clear();
        pfr.art = pfr.sweeping = 0;
        pfr.stale = 0;
        return;
    }
    id = pf_scene_id(sc);
    if (pfr.stale || (pfr.sweeping && pfr.sweep.quality != sc->quality) || (!pfr.sweeping && id != pfr.shown)) {
        pfr.stale = 0;
        pfr.sweeping = 1;
        pfr.tile = 0;
        pfr.art = 0;
        pfr.sweep = *sc;                                /* frozen for the whole sweep */
    }
    t0 = PF_NOW_TICKS();
    while (pfr.sweeping && pfr.tile < PF_TILES && !pf_input_pending() && pf_budget_take(&pfu.bud, 256u)) {
        pf_tile(&pfr.sweep, pfr.tile);
        pfr.tile++;
        if (PF_NOW_TICKS() - t0 > PF_DRAW_TICKS) {     /* the draw ran over its time: stop for this tick and ask the
                                                         * controller for a smaller budget (the same one the load uses) */
            pf_budget_overrun(&pfu.bud, fm1_ms);
            break;
        }
    }
    if (pfr.sweeping && pfr.tile >= PF_TILES) {
        pfr.sweeping = 0;
        pfr.art = 1;
        pfr.shown = pf_scene_id(&pfr.sweep);
    }
}
#endif
