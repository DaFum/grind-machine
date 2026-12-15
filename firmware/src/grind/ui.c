/* SPDX-License-Identifier: GPL-3.0-only */
/* The GRIND pages (GRIDS family: press ARP again to step on from GRIDS): the style and the four controls of the portable
 * rhythm engine as ordinary knob pages. A turned knob builds a config from the style's factory values and the knobs, and
 * hands it to the runtime, which generates in the main loop and publishes at the native cue boundary (WHEN: STEP the
 * next step, END the end of the longest pattern). GRIND_NATIVE only; included once, after runtime.c and before pages.c.
 * The values are screen state: never stored in a project, never an editor parameter. */
#ifndef GRIND_UI_C
#define GRIND_UI_C

static void ui_say(const char *a, const char *b);      /* ui.c */
static void ui_message(const char *s);
static void settings_save(void);                       /* project.c: the device settings, written once stopped */

static const char *const N_GSTYLE[] = {                /* the 22 core styles (gm_style_name) plus MATH (UI only), four letters: a knob column's width */
    "TRAD", "HAMR", "BOMB", "GRAV", "BLST", "DBET", "SKNK", "2XBS", "TECH", "BRUT", "FSLO",
    "ABRP", "STOP", "BRKD", "2STP", "HALF", "CHAO", "INDU", "POLY", "SLDG", "FUNR", "STNR", "MATH"};
/* The STYLE list: the 22 styles, then MATH = Technical (9) on a 7/4 grid (3+2+2 quarters, 28 sixteenths). The extra
 * entry is a UI choice over the same core, so the core's ids, the saved bytes and the golden patterns stay as they were. */
#define GM_UI_STYLES (GM_ALGORITHM_COUNT + 1u)
typedef char gm_style_names_complete[sizeof N_GSTYLE / sizeof N_GSTYLE[0] == GM_UI_STYLES ? 1 : -1];
static gm_result gm_ui_style_config(uint32_t idx, gm_config *c)
{
    gm_result r;
    if (idx >= GM_UI_STYLES)
        return GM_INVALID;
    if (idx < GM_ALGORITHM_COUNT)
        return gm_factory_config((uint8_t)(idx + 1u), c);
    r = gm_factory_config(9, c);
    if (r == GM_OK)
        c->grid = (gm_grid){7, 4, 16, 1};
    return r;
}
static const char *gm_ui_style_name(uint32_t idx)
{
    return idx < GM_ALGORITHM_COUNT ? gm_style_name((uint8_t)(idx + 1u)) : idx == GM_ALGORITHM_COUNT ? "Mathcore 7/4" : "";
}
static const char *const N_GWHEN[] = {"STEP", "END"};
static const char *const N_GKIT[] = {"--", "ROLE"};
static const char *const N_GUNDO[] = {"--", "UNDO"};
static const char *const N_GFREE[] = {"--", "ALL"};
static const char *const N_GOK[] = {"--", "OK"};
static const char *const N_GCUT[] = {"--", "CUT"};
static const char *const N_GLOCK[] = {"FREE", "LOCK"};   /* BRUTAL EVOLUTION: a layer of the selected track, free or locked */
static const char *const N_GMUTA[] = {"--", "MUT"};
static const char *const N_TCURV[] = {"UP", "DOWN", "ALT", "CHAOS", "MOTIF", "PULSE"};   /* TIMBRE: the six contours (be.h order) */
static const char *const N_TTARG[] = {"INDEX", "MDEC", "FBK"};                             /* the FM knob the contour moves */
static const char *const N_MCAP[] = {"--", "CAP"};                                          /* MORPH: a GO knob, the right detent acts */
static const char *const N_MON[] = {"OFF", "ON"};
static const char *const N_BMODE[] = {"OFF", "METAL", "GROWL", "CHAOS", "NOISE"};          /* BRUTAL: the FM voice's mode (be.h order) */

enum { GU_STYLE, GU_AGGR, GU_DENS, GU_CHAOS, GU_HUMAN, GU_MUT, GU_WHEN, GU_KIT, GU_KEEP, GU_UNDO, GU_FREE, GU_BROWSE, GU_PVBANK, GU_OK, GU_VARY, GU_SINK, GU_SWELL, GU_CUT, GU_LRHY, GU_LTIME, GU_LTMBR, GU_LMUT, GU_TCURV, GU_TAMT, GU_TSPAN, GU_TTARG, GU_BMODE, GU_BBRUT, GU_BTUNE, GU_BDEC, GU_MPOS, GU_MCAPA, GU_MCAPB, GU_MON, GU_MOVE, GU_N };
static const param_desc_t GP_GRIND[GU_N] = {
    [GU_STYLE] = PE("STYLE", N_GSTYLE, 0),
    [GU_AGGR] = PD("AGGR", F_PCT, 0, 100, 75),
    [GU_DENS] = PD("DENS", F_PCT, 0, 100, 65),
    [GU_CHAOS] = PD("CHAOS", F_PCT, 0, 100, 20),
    [GU_HUMAN] = PD("HUMAN", F_PCT, 0, 100, 25),
    [GU_MUT] = PD("MUT", F_INT, 0, 99, 0),
    [GU_WHEN] = PE("WHEN", N_GWHEN, 1),
    [GU_KEEP] = PD("KEEP", F_INT, 0, NSTEP, 0),       /* how many steps of the selected track the generator leaves alone: up keeps
                                                       * the whole track, down frees it (one step: hold its key in STEPS) */
    [GU_UNDO] = PE("UNDO", N_GUNDO, 0),               /* an action, and its own undo: the last GRIND change back, again: forward */
    [GU_FREE] = PE("FREE", N_GFREE, 0),               /* an action: no step of any track kept */
    [GU_KIT] = PE("KIT", N_GKIT, 0),                  /* an action: ROLE sets the eight sounds (twice to act) */
    [GU_BROWSE] = PE("STYLE", N_GSTYLE, 0),           /* the style browser: the style looked at, nothing live changes */
    [GU_PVBANK] = PD("BANK", F_INT, 1, 4, 1),         /* which 16 steps of a longer pattern the preview shows */
    [GU_VARY] = PD("VARY", F_INT, 0, 100, 0),         /* natural hit variation: a velocity swing per hit (seq.c), no pattern change */
    [GU_SINK] = PD("SINK", F_INT, 0, 100, 0),         /* B3: the master sinks toward a lowpass; back to 0 it is the normal sound */
    [GU_SWELL] = PD("SWELL", F_INT, 0, 100, 0),       /* B3: more of the mix into the delay and reverb; back to 0, as before */
    [GU_CUT] = PE("CUT", N_GCUT, 0),                  /* B3: a performance stop: the transport, a pending change and the voices */
    [GU_OK] = PE("APPLY", N_GOK, 0),                  /* an action: the browsed style becomes the committed one */
    [GU_LRHY] = PE("RHY", N_GLOCK, 0),                /* LOCKS: the selected track's rhythm (hits, accents, ratchets, notes) is protected from MUT */
    [GU_LTIME] = PE("TIME", N_GLOCK, 0),              /* its micro-timing */
    [GU_LTMBR] = PE("TMBR", N_GLOCK, 0),              /* its timbre contour (protected from MUT; the TIMBRE page's own knobs are never locked) */
    [GU_LMUT] = PE("MUT", N_GMUTA, 0),                /* an action (right detent): mutate the free layers of the selected track only */
    [GU_TCURV] = PE("CURV", N_TCURV, 0),              /* TIMBRE: the selected track's contour over its steps (FM only) */
    [GU_TAMT] = PD("AMT", F_PCT, 0, 100, 0),          /* how far it moves the knob; 0: no contour */
    [GU_TSPAN] = PD("SPAN", F_INT, 1, 64, 16),        /* steps one pass of the contour takes */
    [GU_TTARG] = PE("TARG", N_TTARG, 0),              /* INDEX, MDEC or FBK of the generic FM model */
    [GU_BMODE] = PE("MODE", N_BMODE, 0),              /* BRUTAL: the selected FM track's mode, latched by its next hit (FM only) */
    [GU_BBRUT] = PD("BRUT", F_INT, 0, 127, 0),        /* its intensity; 0: the legacy voice */
    [GU_BTUNE] = PD("TUNE", F_INT, 0, 127, 0),        /* (a placeholder: pages.c page_desc edits the track's own P_E0 TUNE) */
    [GU_BDEC] = PD("DEC", F_INT, 0, 127, 0),          /* (and its P_E1 DECAY: one storage, the EDIT page's routing) */
    [GU_MPOS] = PD("POS", F_PCT, 0, 100, 0),          /* MORPH: where between the captured A and B the next hit sounds */
    [GU_MCAPA] = PE("CAP A", N_MCAP, 0),              /* the selected FM track's sound now becomes endpoint A (right detent) */
    [GU_MCAPB] = PE("CAP B", N_MCAP, 0),              /* ... endpoint B */
    [GU_MON] = PE("MORPH", N_MON, 0),                 /* the hits play the morph (needs two compatible endpoints) */
    [GU_MOVE] = PD("MOVE", F_INT, 0, 200, 100),       /* BE06 LIVE: the session-wide MOVE in % (100 neutral); a view of be_move, written by be_move_set */
};
static int16_t gm_v[GU_N] = {0, 75, 65, 20, 25, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100};   /* = the descriptors' defaults: the factory voicing of style 1 */

/* KIT: the eight tracks' sounds for the eight roles the generator writes (gm_role order: K S H R C X TH TL), from the
 * models the default kit already has. The cymbals share one model and the toms another, told apart by TUNE and
 * DECAY (semitones, 0..127): these offsets are starting points, not tuned by ear. It replaces the tracks' models and
 * sound knobs, so it asks twice and works only while stopped; levels, pans, FX sends and the patterns stay. */
static const struct { uint8_t model, note; int8_t tune, decay; } GM_ROLE_KIT[GM_TRACKS] = {
    {DM_KTRX, 36, 0, -1},   /* kick */
    {DM_SDTRX, 38, 0, -1},  /* snare */
    {DM_CHTRX, 42, 0, -1},  /* hi-hat */
    {DM_CYTRX, 51, -5, 55}, /* ride */
    {DM_CYTRX, 49, 0, 70},  /* crash */
    {DM_CYTRX, 52, 5, 45},  /* china */
    {DM_XTTRX, 50, 5, -1},  /* tom, high */
    {DM_XTTRX, 45, -5, -1}, /* tom, low */
};
static uint8_t gm_kit_arm;                             /* frames left to confirm ROLE (counted down in gm_ui_frame) */

static void gm_kit_roles(void)
{
    uint32_t k;
    fm1_irq_off();                                     /* the audio ISR must not see half a kit */
    for (k = 0; k < GM_TRACKS; k++) {
        track_t *t = &trk[k];
        const dmodel_t *m = &DMODELS[GM_ROLE_KIT[k].model];
        be_sx_fp_decl(be_fp, k);                       /* BE05: the session revision (a track already in its role keeps its token) */
        drum_set_model(t, GM_ROLE_KIT[k].model);
        t->p[P_NOTE] = GM_ROLE_KIT[k].note;
        t->p[P_E0] = (int16_t)clamp(m->edit[0].def + GM_ROLE_KIT[k].tune, m->edit[0].min, m->edit[0].max);
        if (GM_ROLE_KIT[k].decay >= 0)
            t->p[P_E1] = (int16_t)clamp(GM_ROLE_KIT[k].decay, m->edit[1].min, m->edit[1].max);
        t->pre_ed = 1;                                 /* (a SOUND knob moved since the preset: presets.c) */
        be_sx_fp_chk_isr(be_fp, k);
    }
    fm1_irq_on();
}

/* Saved with the device settings (project.c persist_t.palette, bits 18..23: free until now), not in a project, so no
 * stored format grows or changes: STYLE (5 bits) and WHEN (1 bit, stored inverted: a record from a firmware without the
 * engine has these bits clear and so reads STYLE 1, WHEN END, the defaults). AGGR DENS CHAOS HUMAN are the style's
 * factory values at power-on (MUT 0): the style is what is remembered, not the last knob positions. */
#define GM_SET_SHIFT 18u
static uint32_t gm_settings_pack(void)
{
    return ((uint32_t)gm_v[GU_STYLE] & 31u) | (uint32_t)(gm_v[GU_WHEN] ? 0u : 1u) << 5;
}
static void gm_settings_unpack(uint32_t v)
{
    gm_config f;
    uint32_t style = v & 31u;
    if (style >= GM_UI_STYLES)                         /* (a damaged record: the default style) */
        style = 0;
    gm_v[GU_STYLE] = (int16_t)style;
    gm_v[GU_WHEN] = (v >> 5) & 1u ? 0 : 1;
    if (gm_ui_style_config(style, &f) == GM_OK) {
        gm_v[GU_AGGR] = f.aggression;
        gm_v[GU_DENS] = f.density;
        gm_v[GU_CHAOS] = f.chaos;
        gm_v[GU_HUMAN] = f.humanize;
    }
    gm_v[GU_MUT] = 0;
}
static gm_result gm_last_result;                     /* retained for the USB editor after the panel reports it */
static uint8_t gm_save_t;                              /* frames until a changed style / WHEN is written (a turn through
                                                        * the list writes once, not at every detent) */

/* UNDO / REDO swap the generator config with the pattern: afterwards the panel shows the style and controls of the pattern
 * that is live again (so MUT and the next turn start from what the player hears), but only when that config is known: a
 * boot or load default is no pattern's config. Read after the swap, it needs no "before": a style turn that never played
 * is put back as well. 1: the panel's style changed. */
static int gm_ui_follow_config(void)
{
    const gm_config *now = &gmrt.ctl.active_config;
    gm_config f;
    uint32_t i;
    if (!be_cfg_known)
        return 0;
    for (i = 0; i < GM_UI_STYLES; i++)
        if (gm_ui_style_config(i, &f) == GM_OK && f.algorithm == now->algorithm && f.seed == now->seed &&
            f.grid.num == now->grid.num && f.grid.den == now->grid.den && f.grid.division == now->grid.division) {
            int changed = gm_v[GU_STYLE] != (int16_t)i;
            gm_v[GU_STYLE] = (int16_t)i;
            gm_v[GU_AGGR] = now->aggression;
            gm_v[GU_DENS] = now->density;
            gm_v[GU_CHAOS] = now->chaos;
            gm_v[GU_HUMAN] = now->humanize;
            gm_v[GU_MUT] = (int16_t)now->mutation;      /* (the counter belongs to the config, as the knobs do) */
            return changed;
        }
    return 0;
}
/* The panel's and the USB editor's UNDO: the swap, the panel following it, the changed style remembered. */
static int gm_ui_undo(void)
{
    int u = gm_runtime_undo();
    if (u > 0 && gm_ui_follow_config())
        gm_save_t = 90;                                /* (the style that is live again is the one remembered) */
    return u;
}

/* the knobs as a config: the style's factory grid and seed, the four controls, MUT as the mutation counter */
static gm_result gm_ui_config(gm_config *c)
{
    gm_result r = gm_ui_style_config((uint32_t)gm_v[GU_STYLE], c);
    if (r != GM_OK)
        return r;
    c->aggression = (uint8_t)gm_v[GU_AGGR];
    c->density = (uint8_t)gm_v[GU_DENS];
    c->chaos = (uint8_t)gm_v[GU_CHAOS];
    c->humanize = (uint8_t)gm_v[GU_HUMAN];
    c->mutation = (uint32_t)gm_v[GU_MUT];
    c->bpm = (uint16_t)clamp(song.g[G_BPM], 40, 350);   /* (the tempo stays the player's: it only scales the micro timing) */
    return GM_OK;
}

/* STYLE BROWSER (the fifth GRIND page): look at a style on the live pattern before it goes live. The preview is made by
 * the runtime's own gm_runtime_make (the live pattern and the KEEP mask as the base, the style's factory controls), so it
 * is what APPLY would publish; it is made in the main loop only while no stage is in use (the base shares the stage's
 * bytes), else it says BUSY and tries again. Only compact row bitmaps are kept; nothing is published while browsing, and
 * leaving the page puts the cursor back on the committed style. The style's tempo is shown, never applied. */
enum { PV_NONE, PV_READY, PV_BUSY, PV_FAIL };
static struct {
    uint8_t on[GM_TRACKS][8], acc[GM_TRACKS][8], rat[GM_TRACKS][8];   /* bit s of row t: the step is on / accented / ratcheted */
    uint8_t len, div, num, den, state, idx, res;
    uint16_t bpm;                                      /* the style's own (a label) */
    uint32_t rev;                                      /* the live pattern's revision it was made from */
    uint32_t sig;                                      /* LIVE: the knobs it was made from (a hash) */
    uint8_t live;                                      /* 1: made from the knobs (GRIND 1/5, 2/5), 0: a browsed style's own controls */
} gm_pv;

/* the compact bitmaps of gmrt.out into gm_pv (made by gm_runtime_make just before) */
static void gm_pv_store(void)
{
    uint32_t k, s;
    memset(gm_pv.on, 0, sizeof gm_pv.on);
    memset(gm_pv.acc, 0, sizeof gm_pv.acc);
    memset(gm_pv.rat, 0, sizeof gm_pv.rat);
    gm_pv.len = gmrt.out.timing[0].length;
    gm_pv.div = gmrt.out.timing[0].division;
    for (k = 0; k < GM_TRACKS; k++)
        for (s = 0; s < gmrt.out.timing[k].length && s < GM_STEPS; s++) {
            gm_cell a = gmrt.out.cell[k][s];
            if (a.flags & GM_ON)
                gm_pv.on[k][s >> 3] |= (uint8_t)(1u << (s & 7u));
            if (a.flags & GM_ACC)
                gm_pv.acc[k][s >> 3] |= (uint8_t)(1u << (s & 7u));
            if (a.flags >> GM_RAT_SHIFT)
                gm_pv.rat[k][s >> 3] |= (uint8_t)(1u << (s & 7u));
        }
}

static int gm_pv_blocked(void)                         /* a request is staged or waiting, or a session import owns gmrt.out: no picture can be made now, and none may share its bytes */
{
    return gmrt.ctl.stage_state != GM_STAGE_FREE || gmrt.ctl.has_pending || gm_scratch_live();
}

static void gm_pv_update(void)                         /* the browser: the browsed style on its own factory controls */
{
    gm_config c;
    uint32_t idx = (uint32_t)gm_v[GU_BROWSE], rev = gmrt.ctl.native_revision;
    gm_result r;
    if ((gm_pv.state == PV_READY || gm_pv.state == PV_FAIL) && !gm_pv.live && gm_pv.idx == idx && gm_pv.rev == rev)
        return;
    gm_pv.idx = (uint8_t)idx;
    gm_pv.live = 0;
    if (gm_pv_blocked()) {                                     /* wait (not cached) */
        gm_pv.state = PV_BUSY;
        return;
    }
    r = gm_ui_style_config(idx, &c);
    if (r == GM_OK) {
        gm_pv.bpm = c.bpm;
        gm_pv.num = c.grid.num;
        gm_pv.den = c.grid.den;
        c.bpm = (uint16_t)clamp(song.g[G_BPM], 40, 350);   /* (as a submitted request: the tempo stays the player's) */
        r = gm_runtime_make(&c);
    }
    gm_pv.rev = rev;
    gm_pv.res = (uint8_t)r;
    if (r != GM_OK) {
        gm_pv.state = PV_FAIL;
        return;
    }
    gm_pv_store();
    gm_pv.state = PV_READY;
}

/* GRIND 1/5 and 2/5: the picture of what the knobs would make (STYLE AGGR DENS CHAOS HUMAN MUT as a submitted request
 * would carry them). Made at most once a frame and only when a knob or the live pattern moved (gm_runtime_make is
 * microseconds on the host; the main loop, never the audio ISR). A staged request in use: the last picture stays. */
static void gm_pv_live(void)
{
    gm_config c;
    uint32_t sig = 2166136261u, k, rev = gmrt.ctl.native_revision;
    gm_result r;
    for (k = GU_STYLE; k <= GU_MUT; k++)
        sig = (sig ^ (uint32_t)gm_v[k]) * 16777619u;
    sig = (sig ^ (uint32_t)clamp(song.g[G_BPM], 40, 350)) * 16777619u;
    if ((gm_pv.state == PV_READY || gm_pv.state == PV_FAIL) && gm_pv.live && gm_pv.sig == sig && gm_pv.rev == rev)
        return;
    if (gm_pv_blocked()) {                                     /* a browser grid still cached must not pass for the live preview; a live picture stays */
        if (!gm_pv.live)
            gm_pv.state = PV_BUSY;
        return;
    }
    r = gm_ui_config(&c);
    if (r == GM_OK) {
        gm_pv.bpm = c.bpm;
        gm_pv.num = c.grid.num;
        gm_pv.den = c.grid.den;
        r = gm_runtime_make(&c);
    }
    gm_pv.live = 1;
    gm_pv.sig = sig;
    gm_pv.rev = rev;
    gm_pv.idx = (uint8_t)gm_v[GU_STYLE];
    gm_pv.res = (uint8_t)r;
    if (r != GM_OK) {
        gm_pv.state = PV_FAIL;
        return;
    }
    gm_pv_store();
    gm_pv.state = PV_READY;
}

/* TOOLS INIT: the performance macros (SINK, SWELL, VARY) off, their knobs back to 0 */
static void gm_macros_reset(void)
{
    gm_sink = gm_swell = gm_vary = 0;
    gm_v[GU_SINK] = gm_v[GU_SWELL] = gm_v[GU_VARY] = 0;
}
/* B3: SINK and SWELL (0..100) */
static void gm_master_set(uint32_t sink, uint32_t swell)
{
    gm_sink = (uint8_t)(sink > 100u ? 100u : sink);
    gm_swell = (uint8_t)(swell > 100u ? 100u : swell);
}
/* B3: CUT, a performance stop through the ordinary paths: STOP (a queued cue is dropped, the notes end), every track's voices
 * cut, a staged or waiting Grind change cancelled. Nothing is written to a pattern or a setting; a later PLAY is an ordinary
 * PLAY (transport_req is a request the sequencer consumes, a CUT leaves nothing behind). The delay and reverb tails ring out. */
static uint16_t gm_cut_id;                              /* CUTs that stopped something (PIXEL FORGE's LIVE mark reads it) */
static void gm_master_cut(void)
{
    uint32_t k, i, was = song.playing || gmrt.ctl.has_pending || gmrt.ctl.stage_state == GM_STAGE_READY ||
                         gmrt.ctl.stage_state == GM_STAGE_WRITING || transport_req == 1u;   /* (what CUT drops: a queued Grind change or a queued PLAY; a RETIRED or READING stage is not CUT's) */
    for (k = 0; k < NTRK && !was; k++)                  /* ... or a voice sounding: only a CUT that had something to stop is a mark */
        for (i = 0; i < NDV; i++)
            was |= trk[k].v[i].active || trk[k].lv[i].active;
    if (was)
        gm_cut_id++;
    fm1_irq_off();                                      /* one coherent request at the next audio block */
    gm_runtime_stop();
    transport_req = 2;
    panic_req = (uint8_t)((1u << NTRK) - 1u);
    fm1_irq_on();
}
/* the TIMBRE and BRUTAL knobs reach be_recipe_set by their offset from GU_TCURV: the order of the six ids is the order of its fields */
_Static_assert(GU_TCURV - GU_TCURV == BE_SET_CURVE && GU_TAMT - GU_TCURV == BE_SET_AMOUNT && GU_TSPAN - GU_TCURV == BE_SET_SPAN &&
                   GU_TTARG - GU_TCURV == BE_SET_TARGET && GU_BMODE - GU_TCURV == BE_SET_MODE && GU_BBRUT - GU_TCURV == BE_SET_BRUTAL,
               "GU_TCURV..GU_BBRUT follow BE_SET_CURVE..BE_SET_BRUTAL");
/* a knob of the GRIND pages was turned (edit_param): the style brings its factory controls, then the request goes out */
static void gm_ui_changed(uint32_t id)
{
    gm_config c;
    gm_result r;
    if (id == GU_SINK || id == GU_SWELL) {             /* the macros: held levels, read by perform.c every block */
        gm_master_set((uint32_t)gm_v[GU_SINK], (uint32_t)gm_v[GU_SWELL]);
        return;
    }
    if (id == GU_MOVE) {                               /* BE06: one global (ALL tracks); the knob only proxies be_move, the frame shows it back */
        be_move_set((uint32_t)(gm_v[GU_MOVE] < 0 ? 0 : gm_v[GU_MOVE]));
        gm_v[GU_MOVE] = be_move;
        return;
    }
    if (id == GU_CUT) {
        if (!gm_v[GU_CUT])
            return;
        gm_v[GU_CUT] = 0;
        gm_master_cut();
        return;
    }
    if (id == GU_VARY) {                               /* a feel, not a pattern: read by the sequencer per hit */
        gm_vary = (uint8_t)gm_v[GU_VARY];
        return;
    }
    if (id == GU_LRHY || id == GU_LTIME || id == GU_LTMBR) {   /* a layer lock of the selected track (the track is read once) */
        be_lock_set((uint8_t)song.sel, id == GU_LRHY ? BE_RHY : id == GU_LTIME ? BE_TIME : BE_TMBR, gm_v[id]);
        return;
    }
    if (id >= GU_TCURV && id <= GU_BBRUT) {            /* the TIMBRE and BRUTAL knobs: the selected track's recipe, live (the frame puts the stored value back) */
        r = be_recipe_set((uint8_t)song.sel, (uint8_t)(id - GU_TCURV), (uint8_t)gm_v[id]);
        if (r == GM_UNSUPPORTED)
            ui_message("FM ONLY");
        return;
    }
    if (id == GU_MPOS) {                               /* the next hit's position (a ringing voice and a running roll keep theirs) */
        be_morph_set_pos(song.sel, (uint32_t)gm_v[GU_MPOS]);
        return;
    }
    if (id == GU_MCAPA || id == GU_MCAPB) {            /* CAP: the right detent captures, the left one is nothing; the knob rests at "--" */
        uint32_t slot = id == GU_MCAPB, was_on = be_mon[song.sel % NTRK];
        if (!gm_v[id])
            return;
        gm_v[id] = 0;
        r = be_morph_capture(song.sel, slot);
        if (r == GM_UNSUPPORTED)
            ui_message("FM ONLY");
        else if (r != GM_OK)
            ui_message("NOT CAPTURED");
        else if (was_on && !be_mon[song.sel % NTRK])
            ui_message("MODEL MISMATCH");              /* (the re-capture no longer matches the other end: ON went off, said) */
        else
            ui_message(slot ? "CAPTURED B" : "CAPTURED A");
        return;
    }
    if (id == GU_MON) {                                /* ON needs two valid, compatible endpoints; the frame puts the stored state back */
        if (be_morph_set_on(song.sel, gm_v[GU_MON] != 0) != GM_OK) {
            uint32_t st = be_morph_state(song.sel);
            ui_message(st == BM_NOFM ? "FM ONLY" : st == BM_MISMATCH ? "MODEL MISMATCH" : "CAP A AND B");
        }
        return;
    }
    if (id == GU_LMUT) {                               /* the right detent acts, the left one is nothing */
        uint8_t track = (uint8_t)song.sel;
        if (!gm_v[GU_LMUT])
            return;
        gm_v[GU_LMUT] = 0;
        r = gm_ui_config(&c);                           /* the style and controls the panel shows */
        if (r == GM_OK)
            r = be_submit_cfg(track, BE_ALL, &c);
        gm_last_result = r;                             /* (a stale NOT APPLIED does not outlive a request that went out; the stage the next poll makes of it clears the controller's status) */
        if (r == GM_OK)
            ui_message(song.playing ? "PENDING END" : "MUTATING");
        else if (r == GM_NO_CHANGE)
            ui_message("LOCKED");
        else if (r == GM_UNSUPPORTED)
            ui_message(chain.running ? "STOP THE SONG" : "FM ONLY");
        else
            ui_message("GRIND ?");
        return;
    }
    if (id == GU_BROWSE || id == GU_PVBANK)
        return;                                        /* looking: nothing live changes, the frame makes the preview */
    if (id == GU_OK) {                                 /* APPLY: the browsed style, as a STYLE turn (its factory controls) */
        if (!gm_v[GU_OK])
            return;
        gm_v[GU_OK] = 0;
        if (chain.running) {                           /* a song refuses every GRIND request: no control changes for one that cannot go out */
            ui_message("STOP THE SONG");
            return;
        }
        if (gm_pv.state != PV_READY || gm_pv.live || gm_pv.idx != (uint32_t)gm_v[GU_BROWSE] || gm_pv.rev != gmrt.ctl.native_revision) {                 /* nothing was shown that APPLY could publish: no control changes */
            ui_message(gm_pv.state == PV_FAIL ? "KEEP DOES NOT FIT" : "WAIT");
            return;
        }
        gm_v[GU_STYLE] = gm_v[GU_BROWSE];
        id = GU_STYLE;
    }
    if (id == GU_KIT) {                                /* a GO button: one detent arms, a second one within ~1.5 s acts */
        if (!gm_v[GU_KIT])
            return;
        gm_v[GU_KIT] = 0;
        if (!gm_kit_arm) {
            gm_kit_arm = 90;
            ui_say("AGAIN: ", "ROLE KIT");
            return;
        }
        gm_kit_arm = 0;
        if (song.playing || transport_req == 1u) {
            ui_message("STOP FIRST");
            return;
        }
        gm_kit_roles();
        ui_message("ROLE KIT SET");
        return;
    }
    if (id == GU_KEEP) {                               /* the knob shows the count: up keeps the track, down frees it */
        uint32_t n = gm_keep_count(song.sel);
        if ((uint32_t)gm_v[GU_KEEP] > n) {
            fm1_irq_off();
            gm_keep_track(song.sel, 1);
            fm1_irq_on();
            ui_message("TRACK KEPT");
        } else if ((uint32_t)gm_v[GU_KEEP] < n) {
            fm1_irq_off();
            gm_keep_track(song.sel, 0);
            fm1_irq_on();
            ui_message("TRACK FREE");
        }
        gm_v[GU_KEEP] = (int16_t)gm_keep_count(song.sel);
        return;
    }
    if (id == GU_FREE) {
        if (gm_v[GU_FREE]) {
            gm_v[GU_FREE] = 0;
            fm1_irq_off();
            gm_keep_free();
            fm1_irq_on();
            ui_message("ALL FREE");
        }
        return;
    }
    if (id == GU_UNDO) {
        int u;
        if (!gm_v[GU_UNDO])
            return;
        gm_v[GU_UNDO] = 0;
        u = gm_ui_undo();
        ui_message(u < 0 ? "STOP THE SONG" : !u ? "NOTHING TO UNDO" : gmrt.undo_was_undo ? "UNDONE" : "REDONE");
        return;
    }
    if (id == GU_STYLE) {
        gm_config f;
        if (gm_ui_style_config((uint32_t)gm_v[GU_STYLE], &f) == GM_OK) {
            gm_v[GU_AGGR] = f.aggression;
            gm_v[GU_DENS] = f.density;
            gm_v[GU_CHAOS] = f.chaos;
            gm_v[GU_HUMAN] = f.humanize;
            gm_v[GU_MUT] = 0;
        }
    }
    if (id == GU_STYLE || id == GU_WHEN)
        gm_save_t = 90;                                /* (about 1.5 s after the last turn) */
    r = gm_ui_config(&c);
    if (r == GM_OK)
        r = gm_runtime_submit(&c, gm_v[GU_WHEN] ? GM_BOUNDARY_PATTERN : GM_BOUNDARY_STEP,
                              id == GU_STYLE ? GM_REQUEST_STYLE : id == GU_MUT ? GM_REQUEST_MUTATE : GM_REQUEST_MORPH);
    gm_last_result = r;
    if (r == GM_UNSUPPORTED)
        ui_message(chain.running ? "STOP THE SONG" : "NOT NOW");
    else if (r != GM_OK)
        ui_message("GRIND ?");
}

/* the TIMBRE page shows the selected track's recipe: refreshed every frame and at once when the selection changes */
static void gm_ui_sync_sel(void)
{
    const be_recipe *r = &be_act[song.sel % NTRK];
    gm_v[GU_TCURV] = r->curve;
    gm_v[GU_TAMT] = r->amount;
    gm_v[GU_TSPAN] = r->span;
    gm_v[GU_TTARG] = r->target;
    gm_v[GU_BMODE] = r->mode;                          /* (the BRUTAL page: its TUNE and DEC are the track's own knobs) */
    gm_v[GU_BBRUT] = r->brutal;
    gm_v[GU_MPOS] = be_mpos[song.sel % NTRK];          /* (the MORPH page: the selected track's own state; CAP rests at "--") */
    gm_v[GU_MON] = be_mon[song.sel % NTRK];
    gm_v[GU_MCAPA] = gm_v[GU_MCAPB] = 0;
    gm_v[GU_MOVE] = be_move;                           /* (LIVE: the session's MOVE, whoever wrote it last) */
}

/* every UI frame: the runtime's main-loop work, and what became of the requests (said once each) */
static void gm_ui_frame(int browsing)                  /* browsing: 1 the STYLE BROWSER page is the one shown, 2 a live-preview page (GRIND 1/5, 2/5) */
{
    static uint32_t seen;
    uint32_t n;
    gm_result st;
    if (gm_kit_arm)
        gm_kit_arm--;
    if (gm_save_t && !--gm_save_t)
        settings_save();
    gm_v[GU_KEEP] = (int16_t)gm_keep_count(song.sel);  /* (the selected track's: it follows the selection) */
    gm_v[GU_LRHY] = (be_act[song.sel % NTRK].locks & BE_RHY) != 0;     /* (the LOCKS page shows the selected track's own locks) */
    gm_v[GU_LTIME] = (be_act[song.sel % NTRK].locks & BE_TIME) != 0;
    gm_v[GU_LTMBR] = (be_act[song.sel % NTRK].locks & BE_TMBR) != 0;
    gm_ui_sync_sel();
    gm_runtime_poll();
    if (browsing == 2)
        gm_pv_live();
    if (browsing == 1) {
        gm_pv_update();
        if (gm_pv.state == PV_READY && gm_v[GU_PVBANK] > (int16_t)((gm_pv.len + 15u) / 16u))
            gm_v[GU_PVBANK] = (int16_t)((gm_pv.len + 15u) / 16u);   /* (a 16-step style has one bank) */
    } else {
        gm_v[GU_BROWSE] = gm_v[GU_STYLE];                /* (leaving the page cancels: the cursor is the committed style) */
    }
    n = gm_runtime_commits();
    if (n != seen) {
        seen = n;
        ui_message(be_last_was_be ? "MUTATED" : gm_ui_style_name((uint32_t)gm_v[GU_STYLE]));   /* (the full name: the column has four letters) */
        return;
    }
    st = gm_runtime_status();
    if (st != GM_OK) {
        gm_last_result = st;
        ui_message(st == GM_STALE ? "NOT APPLIED" : st == GM_LOCK_CONFLICT ? "KEEP DOES NOT FIT" :
                   st == GM_NO_CHANGE ? "NO CHANGE" :
                   st == GM_UNSUPPORTED ? "TRACK DIFFERS" : "GRIND ?");   /* (UNSUPPORTED: a track on another source, or a division the core does not know, 16T for one) */
        gm_runtime_ack_status();
    }
}

#endif
