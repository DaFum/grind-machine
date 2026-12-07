/* SPDX-License-Identifier: GPL-3.0-only */
/* BE04 T10: SINE FOLDER, an appended INSERT type (GRIND_NATIVE only). The legacy types' PCM is pinned by FNV-1a hashes
 * taken from the unmodified INSERT before this change (independent of the new code). */
#undef NDEBUG   /* built for GRIND_NATIVE 0 and 1 (the runner's -D) */
#include <assert.h>
#include <math.h>
#include "../drum_host.h"

static int fails;
static const char *mn;
static int check(const char *what, int ok)
{
    printf("%s  %s%s%s\n", ok ? "ok  " : "FAIL", mn ? mn : "", mn ? ": " : "", what);
    if (!ok)
        fails++;
    return ok;
}

#define N 4096u
static uint32_t fnv(const int32_t *p, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++)
        h = (h ^ (uint32_t)p[i]) * 16777619u;
    return h;
}

/* the generic FM voice, two overlapping hits (0 and 1024), the INSERT as given; the track's block into pcm */
static void render(int32_t ty, int32_t a, int32_t b, int32_t c, int32_t mix, int32_t *pcm)
{
    uint32_t f, i;
    host_init();
    old_set_model(&trk[0], DM_FM);
    trk[0].p[P_E5] = 40;
    trk[0].p[P_E6] = 100;
    trk[0].p[P_ITYPE] = (int16_t)ty;
    trk[0].p[P_IA] = (int16_t)a;
    trk[0].p[P_IB] = (int16_t)b;
    trk[0].p[P_IC] = (int16_t)c;
    trk[0].p[P_IMIX] = (int16_t)mix;
    for (f = 0; f < N; f += CTL) {
        if (f == 0 || f == 1024u)
            drum_hit(&trk[0], 100);
        drum_block_begin();
        track_render(&trk[0], blk, CTL);
        track_insert(&trk[0], blk, CTL);              /* (mix_part: after DIST) */
        for (i = 0; i < CTL; i++)
            pcm[f + i] = blk[i];
    }
}

static int32_t pcm[N], pcm2[N];

/* ty a b c mix: the legacy knobs per type, taken from the INSERT before BE04 */
static const int32_t LEG[8][5] = {
    {IT_SOFT, 64, 96, 96, 127}, {IT_HARD, 90, 96, 96, 127}, {IT_FOLD, 100, 96, 96, 127}, {IT_FUZZ, 80, 60, 96, 127},
    {IT_CRUSH, 40, 64, 96, 127}, {IT_PHASER, 64, 96, 96, 127}, {IT_FLANGER, 64, 96, 96, 127}, {IT_CHORUS, 64, 96, 96, 127},
};
static const uint32_t LEG_HASH[8] = {3994285993u, 3894514904u, 1596439878u, 2767282284u, 2310621281u, 3792262746u, 35207348u, 2681497228u};

#if GRIND_NATIVE
/* the independent reference: sin in double (the cycle's fraction from the gains' definition, not the firmware's code) */
static double ref_f(int32_t v, int32_t a, int32_t b, int32_t c)
{
    double fold = 1.0 + 3.0 * a / 127.0;
    double sym = (b - 64) * 16.0 / 4096.0;                 /* +-0.246 */
    double g = fold * (v >= 0 ? 1.0 + sym : 1.0 - sym);
    double bias = (c - 64) / 256.0;                         /* cycles: +-quarter */
    double cyc = (double)v * g / 131072.0;
    return (sin(2.0 * M_PI * (cyc + bias)) - sin(2.0 * M_PI * bias)) / 2.0 * 32767.0;
}

static void shape_cases(void)
{
    static const int32_t K[3] = {0, 64, 127};
    uint32_t ia, ib, ic, bad0 = 0, badref = 0, badpk = 0, n = 0;
    int32_t v, worst = 0, peak = 0;
    for (ia = 0; ia < 3u; ia++)
        for (ib = 0; ib < 3u; ib++)
            for (ic = 0; ic < 3u; ic++) {
                sine_k_t k;
                int32_t a = K[ia], b = K[ib], c = K[ic];
                ins_sine_k(&k, a, b, c);
                if (ins_sine_f(&k, 0) != 0)
                    bad0++;
                for (v = -230000; v <= 230000; v += 97) {
                    int32_t y = ins_sine_f(&k, v), e;
                    double r = ref_f(v, a, b, c);
                    e = (int32_t)fabs((double)y - r);
                    if (v > -65536 && v < 65536 && e > worst)
                        worst = e;
                    if (e > 8 + (int32_t)(30.0 * fabs((double)v * (1.0 + 3.0 * a / 127.0) * 1.25 / 131072.0)))
                        badref++;                        /* (the gains are Q12: their rounding grows with the cycles) */
                    if (y > peak) peak = y;
                    if (-y > peak) peak = -y;
                    if (y > 32767 || y < -32767)
                        badpk++;
                    n++;
                }
            }
    check("f(0) == 0 exactly for FOLD / SYMM / BIAS at min, centre and max", bad0 == 0);
    check("the shape follows an independent double-precision sine (within 8 + 30 per cycle of the Q12 gain rounding) over the whole input range", badref == 0);
    printf("     worst error %d, %u points, peak %d\n", worst, n, peak);
    check("the output never leaves +-32767 (no overflow at the extremes)", badpk == 0);
    check("the shape reaches full scale: it is a fold, not a dead zone", peak > 32000);
}

static void shape_folds(void)
{
    sine_k_t k0, k1;
    int32_t v, prev, dir, turns0 = 0, turns1 = 0, last;
    ins_sine_k(&k0, 0, 64, 64);
    ins_sine_k(&k1, 127, 64, 64);
    prev = ins_sine_f(&k0, -32768);
    last = 0;
    for (v = -32768 + 64; v <= 32768; v += 64) {
        int32_t y = ins_sine_f(&k0, v);
        dir = y > prev ? 1 : y < prev ? -1 : 0;
        if (dir && last && dir != last)
            turns0++;
        if (dir)
            last = dir;
        prev = y;
    }
    prev = ins_sine_f(&k1, 0);
    last = 0;
    for (v = 64; v <= 32768; v += 64) {
        int32_t y = ins_sine_f(&k1, v);
        dir = y > prev ? 1 : y < prev ? -1 : 0;
        if (dir && last && dir != last)
            turns1++;
        if (dir)
            last = dir;
        prev = y;
    }
    check("FOLD 0 is monotonic over a voice's full scale (a gentle curve)", turns0 == 0);
    check("FOLD 127 folds: the curve turns back inside a full-scale swing", turns1 >= 1);
    {
        sine_k_t ka, kb;
        ins_sine_k(&ka, 64, 0, 64);
        ins_sine_k(&kb, 64, 127, 64);
        check("SYMM sets unequal positive and negative gains (extremes differ in both directions)",
              ins_sine_f(&ka, 20000) != ins_sine_f(&kb, 20000) && ins_sine_f(&ka, -20000) != ins_sine_f(&kb, -20000));
        check("SYMM centre is odd: f(-v) == -f(v) with BIAS centre", ins_sine_f(&k0, 9000) == -ins_sine_f(&k0, -9000));
    }
}

static void legacy_is_exact(void)
{
    uint32_t t;
    check("the old IDs stay: OFF..CHORUS == 0..8, SINE is appended as 9, IT_N 10",
          IT_OFF == 0 && IT_SOFT == 1 && IT_HARD == 2 && IT_FOLD == 3 && IT_FUZZ == 4 && IT_CRUSH == 5 && IT_PHASER == 6 &&
              IT_FLANGER == 7 && IT_CHORUS == 8 && IT_SINE == 9 && IT_N == 10);
    for (t = 0; t < 8u; t++) {
        render(LEG[t][0], LEG[t][1], LEG[t][2], LEG[t][3], LEG[t][4], pcm);
        check("legacy type: the PCM equals the pinned pre-change hash", fnv(pcm, N) == LEG_HASH[t]);
    }
}

/* a steady tone through the real insert, wet fully up: the output is the shape of the input (an independent double sine of
 * it), not a swept effect's: the dispatcher reaches the SINE loop */
static void routes_to_the_shape(void)
{
    uint32_t f, i, n = 0;
    double e2 = 0, r2 = 0;
    host_init();
    trk[0].p[P_ITYPE] = IT_SINE;
    trk[0].p[P_IA] = 80;
    trk[0].p[P_IB] = 64;
    trk[0].p[P_IC] = 64;
    trk[0].p[P_IMIX] = 127;
    for (f = 0; f < 120u; f++) {
        int32_t x[CTL];
        for (i = 0; i < CTL; i++)
            blk[i] = x[i] = (int32_t)(14000.0 * sin(2.0 * M_PI * 0.02 * (double)(f * CTL + i)));
        track_insert(&trk[0], blk, CTL);
        if (f < 60u)
            continue;                                    /* (the wet fade-in and the filters settle) */
        for (i = 0; i < CTL; i++) {
            double r = ref_f(x[i], 80, 64, 64), d = (double)blk[i] - r;
            e2 += d * d;
            r2 += r * r;
            n++;
        }
    }
    printf("     tone through the insert: error %.1f %% of the reference (%u samples)\n", 100.0 * sqrt(e2 / r2), n);
    check("a tone through the real insert is the sine shape of it (error under 6 % rms)", n > 1000 && sqrt(e2 / r2) < 0.06);
}

static void render_cases(void)
{
    uint32_t i;
    int32_t pk = 0;
    render(IT_OFF, 64, 64, 64, 127, pcm);
    render(IT_SINE, 64, 64, 64, 0, pcm2);
    check("SINE with MIX 0: the dry track, bit for bit", memcmp(pcm, pcm2, sizeof pcm) == 0);
    render(IT_SINE, 100, 90, 30, 127, pcm2);
    check("SINE with MIX 127 changes the sound", memcmp(pcm, pcm2, sizeof pcm) != 0);
    for (i = 0; i < N; i++) {
        if (pcm2[i] > pk) pk = pcm2[i];
        if (-pcm2[i] > pk) pk = -pcm2[i];
    }
    check("SINE is alive and bounded", pk > 1000 && pk < 600000);
    /* exact zero from rest at high wet and a big BIAS: no pulse from the static offset */
    {
        uint32_t f, bad = 0;
        host_init();
        trk[0].p[P_ITYPE] = IT_SINE;
        trk[0].p[P_IA] = 127;
        trk[0].p[P_IB] = 127;
        trk[0].p[P_IC] = 127;
        trk[0].p[P_IMIX] = 127;
        for (f = 0; f < 64u; f++) {
            memset(blk, 0, sizeof blk);
            track_insert(&trk[0], blk, CTL);
            for (i = 0; i < CTL; i++)
                bad += blk[i] != 0;
        }
        check("digital silence in: exactly zero out at FOLD/SYMM/BIAS max, MIX max (no self-made impulse)", bad == 0);
        trk[0].p[P_IC] = 0;
        for (f = 0; f < 64u; f++) {
            memset(blk, 0, sizeof blk);
            track_insert(&trk[0], blk, CTL);
            for (i = 0; i < CTL; i++)
                bad += blk[i] != 0;
        }
        check("... and with BIAS min", bad == 0);
    }
}


/* the full decay: a signal, then long digital silence. The insert must come back to exact zero (no limit cycle, no
 * residual DC) and stay there; and the largest legal inputs (the low-cut's +-230000 clamp, the extremes of FOLD / SYMM /
 * BIAS, every sign pattern) must stay bounded with no overflow (the sanitizer builds trap it). */
static int32_t run_blocks(int pattern, int32_t amp, uint32_t blocks, int32_t *peak)
{
    uint32_t f, i, last_nonzero = 0;
    int32_t pk = 0;
    for (f = 0; f < blocks; f++) {
        for (i = 0; i < CTL; i++) {
            int32_t v = 0;
            if (pattern == 1)                              /* full-scale square, the fastest sign changes */
                v = ((f * CTL + i) & 1u) ? amp : -amp;
            else if (pattern == 2)                         /* full-scale DC step (stays at the extreme) */
                v = amp;
            else if (pattern == 3)                         /* slow full-scale square */
                v = (((f * CTL + i) >> 5) & 1u) ? amp : -amp;
            blk[i] = v;
        }
        track_insert(&trk[0], blk, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t o = blk[i] < 0 ? -blk[i] : blk[i];
            if (o > pk) pk = o;
            if (blk[i] != 0) last_nonzero = f;
        }
    }
    if (peak) *peak = pk;
    return (int32_t)last_nonzero;
}

static void decay_and_extremes(void)
{
    static const int32_t K[3] = {0, 64, 127};
    static const int32_t AMP[4] = {1, 32767, 230000, (1 << 22) - 1};   /* Q15 full scale, the low cut's clamp, and the widest input the shared (x << 8) low-cut state of every drive defines */
    uint32_t ai, bi, ci, pat, am, cases = 0, bounded = 0, silent = 0, to_zero = 0, worst_tail = 0;
    for (ai = 0; ai < 3u; ai++)
        for (bi = 0; bi < 3u; bi++)
            for (ci = 0; ci < 3u; ci++)
                for (pat = 1; pat <= 3u; pat++)
                    for (am = 0; am < 4u; am++) {
                        int32_t pk = 0, tail;
                        host_init();
                        trk[0].p[P_ITYPE] = IT_SINE;
                        trk[0].p[P_IA] = (int16_t)K[ai];
                        trk[0].p[P_IB] = (int16_t)K[bi];
                        trk[0].p[P_IC] = (int16_t)K[ci];
                        trk[0].p[P_IMIX] = 127;
                        run_blocks((int)pat, AMP[am], 256u, &pk);
                        cases++;
                        bounded += pk <= AMP[am] + 65536;  /* the dry input (the MIX ramps in) plus a wet of +-32767: nothing blows up */
                        tail = run_blocks(0, 0, 8192u, NULL);   /* then 8192 blocks of digital silence */
                        silent += tail < 8192 - 1;        /* the last block is exactly zero */
                        to_zero += tail < 4096;            /* and it was already zero by the middle (the whole decay is in the first half) */
                        if ((uint32_t)tail > worst_tail) worst_tail = (uint32_t)tail;
                    }
    printf("     (%u cases, worst decay %u blocks)\n", cases, worst_tail);
    check("extremes (FOLD/SYMM/BIAS 0/64/127, +-1..2^22-1, square/DC/slow) stay bounded", bounded == cases);
    check("after a signal and 8192 blocks of silence, the output is exactly zero", silent == cases);
    check("... and it was zero by block 4096 (the decay is finished, not a limit cycle)", to_zero == cases);
}

/* the real mixer lifecycle (fx.c mix_part): a hit, the voice ends, the track's 64-block tail runs out and the mixer stops
 * calling the insert. The SINE's filters must rest at zero then (not part-settled until the next hit), the cut must be
 * inaudible, and a hit after a long silence must start from that rest. */
static void mixer_tail(void)
{
    uint32_t f, i, last_nz = 0, stopped = 0;
    int32_t cut = 0, pk = 0;
    host_init();
    old_set_model(&trk[0], DM_FM);
    trk[0].p[P_E5] = 40;
    trk[0].p[P_E6] = 100;
    trk[0].p[P_ITYPE] = IT_SINE;
    trk[0].p[P_IA] = 127;
    trk[0].p[P_IB] = 127;
    trk[0].p[P_IC] = 127;
    trk[0].p[P_IMIX] = 127;
    trk[0].p[P_DIST] = 0;
    trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    drum_hit(&trk[0], 100);
    for (f = 0; f < 6000u; f++) {
        int32_t m = 0;
        memset(mix_l, 0, sizeof mix_l);
        memset(mix_r, 0, sizeof mix_r);
        drum_block_begin();
        mix_part(&trk[0], CTL, NTRK);
        for (i = 0; i < CTL; i++) {
            int32_t a = mix_l[i] < 0 ? -mix_l[i] : mix_l[i];
            if (a > m) m = a;
        }
        if (m > pk) pk = m;
        if (m) { last_nz = f; cut = m; }
        if (!stopped && !trk[0].tail && f > 8u)
            stopped = f;
    }
    printf("     (mixer: peak %d, last sound block %u, tail expired at %u, last block's peak %d, hp %d dc %d)\n", pk, last_nz, stopped, cut, ins[0].hp, ins[0].dc);
    check("the mixer's tail expired in the run", stopped && stopped < 6000u);
    check("... and the SINE's low cut and DC blocker rest at exactly zero then (nothing part-settled kept)", ins[0].hp == 0 && ins[0].dc == 0);
    check("... the last audible block is a tiny fraction of the hit (the cut at the tail's end is inaudible)", pk > 0 && cut * 1000 < pk);
    /* the next hit after the long silence: it starts from that rest (hp, dc zero), keeps the insert as selected (wet at its
     * target, the latched knobs) and sounds like the first one */
    {
        int32_t pk2 = 0, w0 = ins[0].w;
        uint8_t k0 = ins[0].sk[0];
        drum_hit(&trk[0], 100);
        for (f = 0; f < 60u; f++) {
            int32_t m = 0;
            memset(mix_l, 0, sizeof mix_l);
            drum_block_begin();
            mix_part(&trk[0], CTL, NTRK);
            for (i = 0; i < CTL; i++) {
                int32_t a = mix_l[i] < 0 ? -mix_l[i] : mix_l[i];
                if (a > m) m = a;
            }
            if (m > pk2) pk2 = m;
        }
        check("the next hit keeps the wet and the knobs and sounds like the first (no stale state, no lost insert)",
              w0 == ins[0].w && ins[0].sk[0] == k0 && w0 > 0 && pk2 * 4 > pk && pk2 < pk * 4);
    }
}

/* the outgoing SINE keeps ITS A B C while it fades: changing TYPE and the three knobs together must not change what the
 * fade-out block sounds like. The two runs differ only in the knobs after the switch. */
static void outgoing_keeps_its_knobs(void)
{
    uint32_t run, f, i, diff = 0, tail_diff = 0;
    int32_t out[2][64 * 4];
    for (run = 0; run < 2u; run++) {
        host_init();
        trk[0].p[P_ITYPE] = IT_SINE;
        trk[0].p[P_IA] = 110;
        trk[0].p[P_IB] = 20;
        trk[0].p[P_IC] = 100;
        trk[0].p[P_IMIX] = 127;
        for (f = 0; f < 64u; f++) {                       /* sine in, wet fully up */
            for (i = 0; i < CTL; i++)
                blk[i] = (int32_t)(20000.0 * sin(0.07 * (double)(f * CTL + i)));
            track_insert(&trk[0], blk, CTL);
        }
        trk[0].p[P_ITYPE] = IT_CRUSH;                     /* the switch: SINE fades out, CRUSH not yet running */
        if (run) {
            trk[0].p[P_IA] = 3;
            trk[0].p[P_IB] = 120;
            trk[0].p[P_IC] = 5;
        }
        for (f = 0; f < 4u; f++) {
            for (i = 0; i < CTL; i++)
                blk[i] = (int32_t)(20000.0 * sin(0.07 * (double)((64 + f) * CTL + i)));
            track_insert(&trk[0], blk, CTL);
            for (i = 0; i < CTL; i++)
                out[run][f * CTL + i] = blk[i];
        }
    }
    for (i = 0; i < 4u * CTL; i++)
        diff += out[0][i] != out[1][i];
    check("the fade-out of SINE ignores the new knob values (latched A/B/C)", diff == 0);
    (void)tail_diff;
}

static void type_changes(void)
{
    uint32_t f, i, bad = 0, nz = 0;
    int32_t ty_list[4] = {IT_CRUSH, IT_PHASER, IT_OFF, IT_FOLD};
    uint32_t t;
    for (t = 0; t < 4u; t++) {
        host_init();
        trk[0].p[P_ITYPE] = IT_SINE;
        trk[0].p[P_IMIX] = 127;
        trk[0].p[P_IA] = 90;
        trk[0].p[P_IB] = 80;
        trk[0].p[P_IC] = 50;
        for (f = 0; f < 200u; f++) {
            if (f == 40u) trk[0].p[P_ITYPE] = (int16_t)ty_list[t];
            if (f == 120u) trk[0].p[P_ITYPE] = IT_SINE;
            for (i = 0; i < CTL; i++)
                blk[i] = (int32_t)(18000.0 * sin(0.05 * (double)(f * CTL + i)));
            track_insert(&trk[0], blk, CTL);
            for (i = 0; i < CTL; i++) {
                if (blk[i] > 600000 || blk[i] < -600000)
                    bad++;
                nz += blk[i] != 0;
            }
        }
    }
    check("quick type changes SINE <-> CRUSH / PHASR / OFF / FOLD stay bounded and alive", bad == 0 && nz > 1000);
    /* SINE -> OFF, silence: the insert comes to rest with no residual wet on the next block */
    host_init();
    trk[0].p[P_ITYPE] = IT_SINE;
    trk[0].p[P_IMIX] = 127;
    for (f = 0; f < 32u; f++) {
        for (i = 0; i < CTL; i++)
            blk[i] = (int32_t)(20000.0 * sin(0.2 * (double)(f * CTL + i)));
        track_insert(&trk[0], blk, CTL);
    }
    trk[0].p[P_ITYPE] = IT_OFF;
    for (f = 0; f < 80u; f++) {                          /* (the fade-out runs, then the insert is off) */
        for (i = 0; i < CTL; i++)
            blk[i] = 0;
        track_insert(&trk[0], blk, CTL);
    }
    trk[0].p[P_ITYPE] = IT_SINE;                         /* back in: from rest, no stale filter, DC or latch */
    trk[0].p[P_IA] = 127;
    trk[0].p[P_IC] = 127;
    for (f = 0; f < 8u; f++) {
        memset(blk, 0, sizeof blk);
        track_insert(&trk[0], blk, CTL);
        for (i = 0; i < CTL; i++)
            bad += blk[i] != 0;
    }
    check("SINE -> OFF -> SINE from silence: exactly zero, no residual state from the earlier run", bad == 0);
}

static void descriptors(void)
{
    const param_desc_t *da, *db, *dc;
    trk[0].p[P_ITYPE] = IT_SINE;
    da = track_desc(&trk[0], P_IA);
    db = track_desc(&trk[0], P_IB);
    dc = track_desc(&trk[0], P_IC);
    check("the TYPE knob has the appended name", TP[P_ITYPE].max == IT_SINE && strcmp(N_ITYPE[IT_SINE], "SINE") == 0);
    check("A B C name FOLD SYMM BIAS, 0..127, centred defaults for SYMM and BIAS",
          strcmp(da->label, "FOLD") == 0 && strcmp(db->label, "SYMM") == 0 && strcmp(dc->label, "BIAS") == 0 &&
              da->min == 0 && da->max == 127 && db->min == 0 && db->max == 127 && dc->min == 0 && dc->max == 127 &&
              db->def == 64 && dc->def == 64);
    trk[0].p[P_ITYPE] = IT_CHORUS;
    check("CHORUS keeps RATE DEPTH FDBK (SINE is not routed as a swept effect)",
          strcmp(track_desc(&trk[0], P_IA)->label, "RATE") == 0 && strcmp(track_desc(&trk[0], P_IC)->label, "FDBK") == 0);
}

#endif

/* GRIND_NATIVE 0: the INSERT is the upstream one: nine types, no SINE, the same PCM as before this change */
#if !GRIND_NATIVE
static void native0_is_upstream(void)
{
    uint32_t t;
    check("native 0: IT_N is 9 and TYPE's last value is CHOR", IT_N == 9 && TP[P_ITYPE].max == 8 &&
          strcmp(N_ITYPE[8], "CHOR") == 0);
    for (t = 0; t < 8u; t++) {
        render(LEG[t][0], LEG[t][1], LEG[t][2], LEG[t][3], LEG[t][4], pcm);
        check("native 0: the legacy type's PCM equals the pinned pre-change hash", fnv(pcm, N) == LEG_HASH[t]);
    }
    trk[0].p[P_ITYPE] = 8;
    check("native 0: A B C of the last type are still RATE DEPTH FDBK", strcmp(track_desc(&trk[0], P_IA)->label, "RATE") == 0);
}
#endif

int main(int argc, char **argv)
{
    if (argc > 1) {                                      /* the baseline taken on the unmodified INSERT */
        uint32_t k;
        for (k = 0; k < 8u; k++) {
            render(LEG[k][0], LEG[k][1], LEG[k][2], LEG[k][3], LEG[k][4], pcm);
            printf("%uu, ", fnv(pcm, N));
        }
        printf("\n");
        return 0;
    }
#if !GRIND_NATIVE
    native0_is_upstream();
#else
    mn = "shape";
    shape_cases();
    shape_folds();
    mn = "legacy";
    legacy_is_exact();
    mn = "render";
    routes_to_the_shape();
    render_cases();
    outgoing_keeps_its_knobs();
    type_changes();
    decay_and_extremes();
    mixer_tail();
    mn = "params";
    descriptors();
#endif
    printf("%s\n", fails ? "FAILED" : "all ok");
    return fails ? 1 : 0;
}
