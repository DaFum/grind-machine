/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE core: style mapping, visual hash, RGB565. Unsigned integer math only. */
#include "pixel.h"

/* the visual hash: its own mixer (not the rhythm engine's random), a fixed bijection of 32 bits; 0 maps to 0 */
uint32_t pf_visual_hash(uint32_t x)
{
    x ^= x >> 16;
    x *= UINT32_C(0x7feb352d);
    x ^= x >> 15;
    x *= UINT32_C(0x846ca68b);
    return x ^ (x >> 16);
}

uint16_t pf_rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((uint16_t)(r >> 3) << 11) | ((uint16_t)(g >> 2) << 5) | (uint16_t)(b >> 3));
}

#define PF_STYLES 22u
/* core style ids 1..22 (design 5.3): {form, palette} */
static const uint8_t STYLE[PF_STYLES][2] = {
    {PF_BLAST, PF_INFERNO},      {PF_BLAST, PF_INFERNO},      {PF_FRACTURE, PF_INFERNO},
    {PF_BLAST, PF_INFERNO},      {PF_CHAOTIC, PF_TOXIC},        {PF_SCAN, PF_TOXIC},
    {PF_CHAOTIC, PF_TOXIC},        {PF_BLAST, PF_BLOOD},        {PF_MATH, PF_CIRCUIT},
    {PF_FRACTURE, PF_BLOOD},     {PF_VOID_RINGS, PF_IMPACT},  {PF_FRACTURE, PF_IMPACT},
    {PF_SCAN, PF_IMPACT},        {PF_FRACTURE, PF_IMPACT},    {PF_SCAN, PF_IMPACT},
    {PF_VOID_RINGS, PF_IMPACT},  {PF_GLITCH, PF_GLITCH_PAL},  {PF_SCAN, PF_GLITCH_PAL},
    {PF_MATH, PF_GLITCH_PAL},    {PF_DOOM, PF_VOID},          {PF_VOID_RINGS, PF_VOID},
    {PF_DOOM, PF_VOID},
};
typedef char pf_style_size[sizeof STYLE / sizeof STYLE[0] == PF_STYLES ? 1 : -1];
typedef char pf_form_fit[PF_FORM_COUNT == 8 ? 1 : -1];
typedef char pf_pal_fit[PF_PAL_COUNT == 8 ? 1 : -1];

/* style 9 on 7/4 (the UI's MATH entry) keeps TECH's form and palette: the label and the phase differ, not the look, so
 * num / den are not read here */
void pf_style_map(uint8_t known, uint8_t algorithm, uint8_t num, uint8_t den, uint8_t *form, uint8_t *palette)
{
    (void)num;
    (void)den;
    if (!known || algorithm < 1u || algorithm > PF_STYLES) {
        *form = PF_VOID_RINGS;
        *palette = PF_NEUTRAL;
        return;
    }
    *form = STYLE[algorithm - 1u][0];
    *palette = STYLE[algorithm - 1u][1];
}

/* ---- the eight forms: integer predicates on a 16 x 16 grid centred between cells (design 5.1). Every divisor is a
 * constant, every sum fits 32 bits, the loops have fixed bounds: no recursion, no state, no allocation */
static unsigned pf_min(unsigned a, unsigned b) { return a < b ? a : b; }
static unsigned pf_abs_diff(unsigned a, unsigned b) { return a > b ? a - b : b - a; }

uint8_t pf_cell(const pf_scene *scene, uint8_t x, uint8_t y)
{
    unsigned xx, yy, ax, ay, m, d, r2, r, delta, energy, density, chaos, p, max_level, on = 0;
    uint32_t h;
    if (!scene || x >= PF_GRID || y >= PF_GRID || scene->quality == PF_OFF || scene->quality > PF_FULL ||
        scene->form >= PF_FORM_COUNT)
        return 0;
    xx = scene->quality == PF_REDUCED ? x & ~1u : x;    /* REDUCED samples 2 x 2 blocks */
    yy = scene->quality == PF_REDUCED ? y & ~1u : y;
    ax = (2u * xx > 15u) ? 2u * xx - 15u : 15u - 2u * xx;
    ay = (2u * yy > 15u) ? 2u * yy - 15u : 15u - 2u * yy;
    m = ax > ay ? ax : ay;
    d = ax + ay;
    r2 = ax * ax + ay * ay;                              /* <= 450 */
    energy = pf_min(scene->energy, PF_LEVEL_MAX);
    density = pf_min(scene->density, PF_LEVEL_MAX);
    chaos = pf_min(scene->chaos, PF_LEVEL_MAX);
    p = scene->phase & 15u;
    r = p + 2u;
    delta = pf_abs_diff(r2, r * r);
    h = pf_visual_hash(scene->visual_seed ^ (xx * 257u + yy * 65537u) ^ (p * UINT32_C(0x9e3779b9)));
    switch (scene->form) {
    case PF_BLAST:                                       /* a quantised ring and a small core */
        on = delta <= 3u + energy / 4u || d <= 1u + energy / 20u;
        break;
    case PF_FRACTURE:                                    /* mirrored diagonal splinters, the outer ones gated */
        on = ((xx + 2u * yy + p + (h & 1u)) % 9u) < 1u + density / 35u && (d <= 8u || ((h >> 8) % 100u) < 25u + chaos / 2u);
        break;
    case PF_CHAOTIC:                                       /* hashed cells inside hashed 4 x 4 clusters */
        on = h % 100u < 5u + density / 2u &&
             pf_visual_hash(scene->visual_seed ^ ((xx / 4u) * 257u + (yy / 4u) * 65537u) ^ ((p / 4u) * UINT32_C(0x85ebca6b))) %
                     100u < 30u + chaos / 2u;
        break;
    case PF_VOID_RINGS:                                  /* square ring contours, a narrow second one when loud */
        on = ((m / 2u + p / 2u) % 4u) == 0u || (energy >= 70u && ((m + p) % 16u) == 7u);
        break;
    case PF_MATH:                                        /* asymmetric modular lines */
        on = ((3u * xx + 2u * yy + p) % 11u) < 1u + energy / 40u || (energy >= 60u && ((2u * xx + 3u * yy + 2u * p + 5u) % 13u) == 0u);
        break;
    case PF_GLITCH:                                      /* wandering blocks 4 wide, 2 high */
        on = pf_visual_hash(scene->visual_seed ^ ((xx / 4u) * 61u + (yy / 2u) * 499u) ^ ((p / 2u) * UINT32_C(0xc2b2ae35))) %
                 100u < 10u + chaos / 2u;
        break;
    case PF_DOOM:                                        /* a slow square front */
        on = pf_abs_diff(m, 1u + p) <= 1u + energy / 50u;
        break;
    default:                                             /* PF_SCAN: bars, across or down by the accent role's parity */
        if (scene->accent_role != 0xffu && (scene->accent_role & 1u))
            on = ((xx + p / 2u + yy / 4u) % 8u) < 1u + energy / 50u;
        else
            on = ((yy + p / 2u + xx / 4u) % 8u) < 1u + energy / 50u;
        break;
    }
    if (!on)
        return 0;
    max_level = pf_min(1u + energy / 25u, scene->quality == PF_REDUCED ? 3u : 5u);
    return (uint8_t)(1u + (h >> 16) % max_level);
}
