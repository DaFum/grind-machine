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
    {0xA82828, 0xD83C28, 0xFB6030, 0xFF9E43, 0xFFE1A0},   /* INFERNO */
    {0x9A2639, 0xC8344A, 0xEC4058, 0xFB7181, 0xFFD0D0},   /* BLOOD */
    {0x367E36, 0x58AC38, 0x85D938, 0xB5EF50, 0xECFFC0},   /* TOXIC */
    {0x925420, 0xC27B24, 0xEDA32C, 0xFFD151, 0xFFF0AC},   /* IMPACT */
    {0x1D688E, 0x258EBC, 0x27BAE4, 0x6CE6FA, 0xCCFAFF},   /* CIRCUIT */
    {0x6949A0, 0x865BCB, 0xAB74F2, 0xD096FF, 0xEFD7FF},   /* VOID */
    {0x7751A6, 0xAC60D5, 0xED88F7, 0x50E2F5, 0xCCF861},   /* GLITCH */
    {0x526172, 0x748699, 0x9CABBC, 0xC9D4DF, 0xF3F7FF},   /* NEUTRAL */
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
            if (i == 1u) {
                unsigned r = ((want >> 11) & 31u) * 8u, g = ((want >> 5) & 63u) * 4u, b = (want & 31u) * 8u;
                assert(3u * r + 6u * g + b >= 380u);  /* the darkest cell is visible on the near-black field */
            }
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

/* PF03 reference frames: seed 123, phase 4, energy 80, density 65, chaos 35, accent role 0. */
static const uint32_t SIG_FULL[PF_FORM_COUNT] = {
    UINT32_C(0x195afbe5), UINT32_C(0x9770748d), UINT32_C(0x06d577d6), UINT32_C(0x86436705),
    UINT32_C(0xa5eab7ca), UINT32_C(0xc4f9299e), UINT32_C(0x64e36409), UINT32_C(0xbb4272f9)};
static const uint32_t SIG_REDUCED[PF_FORM_COUNT] = {
    UINT32_C(0x2431cb7d), UINT32_C(0x72aab851), UINT32_C(0xb884e9c9), UINT32_C(0xa7517845),
    UINT32_C(0x27ea63ed), UINT32_C(0x566a3ee5), UINT32_C(0x0814a4e1), UINT32_C(0x3c911ced)};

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

/* PF05 / T21: one fixed-width digest over the whole matrix - 8 forms x 8 palettes x 3 qualities x 16 phases, the 23 style
 * entries plus the unknown (neutral) style, and the palette colours - so the host build and the WASM core lane can be
 * compared by one number instead of by two builds agreeing with themselves. Bytes are hashed in a fixed order
 * (never a struct). The expected value was recorded from this build; it pins parity, it is not an independent oracle. */
#define MATRIX_SIG UINT32_C(0x88e0c7ce)
static uint32_t matrix_sig(void)
{
    uint32_t h = UINT32_C(2166136261);
    unsigned f, p, q, ph, a, n;
#define FEED(b) (h = (h ^ (uint32_t)(b)) * UINT32_C(16777619))
    for (f = 0; f < PF_FORM_COUNT; f++)
        for (p = 0; p < PF_PAL_COUNT; p++)
            for (q = 0; q < 3u; q++)
                for (ph = 0; ph < 16u; ph++) {
                    pf_scene s = {.visual_seed = 0x5eed0001u + f * 7u + p, .form = (uint8_t)f, .palette = (uint8_t)p,
                                  .phase = (uint8_t)ph, .energy = (uint8_t)(ph * 6u), .density = 65, .chaos = 35,
                                  .quality = (uint8_t)q, .accent_role = (uint8_t)(ph & 7u)};
                    unsigned x, y;
                    for (y = 0; y < PF_GRID; y++)
                        for (x = 0; x < PF_GRID; x++)
                            FEED(pf_cell(&s, (uint8_t)x, (uint8_t)y));
                }
    for (a = 0; a < 23u; a++)
        for (n = 0; n < 3u; n++) {
            uint8_t form, pal;
            pf_style_map(1, (uint8_t)a, (uint8_t)(2u + n), (uint8_t)(3u + n), &form, &pal);
            FEED(form); FEED(pal);
        }
    {
        uint8_t form, pal;
        pf_style_map(0, 0, 0, 0, &form, &pal);
        FEED(form); FEED(pal);
        assert(pal == PF_NEUTRAL);                      /* an unknown origin is the neutral palette */
    }
    for (p = 0; p < PF_PAL_COUNT; p++)
        for (q = 0; q < PF_PALETTE_LEVELS; q++) {
            uint16_t c = pf_palette_color((uint8_t)p, (uint8_t)q, 0x0841u);
            FEED(c & 0xffu); FEED(c >> 8);
        }
#undef FEED
    return h;
}
static void matrix_parity(void)
{
    uint32_t a = matrix_sig();
    printf("pixel_core matrix signature 0x%08x\n", (unsigned)a);
    assert(a == matrix_sig());                          /* deterministic replay */
    assert(a == MATRIX_SIG);
}

int main(void)
{
    mapping_and_colors();
    hash_vectors();
    every_style();
    every_palette_entry();
    shapes();
    fixed_signatures();
    matrix_parity();
    bounds();
    families();
    quiet();
    puts("test_pixel_core: all passed");
    return 0;
}
