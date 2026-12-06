/* SPDX-License-Identifier: GPL-3.0-only */
/* BE02 T05: deterministic TIMBRE contours and the timbre-only mutation. Expected values come from the independent
 * integer model in tools/grind/be_reference.py (BE02 T05 section), not from the code under test. */
#include "common.h"
#include "be.h"
#include <stdio.h>
#include <string.h>

static be_recipe rec(uint8_t curve, uint8_t amount, uint8_t span, uint32_t key)
{
    be_recipe r;
    be_recipe_init(&r, 1u, 0);
    r.curve = curve;
    r.amount = amount;
    r.span = span;
    r.key[2] = key;
    r.flags = BE_FLAG_TIMBRE;
    return r;
}

static void check_seq(const be_recipe *r, uint8_t track, const int16_t *want, unsigned n)
{
    for (unsigned s = 0; s < n; ++s)
        assert(be_contour(r, track, (uint8_t)s) == want[s]);
}

static void rounding(void)
{
    assert(be_round_signed(254, 4) == 64);          /* half rounds away from zero: 63.5 -> 64 */
    assert(be_round_signed(-254, 4) == -64);
    assert(be_round_signed(7, 5) == 1 && be_round_signed(-7, 5) == -1);
    assert(be_round_signed(2, 5) == 0 && be_round_signed(-2, 5) == 0);
    assert(be_round_signed(12700, 100) == 127);
    assert(be_round_signed(INT32_MAX, 2) == 1073741824);   /* (no overflow at the extremes) */
    assert(be_round_signed(INT32_MIN, 2) == -1073741824);
    assert(be_round_signed(INT32_MIN, 3) == -715827883);
    assert(be_round_signed(INT32_MIN, 1) == INT32_MIN);
    assert(be_round_signed(5, 0) == 0);             /* a zero divisor is refused, not divided */
}

static void shapes(void)
{
    const int16_t asc[] = { -127, -63, 0, 64, 127, -127, -63 };      /* span 5: step 5 is step 0 again, step 7 is step 2's value class */
    const int16_t desc[] = { 127, 63, 0, -64, -127 };
    const int16_t alt50[] = { -64, 64, -64, 64 };
    const int16_t motif[] = { -64, 32, -32, 96, -64, 32, -32, 96 };
    const int16_t pulse[] = { 127, 0, 0, 0, 127, 0, 0, 0 };
    be_recipe r = rec(BE_ASCEND, 100, 5, 0);
    check_seq(&r, 0, asc, 7);
    assert(be_contour(&r, 0, 7) == be_contour(&r, 0, 2));            /* the same logical step keeps its value */
    r = rec(BE_DESCEND, 100, 5, 0);
    check_seq(&r, 0, desc, 5);
    r = rec(BE_ALTERNATE, 50, 4, 0);
    check_seq(&r, 0, alt50, 4);
    r = rec(BE_MOTIF, 100, 8, 0);
    check_seq(&r, 0, motif, 8);
    r = rec(BE_PULSE, 100, 4, 0);
    check_seq(&r, 0, pulse, 8);
    r = rec(BE_ASCEND, 100, 64, 0);
    assert(be_contour(&r, 0, 0) == -127 && be_contour(&r, 0, 1) == -123 && be_contour(&r, 0, 31) == -2);
    assert(be_contour(&r, 0, 32) == 2 && be_contour(&r, 0, 62) == 123 && be_contour(&r, 0, 63) == 127);
    r = rec(BE_ASCEND, 100, 1, 0);                                   /* span 1: no slope to speak of */
    assert(be_contour(&r, 0, 3) == 0);
    r.curve = BE_DESCEND;
    assert(be_contour(&r, 0, 3) == 0);
    r.curve = BE_ALTERNATE;
    assert(be_contour(&r, 0, 3) == -127);
    r.curve = BE_MOTIF;
    assert(be_contour(&r, 0, 3) == -64);
    r.curve = BE_PULSE;
    assert(be_contour(&r, 0, 3) == 127);
}

static void chaotic(void)
{
    const uint32_t key = UINT32_C(0x2550df90);
    const int16_t t0[] = { -126, 66, -13, 65, 90, 47, 112, 104, -126, 66 };   /* span 8: step 8 is step 0 */
    const int16_t t3[] = { 7, -105, -82, -66 };
    const int16_t a40[] = { -50, 26, -5, 26 };
    be_recipe r = rec(BE_CHAOTIC, 100, 8, key);
    check_seq(&r, 0, t0, 10);
    check_seq(&r, 3, t3, 4);                                         /* the track is part of the mix */
    r.amount = 40;
    check_seq(&r, 0, a40, 4);
    r.amount = 100;
    for (int s = 9; s >= 0; --s)                                     /* the order of the calls does not matter */
        assert(be_contour(&r, 0, (uint8_t)s) == t0[s]);
    r.key[2] ^= 1u;                                                  /* a different key is a different contour */
    int differ = 0;
    for (unsigned s = 0; s < 8u; ++s)
        differ |= be_contour(&r, 0, (uint8_t)s) != t0[s];
    assert(differ);
}

static void limits(void)
{
    for (unsigned curve = 0; curve < BE_CURVE_N; ++curve)
        for (unsigned span = 1; span <= BE_SPAN_MAX; ++span)
            for (unsigned step = 0; step < 64u; ++step) {
                be_recipe r = rec((uint8_t)curve, 100, (uint8_t)span, UINT32_C(0xA5A5A5A5));
                int v = be_contour(&r, (uint8_t)(step & 7u), (uint8_t)step);
                assert(v >= -127 && v <= 127);
                r.amount = 0;                                        /* AMT 0 is exactly neutral */
                assert(be_contour(&r, 0, (uint8_t)step) == 0);
            }
    be_recipe bad = rec(BE_ASCEND, 101, 5, 0);                       /* an invalid recipe contributes nothing */
    assert(be_contour(&bad, 0, 4) == 0);
    bad = rec(BE_CURVE_N, 100, 5, 0);
    assert(be_contour(&bad, 0, 4) == 0);
    bad = rec(BE_ASCEND, 100, 0, 0);
    assert(be_contour(&bad, 0, 4) == 0);
    assert(be_contour(NULL, 0, 0) == 0);
}

static void mutation(void)
{
    be_recipe cur, next, sentinel;
    be_recipe_init(&cur, UINT32_C(0xC0FFEE), 0);
    cur.key[2] = UINT32_C(0x2550df90);
    cur.span = 7;
    cur.mode = BE_GROWL;
    cur.brutal = 33;
    cur.locks = BE_RHY;                                              /* a lock protects the recipe from mutation of the others, not this one */
    memset(&next, 0xEE, sizeof next);
    assert(be_timbre_mutate(&cur, &next) == GM_OK);
    assert(next.key[2] == UINT32_C(0xd263e603) && next.curve == BE_MOTIF && next.target == BE_INDEX && next.amount == 30);
    assert(next.flags == BE_FLAG_TIMBRE);
    assert(next.span == 7 && next.mode == BE_GROWL && next.brutal == 33 && next.locks == BE_RHY);
    assert(next.key[0] == cur.key[0] && next.key[1] == cur.key[1]);  /* the other layers' keys do not move */
    assert(be_recipe_valid(&next));

    cur = next;
    cur.curve = BE_MOTIF;
    cur.target = BE_MDEC;
    cur.amount = 50;
    cur.key[2] = UINT32_C(0xde8080e7);
    assert(be_timbre_mutate(&cur, &next) == GM_OK);
    assert(next.key[2] == UINT32_C(0xac697a9f) && next.curve == BE_PULSE && next.target == BE_INDEX && next.amount == 61);

    be_recipe_init(&cur, 1u, 0);
    cur.key[2] = 1u;
    assert(be_timbre_mutate(&cur, &next) == GM_OK);
    assert(next.key[2] == UINT32_C(0xa4f7896c) && next.curve == BE_PULSE && next.target == BE_MDEC && next.amount == 85);
    assert(next.amount >= 1 && next.amount <= BE_AMOUNT_MAX);

    /* a refusal never writes */
    be_recipe_init(&cur, 1u, 0);
    cur.amount = 101;
    memset(&sentinel, 0xEE, sizeof sentinel);
    next = sentinel;
    assert(be_timbre_mutate(&cur, &next) == GM_INVALID);
    assert(!memcmp(&next, &sentinel, sizeof next));
    assert(be_timbre_mutate(NULL, &next) == GM_INVALID);
    be_recipe_init(&cur, 1u, 0);
    assert(be_timbre_mutate(&cur, NULL) == GM_INVALID);

    /* every accepted result differs from the recipe it came from, and the key always advances */
    be_recipe_init(&cur, UINT32_C(0xBEEF), 2);
    for (unsigned i = 0; i < 200u; ++i) {
        assert(be_timbre_mutate(&cur, &next) == GM_OK);
        assert(next.key[2] != cur.key[2]);
        assert(next.curve != cur.curve || next.target != cur.target || next.amount != cur.amount ||
               !(cur.flags & BE_FLAG_TIMBRE));
        assert(be_recipe_valid(&next) && next.amount >= 1u);
        cur = next;
    }
}

int main(void)
{
    rounding();
    shapes();
    chaotic();
    limits();
    mutation();
    puts("be_timbre: all passed");
    return 0;
}
