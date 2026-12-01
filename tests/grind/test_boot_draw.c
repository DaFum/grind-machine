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
    gm_boot_frame f = gm_boot_sample(t > 999u ? 999u : t);
    gm_boot_draw_full(f);
}
static void wake_full(void)
{
    gm_boot_frame f = {GM_BOOT_WAKE, 0, GM_BOOT_NO_COLUMN, 0};
    gm_boot_draw_full(f);
}

static uint32_t count_in_band(uint16_t color)
{
    uint32_t x, y, n = 0;
    for (y = 128; y < 196u; y++)
        for (x = 20; x < 220u; x++)
            n += fb[y * 240u + x] == color;
    return n;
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
    check("0 ms: nothing revealed yet, the kernel is a 2-pixel dot", PX(25, 138) == 0x30C3 && PX(120, 162) == 0xF26A && PX(120, 164) == 0x0841);
    clear_fb();
    full_at(199);
    check("199 ms: the kernel is 17 px, the first 15 columns are lit", PX(112, 154) == 0xF26A && PX(128, 170) == 0xF26A && PX(25, 138) == 0xB925);
    clear_fb();
    full_at(200);
    check("200 ms: no shard yet", count_in_band(0xF79D) == 0);
    check("200 ms: expansion starts - a red 18-px core, the strike line hot, no shard yet", PX(111, 153) == 0xB925 && PX(44, 64) == 0xB925 && PX(25, 131) == 0xF26A);
    clear_fb();
    full_at(449);
    check("449 ms: shards stand in the band", count_in_band(0xF79D) > 0 && PX(44, 64) == 0xB925);
    clear_fb();
    full_at(450);
    check("450 ms: fracture - the title turns paper, the marker is hot", PX(44, 44) == 0xF79D && PX(25, 131) == 0xF26A);
    clear_fb();
    full_at(749);
    check("749 ms: the last fracture frame, dim strike lines", PX(22, 46) == 0x0841 || PX(22, 46) == 0x30C3);
    clear_fb();
    full_at(750);
    check("750 ms: READY - the card holds, the divider is red, no marker", PX(66, 96) == 0xF79D && PX(24, 124) == 0xB925 && PX(121, 131) == 0x0841);
    clear_fb();
    full_at(999);
    check("999 ms: still the same READY card", PX(66, 96) == 0xF79D && PX(24, 124) == 0xB925 && PX(121, 131) == 0x0841);
    check("text widths 152, 108 and 94", w8 == 152 && w4 == 108 && w2 == 94);
}

static void palette_only(void)
{
    uint32_t t, i, ok = 1, off = 0;
    for (t = 0; t < 1000u; t += 25u) {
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
    static const uint32_t seq[] = {0, 100, 199, 200, 300, 449, 450, 600, 749, 750, 999};
    static const uint32_t skip[][2] = {{0, 750}, {200, 999}, {100, 600}};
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
    for (i = 0; i < 3u; i++) {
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
        gm_boot_frame a = gm_boot_sample(100);
        uint32_t px = host_blit_px, wins = host_wins;
        gm_boot_draw_changed(a, a);
        check("an identical sample sends nothing", host_blit_px == px && host_wins == wins);
        px = host_blit_px;
        gm_boot_draw_changed(gm_boot_sample(0), gm_boot_sample(30));
        check("a dirty update is a bounded window, not the screen", host_blit_px - px <= 200u * 68u && host_blit_px > px);
    }
}

/* Frozen 1.x scene plus an independently written reference of the procedural layer. Do not share the production
 * helpers: a regression there must fail this comparison. */
static uint32_t ref_h(uint32_t seed, uint32_t i)
{
    uint32_t h = (seed ^ (i * 0x9E3779B1u)) * 0x2C1B3C6Du;
    h ^= h >> 15;
    h *= 0x297A2D39u;
    return h ^ (h >> 13);
}
static void ref_fx(gm_boot_frame f, uint32_t seed)
{
    uint32_t i;
    if (f.phase == GM_BOOT_IGNITION && f.impact == 0) {
        int s = 2 + f.revealed;
        cv_rect(120 - s / 2, 162 - s / 2, s, s, GM_BOOT_HOT);
    } else if (f.phase == GM_BOOT_IGNITION) {
        cv_rect(111, 153, 18, 18, GM_BOOT_RED);
        for (i = 0; i < f.cursor; i++) {
            uint32_t a = ref_h(seed, i), b = ref_h(seed, i + 64), z = 2 + (a >> 28) % 4;
            cv_rect(26 + a % 188, 134 + b % 52, z, z, (i & 1) ? GM_BOOT_HOT : GM_BOOT_PAPER);
        }
    } else if (f.phase == GM_BOOT_ATTACK) {
        for (i = 0; i < 16; i++) {
            uint32_t a = ref_h(seed, i), b = ref_h(seed, i + 64), z = 2 + (a >> 28) % 4;
            uint32_t sx = ((b >> 20) & 1) ? 3 : 185, sy = ((b >> 21) & 1) ? 2 : 50;
            cv_rect(26 + (a + f.cursor * sx) % 188, 134 + (b + f.cursor * sy) % 52, z, z,
                    f.impact == 1 ? GM_BOOT_HOT : GM_BOOT_DIM);
        }
    }
}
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
    ref_fx(f, gm_boot_seed);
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
    static const uint32_t at[] = {0, 1, 99, 100, 199, 200, 201, 249, 250, 324, 325, 449, 450, 451, 524, 525, 599, 600, 601, 749,
                                  750, 751, 999, 1000};
    gm_boot_frame frames[1 + sizeof at / sizeof at[0]];
    static uint16_t expected[240 * 240];
    uint32_t n = 0, i, j, ok = 1;
    frames[n++] = (gm_boot_frame){GM_BOOT_WAKE, 0, GM_BOOT_NO_COLUMN, 0};
    for (i = 0; i < sizeof at / sizeof at[0]; i++)
        frames[n++] = gm_boot_sample(at[i]);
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
    check("all 25 full scenes and 625 directed transitions match the independent oracle", ok);
}

static void transfer_cost(void)
{
    /* Windows: the effect band 200x68 = 13600, the title block 201x88 = 17688, the divider 192x2 = 384. */
    static const struct { uint32_t from, to, pixels, windows; } cases[] = {
        {0, 15, 13600, 1},       /* core wake: one band */
        {0, 30, 13600, 1},       /* skipped wake samples: still one band */
        {200, 230, 13600, 1},    /* expansion: one band */
        {199, 200, 31288, 2},    /* impact appears: title block + band */
        {450, 480, 13600, 1},    /* fracture */
        {449, 450, 31288, 2},    /* phase change: title block + band */
        {599, 600, 31288, 2},    /* impact change */
        {749, 750, 31672, 3},    /* ready: title block + divider + band */
        {750, 999, 0, 0},        /* identical READY */
        {0, 750, 31672, 3}       /* skipped the whole presentation */
    };
    uint32_t i, ok = 1, new_px = 0, new_wins = 0, bound = 0, steps = 0;
    gm_boot_frame old;
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint32_t px, wins;
        gm_boot_frame a = gm_boot_sample(cases[i].from), b = gm_boot_sample(cases[i].to);
        gm_boot_draw_full(a);
        px = host_blit_px; wins = host_wins;
        gm_boot_draw_changed(a, b);
        ok &= host_blit_px - px == cases[i].pixels && host_wins - wins == cases[i].windows;
    }
    check("exact dirty-window pixel and window budgets", ok);
    /* Fixed 15 ms sampling, not a device timing simulation. The first full frame and the native cleanup are excluded. */
    old = gm_boot_sample(0);
    gm_boot_draw_full(old);
    for (i = 15; i < 1000u; i += 15u) {
        gm_boot_frame f = gm_boot_sample(i);
        uint32_t px = host_blit_px, wins = host_wins;
        if (gm_boot_key(old) != gm_boot_key(f)) {
            steps++;
            if (old.phase != f.phase || old.impact != f.impact)
                bound += 17688u;
            if ((old.phase >= GM_BOOT_READY) != (f.phase >= GM_BOOT_READY))
                bound += 384u;
        }
        gm_boot_draw_changed(old, f);
        new_px += host_blit_px - px;
        new_wins += host_wins - wins;
        old = f;
    }
    bound += steps * 13600u;
    printf("boot transfers (15 ms samples, %u frames): %u pixels/%u windows; full-screen redraws would be %u\n",
           (unsigned)steps, (unsigned)new_px, (unsigned)new_wins, (unsigned)(steps * 57600u));
    check("a presentation never sends more than the dirty windows", new_px <= bound);
    check("and stays below 30 percent of redrawing the screen each frame", new_px * 10u < steps * 57600u * 3u);
}

static void seed_and_wake(void)
{
    static uint16_t first[240 * 240];
    uint32_t keep = gm_boot_seed, ok = 1, d = 0, i;
    gm_boot_frame f = gm_boot_sample(300), w = {GM_BOOT_WAKE, 0, GM_BOOT_NO_COLUMN, 0};
    clear_fb();
    gm_boot_draw_full(f);
    memcpy(first, fb, sizeof fb);
    clear_fb();
    gm_boot_draw_full(f);
    ok &= memcmp(first, fb, sizeof fb) == 0;                    /* the same seed reproduces the frame */
    check("a fixed seed reproduces the identical frame", ok);
    gm_boot_seed = keep ^ 0x00C0FFEEu;
    clear_fb();
    gm_boot_draw_full(f);
    for (i = 0; i < 240u * 240u; i++)
        d += fb[i] != first[i];
    check("another seed moves the geometry", d > 0);
    gm_boot_seed = keep ^ 0x00C0FFEEu;                           /* seed changes never touch the static WAKE card */
    clear_fb();
    gm_boot_draw_full(w);
    memcpy(first, fb, sizeof fb);
    gm_boot_seed = keep;
    clear_fb();
    gm_boot_draw_full(w);
    check("the static SYSTEM WAKE card does not depend on the seed", memcmp(first, fb, sizeof fb) == 0);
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
    seed_and_wake();
    theme_untouched();
#endif
    printf(fails ? "test_boot_draw: %d FAILED\n" : "test_boot_draw: all passed\n", fails);
    return fails != 0;
}
