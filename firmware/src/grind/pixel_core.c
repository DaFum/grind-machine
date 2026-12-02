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
    unsigned xx, yy, ax, ay, m, d, r2, r, delta, energy, density, chaos, p, level, on;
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
    p = (scene->phase + ((scene->visual_seed >> 7) & 3u)) & 15u;   /* small, stable offset per pattern and mutation */
    level = 1u + (30u - d + energy / 5u) / 11u;
    switch (scene->form) {
    case PF_BLAST:                                       /* a bright core inside a moving circular shock front */
        r = 5u + p / 2u + energy / 25u;
        delta = pf_abs_diff(r2, r * r);
        on = delta <= r * (3u + energy / 35u) || d <= 4u + energy / 20u;
        if (d <= 4u)
            level++;
        break;
    case PF_FRACTURE:                                    /* four mirrored shards, split by a stepped fault */
        r = (ax + ay / 3u + ((p + (scene->visual_seed & 7u)) & 7u)) % 12u;
        on = r < 3u + density / 35u && ay + ax / 2u <= 13u + chaos / 20u;
        level = 1u + (15u - ay + energy / 4u) / 8u;
        break;
    case PF_CHAOTIC: {                                   /* seeded 4 x 4 islands, each with a lit corner */
        uint32_t h = pf_visual_hash(scene->visual_seed ^ (xx / 4u + yy / 4u * 4u) ^ ((p / 4u) * UINT32_C(0x85ebca6b)));
        r = ((xx ^ (h & 3u)) & 3u) + ((yy ^ ((h >> 2) & 3u)) & 3u);
        on = (d <= 8u || (h >> 8) % 100u < 25u + chaos / 2u) && r <= 2u + density / 30u;
        level = 1u + (6u - r + energy / 10u) / 4u;
        break;
    }
    case PF_VOID_RINGS:                                  /* concentric square contours with a slow inward drift */
        r = (m + p / 4u * 2u) % 8u;
        on = r <= 2u + energy / 35u;
        level = 1u + (m + energy / 5u) / 8u;
        break;
    case PF_MATH:                                        /* asymmetric beams in repeating groups of three and two */
        r = (xx + 2u * yy + (yy / 5u) * 3u + p) % 13u;
        on = r < 2u + energy / 35u || (energy >= 55u && (2u * xx + yy + p) % 11u < 2u);
        level = 1u + (xx + energy / 5u) / 8u;
        break;
    case PF_GLITCH: {                                    /* displaced scan blocks with an occasional neon seam */
        uint32_t h = pf_visual_hash(scene->visual_seed ^ (yy / 2u) ^ ((p / 2u) * UINT32_C(0xc2b2ae35)));
        r = (xx + (h & 7u) + p) % 13u;
        on = (r < 4u && (d < 12u || (h >> 8) % 100u < 45u + chaos / 2u)) ||
             (r >= 8u && r <= 9u + energy / 40u && (h & 0x80u));
        level = (r >= 8u) ? 4u + ((h >> 6) & 1u) : 1u + (3u - pf_min(r, 3u) + energy / 8u) / 6u;
        break;
    }
    case PF_DOOM:                                        /* broad octagonal pressure front with a low central echo */
        r = 6u + p / 2u;
        delta = pf_abs_diff((m + d) / 2u, r);
        on = delta <= 2u + energy / 27u || d <= 4u;
        level = 1u + (4u + energy / 8u) / (1u + delta);
        break;
    default:                                             /* PF_SCAN: bars, across or down by the accent role's parity */
        if (scene->accent_role != 0xffu && (scene->accent_role & 1u)) {
            unsigned swap = xx;
            xx = yy;
            yy = swap;
        }
        r = (yy + p / 2u + xx / 4u) % 8u;
        on = (r < 2u + energy / 35u) && xx >= yy / 4u && xx < 16u - yy / 4u;
        level = 1u + (xx + energy / 5u) / 8u;
        break;
    }
    if (!on)
        return 0;
    return (uint8_t)pf_min(level, scene->quality == PF_REDUCED ? 3u : 5u);
}
