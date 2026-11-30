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
    {PF_BLAST, PF_INFERNO},      {PF_CHAOS, PF_TOXIC},        {PF_SCAN, PF_TOXIC},
    {PF_CHAOS, PF_TOXIC},        {PF_BLAST, PF_BLOOD},        {PF_MATH, PF_CIRCUIT},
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
