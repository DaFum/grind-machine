/* SPDX-License-Identifier: GPL-3.0-only */
/* BLAST IGNITION scene (docs/superpowers/specs/2026-11-27-grind-blast-ignition-design.md): the title card and an eight-track,
 * sixteen-step motif drawn with the existing canvas (cv_*), the MD_F3 font and a local five-colour palette. Included once
 * from boot_ui.c (firmware) or from a test fixture after the graphics; nothing here touches the stored theme. */
#include "boot_anim.h"
static const uint16_t GM_BOOT_BG = RGB(8, 8, 9);
static const uint16_t GM_BOOT_DIM = RGB(49, 26, 29);
static const uint16_t GM_BOOT_RED = RGB(188, 37, 45);
static const uint16_t GM_BOOT_HOT = RGB(244, 76, 81);
static const uint16_t GM_BOOT_PAPER = RGB(246, 240, 239);
static const uint16_t GM_BOOT_PATTERN[8] = {
    0x5555u, 0xAAAAu, 0x5555u, 0x8888u,
    0x0800u, 0x2000u, 0x8000u, 0x8001u
};
/* Draw one complete column, including the independent cursor marker.
 * Shared by full and incremental rendering: a clean pixel is never guessed. */
static void gm_boot_column(gm_boot_frame f, uint32_t c)
{
    uint32_t r;
    int32_t x = 25 + 12 * (int32_t)c;
    for (r = 0; r < 8u; r++) {
        uint16_t color = GM_BOOT_DIM;
        if (f.phase != GM_BOOT_WAKE && c < f.revealed && ((GM_BOOT_PATTERN[r] >> c) & 1u))
            color = f.phase == GM_BOOT_ATTACK && c == f.cursor ? GM_BOOT_HOT : GM_BOOT_RED;
        cv_rect(x, 138 + 7 * (int32_t)r, 10, 4, color);
    }
    if (c == f.cursor)
        cv_rect(x, 131, 10, 2, GM_BOOT_HOT);
}
/* Procedural layer (T19): a kernel that wakes, expands and fractures into shards. Integer hash of a per-session seed, five-colour
 * palette only, every rectangle inside the fixed band x 22..218, y 130..194 (GM_BOOT_FX_*), so a bounded window can repaint it
 * and the two-window full scene still agrees with it. Independent of audio, theme and the running song. */
#define GM_BOOT_FX_X 20
#define GM_BOOT_FX_Y 128
#define GM_BOOT_FX_W 200
#define GM_BOOT_FX_H 68
static uint32_t gm_boot_seed = 0x51F0A1u;
static uint32_t gm_boot_hash(uint32_t i)
{
    uint32_t h = (gm_boot_seed ^ (i * 0x9E3779B1u)) * 0x2C1B3C6Du;
    h ^= h >> 15;
    h *= 0x297A2D39u;
    return h ^ (h >> 13);
}
static void gm_boot_fx(gm_boot_frame f)
{
    uint32_t i;
    if (f.phase == GM_BOOT_IGNITION && f.impact == 0u) {          /* core wake: the kernel grows */
        int32_t s = 2 + (int32_t)f.revealed;
        cv_rect(120 - s / 2, 162 - s / 2, s, s, GM_BOOT_HOT);
    } else if (f.phase == GM_BOOT_IGNITION) {                     /* ignition: kernel holds, shards appear one by one */
        cv_rect(111, 153, 18, 18, GM_BOOT_RED);
        for (i = 0; i < f.cursor; i++) {
            uint32_t a = gm_boot_hash(i), b = gm_boot_hash(i + 64u), z = 2u + (a >> 28) % 4u;
            cv_rect(26 + (int32_t)(a % 188u), 134 + (int32_t)(b % 52u), (int32_t)z, (int32_t)z,
                    i & 1u ? GM_BOOT_HOT : GM_BOOT_PAPER);
        }
    } else if (f.phase == GM_BOOT_ATTACK) {                       /* fracture: the shards fly apart, wrapping inside the band */
        for (i = 0; i < 16u; i++) {
            uint32_t a = gm_boot_hash(i), b = gm_boot_hash(i + 64u), z = 2u + (a >> 28) % 4u;
            uint32_t dx = (b >> 20) & 1u ? 3u : 185u, dy = (b >> 21) & 1u ? 2u : 50u;
            cv_rect(26 + (int32_t)((a + f.cursor * dx) % 188u), 134 + (int32_t)((b + f.cursor * dy) % 52u),
                    (int32_t)z, (int32_t)z, f.impact == 1u ? GM_BOOT_HOT : GM_BOOT_DIM);
        }
    }
}
/* The layer's own change key: zero where it draws nothing (WAKE, READY, FINISHED). */
static uint32_t gm_boot_fx_key(gm_boot_frame f)
{
    return f.phase == GM_BOOT_IGNITION || f.phase == GM_BOOT_ATTACK ? gm_boot_key(f) : 0u;
}
static void gm_boot_scene(gm_boot_frame f)
{
    uint32_t c;
    int wake = f.phase == GM_BOOT_WAKE;
    uint16_t title = f.phase >= GM_BOOT_ATTACK ? GM_BOOT_PAPER : GM_BOOT_RED;
    uint16_t sub = wake ? GM_BOOT_DIM : f.phase >= GM_BOOT_READY ? GM_BOOT_PAPER : GM_BOOT_HOT;
    cv_frame(8, 8, 224, 224, GM_BOOT_DIM);
    md_text((240 - md_text_w(&MD_F3, 8, "GRIND")) / 2, 44, &MD_F3, 8, "GRIND", title);
    md_text((240 - md_text_w(&MD_F3, 4, "MACHINE")) / 2, 96, &MD_F3, 4, "MACHINE", sub);
    md_text((240 - md_text_w(&MD_F3, 2, "FM-1 EDITION")) / 2, 210, &MD_F3, 2,
            "FM-1 EDITION", wake ? GM_BOOT_DIM : GM_BOOT_PAPER);
    cv_rect(24, 124, 192, 2, f.phase >= GM_BOOT_READY ? GM_BOOT_RED : GM_BOOT_DIM);
    for (c = 0; c < 16u; c++)
        gm_boot_column(f, c);
    gm_boot_fx(f);
    if (f.impact) {
        uint16_t color = f.impact == 1u ? GM_BOOT_HOT : GM_BOOT_DIM;
        cv_line(22, 46, 36, 52, color); cv_line(20, 68, 34, 68, color);
        cv_line(22, 90, 36, 84, color); cv_line(204, 52, 218, 46, color);
        cv_line(206, 68, 220, 68, color); cv_line(204, 84, 218, 90, color);
        if (f.impact == 1u)
            cv_rect(44, 64, 152, 2, GM_BOOT_RED);
    }
}
static void gm_boot_window(gm_boot_frame f, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    /* Only the fixed, bounded windows below reach this private helper. */
    cv_oy = 0;
    cv_begin_win(x, y, w, h, 0, GM_BOOT_BG);
    gm_boot_scene(f);
    cv_blit(0, 0);
    cv_oy = 0;
}
static void gm_boot_draw_full(gm_boot_frame f)
{
    gm_boot_window(f, 0, 0, 240, 120);
    gm_boot_window(f, 0, 120, 240, 120);
}
/* Compare visible column properties, not elapsed time. Every pattern column
 * contains at least one set bit. A skipped sample can reveal multiple columns;
 * old/new cursor columns must also be refreshed to erase the old highlight. */
static uint32_t gm_boot_column_key(gm_boot_frame f, uint32_t c)
{
    uint32_t lit = f.phase != GM_BOOT_WAKE && c < f.revealed;
    uint32_t cursor = c == f.cursor;
    uint32_t hot = lit && cursor && f.phase == GM_BOOT_ATTACK;
    return lit | (cursor << 1) | (hot << 2);
}
static void gm_boot_columns_window(gm_boot_frame f, uint32_t first, uint32_t last)
{
    uint32_t c;
    /* Inclusive column range; y=131..190 contains the marker and all eight
     * rows. The 2-pixel gaps are restored by clearing the bounded canvas. */
    cv_oy = 0;
    cv_begin_win(25u + 12u * first, 131u, 12u * (last - first) + 10u, 60u, 0, GM_BOOT_BG);
    for (c = first; c <= last; c++)
        gm_boot_column(f, c);
    gm_boot_fx(f);
    cv_blit(0, 0);
    cv_oy = 0;
}
static void gm_boot_draw_changed(gm_boot_frame old, gm_boot_frame f)
{
    uint32_t c = 0;
    if (gm_boot_key(old) == gm_boot_key(f))
        return;
    /* WAKE also changes the footer, outside the dynamic windows. Native boot
     * normally uses a full first frame; retain correctness for preview callers. */
    if (old.phase == GM_BOOT_WAKE || f.phase == GM_BOOT_WAKE) {
        gm_boot_draw_full(f);
        return;
    }
    if (old.phase != f.phase || old.impact != f.impact)
        gm_boot_window(f, 20, 36, 201, 88);
    if ((old.phase >= GM_BOOT_READY) != (f.phase >= GM_BOOT_READY))
        gm_boot_window(f, 24, 124, 192, 2);
    /* Coalesce contiguous dirty columns, but do not transmit clean spans.
     * All windows retain the existing canvas/DMA ownership protocol. */
    if (gm_boot_fx_key(old) != gm_boot_fx_key(f)) {
        gm_boot_window(f, GM_BOOT_FX_X, GM_BOOT_FX_Y, GM_BOOT_FX_W, GM_BOOT_FX_H);
        return;                                 /* the band contains every column and the marker */
    }
    while (c < 16u) {
        uint32_t first;
        if (gm_boot_column_key(old, c) == gm_boot_column_key(f, c)) {
            c++;
            continue;
        }
        first = c++;
        while (c < 16u && gm_boot_column_key(old, c) != gm_boot_column_key(f, c))
            c++;
        gm_boot_columns_window(f, first, c - 1u);
    }
}
