/* SPDX-License-Identifier: GPL-3.0-only */
/* BE03 T08: BRUTAL PERC, four latched FM modes on the generic FM model (METAL GROWL CHAOS NOISE). The legacy PCM is pinned
 * by an FNV-1a hash taken from the unmodified FM render before this change (independent of the new code). */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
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
#define LEGACY_HASH_A 374607295u   /* FNV-1a of the unmodified FM render (CA, 2 hits), taken before BE03 */

typedef struct { int16_t tune, ratio, sweep, fbk, mdec; } cfg_t;
static const cfg_t CA = {0, 6, 40, 100, 60};         /* high feedback, sweep, mid ratio: the busy case */

static uint32_t fnv(const int32_t *p, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++)
        h = (h ^ (uint32_t)p[i]) * 16777619u;
    return h;
}

static void setup(const cfg_t *c)
{
    host_init();
    old_set_model(&trk[0], DM_FM);
    trk[0].p[P_E0] = c->tune;
    trk[0].p[P_E3] = c->ratio;
    trk[0].p[P_E5] = c->sweep;
    trk[0].p[P_E6] = c->fbk;
    trk[0].p[P_E4] = c->mdec;
}

/* two overlapping hits (the second one 1024 samples after the first), mode/brut latched at each hit */
static void capture(const cfg_t *c, uint8_t mode, uint8_t brut, int32_t *pcm, int32_t *peak)
{
    uint32_t f, i;
    int32_t pk = 0;
    setup(c);
    be_act[0].mode = mode;
    be_act[0].brutal = brut;
    for (f = 0; f < N; f += CTL) {
        if (f == 0 || f == 1024u)
            drum_hit(&trk[0], 100);
        drum_block_begin();
        track_render(&trk[0], blk, CTL);
        for (i = 0; i < CTL; i++) {
            pcm[f + i] = blk[i];
            if (blk[i] > pk) pk = blk[i];
            if (-blk[i] > pk) pk = -blk[i];
        }
    }
    if (peak)
        *peak = pk;
}

static int32_t ref[N], pcm[N], pcm2[N];
static const char *const MN[BE_MODE_N] = {"OFF", "METAL", "GROWL", "CHAOS", "NOISE"};

static void legacy_is_exact(void)
{
    uint32_t m;
    capture(&CA, BE_OFF, 127, ref, 0);
    check("legacy: the FM render is audible", fnv(ref, N) != 2166136261u);
    printf("     legacy hash %u\n", fnv(ref, N));
    check("legacy: OFF equals the pinned pre-change PCM", fnv(ref, N) == LEGACY_HASH_A);
    for (m = BE_METAL; m < BE_MODE_N; m++) {
        capture(&CA, (uint8_t)m, 0, pcm, 0);
        mn = MN[m];
        check("BRUT 0 is the legacy PCM, bit for bit", memcmp(ref, pcm, sizeof ref) == 0);
        mn = 0;
    }
}

static void modes_change_sound(void)
{
    uint32_t m;
    int32_t pk, pk0;
    capture(&CA, BE_OFF, 0, ref, &pk0);
    for (m = BE_METAL; m < BE_MODE_N; m++) {
        capture(&CA, (uint8_t)m, 127, pcm, &pk);
        capture(&CA, (uint8_t)m, 127, pcm2, 0);
        mn = MN[m];
        check("BRUT 127 changes the sound against OFF", memcmp(ref, pcm, sizeof ref) != 0);
        check("deterministic: the same hits give the same PCM", memcmp(pcm, pcm2, sizeof pcm) == 0);
        check("bounded and alive", pk > 1000 && pk < 4 * pk0 + 100000);
        capture(&CA, (uint8_t)m, 30, pcm2, 0);
        check("BRUT is an amount (30 differs from 127)", memcmp(pcm, pcm2, sizeof pcm) != 0);
    }
    mn = 0;
}

/* the legal extremes, with the real longest envelope: DECAY and MDEC 127, TUNE +-24 and a played-note offset of +-24
 * (dm_tune clamps nt to +-24), RATIO at both ends, SWEEP and FBK 127. The peak is tracked in 64 bits through the whole
 * tail, both voices must end, and the block after that is exactly zero. */
static void extremes_and_tails(void)
{
    static const int16_t TUNE[3] = {-24, 0, 24}, RATIO[3] = {0, 8, 15}, NOTE[2] = {-24, 24};
    uint32_t m, a, b, n, f, i, runs = 0, bad_peak = 0, bad_end = 0, bad_zero = 0;
    int64_t worst = 0;
    for (m = BE_METAL; m < BE_MODE_N; m++)
        for (a = 0; a < 3; a++)
            for (b = 0; b < 3; b++)
                for (n = 0; n < 2; n++) {
                    cfg_t c = {TUNE[a], RATIO[b], 127, 127, 127};
                    int64_t pk = 0;
                    uint32_t ended = 0;
                    setup(&c);
                    trk[0].p[P_E1] = 127;                                /* DECAY at its top (old_set_model leaves the historical 50) */
                    be_act[0].mode = (uint8_t)m;
                    be_act[0].brutal = 127;
                    drum_play(&trk[0], 127, NOTE[n]);
                    drum_play(&trk[0], 127, NOTE[n]);                    /* two voices, at the played-note offset */
                    for (f = 0; f < 12u * FS / CTL && !ended; f++) {     /* 12 s: past the 4 s DECAY */
                        drum_block_begin();
                        track_render(&trk[0], blk, CTL);
                        for (i = 0; i < CTL; i++) {
                            int64_t x = blk[i] < 0 ? -(int64_t)blk[i] : blk[i];
                            if (x > pk)
                                pk = x;
                        }
                        ended = !trk[0].v[0].active && !trk[0].v[1].active && !trk[0].dtail;
                    }
                    runs++;
                    if (pk > worst)
                        worst = pk;
                    if (pk >= (1 << 22))
                        bad_peak++;
                    if (!ended)
                        bad_end++;
                    drum_block_begin();                                  /* the isolated track: silence after the tail, exactly */
                    track_render(&trk[0], blk, CTL);
                    for (i = 0; i < CTL; i++)
                        if (blk[i] != 0)
                            bad_zero++;
                }
    printf("     extremes: %u runs, worst peak %lld (limit 2^22)\n", runs, (long long)worst);
    check("extremes: 72 runs with DECAY 127, +-24 TUNE and note offsets", runs == 72u);
    check("extremes: the peak stays below 2^22 through the whole tail (64-bit tracking)", bad_peak == 0);
    check("extremes: both voices and the declick tail end", bad_end == 0);
    check("extremes: the block after the tail is exactly zero", bad_zero == 0);
}

/* METAL at the top of the legal range: TUNE +24, a played note +24, RATIO index 15, BRUT 127, SWEEP 0. The undetuned
 * modulator increment already exceeds UINT32_MAX there, so the cap must be applied to the wide product. */
static void metal_cap_is_applied_to_the_wide_product(void)
{
    cfg_t top = {24, 15, 0, 0, 60};
    dvoice_t *v = &trk[0].v[0];
    uint32_t i, ph0;
    int ok = 1;
    setup(&top);
    be_act[0].mode = BE_METAL;
    be_act[0].brutal = 127;
    drum_play(&trk[0], 100, 24);                                       /* a played note of +24 (drum_hit plays note 0) */
    ok &= v->active && v->inc[0] != 0 && (v->k[2] & 0xFFFF0000u) == 0x10000u;
    ok &= v->inc[1] == UINT32_C(0x7fffffff);                           /* the independent expectation: beyond the cap, so the cap */
    ph0 = v->ph[1];
    drum_block_begin();
    track_render(&trk[0], blk, CTL);
    ok &= (uint32_t)(v->ph[1] - ph0) == (uint32_t)((uint64_t)UINT32_C(0x7fffffff) * CTL);   /* the phase advance, SWEEP 0 */
    check("METAL: an increment past UINT32_MAX saturates at the cap (no wrap below Nyquist), the phase advances by it", ok);

    {   /* a middle case: the detune is 1.5x of the legacy increment (within rounding), measured on a real OFF hit */
        cfg_t mid = {0, 6, 0, 0, 60};
        uint32_t off_inc, met_inc;
        setup(&mid);
        be_act[0].mode = BE_OFF;
        drum_hit(&trk[0], 100);
        off_inc = trk[0].v[0].inc[1];
        setup(&mid);
        be_act[0].mode = BE_METAL;
        be_act[0].brutal = 127;
        drum_hit(&trk[0], 100);
        met_inc = trk[0].v[0].inc[1];
        check("METAL: BRUT 127 detunes the modulator by 1.5 in the uncapped range",
              off_inc > 1000u && met_inc > off_inc && (met_inc - off_inc) * 2u + 4u >= off_inc && (met_inc - off_inc) * 2u <= off_inc + 4u);
    }
}

static void latched_at_the_hit(void)
{
    uint32_t i, nm = 0, ng = 0;
    setup(&CA);
    be_act[0].mode = BE_METAL;
    be_act[0].brutal = 100;
    drum_hit(&trk[0], 100);
    drum_block_begin();
    track_render(&trk[0], blk, CTL);
    be_act[0].mode = BE_GROWL;                                            /* edited while the first rings */
    be_act[0].brutal = 50;
    drum_hit(&trk[0], 100);
    for (i = 0; i < NDV; i++)
        if (trk[0].v[i].active) {
            uint32_t k = trk[0].v[i].k[2];
            nm += ((k >> 8) & 0xFFu) == BE_METAL && (k & 0xFFu) == 100u;
            ng += ((k >> 8) & 0xFFu) == BE_GROWL && (k & 0xFFu) == 50u;
        }
    check("latch: the ringing voice keeps METAL/100, the new one takes GROWL/50", nm == 1u && ng == 1u);
}

int main(void)
{
    legacy_is_exact();
    modes_change_sound();
    extremes_and_tails();
    metal_cap_is_applied_to_the_wide_product();
    latched_at_the_hit();
    printf(fails ? "test_be_perc: %d FAILED\n" : "test_be_perc: all passed\n", fails);
    return fails != 0;
}
