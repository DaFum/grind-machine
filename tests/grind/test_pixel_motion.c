/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "pixel.h"

static pf_snapshot base(void)
{
    pf_snapshot s;
    memset(&s, 0, sizeof s);
    s.now_ms = 100;
    s.origin_known = 1;
    s.algorithm = 1;
    s.grid_num = 4;
    s.grid_den = 4;
    s.origin_seed = 42;
    s.bpm = 180;
    s.aggression = 75;
    s.density = 65;
    s.chaos = 20;
    s.playing = 1;
    return s;
}

static void motion_contract(void)
{
    pf_motion a, b;
    pf_snapshot s = base();
    pf_scene x, y;
    pf_motion_reset(&a);
    pf_motion_reset(&b);
    s.length[0] = 16;
    s.step_count[0] = 5;
    s.step[0] = 5;
    s.peak[0] = 80;
    pf_scene_sample(&a, &s, 17, PF_FULL, &x);
    pf_scene_sample(&b, &s, 17, PF_FULL, &y);
    assert(x.visual_seed == y.visual_seed && x.phase == y.phase);
    assert(x.palette == PF_INFERNO && x.form == PF_BLAST && x.energy == y.energy);
    assert(x.quality == PF_FULL && x.density == 65 && x.chaos == 20 && x.accent_role == 0);
    assert(x.phase == 5);                               /* step 5 of 16: 5 * 16 / 16 */
    s.step_count[0]++;
    s.step[0]++;
    s.now_ms += 80;
    pf_scene_sample(&a, &s, 17, PF_FULL, &y);
    assert(y.phase == 6);
    s.playing = 0;                                      /* STOP: counters frozen, the quiet slow phase runs on time */
    s.peak[0] = 0;
    s.now_ms += 500;
    pf_scene_sample(&a, &s, 17, PF_FULL, &x);
    assert(x.phase == (uint8_t)((s.now_ms / 250u) & 15u));
    s.peak[1] = 100;                                    /* a manual hit on role 1 */
    s.now_ms += 50;
    pf_scene_sample(&a, &s, 17, PF_FULL, &y);
    assert(y.energy > x.energy && y.accent_role == 1 && y.energy == 100);
    s.origin_known = 0;
    pf_scene_sample(&a, &s, 17, PF_FULL, &y);
    assert(y.palette == PF_NEUTRAL && y.form == PF_VOID_RINGS && y.density == 50 && y.chaos == 20);
}

static void seed_isolation(void)
{
    pf_motion a, b;
    pf_snapshot s = base();
    pf_scene x, y, z;
    s.length[0] = 16;
    s.step_count[0] = 3;
    s.peak[2] = 60;
    pf_motion_reset(&a);
    pf_motion_reset(&b);
    pf_scene_sample(&a, &s, 1, PF_FULL, &x);
    pf_scene_sample(&b, &s, 2, PF_FULL, &y);
    assert(x.visual_seed != y.visual_seed);             /* another session: another seed */
    assert(x.phase == y.phase && x.energy == y.energy && x.form == y.form && x.palette == y.palette && x.accent_role == y.accent_role);
    s.origin_seed = 43;                                 /* another origin or mutation: another seed, same session */
    pf_motion_reset(&b);
    pf_scene_sample(&b, &s, 1, PF_FULL, &z);
    assert(z.visual_seed != x.visual_seed);
    s.origin_seed = 42;
    s.algorithm = 2;                                    /* the style itself: a factory seed alone may be 0 for every style */
    pf_motion_reset(&b);
    pf_scene_sample(&b, &s, 1, PF_FULL, &z);
    assert(z.visual_seed != x.visual_seed);
    s.algorithm = 1;
    s.mutation = 1;
    pf_motion_reset(&b);
    pf_scene_sample(&b, &s, 1, PF_FULL, &z);
    assert(z.visual_seed != x.visual_seed);
    s.mutation = 0;
    s.origin_known = 0;                                 /* unknown origin: the origin and mutation do not enter */
    pf_motion_reset(&a);
    pf_scene_sample(&a, &s, 1, PF_FULL, &x);
    s.origin_seed = 99;
    s.mutation = 7;
    pf_motion_reset(&b);
    pf_scene_sample(&b, &s, 1, PF_FULL, &y);
    assert(x.visual_seed == y.visual_seed);
}

static void edge_inputs(void)
{
    pf_motion m, copy;
    pf_snapshot s = base(), keep;
    pf_scene x, y;
    unsigned i;
    pf_motion_reset(&m);
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);            /* length 0 everywhere: phase 0, no division */
    assert(x.phase == 0);
    s.length[3] = 7;                                    /* the first track with a length leads (3+2+2 meter) */
    s.step[3] = 5;                                      /* (the position the track plays) */
    s.step_count[3] = 100000;                           /* (the native event counter says something else: the position leads) */
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);
    assert(x.phase == (uint8_t)(5u * 16u / 7u));
    s.length[0] = 16;                                   /* polymetric: track 0 leads again */
    s.step[0] = 8;
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);
    assert(x.phase == 8);
    s.algorithm = 20;                                   /* DOOM PULSE moves at half speed */
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);
    assert(x.form == PF_DOOM && x.phase == 4);
    s.algorithm = 1;
    for (i = 0; i < 4; i++) {                           /* energy bounds for any peak, any elapsed time */
        s.peak[i] = (uint8_t)(i * 90u);
        s.now_ms += i == 3 ? 0xf0000000u : 7;           /* a huge gap */
        pf_scene_sample(&m, &s, 5, PF_FULL, &x);
        assert(x.energy <= 100 && x.density <= 100 && x.chaos <= 100 && x.phase < 16);
    }
    s.now_ms = 5;                                       /* the clock went back: no huge decay, no crash */
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);
    assert(x.energy <= 100);
    s.aggression = 255;
    s.density = 200;
    s.chaos = 250;
    pf_scene_sample(&m, &s, 5, PF_FULL, &x);
    assert(x.density == 100 && x.chaos == 100 && x.energy <= 100);
    pf_scene_sample(&m, &s, 5, PF_OFF, &x);             /* OFF: the status is kept, no optional motion */
    assert(x.quality == PF_OFF && x.energy == 0 && x.form == PF_BLAST && x.palette == PF_INFERNO);
    pf_scene_sample(&m, &s, 5, 9, &x);                  /* an invalid profile is OFF */
    assert(x.quality == PF_OFF);
    pf_scene_sample(&m, &s, 5, PF_REDUCED, &x);
    assert(x.quality == PF_REDUCED);
    keep = s;                                           /* the snapshot is input only; a copy of the motion state samples a
                                                         * candidate without touching the live one */
    copy = m;
    pf_scene_sample(&copy, &s, 5, PF_FULL, &y);
    assert(!memcmp(&keep, &s, sizeof s));
    pf_scene_sample(&m, &s, 5, PF_REDUCED, &x);
    pf_scene_sample(&copy, &s, 5, PF_REDUCED, &y);
    assert(x.phase == y.phase && x.energy == y.energy && x.visual_seed == y.visual_seed);
}

static void decay_and_replay(void)
{
    pf_motion a, b;
    pf_snapshot s = base();
    pf_scene x, y;
    unsigned i;
    pf_motion_reset(&a);
    pf_motion_reset(&b);
    s.playing = 0;
    s.peak[4] = 100;
    pf_scene_sample(&a, &s, 3, PF_FULL, &x);
    assert(x.energy == 100 && x.accent_role == 4);
    s.peak[4] = 0;
    s.now_ms += 120;                                    /* decays by elapsed / 12 per sample: 10 */
    pf_scene_sample(&a, &s, 3, PF_FULL, &x);
    assert(x.energy == 90 && x.accent_role == 0xff);
    s.now_ms += 100000;                                 /* an idle minute: gone, never below 0 */
    pf_scene_sample(&a, &s, 3, PF_FULL, &x);
    assert(x.energy == 0);
    s.peak[6] = 30;                                     /* two equal peaks: the lower role leads */
    s.peak[2] = 30;
    pf_scene_sample(&a, &s, 3, PF_FULL, &x);
    assert(x.accent_role == 2);
    s = base();                                         /* the same inputs, the same scenes: replay */
    pf_motion_reset(&a);
    for (i = 0; i < 40; i++) {
        s.now_ms += 33;
        s.step[0] = (uint8_t)(i / 3u);
        s.step_count[0] = i / 3u;
        s.length[0] = 16;
        s.peak[i % 8u] = (uint8_t)(i * 7u);
        pf_scene_sample(&a, &s, 11, PF_FULL, &x);
        pf_scene_sample(&b, &s, 11, PF_FULL, &y);
        assert(x.visual_seed == y.visual_seed && x.phase == y.phase && x.energy == y.energy &&
               x.accent_role == y.accent_role && x.form == y.form && x.palette == y.palette);
    }
}

static void phase_from_the_playing_source(void)       /* a Grids pattern moves the position, not the native counter */
{
    pf_motion m;
    pf_snapshot s = base();
    pf_scene x;
    pf_motion_reset(&m);
    s.length[0] = 32;
    s.step[0] = 2;                                      /* the Grids position: step 2 of 32 */
    s.step_count[0] = 0;                                /* ... while the native counter has not moved */
    pf_scene_sample(&m, &s, 1, PF_FULL, &x);
    assert(x.phase == 1u);                              /* 2 * 16 / 32: the source's phase, not 0 */
    s.length[0] = 12;                                   /* a nonstandard length */
    s.step[0] = 9;
    pf_scene_sample(&m, &s, 1, PF_FULL, &x);
    assert(x.phase == (uint8_t)(9u * 16u / 12u));
    s.step[0] = 250;                                    /* a position past the length wraps in the length */
    pf_scene_sample(&m, &s, 1, PF_FULL, &x);
    assert(x.phase == (uint8_t)((250u % 12u) * 16u / 12u));
}

static void decay_in_small_steps(void)
{
    pf_motion m;
    pf_snapshot s = base();
    pf_scene x;
    uint32_t t;
    pf_motion_reset(&m);
    s.length[0] = 16;
    s.peak[0] = 100;
    pf_scene_sample(&m, &s, 17, PF_FULL, &x);
    assert(m.envelope == 100);
    s.peak[0] = 0;
    for (t = 0; t < 1200u; t += 10u) {                  /* frames of 10 ms: 12 ms steps must still add up */
        s.now_ms += 10u;
        pf_scene_sample(&m, &s, 17, PF_FULL, &x);
    }
    assert(m.envelope == 0);                            /* 100 in 1.2 s, however the time is cut into frames */
}

int main(void)
{
    motion_contract();
    seed_isolation();
    edge_inputs();
    decay_and_replay();
    decay_in_small_steps();
    phase_from_the_playing_source();
    puts("test_pixel_motion: all passed");
    return 0;
}
