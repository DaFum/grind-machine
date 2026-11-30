/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "pixel.h"

/* the design's style table (5.3), written out independently of the implementation's table */
static const uint8_t expected[22][2] = {
    {PF_BLAST, PF_INFERNO}, {PF_BLAST, PF_INFERNO},
    {PF_FRACTURE, PF_INFERNO}, {PF_BLAST, PF_INFERNO},
    {PF_CHAOS, PF_TOXIC}, {PF_SCAN, PF_TOXIC}, {PF_CHAOS, PF_TOXIC},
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

int main(void)
{
    mapping_and_colors();
    hash_vectors();
    every_style();
    every_palette_entry();
    puts("test_pixel_core: all passed");
    return 0;
}
