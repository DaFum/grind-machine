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

static void extremes_and_tails(void)
{
    static const int16_t TUNE[3] = {-24, 0, 24}, RATIO[3] = {0, 8, 15};
    uint32_t m, a, b, f, bad = 0, runs = 0;
    for (m = BE_METAL; m < BE_MODE_N; m++)
        for (a = 0; a < 3; a++)
            for (b = 0; b < 3; b++) {
                cfg_t c = {TUNE[a], RATIO[b], 127, 127, 127};
                int32_t pk;
                uint32_t e = 0;
                capture(&c, (uint8_t)m, 127, pcm, &pk);
                runs++;
                if (pk >= (1 << 22))
                    bad++;
                for (f = 0; f < 600u; f++) {                              /* the tail ends (long, MDEC/DECAY at their top) */
                    drum_block_begin();
                    track_render(&trk[0], blk, CTL);
                    if (trk[0].v[0].active || trk[0].v[1].active)
                        e = f;
                }
                if (e >= 590u)
                    bad++;
            }
    check("extremes: bounded, and the tails end", runs == 36u && bad == 0);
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
    latched_at_the_hit();
    printf(fails ? "test_be_perc: %d FAILED\n" : "test_be_perc: all passed\n", fails);
    return fails != 0;
}
