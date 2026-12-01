/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "pixel.h"

/* the design's style table (5.3), written out independently of the implementation's table */
static const uint8_t expected[22][2] = {
    {PF_BLAST, PF_INFERNO}, {PF_BLAST, PF_INFERNO},
    {PF_FRACTURE, PF_INFERNO}, {PF_BLAST, PF_INFERNO},
    {PF_CHAOTIC, PF_TOXIC}, {PF_SCAN, PF_TOXIC}, {PF_CHAOTIC, PF_TOXIC},
    {PF_BLAST, PF_BLOOD}, {PF_MATH, PF_CIRCUIT}, {PF_FRACTURE, PF_BLOOD},
    {PF_VOID_RINGS, PF_IMPACT}, {PF_FRACTURE, PF_IMPACT},
    {PF_SCAN, PF_IMPACT}, {PF_FRACTURE, PF_IMPACT}, {PF_SCAN, PF_IMPACT},
    {PF_VOID_RINGS, PF_IMPACT}, {PF_GLITCH, PF_GLITCH_PAL},
    {PF_SCAN, PF_GLITCH_PAL}, {PF_MATH, PF_GLITCH_PAL},
    {PF_DOOM, PF_VOID}, {PF_VOID_RINGS, PF_VOID}, {PF_DOOM, PF_VOID}
};

/* the design's palettes (5.2) as sRGB hex, dark to light */
static const uint32_t HEX[8][5] = {
    {0x450A0A, 0x991B1B, 0xEF4444, 0xF97316, 0xFEF3C7},   /* INFERNO */
    {0x200508, 0x650B16, 0x991B1B, 0xDC2626, 0xFCA5A5},   /* BLOOD */
    {0x052E16, 0x166534, 0x22C55E, 0xA3E635, 0xECFCCB},   /* TOXIC */
    {0x451A03, 0x92400E, 0xD97706, 0xFBBF24, 0xFEF9C3},   /* IMPACT */
    {0x083344, 0x155E75, 0x0891B2, 0x22D3EE, 0xCFFAFE},   /* CIRCUIT */
    {0x1E1B4B, 0x4C1D95, 0x7C3AED, 0xC084FC, 0xE9D5FF},   /* VOID */
    {0x312E81, 0x86198F, 0xC026D3, 0x06B6D4, 0xA3E635},   /* GLITCH */
    {0x171717, 0x404040, 0x737373, 0xA3A3A3, 0xE5E5E5},   /* NEUTRAL */
};

static void mapping_and_colors(void)
{
    uint8_t form, pal;
    pf_style_map(1, 1, 4, 4, &form, &pal);
    assert(form == PF_BLAST && pal == PF_INFERNO);
    pf_style_map(1, 9, 7, 4, &form, &pal);
    assert(form == PF_MATH && pal == PF_CIRCUIT);
    pf_style_map(1, 10, 4, 4, &form, &pal);
    assert(form == PF_FRACTURE && pal == PF_BLOOD);
    pf_style_map(0, 10, 4, 4, &form, &pal);
    assert(form == PF_VOID_RINGS && pal == PF_NEUTRAL);
    pf_style_map(1, 255, 4, 4, &form, &pal);
    assert(form == PF_VOID_RINGS && pal == PF_NEUTRAL);
    pf_style_map(1, 0, 4, 4, &form, &pal);
    assert(form == PF_VOID_RINGS && pal == PF_NEUTRAL);
    pf_style_map(1, 23, 4, 4, &form, &pal);
    assert(form == PF_VOID_RINGS && pal == PF_NEUTRAL);
    assert(pf_rgb565(255, 0, 0) == 0xf800u);
    assert(pf_rgb565(0, 255, 0) == 0x07e0u);
    assert(pf_rgb565(0, 0, 255) == 0x001fu);
    assert(pf_rgb565(0, 0, 0) == 0u && pf_rgb565(255, 255, 255) == 0xffffu);
    assert(pf_palette_color(PF_INFERNO, 0, 0xabcd) == 0xabcdu);
    assert(pf_palette_color(255, 255, 0xabcd) == 0xabcdu);
    assert(pf_palette_color(255, 3, 0xabcd) == 0xabcdu);
    assert(pf_palette_color(PF_INFERNO, 6, 0xabcd) == 0xabcdu);
    assert(pf_palette_color(PF_PAL_COUNT, 1, 0xabcd) == 0xabcdu);
}

static void hash_vectors(void)
{
    assert(pf_visual_hash(0u) == UINT32_C(0x00000000));
    assert(pf_visual_hash(1u) == UINT32_C(0x688990c0));
    assert(pf_visual_hash(UINT32_MAX) == UINT32_C(0x6768824a));
    assert(pf_visual_hash(123u) == UINT32_C(0xc6e68978));
    assert(pf_visual_hash(124u) == UINT32_C(0x48398c44));
}

static void every_style(void)
{
    unsigned id;
    for (id = 1; id <= 22; id++) {
        uint8_t f, p;
        pf_style_map(1, (uint8_t)id, 4, 4, &f, &p);
        assert(f == expected[id - 1][0] && p == expected[id - 1][1]);
        pf_style_map(0, (uint8_t)id, 4, 4, &f, &p);
        assert(f == PF_VOID_RINGS && p == PF_NEUTRAL);
        pf_style_map(1, (uint8_t)id, 7, 4, &f, &p);     /* only style 9 reads the meter, and keeps its entry */
        assert(f == expected[id - 1][0] && p == expected[id - 1][1]);
    }
}

static void every_palette_entry(void)
{
    unsigned p, i;
    for (p = 0; p < PF_PAL_COUNT; p++)
        for (i = 1; i <= 5; i++) {
            uint32_t c = HEX[p][i - 1];
            uint16_t want = (uint16_t)((((c >> 16) & 0xffu) >> 3) << 11 | (((c >> 8) & 0xffu) >> 2) << 5 |
                                       ((c & 0xffu) >> 3));
            assert(pf_palette_color((uint8_t)p, (uint8_t)i, 0x1234u) == want);
        }
}

static uint32_t image_sig(const pf_scene *s)
{
    uint32_t h = UINT32_C(2166136261);
    unsigned x, y;
    for (y = 0; y < PF_GRID; y++)
        for (x = 0; x < PF_GRID; x++) {
            uint8_t v = pf_cell(s, (uint8_t)x, (uint8_t)y);
            assert(v < PF_PALETTE_LEVELS);
            h = (h ^ v) * UINT32_C(16777619);
        }
    return h;
}

static unsigned lit(const pf_scene *s)
{
    unsigned x, y, n = 0;
    for (y = 0; y < PF_GRID; y++)
        for (x = 0; x < PF_GRID; x++)
            n += pf_cell(s, (uint8_t)x, (uint8_t)y) != 0;
    return n;
}

static void shapes(void)
{
    pf_scene s = {.visual_seed = 123u, .form = PF_BLAST, .palette = PF_INFERNO, .phase = 4, .energy = 80,
                  .density = 65, .chaos = 35, .quality = PF_FULL, .accent_role = 0};
    uint32_t a = image_sig(&s), b;
    assert(a == image_sig(&s));
    s.phase = 7;
    assert(a != image_sig(&s));
    s.form = PF_CHAOTIC;
    b = image_sig(&s);
    s.visual_seed = 321u;
    assert(b != image_sig(&s));
    s.quality = PF_OFF;
    assert(pf_cell(&s, 7, 7) == 0 && lit(&s) == 0);
    s.quality = PF_FULL;
    assert(pf_cell(&s, PF_GRID, 0) == 0 && pf_cell(&s, 0, PF_GRID) == 0 && pf_cell(&s, 255, 255) == 0);
    s.form = 255;
    assert(pf_cell(&s, 3, 3) == 0);
    s.form = PF_BLAST;
    s.quality = 3;
    assert(pf_cell(&s, 3, 3) == 0);
    assert(pf_cell(0, 3, 3) == 0);
}

/* fixed signatures from an independent integer reference of the design's predicates (written separately in Python from
 * the plan's table, run once; reviewed against the table, not recorded from this implementation): seed 123, phase 4,
 * energy 80, density 65, chaos 35, accent role 0 */
static const uint32_t SIG_FULL[PF_FORM_COUNT] = {
    UINT32_C(0xca3121e4), UINT32_C(0xc50c4838), UINT32_C(0x43913be5), UINT32_C(0x2980244f),
    UINT32_C(0x70bed25d), UINT32_C(0x1a0232e0), UINT32_C(0xc1af2ccd), UINT32_C(0x19f804b2)};
static const uint32_t SIG_REDUCED[PF_FORM_COUNT] = {
    UINT32_C(0x9c5bda25), UINT32_C(0x1187684d), UINT32_C(0xa77368f1), UINT32_C(0xc5995c7d),
    UINT32_C(0x75d2c5c9), UINT32_C(0x4ab425a9), UINT32_C(0xe053a71d), UINT32_C(0x12431511)};

static void fixed_signatures(void)
{
    unsigned f;
    for (f = 0; f < PF_FORM_COUNT; f++) {
        pf_scene s = {.visual_seed = 123u, .form = (uint8_t)f, .palette = PF_INFERNO, .phase = 4, .energy = 80,
                      .density = 65, .chaos = 35, .quality = PF_FULL, .accent_role = 0};
        assert(image_sig(&s) == SIG_FULL[f]);
        s.quality = PF_REDUCED;
        assert(image_sig(&s) == SIG_REDUCED[f]);
        assert(SIG_FULL[f] != SIG_REDUCED[f]);          /* REDUCED differs in geometry */
    }
}

/* every form, both profiles, phases 0..15, the boundary levels, valid and invalid coordinates: levels 0..5 and
 * nothing outside the grid; OFF is empty; a REDUCED image is made of 2 x 2 blocks capped at level 3 */
static void bounds(void)
{
    static const uint8_t LV[] = {0, 1, 50, 99, 100, 255};
    unsigned f, q, p, e, d, c, x, y;
    for (f = 0; f < PF_FORM_COUNT; f++)
        for (q = 0; q <= PF_FULL; q++)
            for (p = 0; p < 16; p++)
                for (e = 0; e < 6; e++)
                    for (d = 0; d < 6; d += (e == 0 ? 1 : 5))
                        for (c = 0; c < 6; c += (d == 0 ? 1 : 5)) {
                            pf_scene s = {.visual_seed = 0xdeadbeefu ^ (uint32_t)(f * 977u + p), .form = (uint8_t)f,
                                          .phase = (uint8_t)p, .energy = LV[e], .density = LV[d], .chaos = LV[c],
                                          .quality = (uint8_t)q, .accent_role = (uint8_t)(c & 1u ? 0xff : p & 7u)};
                            for (y = 0; y < PF_GRID + 2u; y++)
                                for (x = 0; x < PF_GRID + 2u; x++) {
                                    uint8_t v = pf_cell(&s, (uint8_t)x, (uint8_t)y);
                                    assert(v < PF_PALETTE_LEVELS);
                                    if (x >= PF_GRID || y >= PF_GRID || q == PF_OFF)
                                        assert(v == 0);
                                    if (q == PF_REDUCED) {
                                        assert(v <= 3);
                                        assert(v == pf_cell(&s, (uint8_t)(x & ~1u), (uint8_t)(y & ~1u)) ||
                                               x >= PF_GRID || y >= PF_GRID);
                                    }
                                }
                        }
}

/* every family draws something at representative energies, and reads as a different image at another energy, phase
 * and seed; the cell value does not depend on the order the cells are asked in */
static void families(void)
{
    static const uint8_t E[] = {10, 50, 90};
    unsigned f, i, x, y;
    for (f = 0; f < PF_FORM_COUNT; f++) {
        uint32_t seen[3];
        for (i = 0; i < 3; i++) {
            pf_scene s = {.visual_seed = 77u, .form = (uint8_t)f, .phase = (uint8_t)(3 + i * 5), .energy = E[i],
                          .density = 50, .chaos = 40, .quality = PF_FULL, .accent_role = 0xff};
            assert(lit(&s) > 0);
            seen[i] = image_sig(&s);
        }
        assert(seen[0] != seen[1] && seen[1] != seen[2] && seen[0] != seen[2]);
    }
    {
        pf_scene s = {.visual_seed = 9u, .form = PF_GLITCH, .phase = 6, .energy = 60, .density = 50, .chaos = 60,
                      .quality = PF_FULL, .accent_role = 1};
        uint8_t fwd[PF_GRID][PF_GRID];
        for (y = 0; y < PF_GRID; y++)
            for (x = 0; x < PF_GRID; x++)
                fwd[y][x] = pf_cell(&s, (uint8_t)x, (uint8_t)y);
        for (y = PF_GRID; y-- > 0;)
            for (x = PF_GRID; x-- > 0;)
                assert(pf_cell(&s, (uint8_t)x, (uint8_t)y) == fwd[y][x]);
    }
}

/* a quiet scene is calmer, not undefined: zero energy still draws, but fewer or equal cells than full energy */
static void quiet(void)
{
    unsigned f;
    for (f = 0; f < PF_FORM_COUNT; f++) {
        pf_scene lo = {.visual_seed = 5u, .form = (uint8_t)f, .phase = 2, .energy = 0, .density = 0, .chaos = 0,
                       .quality = PF_FULL, .accent_role = 0xff};
        pf_scene hi = lo;
        hi.energy = 100;
        hi.density = 100;
        hi.chaos = 100;
        assert(lit(&lo) > 0);
        assert(lit(&lo) <= lit(&hi));
    }
}

int main(void)
{
    mapping_and_colors();
    hash_vectors();
    every_style();
    every_palette_entry();
    shapes();
    fixed_signatures();
    bounds();
    families();
    quiet();
    puts("test_pixel_core: all passed");
    return 0;
}
