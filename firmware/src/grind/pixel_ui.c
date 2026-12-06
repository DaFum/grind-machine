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
/* the last commit's visible mark (compact, RAM only; set by pf_ui_feedback_poll) */
static struct {
    uint32_t seen, t0;
    uint16_t mask[PF_ROLES];
    uint32_t rev, uid;           /* the identity the mark was made for (an edit or undo since: the marks go) */
    uint16_t bpm;                /* the tempo of the request that was committed (gm_note.bpm) */
    uint32_t pv_sig;             /* the GENERATE preview the marks belong to (gm_pv.sig, taken at the first draw after the commit) */
    uint8_t id, active, kind, track, layers, have, pv_set;
} pfn;
static struct {
    pf_motion mo;
    pf_budget bud;
    pf_scene scene;
    uint8_t peak[PF_ROLES];
    uint32_t seed;
} pfu;
/* optional drawing yields to the user: any encoder detent waiting at the draw (the input of this frame comes first) holds the
 * tiles, and a tick whose tiles took more than PF_DRAW_TICKS (3 ms of the 24 MHz tick) lowers the quality. The clock is the UI
 * loop's own (fm1_ticks); a host fixture injects its own (PF_NOW_TICKS), never a wall clock */
#ifndef PF_NOW_TICKS
#define PF_NOW_TICKS() fm1_ticks()
#endif
#define PF_DRAW_TICKS (3u * 1000u * FM1_TICKS_PER_US)
static uint32_t pf_note_edges_pending(void)              /* the pad edges the UI has not taken yet (a peek: they stay) */
{
#if defined(SIM_HOST)
    return fm1_in.notes_pressed;
#elif defined(DRUM_HOST)
    return host_note_edges;
#else
    return fm1_in.notes_pressed;
#endif
}
static int pf_input_pending(void)
{
    uint32_t e;
#if defined(SIM_HOST)
    if (fm1_in.pressed || fm1_in.notes_pressed)
#elif defined(DRUM_HOST)
    if (host_btn_edges || host_note_edges)
#else
    if (fm1_in.pressed || fm1_in.released || fm1_in.notes_pressed)
#endif
        return 1;
    for (e = 0; e < 7u; e++)
        if (enc_pending(e))
            return 1;
    return 0;
}
/* every optional window (the row, the strip, a band of marks, a tile) yields to input waiting at the draw and is timed against the same
 * limit: pf_clock() before, pf_draw_done(t0) after; a window that ran over lowers the quality through the same controller */
static uint32_t pf_clock(void) { return PF_NOW_TICKS(); }
static void pf_draw_done(uint32_t t0)
{
    if (PF_NOW_TICKS() - t0 > PF_DRAW_TICKS)
        pf_budget_overrun(&pfu.bud, fm1_ms);
}

/* power-on / cold reset: FULL requested, a fresh motion, the session seed from the UI time read once */
static void pf_ui_reset(uint32_t now_ms)
{
    uint32_t i;
    pf_motion_reset(&pfu.mo);
    pf_budget_reset(&pfu.bud, now_ms, song.sheds);
    for (i = 0; i < PF_ROLES; i++)
        pfu.peak[i] = 0;
    pfu.seed = now_ms;
    memset(&pfn, 0, sizeof pfn);
    pfu.scene.visual_seed = 0;
    pfu.scene.form = PF_VOID_RINGS;
    pfu.scene.palette = PF_VOID;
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
    known = be_cfg_known && !chain.running;              /* (a SONG plays its slots' steps: the local config is not their origin) */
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

/* the last commit's mark, once per UI look (the main loop). A new commit is seen by its counter (equality: it may wrap)
 * and shown only when it is still the live pattern's: the notice, the controller's revision and the undo identity must
 * all agree, else an edit, an undo or a reset came first and there is nothing true to show. The marks come from the real
 * difference between the pattern before the commit (the undo copy) and the live one: the visible bank's changed steps,
 * and the layers that really differ (RHY: on / accent / slide / tie / ratchet / condition; TIME: micro, length, division,
 * swing, source). Several commits between two looks give the latest only. */
#define PF_PULSE_MS 250u
static uint32_t pf_step_diff(const step_t *a, const step_t *b)   /* bit 0 RHY, bit 1 TIME */
{
    uint32_t d = 0;
    uint8_t x = ((const uint8_t *)a)[0] ^ ((const uint8_t *)b)[0];
    if ((x & 0x3Fu) || a->cond != b->cond || a->nt != b->nt)
        d |= BE_RHY;
    if (a->micro != b->micro)
        d |= BE_TIME;
    return d;
}
static void pf_ui_feedback_poll(uint32_t now_ms)
{
    uint32_t c, rev, uid, k, i, lo, hi, layers = 0, any = 0, bank = ui.bank, ok = 1;
    uint16_t mask[PF_ROLES];
    uint8_t ok_undo, kind, track, req;
    uint16_t bpm;
    step_t before[16], after[16];
    uint8_t timing_d[NTRK];
    fm1_irq_off();
    c = gm_note.commits;
    rev = gm_note.valid ? gm_note.native_revision : 0u;
    uid = gm_note.undo_id;
    kind = gm_note.kind;
    track = gm_note.track;
    req = gm_note.layers;
    bpm = gm_note.bpm;
    ok_undo = (uint8_t)(gm_note.valid && gm_note.native_revision == gmrt.ctl.native_revision && gm_note.undo_id == gmrt.undo_id &&
                        gmrt.undo_ok);
    fm1_irq_on();
    if (pfn.active && now_ms - pfn.t0 >= PF_PULSE_MS)
        pfn.active = 0;                                  /* the mark has been shown its time */
    if (!gm_note.valid) {                                /* nothing committed yet, or a reset: the counter starts over */
        pfn.active = 0;
        pfn.have = 0;
        return;
    }
    if (pfn.have && c == pfn.seen)
        return;                                          /* no new commit since the last look */
    pfn.have = 1;
    pfn.seen = c;
    pfn.active = 0;
    if (!ok_undo)
        return;
    lo = 0;
    hi = NTRK;
    if (kind == GM_REQUEST_BE_LAYER && track < NTRK) {   /* a track's layers touch that track */
        lo = track;
        hi = track + 1u;
    }
    for (k = 0; k < PF_ROLES; k++)
        mask[k] = 0;
    for (k = lo; k < hi && k < NTRK; k++) {
        uint32_t c;
        fm1_irq_off();
        timing_d[k] = (uint8_t)(gmrt.undo.len[k] != (uint8_t)trk[k].p[P_SLEN] || gmrt.undo.div[k] != (uint8_t)trk[k].p[P_SDIV] ||
                                gmrt.undo.swing[k] != (uint8_t)trk[k].p[P_SSWING] || gmrt.undo.src[k] != (uint8_t)trk[k].p[P_SRC]);
        fm1_irq_on();
        for (c = 0; c < NSTEP / 16u; c++) {              /* 16 steps at a time: a bank under the guard, the compare outside (two
                                                          * 64 B copies, not a track's 512 B) */
            fm1_irq_off();
            memcpy(before, &gmrt.undo.st[k][c * 16u], sizeof before);
            memcpy(after, &trk[k].step[c * 16u], sizeof after);
            fm1_irq_on();
            for (i = 0; i < 16u; i++) {
                uint32_t d = pf_step_diff(&before[i], &after[i]);
                if (!d)
                    continue;
                layers |= d;
                if (kind != GM_REQUEST_BE_LAYER ? c == bank : 1u)
                    mask[k] |= (uint16_t)(1u << i);        /* (a layer commit: its whole track, folded to one bank's 16 cells) */
                any = 1;
            }
        }
        if (timing_d[k]) {
            layers |= BE_TIME;
            any = 1;
        }
        if (kind == GM_REQUEST_BE_LAYER && (req & BE_TMBR)) {   /* TMBR owns no step byte: its change is the recipe's timbre fields (the undo copy
                                                                 * follows a manual edit, so only this commit shows as a difference) */
            be_recipe ra, rb;
            fm1_irq_off();
            ra = be_undo[k];
            rb = be_act[k];
            fm1_irq_on();
            if (ra.key[2] != rb.key[2] || ra.curve != rb.curve || ra.target != rb.target || ra.amount != rb.amount || ra.flags != rb.flags) {
                layers |= BE_TMBR;
                any = 1;
            }
        }
    }
    fm1_irq_off();                                       /* the identity again: a change meanwhile discards the marks */
    ok = gm_note.valid && gm_note.commits == c && gm_note.native_revision == gmrt.ctl.native_revision &&
         gm_note.undo_id == gmrt.undo_id && gmrt.undo_ok;
    fm1_irq_on();
    if (!ok || !any)
        return;                                          /* nothing really changed, or it is stale: no pulse */
    if (kind == GM_REQUEST_BE_LAYER)
        layers &= req;                                   /* only the layers the request carried and that really differ */
    if (!layers)
        return;
    for (k = 0; k < PF_ROLES; k++)
        pfn.mask[k] = mask[k];
    pfn.rev = rev;                                       /* (the identity this mark was checked against, read in the guard) */
    pfn.uid = uid;
    pfn.kind = kind;
    pfn.track = kind == GM_REQUEST_BE_LAYER ? track : 0xFFu;
    pfn.layers = (uint8_t)layers;
    pfn.t0 = now_ms;
    pfn.id++;
    pfn.bpm = bpm;
    pfn.pv_set = 0;
    pfn.active = 1;
}
/* the mark is shown for PF_PULSE_MS of UI time after it was made */
static int pf_ui_pulse(uint32_t now_ms) { return pfn.active && now_ms - pfn.t0 < PF_PULSE_MS; }

/* the page dissolve (ui_draw.c gx_tick / gx_mask: the one 4 x 4 Bayer reveal) follows the effective profile: FULL all seven
 * levels, REDUCED two, OFF none (the final graph at once). The profile is read when a dissolve starts */
static uint32_t pf_ui_dissolve_steps(void)
{
    return pfu.bud.effective == PF_FULL ? 7u : pfu.bud.effective == PF_REDUCED ? 2u : 0u;
}

/* ---- the optional accents of the existing views (design 7): they colour or add a few pixels inside geometry the view
 * already redraws, take their data from what the view already shows (its meter, its marks), and are drawn only when the
 * effective profile is not OFF. Nothing here is a second consumer of a peak and nothing writes to the music */
static int pf_fx_on(void) { return pfu.bud.effective != PF_OFF; }
static int pf_fx_reduced(void) { return pfu.bud.effective == PF_REDUCED; }
static uint16_t pf_fx_color(uint32_t level)
{
    uint8_t form, pal;
    pf_style_map(be_cfg_known && !chain.running, be_cfg_known && !chain.running ? gmrt.ctl.active_config.algorithm : 0u,
                 gmrt.ctl.active_config.grid.num, gmrt.ctl.active_config.grid.den, &form, &pal);
    if (level > (pfu.bud.effective == PF_REDUCED ? 3u : 5u))
        level = pfu.bud.effective == PF_REDUCED ? 3u : 5u;
    return pf_palette_color(pal, level ? level : 1u, C_BG);
}
/* HOME: a row of 8 cells at the scope band's top right, as many lit as the level meter says (the selected track's, the
 * one HOME already shows), each in a step of the style's palette */
static void pf_fx_home(int32_t meter)
{
    int32_t i, n = meter < 0 ? 0 : meter > 35 ? 35 : meter;
    if (!pf_fx_on())
        return;
    if (pf_fx_reduced()) {                               /* REDUCED: half the cells, one colour */
        n = (n * 4 + 17) / 35;
        for (i = 0; i < n && i < 4; i++)
            cv_rect(164 + i * 8, 2, 7, 3, pf_fx_color(3));
        return;
    }
    n = (n * 8 + 17) / 35;
    for (i = 0; i < n && i < 8; i++)
        cv_rect(164 + i * 8, 2, 7, 3, pf_fx_color(1u + (uint32_t)i * 5u / 8u));
}

/* the last commit's marks are still true: shown within its pulse, and only while the pattern is the one it made (an edit
 * or an undo since drops them) */
static int pf_fx_commit_live(void)
{
    int ok;
    if (!pf_fx_on() || !pfn.active || fm1_ms - pfn.t0 >= PF_PULSE_MS)
        return 0;
    fm1_irq_off();
    ok = gmrt.undo_ok && gmrt.undo_id == pfn.uid && gmrt.ctl.native_revision == pfn.rev;
    fm1_irq_on();
    return ok;
}
/* the GENERATE preview's marks describe the candidate the preview showed right after the commit: a later candidate (a knob moved)
 * drops them whole, instead of keeping the timing of a step the preview no longer shows */
static int pf_fx_pv_is_committed(void)                  /* the knobs still describe the config that was committed */
{
    gm_config c;
    const gm_config *a = &gmrt.ctl.active_config;
    return gm_ui_config(&c) == GM_OK && c.algorithm == a->algorithm && c.aggression == a->aggression && c.density == a->density &&
           c.chaos == a->chaos && c.humanize == a->humanize && c.mutation == a->mutation && c.grid.num == a->grid.num &&
           c.grid.den == a->grid.den &&
           c.bpm == pfn.bpm;   /* (the tempo of the request itself: a layer commit restores the earlier config, its tempo with it) */
}
static void pf_fx_pv_note(void)                          /* every UI frame: the first preview made for the committed pattern */
{
    if (pfn.active && !pfn.pv_set && gm_pv.state == PV_READY && gm_pv.live && gm_pv.rev == pfn.rev && pf_fx_pv_is_committed()) {
        pfn.pv_sig = gm_pv.sig;
        pfn.pv_set = 1;
    }
}
static uint32_t pf_fx_pv_ok(void)
{
    return pfn.active && pfn.pv_set && gm_pv.state == PV_READY && gm_pv.sig == pfn.pv_sig;
}
static uint32_t pf_fx_step_changed(uint32_t track, uint32_t step)
{
    step_t a, b;
    int live;
    if (track >= NTRK || step >= NSTEP || !pf_fx_on() || !pfn.active || fm1_ms - pfn.t0 >= PF_PULSE_MS)
        return 0u;
    if (pfn.kind == GM_REQUEST_BE_LAYER && pfn.track != track)
        return 0;                                        /* a track's layers touch that track only */
    fm1_irq_off();                                       /* the identity and the two steps in one guard: a recorded hit between
                                                          * them cannot be drawn as the commit's change */
    live = gmrt.undo_ok && gmrt.undo_id == pfn.uid && gmrt.ctl.native_revision == pfn.rev;
    a = gmrt.undo.st[track][step];
    b = trk[track].step[step];
    fm1_irq_on();
    return live ? pf_step_diff(&a, &b) : 0u;               /* which layers changed: BE_RHY, BE_TIME */
}

/* a layer's own shape (Q33: RHY, TIME and TMBR are told apart by form, not colour): RHY a solid burst, TIME a dotted line,
 * TMBR a contour. (x, y) the top left, w the width the shape may use; REDUCED draws them thinner */
static void pf_fx_layer_mark(int32_t x, int32_t y, uint32_t layer, int32_t w)
{
    uint16_t c = pf_fx_color(5);
    int32_t i, t = pf_fx_reduced() ? 1 : 2;
    if (layer == 0u)
        cv_rect(x, y, w, t, c);
    else if (layer == 1u)
        for (i = 0; i < w; i += 2)
            cv_rect(x + i, y, 1, 1, c);
    else {
        cv_rect(x, y - 1, w, 1, c);
        cv_rect(x, y + 2, w, 1, c);
    }
}

/* KEEP / LOCKS / LIVE: what changed on the page being looked at, seen frame to frame (RAM, 40 B): the mask of KEEP's 16
 * steps per track, LOCKS' layer bits, SINK and SWELL. A page entered starts from what it shows: no mark for the past. */
static struct {
    uint16_t prev[PF_ROLES], diff[PF_ROLES];
    uint32_t t0;
    uint8_t page, id, on, init;
} pfx;
static void pf_fx_sample(uint32_t now)
{
    const page_t *pg = cur_page();
    uint32_t g = (ui.home || ui.menu) ? 0xFFu : pg->graph, r, i, changed = 0;
    uint16_t cur[PF_ROLES];
    if (g != GR_GKEEP && g != GR_GLOCK && g != GR_GMACRO) {
        pfx.init = 0;
        pfx.on = 0;
        return;
    }
    for (r = 0; r < PF_ROLES; r++) {
        cur[r] = 0;
        if (g == GR_GKEEP)
            for (i = 0; i < 16u; i++)
                cur[r] |= (uint16_t)((gm_keep_get(r, i) ? 1u : 0u) << i);
        else if (g == GR_GLOCK)
            cur[r] = be_act[r].locks;
    }
    if (g == GR_GMACRO) {
        cur[0] = (uint16_t)gm_v[GU_SINK];
        cur[1] = (uint16_t)gm_v[GU_SWELL];
        cur[2] = gm_cut_id;                              /* a CUT that stopped something */
    }
    if (!pfx.init || pfx.page != (uint8_t)g) {
        for (r = 0; r < PF_ROLES; r++) {
            pfx.prev[r] = cur[r];
            pfx.diff[r] = 0;
        }
        pfx.init = 1;
        pfx.page = (uint8_t)g;
        pfx.on = 0;
        return;
    }
    for (r = 0; r < PF_ROLES; r++)
        changed |= (uint32_t)(pfx.prev[r] ^ cur[r]);
    if (changed) {
        for (r = 0; r < PF_ROLES; r++)
            pfx.diff[r] = (uint16_t)(pfx.prev[r] ^ cur[r]);   /* only the latest change is marked */
        pfx.t0 = now;
        pfx.on = 1;
        pfx.id++;
    }
    for (r = 0; r < PF_ROLES; r++)
        pfx.prev[r] = cur[r];
    if (pfx.on && now - pfx.t0 >= PF_PULSE_MS)
        pfx.on = 0;
}
static int pf_fx_keep(uint32_t track, uint32_t step)
{
    return pf_fx_on() && pfx.on && cur_page()->graph == GR_GKEEP && track < PF_ROLES && step < 16u && ((pfx.diff[track] >> step) & 1u);
}
static int pf_fx_lock(uint32_t track, uint32_t layer)
{
    int hit;
    if (!pf_fx_on() || track >= PF_ROLES || layer > 2u)
        return 0;
    hit = pfx.on && cur_page()->graph == GR_GLOCK && ((pfx.diff[track] >> layer) & 1u);
    if (!hit && pf_fx_commit_live() && pfn.kind == GM_REQUEST_BE_LAYER && pfn.track == track)
        hit = (pfn.layers >> layer) & 1u;                /* an accepted mutation: the layers that really changed */
    return hit;
}
/* TIMBRE page: the last commit changed this track's timbre recipe (within its pulse, while it is still the live pattern's) */
static int pf_fx_timbre(void)
{
    return pf_fx_commit_live() && pfn.kind == GM_REQUEST_BE_LAYER && pfn.track == (song.sel % NTRK) && (pfn.layers & BE_TMBR);
}
static int pf_fx_macro(uint32_t which)
{
    return pf_fx_on() && pfx.on && cur_page()->graph == GR_GMACRO && which < 2u && pfx.diff[which] != 0u;
}
static int pf_fx_cut(void)
{
    return pf_fx_on() && pfx.on && cur_page()->graph == GR_GMACRO && pfx.diff[2] != 0u;
}
/* the page signature's share: the accents' look (profile and palette) only. A mark that starts or ends is not in it: it repaints
 * its own band (ui_draw.c pfb_pass), a whole graph only when the page itself changed */
static uint32_t pf_fx_sig(void);
/* the audio has shed, or the load is over the limit, and the controller has not ticked since: no optional pixel against it */
static int pf_overloaded(void) { return song.sheds != pfu.bud.last_sheds || song.cpu_q8 >= PF_CPU_OFF; }
static int pf_mark_take(uint32_t pixels)                 /* the budget for one band of marks: more than a grant goes alone in a window */
{
    if (song.sheds != pfu.bud.last_sheds || song.cpu_q8 >= PF_CPU_OFF)
        return 0;                                        /* the load control has not seen this overload yet (it ticks after the draw): no
                                                          * decoration against it */
    return pf_budget_take_one(&pfu.bud, (uint16_t)(pixels > 0xFFFFu ? 0xFFFFu : pixels));
}
/* the largest piece of a band of marks one take may be: the FULL grant (1,024 px) in both profiles. In REDUCED (grant 256 px) such a piece goes alone
 * in its window (pf_budget_take_one), one per 150 ms: splitting to 256 px would stretch a 250 ms mark over seconds */
static uint32_t pf_band_grant(void) { return PF_FULL_PIXELS; }
/* the dissolve's next whole-graph picture: 1 paid (a window nothing else was taken from), 0 this window is already spent (the next one
 * may do), -1 refused for good: the load control has not seen an overload yet, or no optional budget at all (OFF, a popup) */
static int pf_dissolve_take(uint32_t pixels)
{
    if (song.sheds != pfu.bud.last_sheds || song.cpu_q8 >= PF_CPU_OFF || !pfu.bud.due)
        return -1;
    return pf_budget_take_one(&pfu.bud, (uint16_t)(pixels > 0xFFFFu ? 0xFFFFu : pixels)) ? 1 : 0;
}
/* how the accents look now (profile and palette): a view that caches a mark by position adds it to its key, so a drop to OFF or a
 * new style repaints a mark that has not moved */
static uint32_t pf_fx_look(void)
{
    uint8_t form, pal;
    pf_style_map(be_cfg_known && !chain.running, be_cfg_known && !chain.running ? gmrt.ctl.active_config.algorithm : 0u,
                 gmrt.ctl.active_config.grid.num, gmrt.ctl.active_config.grid.den, &form, &pal);
    return (uint32_t)pfu.bud.effective | (uint32_t)pal << 4;
}
static uint32_t pf_fx_sig(void) { return pf_fx_look() * 0x10000u; }
/* a browsed style's colours (the style browser's preview only; the active palette is not touched) */
static uint16_t pf_fx_color_of(uint32_t style_idx, uint32_t level)
{
    gm_config c;
    uint8_t form, pal;
    if (gm_ui_style_config(style_idx, &c) != GM_OK)
        return C_INK;
    pf_style_map(1u, c.algorithm, c.grid.num, c.grid.den, &form, &pal);
    if (level > (pfu.bud.effective == PF_REDUCED ? 3u : 5u))
        level = pfu.bud.effective == PF_REDUCED ? 3u : 5u;
    return pf_palette_color(pal, level ? level : 1u, C_BG);
}

/* ---- SOUND and FX pages: a small strip in the free band above the graph proper (screen y Y_GRAPH + 14, x 160, 64 x 4 px,
 * one budget unit): the selected track's latched peak as lit cells. SOUND draws it as a wave (cells alternate in height and
 * move with the UI time), the FX pages as a flow (the cells fill from the right and a bright one runs along them); an
 * effect that is not on for the track (TYPE / MIX / MODEL / sends at 0) shows nothing. It owns its own window and its own
 * signature, so a changing level redraws 256 px, never the page. The page's peaks have no other consumer: it takes them */
#define PF_STRIP_X 160
#define PF_STRIP_Y (Y_GRAPH + 14)
static struct {
    uint32_t sig, seen;
    uint32_t src;               /* what the level belongs to: the selected track, or a bus and its senders */
    uint8_t shown, level;       /* level: the smoothed peak 0..100 (a hit decays over a few frames, as the meters do) */
} pfs;
static uint32_t pf_bus_peak_tracks(uint32_t send_param)   /* the tracks that send into a bus (mask); the bus' energy is theirs */
{
    uint32_t k, m = 0;
    for (k = 0; k < NTRK; k++)
        if (trk[k].p[send_param] > 0)
            m |= 1u << k;
    return m;
}
static int pf_strip_kind(void)                           /* 0 none, 1 SOUND (wave), 2 FX (flow) */
{
    const track_t *t = TSEL;
    if (ui.home || ui.menu || ui.layer)
        return 0;
    switch (cur_page()->graph) {
    case GR_MODEL:
    case GR_LAYER:
        return 1;
    case GR_FILTER:
        return t->p[P_FTYPE] ? 2 : 0;
    case GR_INSERT:
        return ins_on(t) ? 2 : 0;                        /* TYPE and MIX: an insert that is off shows no flow */
    case GR_SLCR:
        return t->p[P_SLCR] ? 2 : 0;
    case GR_RESON:
        return t->p[P_RMODEL] ? 2 : 0;
    case GR_FX:
        return (t->p[P_CHOR] || t->p[P_DLY] || t->p[P_REV]) ? 2 : 0;
    case GR_DLY:                                         /* the buses: on while a track sends into them and the bus is open */
        return pf_bus_peak_tracks(P_DLY) && song.g[G_DMIX] ? 2 : 0;
    case GR_REV:
        return pf_bus_peak_tracks(P_REV) ? 2 : 0;
    case GR_CHO:
        return pf_bus_peak_tracks(P_CHOR) && song.g[G_CDEPTH] ? 2 : 0;
    default:
        return 0;
    }
}
static int pf_strip_page(void)                            /* the pages whose peaks this strip takes */
{
    uint32_t g;
    if (ui.home || ui.menu || ui.layer)
        return 0;
    g = cur_page()->graph;
    return g == GR_MODEL || g == GR_LAYER || g == GR_FILTER || g == GR_INSERT || g == GR_SLCR || g == GR_RESON || g == GR_FX ||
           g == GR_DLY || g == GR_REV || g == GR_CHO;
}
static void pf_strip_clear(void)
{
    uint32_t i;
    rg_region(PF_STRIP_X, PF_STRIP_Y, 64, 4);
    rg_whole();
    for (i = 0; i < rg.n; i++)
        lcd_fill((uint32_t)(PF_STRIP_X + rg.win[i].x), (uint32_t)(PF_STRIP_Y + rg.win[i].y), (uint32_t)rg.win[i].w,
                 (uint32_t)rg.win[i].h, C_BG);
    pfs.shown = 0;
}
static void pf_strip_frame(void)
{
    uint32_t kind = pf_strip_kind(), lit, i, phase, sig, w, t0;
    int active = !ui.msg_t && !ui.bpm_t && !(ui.hot_t && settings.zoom) && !pp_on() && !gx_trans && pf_fx_on();
    if (!pf_strip_page()) {
        pfs.level = 0;                                  /* off the page: the smoothing keeps nothing for the way back */
        return;
    }
    pf_ui_sample_peaks(1);                              /* the page's peaks: this strip is their one consumer */
    if (!kind || !active) {
        pfs.level = 0;                                  /* inactive (a modal, OFF, no effect): an old peak must not come back */
        if (pfs.shown && !ui.msg_t && !ui.bpm_t)
            pf_strip_clear();
        if (!active)
            pfs.shown = 0;                              /* (a popup repair repaints the band: nothing is left to clear) */
        return;
    }
    {
        uint32_t g = cur_page()->graph, pk, fall, mask = 0, k, src;
        if (g == GR_DLY || g == GR_REV || g == GR_CHO)   /* a bus: the loudest of the tracks that send into it */
            mask = pf_bus_peak_tracks(g == GR_DLY ? P_DLY : g == GR_REV ? P_REV : P_CHOR);
        if (mask) {
            for (pk = 0, k = 0; k < PF_ROLES; k++)
                if (((mask >> k) & 1u) && pfu.peak[k] > pk)
                    pk = pfu.peak[k];
        } else {
            pk = pfu.peak[song.sel < PF_ROLES ? song.sel : 0u];
        }
        src = mask ? 0x100u | mask : (uint32_t)song.sel;
        if (src != pfs.src) {                            /* another track or bus: the old one's decay is not this one's level */
            pfs.src = src;
            pfs.level = 0;
        }
        fall = pfs.level > 12u ? pfs.level - 12u : 0u;
        pfs.level = (uint8_t)(pk > fall ? pk : fall);    /* up at once, down 12 a frame */
    }
    lit = ((uint32_t)pfs.level * 8u + 50u) / 100u;
    if (pf_fx_reduced() && lit > 4u)
        lit = 4u;                                       /* REDUCED: at most half the cells */
    phase = kind == 1u ? (fm1_ms / 200u) & 1u : lit ? (fm1_ms / 150u) % lit : 0u;
    sig = lit | (uint32_t)kind << 4 | phase << 8 | (uint32_t)pfu.bud.effective << 12 | (uint32_t)song.sel << 16;
    if (!(ui.force || ui.graph_sig != pfs.seen || rg.dmg.w || !pfs.shown || sig != pfs.sig))
        return;
    if (pf_input_pending())
        return;                                         /* an input waits: the strip stays dirty for a later frame */
    if (!pf_budget_take(&pfu.bud, 256u))
        return;                                         /* no budget this tick: it waits, nothing is marked drawn */
    t0 = pf_clock();
    rg_region(PF_STRIP_X, PF_STRIP_Y, 64, 4);
    rg_whole();
    for (w = 0; w < rg.n; w++) {
        rg_win(w, PF_STRIP_Y, C_BG);
        cv_oy = 0;
        for (i = 0; i < lit && i < 8u; i++) {
            uint32_t cell = kind == 1u ? i : 7u - i;       /* the flow fills from the right */
            int32_t h = kind == 1u ? 2 + (int32_t)((i + phase) & 1u) * 2 : (i == phase ? 4 : 2);
            cv_rect((int32_t)cell * 8, 4 - h, 7, h, pf_fx_color(kind == 1u ? 1u + i * 5u / 8u : (i == phase ? 5u : 3u)));
        }
        cv_blit(PF_STRIP_X, PF_STRIP_Y);
    }
    pfs.sig = sig;
    pfs.seen = ui.graph_sig;
    pfs.shown = 1;
    pf_draw_done(t0);
}

/* ---- the PIXEL FORGE page's own text (design 6.1): where the pattern comes from and what the motion is doing. A style
 * is named only when the generator made the live pattern (be_cfg_known): else the pattern is MANUAL */
static const char *pf_page_origin(void)
{
    uint32_t idx;
    if (!be_cfg_known || chain.running)                  /* (a SONG: its slots' own origin is not known here) */
        return "MANUAL";
    idx = gmrt.ctl.active_config.algorithm == 9u && gmrt.ctl.active_config.grid.num == 7u ? GM_ALGORITHM_COUNT
        : (uint32_t)gmrt.ctl.active_config.algorithm - 1u;     /* (TECH and MATH share an algorithm: the grid tells them apart) */
    return idx < GM_UI_STYLES ? N_GSTYLE[idx] : "MANUAL";
}
static void pf_page_status(char *b, uint32_t n)
{
    static const char *const PN[3] = {"OFF", "REDUCED", "FULL"};
    uint32_t req = pfu.bud.requested % 3u, eff = pfu.bud.effective % 3u;
    str_cpy(b, song.playing ? "PLAY " : "STOP ", n);
    str_cpy(b + str_len(b), PN[req], n - str_len(b));
    if (eff != req) {                                    /* the motion is held below the chosen profile */
        str_cpy(b + str_len(b), ">", n - str_len(b));
        str_cpy(b + str_len(b), PN[eff], n - str_len(b));
    }
}
static uint32_t pf_page_sig(void)
{
    uint32_t h = 2166136261u;
    h = (h ^ (uint32_t)(be_cfg_known && !chain.running)) * 16777619u;
    h = (h ^ (uint32_t)gmrt.ctl.active_config.algorithm) * 16777619u;
    h = (h ^ (uint32_t)gmrt.ctl.active_config.grid.num) * 16777619u;
    h = (h ^ (uint32_t)song.playing ^ (uint32_t)pfu.bud.requested << 4 ^ (uint32_t)pfu.bud.effective << 8) * 16777619u;
    return h;
}

/* Eight peak indicators below the art. OFF removes the row. */
static struct {
    uint32_t sig;
    uint8_t lv[PF_ROLES];       /* the smoothed peaks (a hit falls over a few frames, as the meters do) */
    uint8_t shown, took;        /* took: the row drew in the last window it was due (a pending picture goes next) */
} pfq;
static void pf_roles_frame(int active, int sweeping)
{
    uint32_t k, sig = 2166136261u, w, t0;
    if (!active || !pf_fx_on()) {
        memset(pfq.lv, 0, sizeof pfq.lv);                /* the smoothing is dropped with the row: no old peak comes back silently */
        if (pfq.shown) {                                 /* OFF (or a modal): the row goes once */
            rg_region(PF_ROLES_X, PF_ROLES_Y, PF_ROLES_W, 4);
            rg_whole();
            for (w = 0; w < rg.n; w++)
                lcd_fill((uint32_t)(PF_ROLES_X + rg.win[w].x), (uint32_t)(PF_ROLES_Y + rg.win[w].y), (uint32_t)rg.win[w].w,
                         (uint32_t)rg.win[w].h, PF_BG);
            pfq.shown = 0;
            pfq.took = 0;
        }
        return;
    }
    for (k = 0; k < PF_ROLES; k++) {
        uint32_t fall = pfq.lv[k] > 20u ? pfq.lv[k] - 20u : 0u;
        pfq.lv[k] = (uint8_t)(pfu.peak[k] > fall ? pfu.peak[k] : fall);   /* up at once, down 20 a frame */
        sig = (sig ^ (pfu.bud.effective == PF_REDUCED && pfq.lv[k] ? 1u : (pfq.lv[k] + 19u) / 20u)) * 16777619u;
    }
    sig ^= (uint32_t)pfu.scene.palette << 24 | (uint32_t)pfu.bud.effective << 16;
    if (!(ui.force || rg_meets(PF_ROLES_X, PF_ROLES_Y, PF_ROLES_W, 4) || !pfq.shown || sig != pfq.sig))
        return;
    if (sweeping && pfu.bud.effective == PF_REDUCED && pfq.took)
        return;                                          /* REDUCED has one tile of grant a window: the row and a pending picture
                                                          * take turns (the turn passes when a tile was really sent), so a row that
                                                          * changes every window cannot stop the sweep */
    if (pf_input_pending())
        return;                                          /* an input waits: the row stays dirty for a later frame */
    if (!pf_budget_take(&pfu.bud, PF_ROLES_W * 4u))
        return;
    pfq.took = 1;
    t0 = pf_clock();
    rg_region(PF_ROLES_X, PF_ROLES_Y, PF_ROLES_W, 4);
    rg_whole();
    for (w = 0; w < rg.n; w++) {
        rg_win(w, PF_ROLES_Y, PF_BG);
        cv_oy = 0;
        for (k = 0; k < PF_ROLES; k++) {
            uint32_t lv = pfq.lv[k] ? (pfu.bud.effective == PF_REDUCED ? 3u : (pfq.lv[k] + 19u) / 20u) : 0u;
            if (lv)
                cv_rect((int32_t)k * PF_ROLE_W, 0, PF_ROLE_W - 1, 4, pf_palette_color(pfu.scene.palette, (uint8_t)lv, PF_BG));
            else
                cv_rect((int32_t)k * PF_ROLE_W + 2, 2, 3, 1, 0x3189u);
        }
        cv_blit(PF_ROLES_X, PF_ROLES_Y);
    }
    pfq.sig = sig;
    pfq.shown = 1;
    pf_draw_done(t0);                                    /* (its time counts as the tiles' does) */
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

/* A tile holds two adjacent cells. Cache palette indices, two per byte, so animation sends only changed cells.
 * The scene is frozen during a sweep. A retarget starts from the actual mix of completed cells on the LCD. */
#define PF_TILE_COLS (PF_GRID / 2u)
#define PF_TILES (PF_TILE_COLS * PF_GRID)
static struct {
    pf_scene sweep;              /* the scene being painted (the last finished one once the sweep is done) */
    uint32_t shown;              /* the scene identity the finished sweep shows */
    uint8_t cells[PF_TILES];      /* packed palette indices, 0xf marks damage */
    uint8_t tile, sweeping, stale, art, reveal;
} pfr;

static uint32_t pf_scene_id(const pf_scene *s)
{
    uint32_t h = s->visual_seed ^ 0x5046u;
    h = pf_visual_hash(h ^ ((uint32_t)s->form | (uint32_t)s->palette << 8 | (uint32_t)s->phase << 16 | (uint32_t)s->quality << 24));
    return pf_visual_hash(h ^ ((uint32_t)s->energy | (uint32_t)s->density << 8 | (uint32_t)s->chaos << 16 |
                               (uint32_t)s->accent_role << 24));
}

/* Account for the exact LCD window, and update the shadow only after sending it. */
static int pf_tile(const pf_scene *s, uint32_t t)
{
    uint32_t x = t % PF_TILE_COLS * 2u, y = t / PF_TILE_COLS;
    uint32_t px = PF_ROI_X + x * PF_CELL_W, py = PF_ROI_Y + y * PF_CELL_H;
    uint8_t a = pf_cell(s, (uint8_t)x, (uint8_t)y), b = pf_cell(s, (uint8_t)(x + 1u), (uint8_t)y);
    uint8_t next = (uint8_t)(a | b << 4), diff = (uint8_t)(next ^ pfr.cells[t]);
    uint32_t w = (diff & 0x0fu) && (diff & 0xf0u) ? 2u * PF_CELL_W : PF_CELL_W;
    if (!diff)
        return 1;
    if (!pf_budget_take(&pfu.bud, (uint16_t)(w * PF_CELL_H)))
        return 0;
    if (w == PF_CELL_W) {
        if (!(diff & 0x0fu)) {
            px += PF_CELL_W;
            a = b;
        }
        lcd_fill(px, py, w, PF_CELL_H, pf_palette_color(s->palette, a, PF_BG));
    } else {
        cv_begin(w, PF_CELL_H, pf_palette_color(s->palette, a, PF_BG));
        cv_oy = 0;
        cv_rect(PF_CELL_W, 0, PF_CELL_W, PF_CELL_H, pf_palette_color(s->palette, b, PF_BG));
        cv_blit(px, py);
    }
    pfr.cells[t] = next;
    pfq.took = 0;
    return 1;
}

/* OFF: the art goes at once, once (a static repair, not an animation) */
static void pf_art_clear(void)
{
    uint32_t i;
    rg_region(PF_ROI_X, PF_ROI_Y, PF_ROI_W, PF_ROI_H);
    rg_whole();
    for (i = 0; i < rg.n; i++)
        lcd_fill((uint32_t)(PF_ROI_X + rg.win[i].x), (uint32_t)(PF_ROI_Y + rg.win[i].y), (uint32_t)rg.win[i].w,
                 (uint32_t)rg.win[i].h, PF_BG);
    memset(pfr.cells, 0, sizeof pfr.cells);
}


/* once per drawn frame, after the page (ui_draw.c). On any other page only the load and the sheds are kept current for the
 * budget, so a return finds no stale count */
static void pf_ui_frame(void)
{
    const pf_scene *sc;
    uint32_t id, t0, i;
    int active;
    pf_ui_feedback_poll(fm1_ms);                        /* the last commit's mark, on any page */
    pf_fx_pv_note();
    pf_fx_sample(fm1_ms);                               /* KEEP / LOCKS / LIVE: what just changed on the page */
    if ((ui.msg_t || ui.bpm_t) && !pf_visualizer_active()) {   /* a message holds the graph still: the marks start when it is gone */
        if (pfn.active)
            pfn.t0 = fm1_ms;
        if (pfx.on)
            pfx.t0 = fm1_ms;
    }
    if (!pf_visualizer_active()) {
        pf_budget_tick(&pfu.bud, fm1_ms, (uint16_t)(song.cpu_q8 > 0xffffu ? 0xffffu : song.cpu_q8), song.sheds,
                       (pf_strip_page() || (!ui.home && pfb_count(cur_page()->graph)) || gx_trans) && !ui.msg_t && !ui.bpm_t ? 0u : 1u);   /* (a strip page,
                                                         * a page with timed marks and a running dissolve have optional budget unless a popup is up) */
        pfr.stale = 1;
        pf_strip_frame();                               /* SOUND / FX pages: the peak strip above the graph (its own budget unit) */
        return;
    }
    pf_ui_sample_peaks(1);                              /* the page owns the peaks: one take a frame */
    pfs.level = 0;                                      /* (the strip pages' smoothing ends here too: it is not frozen for the way back) */
    active = !ui.msg_t && !ui.bpm_t && !(ui.hot_t && settings.zoom) && !pp_on();
    pf_ui_tick(fm1_ms, !active);                        /* a popup or message over the page: no optional drawing */
    if (ui.force) {                                     /* the dark ground was painted by draw_pixel */
        memset(pfr.cells, 0, sizeof pfr.cells);
        pfr.art = pfr.sweeping = 0;
        pfr.stale = 1;
        memset(&pfq, 0, sizeof pfq);
    } else if (rg.dmg.w) {
        for (i = 0; i < PF_TILES; i++) {
            int32_t x = PF_ROI_X + (int32_t)(i % PF_TILE_COLS) * 2 * PF_CELL_W;
            int32_t y = PF_ROI_Y + (int32_t)(i / PF_TILE_COLS) * PF_CELL_H;
            if (rg_meets(x, y, 2 * PF_CELL_W, PF_CELL_H))
                pfr.cells[i] = 0xffu;
        }
    }
    sc = pf_ui_scene();
    if (pfu.bud.effective == PF_OFF) {
        if (pfr.art || pfr.sweeping)
            pf_art_clear();
        pf_roles_frame(0, 0);                           /* (and the tracks' row, once: it is drawn apart from the page) */
        pfr.art = pfr.sweeping = 0;
        pfr.stale = 0;
        return;
    }
    if (!active || rg.dmg.w)
        pfr.stale = 1;
    if (!active) {
        memset(pfq.lv, 0, sizeof pfq.lv);               /* the row's smoothing ends with its being seen (the peaks were taken above): no old level
                                                         * comes back after a popup. Nothing is drawn or cleared here */
        return;
    }
    id = pf_scene_id(sc);
    if (pf_input_pending())
        return;
    /* a new palette: no clear of the whole 160 x 128 px field (20,480 px outside the budget); the sweep that follows repaints every
     * tile, in order and within the grant, so no pixel of the old palette stays once it has finished. It also restarts a sweep
     * that was running with the old one */
    if (pfr.stale || pfr.sweep.quality != sc->quality || pfr.sweep.visual_seed != sc->visual_seed ||
        ((pfr.art || pfr.sweeping) && pfr.sweep.palette != sc->palette) || (!pfr.sweeping && id != pfr.shown)) {
        if ((pfr.art || pfr.sweeping) && pfr.sweep.palette != sc->palette)
            memset(pfr.cells, 0xff, sizeof pfr.cells);  /* the cache holds levels: the same level is another colour now, so every tile is sent
                                                         * again (budgeted, by the sweep), also when a sweep was running */
        pfr.stale = 0;
        pfr.sweeping = 1;
        pfr.tile = 0;
        pfr.reveal = !pfr.art;
        pfr.sweep = *sc;                                /* frozen for the whole sweep */
    }
    t0 = PF_NOW_TICKS();
    pf_roles_frame(1, pfr.sweeping);                           /* the tracks' row beside the picture (its own budget unit) */
    while (pfr.sweeping && pfr.tile < PF_TILES && pfu.bud.due && !pf_input_pending()) {
        uint32_t tile = pfr.tile;
        if (pfr.reveal) {                               /* Bayer order across 4 x 4 groups, one transfer per changed tile */
            uint32_t groups = PF_TILES / 16u, across = PF_TILE_COLS / 4u;
            uint32_t b = GX_BAYER[tile / groups], group = tile % groups;
            tile = (group / across * 4u + b / 4u) * PF_TILE_COLS + group % across * 4u + b % 4u;
        }
        if (!pf_tile(&pfr.sweep, tile))
            break;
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
