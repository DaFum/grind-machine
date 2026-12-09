/* SPDX-License-Identifier: GPL-3.0-only */
#include "be.h"

uint32_t be_key_next(uint32_t key)
{
    return gm_mix32(key ^ UINT32_C(0x9e3779b9));
}

void be_recipe_init(be_recipe *r, uint32_t seed, uint8_t track)
{
    if (!r)
        return;
    for (unsigned l = 0; l < 3u; ++l)
        r->key[l] = gm_mix32(seed ^ gm_mix32((((uint32_t)track + 1u) << 8) | (BE_DOMAIN_RHY + l)));
    r->curve = BE_ASCEND;
    r->amount = 0;
    r->span = 16;
    r->target = BE_INDEX;
    r->mode = BE_OFF;
    r->brutal = 0;
    r->locks = 0;
    r->flags = 0;
}

int be_recipe_valid(const be_recipe *r)
{
    return r && r->curve < BE_CURVE_N && r->target < BE_TARGET_N && r->mode < BE_MODE_N &&
           r->amount <= BE_AMOUNT_MAX && r->span >= 1u && r->span <= BE_SPAN_MAX &&
           r->brutal <= BE_BRUTAL_MAX && (r->locks & ~BE_ALL) == 0u && (r->flags & ~BE_FLAG_MASK) == 0u;
}

int32_t be_round_signed(int32_t n, int32_t d)
{
    if (d <= 0)
        return 0;
    int64_t m = n < 0 ? -(int64_t)n : (int64_t)n;
    int64_t q = (m + d / 2) / d;
    return (int32_t)(n < 0 ? -q : q);                   /* (the sign before the narrowing: INT32_MIN / 1 is representable) */
}

int32_t be_scale_delta(int32_t delta, unsigned move)
{
    if (move == 100u)
        return delta;                                     /* (neutral: the contribution exactly as it was) */
    if (!move)
        return 0;
    int64_t p = (int64_t)delta * (int64_t)move;           /* (widened: no signed wrap at any delta) */
    int64_t q = ((p < 0 ? -p : p) + 50) / 100;            /* halves away from zero, as be_round_signed */
    if (p < 0)
        q = -q;
    return q > INT32_MAX ? INT32_MAX : q < INT32_MIN ? INT32_MIN : (int32_t)q;
}

/* The raw offset of the curve at phase i of a span (-127..127). */
static int32_t be_raw_offset(const be_recipe *r, uint8_t track, unsigned i)
{
    static const int8_t motif[4] = { -64, 32, -32, 96 };
    switch (r->curve) {
    case BE_ASCEND:
        return r->span == 1u ? 0 : -127 + be_round_signed(254 * (int32_t)i, (int32_t)r->span - 1);
    case BE_DESCEND:
        return r->span == 1u ? 0 : 127 - be_round_signed(254 * (int32_t)i, (int32_t)r->span - 1);
    case BE_ALTERNATE:
        return (i & 1u) ? 127 : -127;
    case BE_MOTIF:
        return motif[i & 3u];
    case BE_PULSE:
        return i == 0u ? 127 : 0;
    default:                                              /* BE_CHAOTIC */
        return (int32_t)(gm_mix32(r->key[2] ^ ((uint32_t)track << 8) ^ (uint32_t)i ^ BE_DOMAIN_CHAOS) % 255u) - 127;
    }
}

int16_t be_contour(const be_recipe *r, uint8_t track, uint8_t step)
{
    if (!be_recipe_valid(r))
        return 0;
    return (int16_t)be_round_signed(be_raw_offset(r, track, (unsigned)step % r->span) * (int32_t)r->amount, 100);
}

gm_result be_timbre_mutate(const be_recipe *cur, be_recipe *next)
{
    if (!next || !be_recipe_valid(cur))
        return GM_INVALID;
    uint32_t key = cur->key[2];
    for (unsigned attempt = 0; attempt <= 4u; ++attempt) {   /* (a key that picks what the recipe already has is followed by the next) */
        key = be_key_next(key);
        uint8_t curve = (uint8_t)(gm_mix32(key ^ BE_DOMAIN_CURVE) % BE_CURVE_N);
        uint8_t target = (uint8_t)(gm_mix32(key ^ BE_DOMAIN_TARGET) % BE_TARGET_N);
        uint8_t amount = (uint8_t)(1u + gm_mix32(key ^ BE_DOMAIN_AMOUNT) % BE_AMOUNT_MAX);
        if (curve != cur->curve || target != cur->target || amount != cur->amount || !(cur->flags & BE_FLAG_TIMBRE)) {
            *next = *cur;
            next->key[2] = key;
            next->curve = curve;
            next->target = target;
            next->amount = amount;
            next->flags |= BE_FLAG_TIMBRE;
            return GM_OK;
        }
    }
    return GM_NO_CHANGE;
}

/* ---- BE05 SOUND MORPH: the endpoint maths (T12). Integers only; the target's knob domains are the ones the FM model declares. */
static int ep_in(int16_t v, int lo, int hi) { return v >= lo && v <= hi; }

int be_endpoint_valid(const be_endpoint *e)
{
    unsigned i;
    if (!e || e->flags != BE_EP_VALID || e->mode >= BE_MODE_N || e->brutal > BE_BRUTAL_MAX)
        return 0;
    if (!ep_in(e->p[0], -24, 24) || !ep_in(e->p[3], 0, 15))
        return 0;
    for (i = 1; i < 8u; ++i)
        if (i != 3u && !ep_in(e->p[i], 0, 127))
            return 0;
    return 1;
}

int be_morph_compatible(const be_endpoint *a, const be_endpoint *b)
{
    return be_endpoint_valid(a) && be_endpoint_valid(b) && a->model == b->model && a->mode == b->mode && a->p[3] == b->p[3];
}

int16_t be_lerp_i16(int16_t a, int16_t b, unsigned pos)
{
    if (pos > BE_POS_MAX)
        pos = BE_POS_MAX;
    return (int16_t)(a + be_round_signed(((int32_t)b - a) * (int32_t)pos, 100));
}

void be_morph_resolve(const be_endpoint *a, const be_endpoint *b, unsigned pos, int16_t out[8], uint8_t *brutal)
{
    unsigned i;
    for (i = 0; i < 8u; ++i)
        out[i] = i == 3u ? a->p[3] : be_lerp_i16(a->p[i], b->p[i], pos);
    *brutal = (uint8_t)be_lerp_i16(a->brutal, b->brutal, pos);
}
