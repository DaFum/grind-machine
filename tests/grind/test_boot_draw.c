/* SPDX-License-Identifier: GPL-3.0-only */
/* BA02: the BLAST IGNITION scene on the host framebuffer. Built with GRIND_NATIVE=0 (the existing title only) and =1. */
#undef NDEBUG
#include <assert.h>
#include "../ui_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

#if GRIND_NATIVE
#define PX(x, y) fb[(y) * 240u + (x)]
static uint16_t pal(uint32_t i)
{
    static const uint16_t p[5] = {RGB(8, 8, 9), RGB(49, 26, 29), RGB(188, 37, 45), RGB(244, 76, 81), RGB(246, 240, 239)};
    return p[i];
}
static void clear_fb(void) { memset(fb, 0, sizeof fb); }
static void full_at(uint32_t t)
{
    gm_boot_frame f = gm_boot_sample(t > 399u ? 399u : t);
    gm_boot_draw_full(f);
}
static void wake_full(void)
{
    gm_boot_frame f = {GM_BOOT_WAKE, 0, GM_BOOT_NO_COLUMN, 0};
    gm_boot_draw_full(f);
}

static void probes(void)
{
    uint32_t ok = 1;
    int32_t w8 = md_text_w(&MD_F3, 8, "GRIND"), w4 = md_text_w(&MD_F3, 4, "MACHINE"), w2 = md_text_w(&MD_F3, 2, "FM-1 EDITION");
    clear_fb();
    wake_full();
    ok &= PX(0, 0) == 0x0841 && PX(8, 8) == 0x30C3 && PX(44, 44) == 0xB925;
    check("wake: the dark card, its frame and the red title", ok);
    clear_fb();
    full_at(0);
    check("0 ms: nothing revealed yet", PX(25, 138) == 0x30C3);
    clear_fb();
    full_at(60);
    check("60 ms: the first columns lit, the cursor hot", PX(25, 138) == 0xB925 && PX(121, 131) == 0xF26A);
    clear_fb();
    full_at(199);
    check("199 ms: the strike's line is red", PX(44, 64) == 0xB925);
    clear_fb();
    full_at(200);
    check("200 ms: the strike lines hand over, the title is paper", PX(44, 64) == 0xF79D && PX(121, 138) == 0xF26A && PX(121, 145) == 0x30C3);
    clear_fb();
    full_at(340);
    check("340 ms: the card holds", PX(66, 96) == 0xF79D && PX(24, 124) == 0xB925 && PX(121, 131) == 0x0841);
    check("text widths 152, 108 and 94", w8 == 152 && w4 == 108 && w2 == 94);
}

static void palette_only(void)
{
    uint32_t t, i, ok = 1, off = 0;
    for (t = 0; t < 400u; t += 20u) {
        clear_fb();
        full_at(t);
        for (i = 0; i < 240u * 240u; i++) {
            uint32_t k, hit = 0;
            for (k = 0; k < 5u; k++)
                hit |= fb[i] == pal(k);
            if (!hit)
                off++;
        }
    }
    ok &= off == 0;
    check("every pixel belongs to the five-entry local palette", ok);
}

static void incremental_equals_full(void)
{
    static const uint32_t seq[] = {0, 60, 119, 120, 199, 200, 279, 280, 399};
    static const uint32_t skip[][2] = {{0, 280}, {120, 399}};
    static uint16_t expected[240 * 240];
    uint32_t i, ok = 1;
    for (i = 1; i < sizeof seq / sizeof seq[0]; i++) {
        gm_boot_frame a = gm_boot_sample(seq[i - 1]), b = gm_boot_sample(seq[i]);
        clear_fb();
        gm_boot_draw_full(b);
        memcpy(expected, fb, sizeof fb);
        clear_fb();
        gm_boot_draw_full(a);
        gm_boot_draw_changed(a, b);
        ok &= memcmp(expected, fb, sizeof fb) == 0;
    }
    for (i = 0; i < 2u; i++) {
        gm_boot_frame a = gm_boot_sample(skip[i][0]), b = gm_boot_sample(skip[i][1]);
        clear_fb();
        gm_boot_draw_full(b);
        memcpy(expected, fb, sizeof fb);
        clear_fb();
        gm_boot_draw_full(a);
        gm_boot_draw_changed(a, b);
        ok &= memcmp(expected, fb, sizeof fb) == 0;
    }
    check("a dirty update equals a full redraw (steps and skipped samples)", ok);
    {
        gm_boot_frame a = gm_boot_sample(60);
        uint32_t px = host_blit_px, wins = host_wins;
        gm_boot_draw_changed(a, a);
        check("an identical sample sends nothing", host_blit_px == px && host_wins == wins);
        px = host_blit_px;
        gm_boot_draw_changed(gm_boot_sample(0), gm_boot_sample(30));
        check("a dirty update is a bounded window, not the screen", host_blit_px - px <= 192u * 70u && host_blit_px > px);
    }
}

/* Frozen 1.x scene as an independent pixel oracle. Do not share the new
 * column helper: a regression in that helper must fail this comparison. */
static void legacy_scene(gm_boot_frame f)
{
    uint32_t r, c;
    int wake = f.phase == GM_BOOT_WAKE;
    uint16_t title = f.phase >= GM_BOOT_ATTACK ? GM_BOOT_PAPER : GM_BOOT_RED;
    uint16_t sub = wake ? GM_BOOT_DIM : f.phase >= GM_BOOT_READY ? GM_BOOT_PAPER : GM_BOOT_HOT;
    cv_frame(8, 8, 224, 224, GM_BOOT_DIM);
    md_text((240 - md_text_w(&MD_F3, 8, "GRIND")) / 2, 44, &MD_F3, 8, "GRIND", title);
    md_text((240 - md_text_w(&MD_F3, 4, "MACHINE")) / 2, 96, &MD_F3, 4, "MACHINE", sub);
    md_text((240 - md_text_w(&MD_F3, 2, "FM-1 EDITION")) / 2, 210, &MD_F3, 2,
            "FM-1 EDITION", wake ? GM_BOOT_DIM : GM_BOOT_PAPER);
    cv_rect(24, 124, 192, 2, f.phase >= GM_BOOT_READY ? GM_BOOT_RED : GM_BOOT_DIM);
    for (r = 0; r < 8u; r++) {
        for (c = 0; c < 16u; c++) {
            uint16_t color = GM_BOOT_DIM;
            if (!wake && c < f.revealed && ((GM_BOOT_PATTERN[r] >> c) & 1u))
                color = f.phase == GM_BOOT_ATTACK && c == f.cursor ? GM_BOOT_HOT : GM_BOOT_RED;
            cv_rect(25 + 12 * (int32_t)c, 138 + 7 * (int32_t)r, 10, 4, color);
        }
    }
    if (f.cursor < GM_BOOT_NO_COLUMN)
        cv_rect(25 + 12 * (int32_t)f.cursor, 131, 10, 2, GM_BOOT_HOT);
    if (f.impact) {
        uint16_t color = f.impact == 1u ? GM_BOOT_HOT : GM_BOOT_DIM;
        cv_line(22, 46, 36, 52, color); cv_line(20, 68, 34, 68, color);
        cv_line(22, 90, 36, 84, color); cv_line(204, 52, 218, 46, color);
        cv_line(206, 68, 220, 68, color); cv_line(204, 84, 218, 90, color);
        if (f.impact == 1u)
            cv_rect(44, 64, 152, 2, GM_BOOT_RED);
    }
}

static void legacy_full(gm_boot_frame f)
{
    uint32_t y;
    for (y = 0; y < 240u; y += 120u) {
        cv_oy = 0;
        cv_begin_win(0, y, 240, 120, 0, GM_BOOT_BG);
        legacy_scene(f);
        cv_blit(0, 0);
    }
    cv_oy = 0;
}

static void exhaustive_transitions(void)
{
    gm_boot_frame frames[35];
    static uint16_t expected[240 * 240];
    uint32_t n = 0, i, j, ok = 1;
    frames[n++] = (gm_boot_frame){GM_BOOT_WAKE, 0, GM_BOOT_NO_COLUMN, 0};
    for (i = 0; i < 16u; i++)
        frames[n++] = gm_boot_sample((120u * i + 15u) / 16u);
    for (i = 0; i < 16u; i++)
        frames[n++] = gm_boot_sample(120u + 10u * i);
    frames[n++] = gm_boot_sample(280u);
    frames[n++] = gm_boot_sample(400u);
    for (i = 0; i < n; i++) {
        legacy_full(frames[i]);
        memcpy(expected, fb, sizeof fb);
        gm_boot_draw_full(frames[i]);
        ok &= memcmp(expected, fb, sizeof fb) == 0;
        for (j = 0; j < n; j++) {
            uint32_t px, wins;
            legacy_full(frames[j]);
            px = host_blit_px;
            wins = host_wins;
            gm_boot_draw_changed(frames[j], frames[i]);
            ok &= memcmp(expected, fb, sizeof fb) == 0;
            ok &= host_blit_px - px <= 240u * 240u;
            if (i == j)
                ok &= host_blit_px == px && host_wins == wins;
        }
    }
    check("all 35 full scenes and 1225 directed transitions match the 1.x pixel oracle", ok);
}

static void transfer_cost(void)
{
    static const struct { uint32_t from, to, pixels, windows; } cases[] = {
        {0, 8, 1320, 1},        /* adjacent reveal and cursor */
        {0, 30, 3480, 1},       /* skipped reveals, one contiguous run */
        {120, 130, 1320, 1},    /* adjacent attack cursor */
        {120, 160, 1200, 2},    /* distant cursor: two disjoint columns */
        {199, 200, 19008, 2},   /* logo impact + adjacent columns */
        {279, 280, 18672, 3},   /* logo + divider + last cursor column */
        {280, 399, 0, 0},       /* identical READY */
        {0, 280, 29472, 3}      /* skipped whole attack */
    };
    uint32_t i, ok = 1, old_px = 0, new_px = 0, old_wins = 0, new_wins = 0;
    gm_boot_frame old = gm_boot_sample(0);
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint32_t px, wins;
        gm_boot_frame a = gm_boot_sample(cases[i].from), b = gm_boot_sample(cases[i].to);
        gm_boot_draw_full(a);
        px = host_blit_px; wins = host_wins;
        gm_boot_draw_changed(a, b);
        ok &= host_blit_px - px == cases[i].pixels && host_wins - wins == cases[i].windows;
    }
    check("exact dirty-column pixel and window budgets", ok);
    /* Fixed 15 ms sampling, not a device timing simulation. Initial full
     * frame and final native cleanup are unchanged and excluded. */
    gm_boot_draw_full(old);
    for (i = 15; i < 400u; i += 15u) {
        gm_boot_frame f = gm_boot_sample(i);
        uint32_t px = host_blit_px, wins = host_wins;
        if (old.phase != f.phase || old.impact != f.impact) {
            old_px += 201u * 88u; old_wins++;
        }
        if (old.phase != f.phase || old.revealed != f.revealed || old.cursor != f.cursor) {
            old_px += 192u * 70u; old_wins++;
        }
        gm_boot_draw_changed(old, f);
        new_px += host_blit_px - px;
        new_wins += host_wins - wins;
        old = f;
    }
    printf("boot transfers (15 ms samples): old=%u pixels/%u windows, new=%u pixels/%u windows\n",
           (unsigned)old_px, (unsigned)old_wins, (unsigned)new_px, (unsigned)new_wins);
    check("fixed sampling reduces pixel payload by at least 60 percent", new_px * 5u <= old_px * 2u);
}

static void theme_untouched(void)
{
    uint32_t th, ok = 1;
    for (th = 0; th < (uint32_t)NTHEMES; th++) {
        uint16_t bg, ink;
        uint32_t stored;
        theme_set(THEME_TAG | th);
        bg = C_BG;
        ink = C_INK;
        stored = settings.palette;
        full_at(100);
        ok &= C_BG == bg && C_INK == ink && settings.palette == stored;
    }
    theme_set(THEME_TAG | 0u);
    check("the stored theme and C_BG / C_INK are not changed by the scene", ok);
}
#endif

static void off_build_has_the_old_title(void)
{
    uint32_t ok = 1;
    ui_host_init();
    draw_boot_title();
    ok &= host_wins > 0;
    check("the existing title still draws", ok);
}

int main(void)
{
    off_build_has_the_old_title();
#if GRIND_NATIVE
    probes();
    palette_only();
    incremental_equals_full();
    exhaustive_transitions();
    transfer_cost();
    theme_untouched();
#endif
    printf(fails ? "test_boot_draw: %d FAILED\n" : "test_boot_draw: all passed\n", fails);
    return fails != 0;
}
