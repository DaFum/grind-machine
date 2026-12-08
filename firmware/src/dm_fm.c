/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* FM (spec docs/superpowers/specs/2026-10-08-fm-design.md): 2-operator FM percussion. A carrier sine phase-modulated
 * by a sine at RATIO x the pitch, the depth INDEX x the FM envelope (MDEC); the same envelope raises the pitch by
 * SWEEP (set once per block); the modulator fed back into itself (FBK: the mean of its last two outputs, as the DX7,
 * so it grits up to noise without a whine; the knob spans 0 .. ~2.4 rad, where the grit grows: deeper only repeats the
 * same noise); the amplitude falls over
 * DECAY; VEL: how much
 * the hit's velocity adds to INDEX. 2 voices (a ringing bell is not cut by the next hit). */
#define FM_PM 1300u                                     /* phase modulation: x Q15 x 0..127 -> up to ~8 radians */
#define FM_GAIN(x) (((x) * 3) >> 1)                     /* x 1.5: the defaults level with TOM's */
static const uint16_t FM_RATIO_Q8[16] = {128, 256, 361, 384, 512, 707, 768, 896, 1024, 1382, 1536, 1792, 2048,
                                         2355, 2816, 3584};
static const char *const N_FMRATIO[16] = {"0.5", "1", "1.41", "1.5", "2", "2.76", "3", "3.5", "4", "5.4", "6", "7",
                                          "8", "9.2", "11", "14"};

#if GRIND_NATIVE
#define BRUT_METAL 1u                                   /* = grind/be.h BE_METAL .. BE_NOISE (checked in be_runtime.c: be.h comes later) */
#define BRUT_GROWL 2u
#define BRUT_CHAOS 3u
#define BRUT_NOISE 4u
#endif

/* FM: TUNE DECAY INDEX RATIO, MDEC SWEEP FBK VEL */
static void fm_trigger(track_t *t, dvoice_t *v)
{
#if GRIND_NATIVE
    int16_t be_buf[8];
    const int16_t *p = be_fm_params(t, be_buf);         /* (BE02: INDEX / MDEC / FBK with this hit's timbre contour) */
#else
    const int16_t *p = &t->p[P_E0];
#endif
#if GRIND_NATIVE
    v->inc[0] = inc_tune(HZ(220), p[0] + clamp(t->nt, -24, 24));   /* (= dm_tune(t) with the hit's resolved TUNE: BE05 morph) */
#else
    v->inc[0] = inc_tune(HZ(220), dm_tune(t));
#endif
    v->inc[1] = (uint32_t)(((uint64_t)v->inc[0] * FM_RATIO_Q8[(uint32_t)clamp(p[3], 0, 15)]) >> 8);
    v->ph[0] = v->ph[1] = 0;
    v->env[0] = v->env[1] = ENV1;
    v->k[0] = dk(p[1]);                                 /* DECAY: 5 ms .. 4 s */
    v->k[1] = dk(clamp(p[4], 0, 127) * 114 / 127);      /* MDEC: 5 ms .. 2 s */
    v->x[0] = clamp(p[2] + p[7] * ((int32_t)v->vel - 96) / 127, 0, 127);   /* INDEX + VEL x the velocity over a plain
                                                         * step (96): a plain step plays INDEX (user) */
    v->x[1] = clamp(p[5], 0, 127) * 768 / 127;          /* SWEEP: up to 48 semitones, in 1/16 semitone */
    v->x[2] = clamp(p[6], 0, 127) * 38 / 127;           /* FBK: a depth up to ~2.4 rad (measured: the grit grows to
                                                         * ~2.2 rad, past it only the same noise) */
    v->x[3] = 0;                                        /* the modulator's last two outputs (int16 each) */
#if GRIND_NATIVE
    v->k[2] = be_fm_brutal(t);                          /* BE03: the track's MODE / BRUT latched at this hit (0 = legacy) */
    if (v->k[2] && ((v->k[2] >> 8) & 0xFFu) == BRUT_METAL) {   /* METAL: the modulator detuned by 1 .. 1.5 (Q12), widened, capped below Nyquist */
        uint64_t m = ((uint64_t)v->inc[0] * FM_RATIO_Q8[(uint32_t)clamp(p[3], 0, 15)]) >> 8;   /* the ratio'd increment, kept wide (legacy narrows it above) */
        m = (m * (4096u + (v->k[2] & 0xFFu) * 2048u / 127u)) >> 12;                           /* x 1 .. 1.5 (Q12), still wide */
        v->inc[1] = m > UINT32_C(0x7fffffff) ? UINT32_C(0x7fffffff) : (uint32_t)m;           /* the cap, on the wide product */
    }
#endif
}

#if GRIND_NATIVE
/* BE03 BRUTAL PERC (independent bounded designs, not a BRUTAL FM port): the legacy render above is untouched and runs when
 * MODE is OFF or BRUT 0; a voice with a latched MODE (v->k[2] = 1 << 16 | mode << 8 | BRUT) takes this one. ph[2] is the
 * GROWL sub's phase; NOISE draws from the voice's own seeded v->rng only. */
static inline int32_t brut_shape(int32_t a)             /* CHAOS: odd, bounded (|q| <= 16383), piecewise linear, no division */
{
    int32_t x = a < 0 ? -a : a, q;
    q = x <= 8192 ? x : x <= 16384 ? 8192 + ((x - 8192) >> 1) : 12288 + ((x - 16384) >> 2);
    return a < 0 ? -q : q;
}

__attribute__((noinline, noclone)) static void fm_render_brutal(dvoice_t *v, int32_t *out, uint32_t n)   /* (kept out of line: fm_render and its target cost stay the legacy ones) */
{
    uint32_t i, mult, ic, im, mode = (v->k[2] >> 8) & 0xFFu;
    int32_t brut = (int32_t)(v->k[2] & 0xFFu), w = brut * 64 / 127;
    int32_t idx = v->x[0], fbk = v->x[2], f1 = (int16_t)(v->x[3] & 0xFFFF), f2 = (int16_t)((uint32_t)v->x[3] >> 16);
    uint64_t wide;
    mult = pow2_q16((v->x[1] * env_q15(v->env[1])) >> 15);
    ic = (uint32_t)(((uint64_t)v->inc[0] * mult) >> 16);
    wide = ((uint64_t)v->inc[1] * mult) >> 16;
    im = mode == BRUT_METAL && wide > UINT32_C(0x7fffffff) ? UINT32_C(0x7fffffff) : (uint32_t)wide;
    for (i = 0; i < n; i++) {
        int32_t fe = env_q15(v->env[1]), a = (f1 + f2) >> 1, m, c;
        uint32_t pm = v->ph[1];
        if (mode == BRUT_CHAOS)
            a += ((brut_shape(a) - a) * brut) >> 7;                 /* blend by intensity: |diff| * 127 fits */
        else if (mode == BRUT_NOISE)
            pm += (uint32_t)(dnoise(v) * brut * 64);                /* |noise| <= 32768: below 2^28 */
        m = sine_i(pm + (uint32_t)(a * fbk) * FM_PM);
        c = sine_i(v->ph[0] + (uint32_t)(m * ((idx * fe) >> 15)) * FM_PM);
        if (mode == BRUT_GROWL) {                                     /* a sub at half the carrier, <= 25 % */
            c += ((sine_i(v->ph[2]) - c) * w) >> 8;
            v->ph[2] += ic >> 1;
        }
        f2 = f1;
        f1 = m;
        v->ph[0] += ic;
        v->ph[1] += im;
        dm_put(v, out, i, FM_GAIN(mulq15(c, env_q15(v->env[0]))));
        env_step(v, 0);
        env_step(v, 1);
    }
    v->x[3] = (int32_t)(((uint32_t)(uint16_t)f2 << 16) | (uint16_t)f1);
    if (v->env[0] < ENV_END)
        dm_end(v);
}
#endif

static void fm_render(track_t *t, dvoice_t *v, int32_t *out, uint32_t n)
{
    uint32_t i, mult, ic, im;
    int32_t idx = v->x[0], fbk = v->x[2], f1 = (int16_t)(v->x[3] & 0xFFFF), f2 = (int16_t)((uint32_t)v->x[3] >> 16);
    (void)t;
#if GRIND_NATIVE
    if (v->k[2]) {
        fm_render_brutal(v, out, n);
        return;
    }
#endif
    mult = pow2_q16((v->x[1] * env_q15(v->env[1])) >> 15);   /* SWEEP: the pitch over TUNE this block (Q16) */
    ic = (uint32_t)(((uint64_t)v->inc[0] * mult) >> 16);
    im = (uint32_t)(((uint64_t)v->inc[1] * mult) >> 16);
    for (i = 0; i < n; i++) {
        int32_t fe = env_q15(v->env[1]);
        int32_t m = sine_i(v->ph[1] + (uint32_t)(((f1 + f2) >> 1) * fbk) * FM_PM);
        int32_t c = sine_i(v->ph[0] + (uint32_t)(m * ((idx * fe) >> 15)) * FM_PM);
        f2 = f1;
        f1 = m;
        v->ph[0] += ic;
        v->ph[1] += im;
        dm_put(v, out, i, FM_GAIN(mulq15(c, env_q15(v->env[0]))));
        env_step(v, 0);
        env_step(v, 1);
    }
    v->x[3] = (int32_t)(((uint32_t)(uint16_t)f2 << 16) | (uint16_t)f1);
    if (v->env[0] < ENV_END)
        dm_end(v);
}

#define DM_FM_DEF {"FM", 2, 0, {PD("TUNE", F_SEMI, -24, 24, 0), PD("DECAY", F_INT, 0, 127, 50), \
    PD("INDEX", F_INT, 0, 127, 60), PE("RATIO", N_FMRATIO, 2), PD("MDEC", F_INT, 0, 127, 40), \
    PD("SWEEP", F_INT, 0, 127, 0), PD("FBK", F_INT, 0, 127, 0), PD("VEL", F_INT, 0, 127, 64)}, fm_trigger, fm_render}
