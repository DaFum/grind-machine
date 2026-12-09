/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* LFOs: two per track (spec docs/superpowers/specs/2026-10-06-lfo-design.md), routed by 4 DEST slots a track
 * (fixes 2026-10-21 item 3): each slot a SRC (LFO 1 / LFO 2), a DEST (one of the knobs an LFO can target) and its own
 * DEPTH. Waveforms are functions of the phase (2^32 = one cycle) and MORPH; S&H / WANDER / RANDOM WALK keep state.
 * Output Q15, -32767 .. 32767. */
static uint32_t beat_samples(void);               /* fx.c: a quarter note, the clock's when following */
_Static_assert(FS == 44100, "lfo_tables.h is made for 44.1 kHz");

/* SYNC: one cycle in ticks of a quarter note / 96: 8 bars .. 1/64 */
static const uint16_t LFO_SYNC_TICKS[17] = {3072, 1536, 768, 384, 192, 144, 96, 64, 72, 48, 32, 36, 24, 16, 12, 8, 6};

/* the DEST slots' parameter ids: SRC DEST DEPTH. Slot 1 / 2 are LFO 1's / LFO 2's own DEST and DEPTH (the routing
 * before slots: older projects, motion and MIDI LEARN keep meaning the same), SRC LFO 1 / LFO 2 by default */
enum { LS_SRC, LS_DEST, LS_DEPTH };
#define LS_N 4u
static const uint8_t LS_ID[LS_N][3] = {
    {P_LSRC1, P_LFO1 + LF_DEST, P_LFO1 + LF_DEPTH},
    {P_LSRC2, P_LFO2 + LF_DEST, P_LFO2 + LF_DEPTH},
    {P_LS3SRC, P_LS3DEST, P_LS3DEPTH},
    {P_LS4SRC, P_LS4DEST, P_LS4DEPTH},
};
/* the slot (0..3) parameter id belongs to, its field in *f; -1 none */
static int lfo_slot_of(uint32_t id, uint32_t *f)
{
    uint32_t s, k;
    for (s = 0; s < LS_N; s++)
        for (k = 0; k < 3u; k++)
            if (LS_ID[s][k] == id) {
                *f = k;
                return (int)s;
            }
    return -1;
}
/* an LFO's own knob or a DEST slot's: a change may turn modulation on / off (midi_learn.c ml_set) */
static int lfo_own(uint32_t id) { return (id >= P_LFO1 && id < P_LFO2 + LF_N) || (id >= P_LSRC1 && id <= P_LS4DEPTH); }

/* DEST -> the knob an LFO writes; R.TUN (11) writes no knob: the resonator's fine pitch (lfo_track);
 * F.CUT / F.RES (17, 18): FILTER's CUT / RESO (filter.c); 19..27 (appended: SRR, DST, CHO, DLY, REV, the INSERT's MIX,
 * its A B C) the knobs by name. All are read per block (insert.c, fx.c mix_part), so the modulation reaches the DSP */
static uint32_t lfo_dest_param(uint32_t dest)
{
    return dest >= 1u && dest <= 8u ? P_E0 + dest - 1u : dest == 9u ? (uint32_t)P_LEVEL : dest == 10u ? (uint32_t)P_PAN
         : dest >= 12u && dest <= 16u ? P_RDECAY + dest - 12u : dest == 17u ? (uint32_t)P_FCUT
         : dest == 18u ? (uint32_t)P_FRESO : dest == 19u ? (uint32_t)P_SRR : dest >= 20u && dest <= 23u ? P_DIST + dest - 20u
         : dest == 24u ? (uint32_t)P_IMIX : dest >= 25u && dest <= 27u ? P_IA + dest - 25u : 0xFFu;
}

#if GRIND_NATIVE
/* BE06 MOVE: the knobs whose LFO contribution MOVE scales (a positive list; R.TUN, which writes no knob, is scaled in
 * lfo_track). Continuous knobs only: the generic FM voice's TUNE MOD INDEX MDEC DCY FBK (not RATIO E3, a ratio table, nor VEL
 * E7), LEVEL PAN, the resonator's DECAY MIX TONE POS and STRCT on STRNG / PIPE / MODAL (not CHORD's chord type), FILTER CUT RESO,
 * SRR, the sends, the INSERT's MIX and its A B C for the type it runs unambiguously: the drives and swept ones, SINE, CRUSH's
 * LPF (not BITS / RATE, steps). Anything else keeps the legacy contribution at every MOVE. */
static int lfo_move_ok(const track_t *t, uint32_t pid)
{
    if (pid >= P_E0 && pid <= P_E7)
        return t->p[P_MODEL] == DM_FM && pid != P_E3 && pid != P_E7;
    if (pid == P_RSTRCT)
        return t->p[P_RMODEL] == RS_STRNG || t->p[P_RMODEL] == RS_PIPE || t->p[P_RMODEL] == RS_MODAL;
    if (pid >= P_IA && pid <= P_IC) {
        int ty = ins_eff_type((uint32_t)(t - trk));
        return ty > IT_OFF && (ty != IT_CRUSH || pid == P_IC);
    }
    return pid == P_LEVEL || pid == P_PAN || pid == P_RDECAY || pid == P_RMIX || pid == P_RTONE || pid == P_RPOS ||
           pid == P_FCUT || pid == P_FRESO || pid == P_SRR || (pid >= P_DIST && pid <= P_REV) || pid == P_IMIX;
}

static __attribute__((noinline)) uint32_t lfo_sync_fraction(uint32_t period96)
{
    /* floor(UINT32_MAX * 96 / period96) with 32-bit divides. With a fractional period, ticks <= 144
     * and a beat is at most 66150 samples (40 BPM), so remainder * 96 fits. */
    uint32_t whole = UINT32_MAX / period96;
    uint32_t remainder = UINT32_MAX - whole * period96;
    return whole * 96u + remainder * 96u / period96;
}
#endif

static uint32_t lfo_inc(const int16_t *q)
{
    uint32_t v = (uint32_t)clamp(q[LF_RATE], 0, 127), mode = (uint32_t)clamp(q[LF_MODE], 0, 2);
    if (mode == LM_HZ)
        return LR_HZ_INC[v];
    if (mode == LM_TIME)
        return LR_TIME_INC[v];
    {
        uint32_t spq = beat_samples();                    /* samples a quarter note (the clock's when following) */
        uint32_t period96 = spq * LFO_SYNC_TICKS[v * 17u / 128u];
#if GRIND_NATIVE
        if (period96 % 96u)
            return lfo_sync_fraction(period96);
#endif
        return 0xFFFFFFFFu / (period96 / 96u);
    }
}

/* sine through a gain k (Q4, 16 = 1.0) and a clip: k 16 = sine .. ~616 = a square with softened edges */
static int32_t lfo_clipsine(uint32_t ph, int32_t k) { return clamp(sine_i(ph) * k >> 4, -32767, 32767); }

/* a ramp 0..32767 bent by t (0 straight .. 127 = the curve c) and mapped to -32767 .. 32767 */
static int32_t lfo_bend(int32_t x, int32_t c, int32_t t) { return 2 * (x + t * (c - x) / 127) - 32767; }

static int32_t lfo_shape(uint32_t wave, int32_t morph, uint32_t ph)
{
    int32_t m = clamp(morph, 0, 127), x = (int32_t)(ph >> 17), x2 = x * x >> 15;   /* x: 0 .. 32767 */
    switch (wave) {
    case LW_SQUARE:
        return lfo_clipsine(ph, 16 + (127 - m) * (127 - m) * 600 / 16129);
    case LW_SINE:
        return lfo_clipsine(ph, 16 + m * m * 600 / 16129);
    case LW_SAW:
        return lfo_bend(x, x2, m);
    case LW_RSAW:
        return -lfo_bend(x, x2, m);
    case LW_EXPUP:
        return lfo_bend(x, x2 * x2 >> 15, m);
    case LW_EXPDN: {
        int32_t r = 32767 - x, r2 = r * r >> 15;
        return lfo_bend(r, r2 * r2 >> 15, m);
    }
    case LW_TRI: {                                   /* tides: the peak at m / 127 of the cycle */
        int32_t p = m * 32767 / 127, y;
        if (p <= 0)
            y = 32767 - x;
        else if (p >= 32767)
            y = x;
        else
            y = x < p ? x * 32767 / p : (32767 - x) * 32767 / (32767 - p);
        return 2 * y - 32767;
    }
    default:
        return 0;                                    /* S&H, WANDER, RWALK: lfo_value (state) */
    }
}

/* ------------------------------------------------------- runtime --- */
/* inside mix_block only: lfo_apply ... lfo_restore (song.lfo_in), a hit in between (drum_hit) re-applies its
 * track. The flag lives in song: a new small global would change the frozen code's global layout (H2). */

static int32_t lfo_rnd(track_t *t)                    /* -32767 .. 32767 */
{
    t->lrng = t->lrng * 1664525u + 1013904223u;
    return clamp((int32_t)(t->lrng >> 16) - 32768, -32767, 32767);
}

/* LFO l's value at its phase (+ PHASE); a new cycle (wrapped) draws the random waves' next point */
static int32_t lfo_value(track_t *t, uint32_t l, int wrapped)
{
    const int16_t *q = &t->p[l ? P_LFO2 : P_LFO1];
    lfo_state_t *s = &t->lfo[l];
    uint32_t wave = (uint32_t)clamp(q[LF_WAVE], 0, LW_COUNT - 1), ph = s->ph + (uint32_t)clamp(q[LF_PHASE], 0, 127) * (1u << 25);
    int32_t m = clamp(q[LF_MORPH], 0, 127), f = (int32_t)(ph >> 17);
    if (wave == LW_SH) {
        if (wrapped) {
            s->from = s->out;
            s->to = lfo_rnd(t);
        }
        return m ? s->from + (int32_t)((int64_t)(s->to - s->from) * clamp(f * 127 / m, 0, 32767) >> 15) : s->to;
    }
    if (wave == LW_WANDER) {                          /* 1 .. 8 smooth segments a cycle (MORPH: speed of change) */
        uint32_t seg = 1u + (uint32_t)m / 16u, sp = ph * seg;
        int32_t sf;
        if (sp < s->sub || wrapped) {
            s->from = s->to;
            s->to = lfo_rnd(t);
        }
        s->sub = sp;
        sf = sine_i((sp >> 17) << 15);                /* sin(pi/2 * frac) */
        return s->from + (int32_t)((int64_t)(s->to - s->from) * (sf * sf >> 15) >> 15);
    }
    if (wave == LW_RWALK) {                           /* a step a cycle, glided; MORPH: step size */
        if (wrapped) {
            int32_t step = 512 + m * 16000 / 127, to = s->to + (int32_t)((int64_t)lfo_rnd(t) * step >> 15);
            s->from = s->to;
            s->to = to > 32767 ? 65534 - to : to < -32767 ? -65534 - to : to;
        }
        return s->from + (int32_t)((int64_t)(s->to - s->from) * f >> 15);
    }
    return lfo_shape(wave, m, ph);
}

/* the LFOs of t in mask (bit l) turned on (DEST and DEPTH set): a PLAY LFO joins the cycle it would be in since PLAY
 * (rare: kept out of the per-block loop) */
static __attribute__((noinline)) void lfo_join(track_t *t, uint32_t mask)
{
    uint32_t l;
    for (l = 0; l < 2u; l++) {
        const int16_t *q = &t->p[l ? P_LFO2 : P_LFO1];
        if ((mask >> l & 1u) && q[LF_TRIG] == LT_PLAY && song.playing) {
            t->lfo[l].ph = song.tick * (uint32_t)CTL * lfo_inc(q);
            t->lfo[l].fresh = 1;
        }
    }
}

/* slot s of t (on) adds its modulation: R.TUN to the resonator's fine pitch, a knob to acc (its place in lpid, saved
 * the first time). Inlined per slot: its ids are constants (direct loads) */
static inline __attribute__((always_inline)) void lfo_slot(track_t *t, uint32_t s, int32_t *acc)
{
    uint32_t dest = (uint32_t)clamp(t->p[LS_ID[s][LS_DEST]], 0, 27), pid, k;
    int32_t m = t->lfo[t->p[LS_ID[s][LS_SRC]] ? 1 : 0].out * clamp(t->p[LS_ID[s][LS_DEPTH]], -64, 64) / 64;
    const param_desc_t *d;
    if (dest == 11u) {                                /* R.TUN: the resonator's fine pitch, smooth (TUNE untouched) */
        t->rfine += m * RS_FINE / 32767;
        return;
    }
    pid = lfo_dest_param(dest);
    if (pid == 0xFFu)
        return;
    d = track_desc(t, pid);
    if (!d->label || d->label[0] == '-' || d->max <= d->min)
        return;                                       /* the engine has no such knob */
    for (k = 0; k < t->lnum && t->lpid[k] != pid; k++)
        ;
    if (k == t->lnum) {
        t->lpid[k] = (uint8_t)pid;
        t->lsave[k] = t->p[pid];
        t->lnum++;
        acc[k] = 0;
    }
    acc[k] += m * (d->max - d->min) / 32767;
}

#define LS_ON(t, s) ((uint32_t)((t)->p[LS_ID[s][LS_DEST]] && (t)->p[LS_ID[s][LS_DEPTH]]) << (s))
#define LS_SRC_BIT(t, s) ((t)->p[LS_ID[s][LS_SRC]] ? 2u : 1u)
/* track t: advance its LFOs by n samples (0: none) and write the knobs its DEST slots modulate, saving their set
 * values. An LFO no slot uses (DEST OFF or DEPTH 0) is not computed (its phase waits); the slots' sums are the same
 * terms, in the same order, as the per-LFO routing before slots (an older project sounds the same) */
static void lfo_track(track_t *t, uint32_t n)
{
    uint32_t l, k, used = LS_ON(t, 0) | LS_ON(t, 1) | LS_ON(t, 2) | LS_ON(t, 3), on;
    int32_t acc[LS_N];
    t->rfine = 0;
    if (!used) {                                      /* no slot on: nothing computed, nothing written */
        t->lon = 0;
        return;
    }
    on = (used & 1u ? LS_SRC_BIT(t, 0) : 0u) | (used & 2u ? LS_SRC_BIT(t, 1) : 0u) |
         (used & 4u ? LS_SRC_BIT(t, 2) : 0u) | (used & 8u ? LS_SRC_BIT(t, 3) : 0u);
    if (on & ~(uint32_t)t->lon)
        lfo_join(t, on & ~(uint32_t)t->lon);
    t->lon = (uint8_t)on;
    for (l = 0; l < 2u; l++) {
        const int16_t *q = &t->p[l ? P_LFO2 : P_LFO1];
        lfo_state_t *st = &t->lfo[l];
        uint32_t old, off = (uint32_t)clamp(q[LF_PHASE], 0, 127) << 25;
        if (!((on >> l) & 1u))
            continue;                                 /* off: costs nothing (its phase waits) */
        old = st->ph;
        st->ph += lfo_inc(q) * n;
        st->out = lfo_value(t, l, (n && st->ph + off < old + off) | st->fresh);   /* a new cycle where PHASE puts it,
                                                                                   * or a restart */
        st->fresh = 0;
    }
    if (used & 1u)                                    /* slot by slot, in order (constant ids) */
        lfo_slot(t, 0, acc);
    if (used & 2u)
        lfo_slot(t, 1, acc);
    if (used & 4u)
        lfo_slot(t, 2, acc);
    if (used & 8u)
        lfo_slot(t, 3, acc);
#if GRIND_NATIVE
    {
        uint32_t mv = be_move;                            /* BE06 MOVE: one byte, read once (the main loop writes it under the guard) */
        if (mv != 100u) {                                 /* (100: the original arithmetic, untouched) */
            t->rfine = be_scale_delta(t->rfine, mv);      /* R.TUN: the slots' summed fine pitch, scaled once */
            for (k = 0; k < t->lnum; k++)
                if (lfo_move_ok(t, t->lpid[k]))
                    acc[k] = be_scale_delta(acc[k], mv);  /* the summed contribution, before the clamp around the set value */
        }
    }
#endif
    for (k = 0; k < t->lnum; k++) {
        const param_desc_t *d = track_desc(t, t->lpid[k]);
        t->lval[k] = (int16_t)clamp(t->lsave[k] + acc[k], d->min, d->max);
        t->p[t->lpid[k]] = t->lval[k];
    }
}

#if GRIND_NATIVE
/* The unclamped sum of what the DEST slots add to knob pid right now (the acc[] lfo_track clamps into lval): the same
 * terms, in slot order, from the LFOs' last output; no state is touched (BE02 resolves a hit's timbre around it). */
static int32_t lfo_delta_unclamped(const track_t *t, uint32_t pid)
{
    const param_desc_t *d = track_desc(t, pid);
    int32_t acc = 0;
    uint32_t s;
    if (!d->label || d->label[0] == '-' || d->max <= d->min)
        return 0;
    for (s = 0; s < LS_N; s++) {
        uint32_t dest = (uint32_t)clamp(t->p[LS_ID[s][LS_DEST]], 0, 27);
        if (!t->p[LS_ID[s][LS_DEST]] || !t->p[LS_ID[s][LS_DEPTH]] || dest == 11u || lfo_dest_param(dest) != pid)
            continue;
        acc += t->lfo[t->p[LS_ID[s][LS_SRC]] ? 1 : 0].out * clamp(t->p[LS_ID[s][LS_DEPTH]], -64, 64) / 64 *
               (d->max - d->min) / 32767;
    }
    return lfo_move_ok(t, pid) ? be_scale_delta(acc, be_move) : acc;   /* BE06 MOVE: the same factor as lfo_track, once */
}
#endif

static void lfo_apply(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        lfo_track(&trk[i], n);
    song.lfo_in = 1;
}

static void lfo_restore_track(track_t *t)
{
    uint32_t k;
    for (k = 0; k < t->lnum; k++)
        t->p[t->lpid[k]] = t->lsave[k];
    t->lnum = 0;
}

static void lfo_restore(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        lfo_restore_track(&trk[i]);
    song.lfo_in = 0;
}

/* a hit of t: its HIT LFOs restart; inside the block the knobs are modulated again from there (the trigger reads
 * them next) */
static void lfo_hit(track_t *t)
{
    uint32_t l, any = 0;
    for (l = 0; l < 2u; l++)
        if (t->p[(l ? P_LFO2 : P_LFO1) + LF_TRIG] == LT_HIT) {
            t->lfo[l].ph = 0;
            t->lfo[l].sub = 0;
            t->lfo[l].fresh = 1;
            any = 1;
        }
    if (any && song.lfo_in) {
        lfo_restore_track(t);
        lfo_track(t, 0);
    }
}

/* PLAY: PLAY LFOs restart, the random sequences too (HIT LFOs' as well); inside the block the knobs are modulated
 * again from there (this block's hits read them next) */
static void lfo_start(void)
{
    uint32_t i, l;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        t->lrng = 0x2545F491u * (i + 1u);
        for (l = 0; l < 2u; l++)
            if (t->p[(l ? P_LFO2 : P_LFO1) + LF_TRIG] != LT_FREE) {
                memset(&t->lfo[l], 0, sizeof t->lfo[l]);
                t->lfo[l].fresh = 1;
                t->lon |= (uint8_t)(1u << l);         /* restarted here: no joining */
            }
        if (song.lfo_in) {
            lfo_restore_track(t);
            lfo_track(t, 0);
        }
    }
}

/* the UI: the knob pid of t is modulated now, at *val (its set value + every slot on it, the LFOs' last block) */
static int lfo_live(const track_t *t, uint32_t pid, int32_t *val)
{
    uint32_t s, hit = 0;
    int32_t sum = 0;
    const param_desc_t *d = track_desc(t, pid);
    for (s = 0; s < LS_N; s++) {
        uint32_t dest = (uint32_t)clamp(t->p[LS_ID[s][LS_DEST]], 0, 27);
        int32_t m = t->lfo[t->p[LS_ID[s][LS_SRC]] ? 1 : 0].out * clamp(t->p[LS_ID[s][LS_DEPTH]], -64, 64) / 64;
        if (!dest || !t->p[LS_ID[s][LS_DEPTH]])
            continue;
        if (pid == P_RTUNE && dest == 11u) {          /* R.TUN: TUNE + the fine offset of the last block */
            hit = 1;
            continue;
        }
        if (pid != P_RTUNE && lfo_dest_param(dest) == pid) {
            hit = 1;
            sum += m * (d->max - d->min) / 32767;
        }
    }
    if (!hit)
        return 0;
#if GRIND_NATIVE
    if (pid != P_RTUNE && lfo_move_ok(t, pid))
        sum = be_scale_delta(sum, be_move);               /* BE06 MOVE: what lfo_track wrote (R.TUN's rfine is scaled already) */
#endif
    *val = pid == P_RTUNE ? clamp(t->p[P_RTUNE] + t->rfine / 256, 24, 96) : clamp(t->p[pid] + sum, d->min, d->max);
    return 1;
}

static int32_t lfo_out(const track_t *t, uint32_t l) { return t->lfo[l & 1u].out; }
