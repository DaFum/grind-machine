/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE */
/* The 8 drum tracks: power-on kit, hits (voice choice, choke groups, sample layer), and the per-track
 * render fx.c mixes (track_render). A cut voice is not dropped: its last sample decays in dtail. */

static uint32_t dvage;                                   /* hit counter: voice ages, noise seeds */
static uint8_t safe_start;                            /* SEQ held at power-on: no drum audio (drum_boot_init) */

/* power-on kit (a new project, TOOLS INIT ALL too): the TRX classic kit (owner, 2026-10-21; up to 0.22.0 K909 S808 C808
 * HATC HATO TOM RIM CYMB), each voice on its first preset (drum_set_model), the same roles and notes: kick, snare, clap,
 * closed hat, open hat, tom, rim, cymbal; no track in a choke group (CHOKE's default OFF). Model and MIDI note */
static const uint8_t KIT_DEF[NTRK][2] = {
    {DM_KTRX, 36}, {DM_SDTRX, 38}, {DM_CPTRX, 39}, {DM_CHTRX, 42},
    {DM_OHTRX, 46}, {DM_XTTRX, 45}, {DM_RSTRX, 37}, {DM_CYTRX, 49},
};

static const dmodel_t *trk_model(const track_t *t) { return &DMODELS[(uint32_t)t->p[P_MODEL] % NMODELS]; }

/* a track's swing: its own + the global one, capped at 100 (upstream #31: 200 made 1.8 / 0.2 steps); seq.c, slicer.c */
#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = t->p[P_SSWING] + song.g[G_SWING];
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}

static void dv_cut(track_t *t, dvoice_t *v)
{
    if (v->active)
        t->dtail += v->last;
    v->active = 0;
    v->last = 0;
}

#if GRIND_NATIVE
static void lv_cut(track_t *t, lvoice_t *v)                  /* a layer voice: as dv_cut */
{
    if (v->active)
        t->dtail += v->last;
    v->active = 0;
    v->last = 0;
}

#endif
static void drum_cut(track_t *t)                         /* every voice of t, with the declick tail */
{
    uint32_t i;
    if (t->rs.ring)
        t->rs.kill = 1;                                  /* RESON: the ring fades out with the voices */
    t->rs.hold = 1;                                      /* ... and the cut voices' declick tail starts no new one */
    for (i = 0; i < NDV; i++) {
        dv_cut(t, &t->v[i]);
#if GRIND_NATIVE
        lv_cut(t, &t->lv[i]);
#else
        dv_cut(t, &t->lv[i]);
#endif
    }
    t->gate_n = 0;                                       /* ACID: no gate left to close, nothing slides on */
    t->slide_in = 0;
}

static void model_follow(track_t *t)                     /* the model changed: the old voices stop */
{
    if (t->model != (uint8_t)t->p[P_MODEL]) {
        drum_cut(t);
        t->model = (uint8_t)t->p[P_MODEL];
    }
}

#ifndef DRUM_MAXV
#define DRUM_MAXV 8       /* voices sounding at once over all tracks, model + layer (user decision: realistic use fits the
                           * 1566 reference; the extreme case, ~2388, relies on the device's overload shedding, M1-B;
                           * a heavy model's voice counts 2 (M1-C, user decision) */
#endif

/* what a sounding voice counts toward DRUM_MAXV: a layer voice 1, a model voice its model's weight */
#if GRIND_NATIVE
static uint32_t dv_weight(const track_t *t)               /* (a model voice: a layer voice counts 1) */
#else
static uint32_t dv_weight(const track_t *t, const dvoice_t *v)
#endif
{
#if GRIND_NATIVE
    uint32_t w = DMODELS[t->model % NMODELS].weight;
#else
    uint32_t w = v >= t->lv && v < t->lv + NDV ? 1u : DMODELS[t->model % NMODELS].weight;
#endif
    return w ? w : 1u;
}

/* the voice to go first of any track (model or layer): *ot its track; returns the sounding weight. A gated model's
 * voice (ACID) with its gate open goes last: a TIE or a slide keeps the voice and its age, so a held note would be
 * the oldest and any drum hit would cut it; it is taken only when nothing else sounds. Then a LOW track's voice before
 * a HIGH one's (P_PRIO), then the oldest */
#if GRIND_NATIVE
#define DV_NONE 0xFFFFu                                  /* dv_oldest: no voice sounds */
static uint32_t dv_oldest(track_t **ot, uint32_t *ok)    /* *ok: the voice's index in its track, k < NDV model, else layer */
#else
static uint32_t dv_oldest(track_t **ot, dvoice_t **ov)
#endif
{
#if GRIND_NATIVE
    uint32_t i, k, n = 0, key, best = 0, age = 0, act, a, g;
#else
    uint32_t i, k, n = 0, key, best = 0;
#endif
    *ot = 0;
#if GRIND_NATIVE
    *ok = DV_NONE;
#else
    *ov = 0;
#endif
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 2u * NDV; k++) {
#if GRIND_NATIVE
            const track_t *t = &trk[i];
            if (k < NDV) {
                act = t->v[k].active;
                a = t->v[k].age;
                g = (DMODELS[t->model % NMODELS].gate && (t->v[k].x[2] & 1)) * 2u;
            } else {
                act = t->lv[k - NDV].active;
                a = t->lv[k - NDV].age;
                g = 0;
            }
            if (!act)
#else
            dvoice_t *v = k < NDV ? &trk[i].v[k] : &trk[i].lv[k - NDV];
            if (!v->active)
#endif
                continue;
#if GRIND_NATIVE
            n += k < NDV ? dv_weight(t) : 1u;
            key = g + !t->p[P_PRIO];
            if (*ok == DV_NONE || key < best || (key == best && a < age)) {
                *ok = k;
#else
            n += dv_weight(&trk[i], v);
            key = (k < NDV && DMODELS[trk[i].model % NMODELS].gate && (v->x[2] & 1)) * 2u + !trk[i].p[P_PRIO];
            if (!*ov || key < best || (key == best && v->age < (*ov)->age)) {
                *ov = v;
#endif
                *ot = &trk[i];
                best = key;
#if GRIND_NATIVE
                age = a;
#endif
            }
        }
    return n;
}
#if GRIND_NATIVE
static void dv_cut_k(track_t *t, uint32_t k)             /* dv_oldest's voice */
{
    if (k < NDV)
        dv_cut(t, &t->v[k]);
    else
        lv_cut(t, &t->lv[k - NDV]);
}
#endif

/* a voice of weight w is about to start: sounding voices stop (declick tail; dv_oldest's order: a held ACID note last,
 * a LOW track's first, the oldest) until it fits the cap */
static void dv_make_room(uint32_t w)
{
    track_t *ot;
#if GRIND_NATIVE
    uint32_t ok;
    while (dv_oldest(&ot, &ok) + w > DRUM_MAXV && ok != DV_NONE)
        dv_cut_k(ot, ok);
#else
    dvoice_t *ov;
    while (dv_oldest(&ot, &ov) + w > DRUM_MAXV && ov)
        dv_cut(ot, ov);
#endif
}

/* audio overload (audio.c, > 85 % of a half): one voice stops (dv_oldest's order: a held ACID note last, a LOW
 * track's first, the oldest) */
static void drum_shed(void)
{
    track_t *ot;
#if GRIND_NATIVE
    uint32_t ok;
    if (dv_oldest(&ot, &ok) && ok != DV_NONE)
        dv_cut_k(ot, ok);
#else
    dvoice_t *ov;
    if (dv_oldest(&ot, &ov) && ov)
        dv_cut(ot, ov);
#endif
}

static dvoice_t *dv_alloc(track_t *t, dvoice_t *pool, uint32_t nv, uint32_t w)   /* free, else the oldest */
{
    uint32_t i;
    dvoice_t *v = &pool[0];
    for (i = 0; i < nv; i++) {
        if (!pool[i].active) {
            dv_make_room(w);
            return &pool[i];
        }
        if (pool[i].age < v->age)
            v = &pool[i];
    }
    dv_cut(t, v);
    return v;
}

#if GRIND_NATIVE
static lvoice_t *lv_alloc(track_t *t, uint32_t nv)       /* dv_alloc for the layer: free, else the oldest */
{
    uint32_t i;
    lvoice_t *v = &t->lv[0];
    for (i = 0; i < nv; i++) {
        if (!t->lv[i].active) {
            dv_make_room(1u);
            return &t->lv[i];
        }
        if (t->lv[i].age < v->age)
            v = &t->lv[i];
    }
    lv_cut(t, v);
    return v;
}

#endif
static void dv_init(dvoice_t *v, uint32_t vel)
{
    memset(v, 0, sizeof *v);
    v->active = 1;
    v->vel = (uint8_t)(vel > 127u ? 127u : vel < 1u ? 1u : vel);
    v->age = ++dvage;
    v->rng = (int32_t)(dvage * 2654435761u) | 1;
}

/* silent: muted, or another track soloed and not this one (SOLO: the SMC-Mixer; P_MUTE itself unchanged) */
static int trk_silent(const track_t *t)
{
    return t->p[P_MUTE] || (song.solo && !((song.solo >> (uint32_t)(t - trk)) & 1u));
}

/* one hit of track t at velocity vel (1..127), playing note nt (an offset from C4) */
static void drum_play(track_t *t, uint32_t vel, int32_t nt)
{
    const dmodel_t *m = trk_model(t);
    uint32_t i, nv = m->voices < NDV ? m->voices : NDV;
    dvoice_t *v;
    t->nt = (int8_t)clamp(nt, NT_MIN, NT_MAX);
    if (safe_start)
        return;
    lfo_hit(t);                                     /* HIT LFOs restart, the trigger reads their values */
    if (trk_silent(t) && (uint32_t)(t - trk) != comp_ghost_src())   /* a muted COMP source still plays (GHOST KEEP /
                                                                      * HIDE, fx.c) */
        return;
    trk_filter_hit(t, vel);                             /* FILTER: the hit's sweep (filter.c) */
    if (t->p[P_CHOKE])
        for (i = 0; i < NTRK; i++)
            if (&trk[i] != t && trk[i].p[P_CHOKE] == t->p[P_CHOKE])
                drum_cut(&trk[i]);
    model_follow(t);
    t->rs.hold = 0;                                     /* RESON hears this hit (a model change's cut came first) */
    t->rs.knt = t->nt;                                  /* .. and KEYF follows its note (reson.c reson_key) */
    if ((uint32_t)t->p[P_MODEL] % NMODELS == DM_SMPL && smpl_playable(t))
        for (i = 0; i < NDV; i++)                       /* SAMPLE: CUT ON cuts the voice sounding; a LOOPI one ends
                                                         * at the next hit, CUT or not (declicked: dtail) */
            if (t->v[i].active && (t->p[P_SCUT] == 1 || (t->v[i].k[2] & SE_INF)))
                dv_cut(t, &t->v[i]);
    if ((uint32_t)t->p[P_MODEL] % NMODELS != DM_SMPL || smpl_playable(t)) {   /* nothing to play: no voice */
        v = dv_alloc(t, t->v, nv, m->weight ? m->weight : 1u);
        dv_init(v, vel);
        m->trigger(t, v);
    }
    if (t->p[P_LLEVEL]) {
        int32_t o16;
        uint32_t zi = smp_slot_zone((uint32_t)t->p[P_LSET], t->p[P_LKEY], &o16);   /* (dm_sample.c: SLOT, or a KEY) */
        if (zi != 0xFFFFu && smp_zone(zi)->n) {
#if GRIND_NATIVE
            lvoice_t *lv = lv_alloc(t, nv);
            memset(lv, 0, sizeof *lv);
            lv->active = 1;
            lv->vel = (uint8_t)(vel > 127u ? 127u : vel < 1u ? 1u : vel);
            lv->age = ++dvage;
            smp_go(&lv->sv, zi, o16, t->p[P_LTUNE] + clamp(t->nt, -24, 24), 0, 127);   /* as dm_tune; the whole sample */
            lv->env = ENV1;
            lv->k = dk(t->p[P_LDEC]);
#else
            v = dv_alloc(t, t->lv, nv, 1u);
            dv_init(v, vel);
            smp_go(v, zi, o16, t->p[P_LTUNE] + clamp(t->nt, -24, 24), 0, 127);   /* as dm_tune; the whole sample */
            v->env[0] = ENV1;
            v->k[0] = dk(t->p[P_LDEC]);
#endif
        }
    }
}

static uint32_t hit_gate_len(const track_t *t);          /* seq.c */

/* ---- the SAMPLE model's held notes (dm_sample.c ATK SUS REL): a KEYS key, a pad, a MIDI note holds the gate of the
 * voice its hit started (age above a: dvage before the hit) until let go; a TIE step holds the sounding one on */
#define SH_KEYS (1u << 16)                               /* who holds: the KEYS keyboard */
#define SH_PAD (2u << 16)                                /* .. | the track: its pad */
#define SH_MIDI (3u << 16)                               /* .. | channel << 8 | note */
static int smpl_gated(const track_t *t, const dvoice_t *v)   /* a SAMPLE voice with SUS, its gate open */
{
    return v->active && t->model % NMODELS == DM_SMPL && (v->k[2] & (SE_SUS | SE_REL)) == SE_SUS;
}
static void smpl_hold(track_t *t, uint32_t who, uint32_t a)
{
    uint32_t i;
    for (i = 0; i < NDV; i++)
        if (t->v[i].age > a && smpl_gated(t, &t->v[i])) {
            t->v[i].x[1] = (int32_t)SMPL_HOLD_MAX;
            t->v[i].inc[1] = who;
        }
}
static void smpl_release(uint32_t who)                   /* who let go: the gates it holds close (REL next block) */
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NDV; i++)
            if (trk[k].v[i].inc[1] == who && trk[k].v[i].active) {
                trk[k].v[i].x[1] = 0;
                trk[k].v[i].inc[1] = 0;
            }
}
static void smpl_tie(track_t *t, uint32_t len)          /* a TIE step: the newest note goes on through it */
{
    uint32_t i, b = NDV;
    for (i = 0; i < NDV; i++)
        if (smpl_gated(t, &t->v[i]) && (b == NDV || t->v[i].age > t->v[b].age))
            b = i;
    if (b < NDV && !t->v[b].inc[1])
        t->v[b].x[1] += (int32_t)len;
}

/* MIDI, the keys, Grids: C4. A gated model's (ACID) note no step drives ends as a step's: its gate closes after
 * GATE of the track's step (seq.c seq_tick counts it, stopped too) */
static void drum_hit(track_t *t, uint32_t vel)
{
    drum_play(t, vel, 0);
    if (trk_model(t)->gate) {
        t->gate_n = hit_gate_len(t);
        t->slide_in = 0;
    }
}

/* the engine view's rendered hit (ui_draw.c vg_step), on the UI thread: t's model, one voice (a two-voice model's one
 * hit; no sample layer, no FX, no RESON, no LFO), struck on the scratch track vg_trk (dm_dsp.c) with t's knobs at C4,
 * velocity vel. Nothing live is touched: no voice from the pool, no voice cap, no choke, no age or seed from dvage (age
 * 1 and its seed, as the first hit after power-on: the same knobs, the same sound), the metal bank and SKIN's body the
 * scratch's own. A SAMPLE with no sample: no voice */
static void vg_hit(const track_t *t, uint32_t vel)
{
    dvoice_t *v = &vg_trk.v[0];
    memset(&vg_trk, 0, sizeof vg_trk);
    memcpy(vg_trk.p, t->p, sizeof vg_trk.p);
    vg_trk.model = (uint8_t)((uint32_t)t->p[P_MODEL] % NMODELS);
    memset(vg_metal_ph, 0, sizeof vg_metal_ph);
    memset(&vg_memb, 0, sizeof vg_memb);
    if (vg_trk.model == DM_SMPL && !smpl_playable(&vg_trk))
        return;
    v->active = 1;
    v->vel = (uint8_t)vel;
    v->age = 1;
    v->rng = (int32_t)2654435761u | 1;
    DMODELS[vg_trk.model].trigger(&vg_trk, v);
}

/* the next n (<= CTL) samples of the rendered hit into out (cleared first); 0 once its voice has ended */
static uint32_t vg_render(int32_t *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (!vg_trk.v[0].active)
        return 0;
    DMODELS[vg_trk.model].render(&vg_trk, &vg_trk.v[0], out, n);
    return 1;
}

/* track t's voices and tail into out (cleared first); returns non-zero while anything sounds */
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const dmodel_t *m = trk_model(t);
    uint32_t i, nr = 0;
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (t->wow)
        t->wow = mulq16(t->wow, ACID_WOW);              /* ACID's accent smoother falls every block, sounding or not */
    model_follow(t);
    for (i = 0; i < NDV; i++)
        if (t->v[i].active) {
            m->render(t, &t->v[i], out, n);
            nr++;
        }
    for (i = 0; i < NDV; i++)
        if (t->lv[i].active) {
#if GRIND_NATIVE
            lay_render(&t->lv[i], out, n, mulq15(t->p[P_LLEVEL] * 258, t->lv[i].vel * 258));
#else
            smp_render(&t->lv[i], out, n, mulq15(t->p[P_LLEVEL] * 258, vel_gain(&t->lv[i])), 32767, 0, 0);
#endif
            nr++;
        }
    if (t->dtail) {
        for (i = 0; i < n && t->dtail; i++) {
            int32_t d = t->dtail >> 4;
            out[i] += t->dtail;
            t->dtail -= d ? d : (t->dtail > 0 ? 1 : -1);
        }
        nr++;
    }
    return nr;
}

static void drum_block_begin(void) { dblock++; }

/* model mi with its default sound on t: the voice's first preset (presets.c; else the knobs' defaults), the track's
 * reference on it, not edited. CHOKE is the track's own: a MODEL change never touches it (spec 2026-10-19) */
static void drum_set_model(track_t *t, uint32_t mi)
{
    const dmodel_t *m = &DMODELS[mi % NMODELS];
    uint32_t i, id = preset_first_of(mi % NMODELS);
    preset_t pr;
    drum_cut(t);
#if GRIND_NATIVE
    be_model_changed(t, mi % NMODELS);                 /* (BE02: no timbre recipe off the FM model) */
#endif
    t->p[P_MODEL] = (int16_t)(mi % NMODELS);
    t->model = (uint8_t)t->p[P_MODEL];
    if (id != PRE_NONE && preset_get(id, &pr)) {
        preset_apply(t, &pr, id);
        return;
    }
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = m->edit[i].def;
    if (mi % NMODELS == DM_SMPL)
        senv_put(t->p, 0);                              /* (ATK SUS REL LOOP: their defaults) */
    t->pre = (uint16_t)PRE_NONE;
    t->pre_ed = 0;
}

/* (ACID_MAXTRK: presets.c) */

static uint32_t acid_tracks(const track_t *except)   /* tracks with MODEL ACID, other than except */
{
    uint32_t i, n = 0;
    for (i = 0; i < NTRK; i++)
        n += &trk[i] != except && (uint32_t)trk[i].p[P_MODEL] % NMODELS == DM_ACID;
    return n;
}

static void drum_tracks_init(void)
{
    uint32_t i, k;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        memset(t, 0, sizeof *t);
        for (i = 0; i < P_COUNT; i++)
            if (i < P_E0 || i > P_E7)
                t->p[i] = TP[i].def;
        drum_set_model(t, KIT_DEF[k][0]);
        t->p[P_NOTE] = KIT_DEF[k][1];
        if (KIT_DEF[k][0] == DM_SMPL)
            t->p[P_E5] = KIT_DEF[k][1];             /* the GM kit's sound for that note */
    }
    song.sel = 0;
    song.master_q12 = 2048;
}
