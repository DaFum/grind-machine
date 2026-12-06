/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* The whole FX chain (fx.c mix_block: the tracks' DIST / INSERT / FILTER / RESON, the sends to chorus, delay and reverb,
 * COMP, the master level, DC block, limiter, soft clip) at reachable extremes and under fast parameter changes.
 * Every global FX knob and every track insert knob takes values from its own legal range (TP / GP) - the corners half the
 * time, anything else the other half - and changes between blocks while all 8 tracks are hit hard. Built with
 * -fsanitize=signed-integer-overflow (and ASan): an arithmetic overflow, an out-of-line access or a state that leaves
 * its range aborts the run, and that holds before the master limiter and soft clip as much as after them (the sanitizer sees
 * the arithmetic, not the clipped result). The output itself must stay inside int16. */
#include "drum_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

static uint32_t rng_s;
static uint32_t rnd(void)
{
    rng_s = rng_s * 1664525u + 1013904223u;
    return rng_s >> 8;
}

static int16_t pick(const param_desc_t *d)             /* a legal value: a corner or the middle of nowhere */
{
    uint32_t r = rnd();
    if (r % 3u == 0u)
        return d->min;
    if (r % 3u == 1u)
        return d->max;
    return (int16_t)(d->min + (int32_t)(rnd() % (uint32_t)(d->max - d->min + 1)));
}

static const int GFX[] = {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX, G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH, G_CSRC, G_CTHR,
                          G_CRAT, G_CREL, G_CATK, G_CKNEE, G_CMKUP, G_CGHOST, G_RTYPE, G_DMODE, G_BPM, G_SWING};
static const int TFX[] = {P_LEVEL, P_PAN, P_DIST, P_CHOR, P_DLY, P_REV, P_FTYPE, P_FCUT, P_FRESO, P_FENV, P_FDEC, P_SRR,
                          P_ITYPE, P_IA, P_IB, P_IC, P_IMIX, P_RTUNE, P_RDECAY, P_RMIX, P_RTONE, P_RSTRCT, P_RPOS, P_RKEY,
                          P_DUCK};

static int32_t peak_wet, peak_env;                     /* measured, not asserted: docs/grind/fx-bounds.md */

static uint32_t run(uint32_t seed, uint32_t blocks, uint32_t every, int32_t *peak_out)
{
    static const uint32_t MD[8] = {DM_K909, DM_SMPL, DM_HNOIS, DM_RIM, DM_TOM, DM_K909, DM_HNOIS, DM_SMPL};
    uint32_t b, k, i, bad = 0;
    int32_t peak = 0;
    rng_s = seed;
    host_init();
    for (k = 0; k < NTRK; k++) {
        old_set_model(&trk[k], MD[k]);
        trk[k].p[P_LEVEL] = 127;
        trk[k].p[P_SRC] = 0;
    }
    song.master_q12 = 4096u;
    for (b = 0; b < blocks; b++) {
        if (b % every == 0u) {                          /* the knobs jump, all at once */
            for (i = 0; i < sizeof GFX / sizeof GFX[0]; i++)
                song.g[GFX[i]] = pick(&GP[GFX[i]]);
            for (k = 0; k < NTRK; k++) {
                for (i = 0; i < sizeof TFX / sizeof TFX[0]; i++)
                    trk[k].p[TFX[i]] = pick(&TP[TFX[i]]);
                trk[k].p[P_RMODEL] = RS_OFF;            /* RESON: the caps (4 tracks, 2 CHORD, 2 MODAL) */
                if (k < 4u)
                    trk[k].p[P_RMODEL] = (int16_t)(rnd() % 3u + (k == 0u && rnd() % 2u ? 2u : 0u) + (k == 1u && rnd() % 2u ? 3u : 0u));
                if (trk[k].p[P_RMODEL] > RS_MODAL)
                    trk[k].p[P_RMODEL] = RS_STRNG;
            }
            song.master_q12 = rnd() % 2u ? 4096u : rnd() % 4097u;
        }
        if (b % 11u == 0u)
            for (k = 0; k < NTRK; k++)
                drum_hit(&trk[k], 127);
        mix_block(mixo, CTL);
        for (i = 0; i < CTL; i++)
            if (abs(wet[i]) > peak_wet)
                peak_wet = abs(wet[i]);
        if (lim_env > peak_env)
            peak_env = lim_env;
        for (i = 0; i < 2u * CTL; i++) {
            int32_t v = mixo[i] < 0 ? -mixo[i] : mixo[i];
            if (v > peak)
                peak = v;
            if (v > 32767)
                bad++;
        }
    }
    *peak_out = peak;
    return bad;
}

int main(void)
{
    uint32_t s, bad = 0, seeds_run = 0;
    int32_t peak = 0, pk, loud = 0;
    for (s = 1; s <= 6u; s++) {
        uint32_t every = s % 2u ? 1u : 40u;              /* a new setting every block / every 40 blocks */
        bad += run(0x9e3779b1u * s, 1500u, every, &pk);
        if (pk > peak)
            peak = pk;
        if (pk > 8000)
            loud++;
        seeds_run++;
    }
    printf("     FX bounds: %u runs of 1500 blocks, loudest output sample %d, %u over the int16 range\n", seeds_run, peak, bad);
    printf("     FX bounds, measured: peak |wet| %d, peak limiter envelope %d (LIM_T %d)\n", peak_wet, peak_env, LIM_T);
    check("FX bounds: every run's output stays inside the int16 range", bad == 0u);
    check("FX bounds: the runs were loud (a silent chain proves nothing)", loud >= 3);
    printf("%s\n", fails ? "fx_bounds_test: FAILED" : "fx_bounds_test: all passed");
    return fails != 0;
}
