/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE palettes: the design's sRGB references (5.2) as RGB565, dark to light; index 0 is the caller's background. */
#include "pixel.h"

static const uint16_t PAL[PF_PAL_COUNT][5] = {
    {0xa945, 0xd9e5, 0xfb06, 0xfce8, 0xff14}, /* INFERNO */
    {0x9927, 0xc9a9, 0xea0b, 0xfb90, 0xfe9a}, /* BLOOD */
    {0x33e6, 0x5d67, 0x86c7, 0xb76a, 0xeff8}, /* TOXIC */
    {0x92a4, 0xc3c4, 0xed05, 0xfe8a, 0xff95}, /* IMPACT */
    {0x1b51, 0x2477, 0x25dc, 0x6f3f, 0xcfdf}, /* CIRCUIT */
    {0x6a54, 0x82d9, 0xabbe, 0xd4bf, 0xeebf}, /* VOID */
    {0x7294, 0xab1a, 0xec5e, 0x571e, 0xcfcc}, /* GLITCH */
    {0x530e, 0x7433, 0x9d57, 0xcebb, 0xf7bf}, /* NEUTRAL */
};

uint16_t pf_palette_color(uint8_t palette, uint8_t index, uint16_t bg)
{
    if (palette >= PF_PAL_COUNT || index == 0u || index > 5u)
        return bg;
    return PAL[palette][index - 1u];
}
