/* SPDX-License-Identifier: GPL-3.0-only */
/* BE05 T12: the SOUND MORPH endpoint maths. Expected values are worked by hand from the plan's rule
 * a + round_half_away((b - a) * pos / 100), not taken from the code under test. */
#include "common.h"
#include "be.h"
#include <stdio.h>
#include <string.h>

static be_endpoint ep(const int16_t *p, uint8_t mode, uint8_t brutal)
{
    be_endpoint e;
    memset(&e, 0, sizeof e);
    memcpy(e.p, p, sizeof e.p);
    e.model = 2;                                    /* (any model id: the portable maths does not know the target's) */
    e.mode = mode;
    e.brutal = brutal;
    e.flags = BE_EP_VALID;
    return e;
}

static void lerp(void)
{
    assert(be_lerp_i16(20, 100, 37) == 50);         /* 29.6 rounds to 30 */
    assert(be_lerp_i16(-24, 24, 37) == -6);         /* 17.76 rounds to 18 */
    assert(be_lerp_i16(100, 20, 37) == 70);         /* descending: -29.6 rounds away from zero to -30 */
    assert(be_lerp_i16(0, 1, 50) == 1);             /* a half rounds away from zero... */
    assert(be_lerp_i16(1, 0, 50) == 0);             /* ...which is 1 -> 0 going down: 1 + (-0.5 -> -1) */
    assert(be_lerp_i16(0, -1, 50) == -1);
    assert(be_lerp_i16(-24, 24, 0) == -24 && be_lerp_i16(-24, 24, 100) == 24);   /* the ends are exact */
    assert(be_lerp_i16(77, 77, 41) == 77);          /* equal endpoints: unchanged at every POS */
    assert(be_lerp_i16(20, 100, 250) == 100);       /* POS past 100 is 100 (never extrapolates) */
    assert(be_lerp_i16(INT16_MIN, INT16_MAX, 100) == INT16_MAX && be_lerp_i16(INT16_MIN, INT16_MAX, 0) == INT16_MIN);
    for (unsigned pos = 0; pos <= 100u; pos++) {     /* monotone and inside the endpoints for a rising and a falling pair */
        int16_t up = be_lerp_i16(3, 126, pos), dn = be_lerp_i16(126, 3, pos);
        assert(up >= 3 && up <= 126 && dn >= 3 && dn <= 126);
        if (pos)
            assert(up >= be_lerp_i16(3, 126, pos - 1u) && dn <= be_lerp_i16(126, 3, pos - 1u));
    }
}

static void valid_and_compat(void)
{
    const int16_t pa[8] = {-3, 50, 20, 4, 40, 0, 10, 64}, pb[8] = {7, 90, 100, 4, 90, 30, 70, 0};
    be_endpoint a = ep(pa, BE_METAL, 20), b = ep(pb, BE_METAL, 120), c;
    assert(be_endpoint_valid(&a) && be_endpoint_valid(&b));
    assert(be_morph_compatible(&a, &b));            /* the same discrete fields, a different BRUT intensity */
    assert(be_morph_compatible(&a, &a));
    c = b;
    c.p[3] = 5;                                     /* RATIO is an enum: never interpolated */
    assert(!be_morph_compatible(&a, &c));
    c = b;
    c.mode = BE_GROWL;
    assert(!be_morph_compatible(&a, &c));           /* a different BRUTAL mode */
    c = b;
    c.model = 7;
    assert(!be_morph_compatible(&a, &c));           /* a different model */
    c = b;
    c.flags = 0;
    assert(!be_morph_compatible(&a, &c) && !be_morph_compatible(&c, &a));   /* an empty endpoint */
    assert(!be_morph_compatible(0, &a) && !be_morph_compatible(&a, 0));
    /* every field is range checked (the first value outside the knob's domain is refused) */
    c = a; c.p[0] = -25; assert(!be_endpoint_valid(&c));
    c = a; c.p[0] = 25; assert(!be_endpoint_valid(&c));
    c = a; c.p[3] = 16; assert(!be_endpoint_valid(&c));
    c = a; c.p[3] = -1; assert(!be_endpoint_valid(&c));
    for (unsigned i = 1; i < 8u; i++) {
        if (i == 3u)
            continue;
        c = a; c.p[i] = 128; assert(!be_endpoint_valid(&c));
        c = a; c.p[i] = -1; assert(!be_endpoint_valid(&c));
    }
    c = a; c.mode = BE_MODE_N; assert(!be_endpoint_valid(&c));
    c = a; c.brutal = BE_BRUTAL_MAX + 1u; assert(!be_endpoint_valid(&c));
    c = a; c.flags = 3; assert(!be_endpoint_valid(&c));          /* an unknown flag */
    c = a; c.flags = 0; assert(!be_endpoint_valid(&c));          /* not valid unless the valid bit is set */
    assert(!be_endpoint_valid(0));
    assert(sizeof(be_endpoint) == 20);
}

static void resolve(void)
{
    const int16_t pa[8] = {-24, 50, 20, 4, 40, 0, 10, 64}, pb[8] = {24, 90, 100, 4, 90, 30, 70, 0};
    be_endpoint a = ep(pa, BE_CHAOS, 10), b = ep(pb, BE_CHAOS, 100);
    int16_t out[8];
    uint8_t brutal;
    be_morph_resolve(&a, &b, 37, out, &brutal);
    assert(out[0] == -6);                           /* TUNE -24 -> 24 */
    assert(out[1] == 65);                           /* DECAY 50 -> 90: 14.8 -> 15 */
    assert(out[2] == 50);                           /* INDEX 20 -> 100: 29.6 -> 30 */
    assert(out[3] == 4);                            /* RATIO the shared enum */
    assert(out[4] == 59);                           /* MDEC 40 -> 90: 18.5 -> 19 (half away from zero) */
    assert(out[5] == 11);                           /* SWEEP 0 -> 30: 11.1 -> 11 */
    assert(out[6] == 32);                           /* FBK 10 -> 70: 22.2 -> 22 */
    assert(out[7] == 40);                           /* VEL 64 -> 0: -23.68 -> -24 */
    assert(brutal == 43);                           /* BRUT 10 -> 100: 33.3 -> 33 */
    be_morph_resolve(&a, &b, 0, out, &brutal);
    assert(memcmp(out, pa, sizeof pa) == 0 && brutal == 10);     /* POS 0 is endpoint A exactly */
    be_morph_resolve(&a, &b, 100, out, &brutal);
    assert(memcmp(out, pb, sizeof pb) == 0 && brutal == 100);    /* POS 100 is endpoint B exactly */
    be_morph_resolve(&a, &a, 61, out, &brutal);
    assert(memcmp(out, pa, sizeof pa) == 0 && brutal == 10);     /* A = B: unchanged */
}

int main(void)
{
    lerp();
    valid_and_compat();
    resolve();
    puts("be_morph: ok");
    return 0;
}
