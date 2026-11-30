/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE palettes: the design's sRGB references (5.2) as RGB565, dark to light; index 0 is the caller's background. */
#include "pixel.h"

static const uint16_t PAL[PF_PAL_COUNT][5] = {
    {0x4041, 0x98c3, 0xea28, 0xfb82, 0xff98}, /* INFERNO */
    {0x2021, 0x6042, 0x98c3, 0xd924, 0xfd34}, /* BLOOD */
    {0x0162, 0x1326, 0x262b, 0xa726, 0xeff9}, /* TOXIC */
    {0x40c0, 0x9201, 0xdba0, 0xfde4, 0xffd8}, /* IMPACT */
    {0x0988, 0x12ee, 0x0c96, 0x269d, 0xcfdf}, /* CIRCUIT */
    {0x18c9, 0x48f2, 0x79dd, 0xc43f, 0xeebf}, /* VOID */
    {0x3170, 0x80d1, 0xc13a, 0x05ba, 0xa726}, /* GLITCH */
    {0x10a2, 0x4208, 0x738e, 0xa514, 0xe73c}, /* NEUTRAL */
};

uint16_t pf_palette_color(uint8_t palette, uint8_t index, uint16_t bg)
{
    if (palette >= PF_PAL_COUNT || index == 0u || index > 5u)
        return bg;
    return PAL[palette][index - 1u];
}
