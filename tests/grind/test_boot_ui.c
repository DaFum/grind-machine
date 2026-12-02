/* SPDX-License-Identifier: GPL-3.0-only */
/* BA03: the one-shot BLAST IGNITION presentation inside the real UI loop: eligibility, input priority, cleanup. */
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

/* main.c's order: the title, (the inherited waits), the black fill, then the ordinary UI loop */
static void model_boot(int armed)
{
    ui_host_init();
    gm_boot_ui_reset();
    fm1_ms = 900u;
    if (armed)
        draw_boot_title();
    else
        gm_boot_ui.clock.state = GM_BOOT_DONE;
    lcd_fill(0, 0, 240, 240, C_BG);
}
static void at(uint32_t ms)
{
    fm1_ms = ms;
    ui_frame();
}

static void natural_run(void)
{
    static uint16_t base[240 * 240];
    uint32_t ok = 1, frame0;
    model_boot(0);
    at(1000u);
    at(1400u);
    at(1500u);
    memcpy(base, fb, sizeof fb);                      /* the unarmed baseline: what the native UI draws */
    model_boot(1);
    ok &= gm_boot_ui.clock.state == GM_BOOT_PENDING;
    frame0 = ui.frame;
    at(1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE && PX(25, 138) == 0x30C3 && ui.frame == frame0;   /* the scene, not the UI */
    at(1300u);
    ok &= gm_boot_ui.previous.phase == GM_BOOT_IGNITION && gm_boot_ui.previous.impact == 1;
    at(1500u);
    ok &= PX(44, 64) != 0 && gm_boot_ui.previous.phase == GM_BOOT_ATTACK;
    at(1800u);
    ok &= gm_boot_ui.previous.phase == GM_BOOT_READY;
    at(2000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    at(2100u);
    ok &= memcmp(base, fb, sizeof fb) == 0;           /* completion restores the full native framebuffer */
    at(2200u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && ui.frame > frame0;   /* and it cannot restart */
    check("a natural run: WAKE, the scene on the first ordinary draw, then the native UI exactly as unarmed", ok);
}

static void input_cancels_and_counts_once(void)
{
    uint32_t ok = 1, before, pressed_home, shown_base, shown_armed;
    model_boot(0);
    before = ui.home;
    press(B_EDIT);
    at(1000u);
    pressed_home = ui.home;                            /* EDIT acts on the press pass itself */
    ok &= pressed_home != before;
    release_all();
    at(1010u);
    shown_base = ui.home;                              /* EDIT leaves HOME: observable, once */
    ok &= shown_base != before;
    model_boot(1);
    at(1000u);                                         /* the scene is on screen: ACTIVE, not PENDING */
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE && PX(25, 138) == 0x30C3;
    press(B_EDIT);
    at(1010u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;      /* the first input ends it ... */
    ok &= ui.home == pressed_home;                     /* ... and the press acts in that same pass, once */
    release_all();
    at(1020u);
    shown_armed = ui.home;
    ok &= shown_armed == shown_base;                   /* ... and acts exactly once, as without the presentation */
    model_boot(1);                                     /* and from PENDING: before the scene's first draw */
    ok &= gm_boot_ui.clock.state == GM_BOOT_PENDING;
    press(B_EDIT);
    at(1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && PX(25, 138) != 0x30C3 && ui.home == pressed_home;
    release_all();
    at(1010u);
    ok &= ui.home == shown_base;                       /* the same single action */
    check("the first button press cancels the presentation and plays as without it", ok);

    model_boot(0);
    {
        static uint8_t before_trk[sizeof trk], base_trk[sizeof trk];
        memcpy(before_trk, trk, sizeof trk);
        turn(EN_K1 + 1, 3);
        at(1000u);
        memcpy(base_trk, trk, sizeof trk);
        ok = memcmp(before_trk, base_trk, sizeof trk) != 0;      /* the unarmed turn really edits the project */
        model_boot(1);
        turn(EN_K1 + 1, 3);
        at(1000u);
        ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && memcmp(base_trk, trk, sizeof trk) == 0;
    }
    check("an encoder step cancels it and is applied once, as without it", ok);
}

/* BI2-T01..T05: use the real button-edge handler and the real audio block
 * consumer separately so an overwritten/missing request cannot hide behind
 * the eventual playing flag. Host input and LCD are models, not hardware. */
static void play_boot_fixture(void)
{
    release_all();
    host_btn_edges = 0;
    host_note_edges = 0;
    model_boot(1);
}
static int play_boot_press(uint32_t ms)
{
    uint32_t frame0 = ui.frame;
    int ok = !song.playing && transport_req == 0;
    fm1_ms = ms;
    press(B_PLAY);
    ui_input();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && transport_req == 1u && !song.playing;
    ui_leds();
    ui_draw();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && !gm_boot_ui.has_pixels &&
          !gm_boot_ui.previous_valid && ui.frame > frame0;
    render_mix(0, 0, CTL);                            /* actual events_block consumes PLAY */
    ok &= song.playing && transport_req == 0;
    return ok;
}
static void play_in_boot_phases(void)
{
    static const struct {
        uint32_t elapsed;
        uint8_t phase;
        const char *label;
    } cases[] = {
        {60u, GM_BOOT_IGNITION, "BI2-T02 PLAY during IGNITION cancels and starts transport"},
        {500u, GM_BOOT_ATTACK, "BI2-T03 PLAY during ATTACK cancels and starts transport"},
        {800u, GM_BOOT_READY, "BI2-T04 PLAY during READY cancels and starts transport"}
    };
    uint32_t i;
    int ok;
    play_boot_fixture();
    ok = gm_boot_ui.clock.state == GM_BOOT_PENDING && !gm_boot_ui.has_pixels;
    ok &= play_boot_press(1000u);
    release_all();
    at(1001u);
    ok &= song.playing && transport_req == 0 && gm_boot_ui.clock.state == GM_BOOT_DONE;
    check("BI2-T01 PLAY during PENDING prevents animation and starts transport", ok);
    for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        play_boot_fixture();
        at(1000u);
        at(1000u + cases[i].elapsed);
        ok = gm_boot_ui.clock.state == GM_BOOT_ACTIVE && gm_boot_ui.has_pixels &&
             gm_boot_ui.previous_valid && gm_boot_ui.previous.phase == cases[i].phase;
        ok &= play_boot_press(1001u + cases[i].elapsed);
        release_all();
        at(1002u + cases[i].elapsed);
        ok &= song.playing && transport_req == 0 && gm_boot_ui.clock.state == GM_BOOT_DONE;
        check(cases[i].label, ok);
    }
}
static void held_play_is_one_action(void)
{
    uint32_t i, tick;
    int ok;
    play_boot_fixture();
    at(1000u);
    at(1500u);
    ok = gm_boot_ui.clock.state == GM_BOOT_ACTIVE && gm_boot_ui.previous.phase == GM_BOOT_ATTACK;
    ok &= play_boot_press(1501u);
    tick = song.tick;
    /* Keep the physical level high, but inject no more edges. Test across
     * the one-second deadline and well beyond it. */
    for (i = 0; i < 80u; i++) {
        fm1_ms = 1516u + 15u * i;
        ui_input();
        ok &= ((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u) != 0 &&
              transport_req == 0 && gm_boot_ui.clock.state == GM_BOOT_DONE;
        ui_leds();
        ui_draw();
        render_mix(0, 0, CTL);
        ok &= song.playing && transport_req == 0 && song.tick == tick + 1u &&
              !gm_boot_ui.has_pixels && !gm_boot_ui.previous_valid;
        tick = song.tick;
    }
    release_all();
    at(2500u);
    ok &= song.playing && transport_req == 0 && song.tick == tick + 1u;
    /* A genuinely new edge must still reach native PLAY as STOP. */
    fm1_ms = 1675u;
    press(B_PLAY);
    ui_input();
    ok &= transport_req == 2u && song.playing && gm_boot_ui.clock.state == GM_BOOT_DONE;
    ui_leds();
    ui_draw();
    render_mix(0, 0, CTL);
    ok &= !song.playing && transport_req == 0 && !gm_boot_ui.has_pixels;
    release_all();
    at(1690u);
    check("BI2-T05 held PLAY starts once, release does not toggle, next press stops", ok);
}

/* T20: the same input must have the same persistent outcome at every phase boundary of the one-second presentation as in
 * an unarmed boot, and nothing restarts afterwards. */
static uint32_t outcome_hash(void)
{
    uint32_t h = 2166136261u, i;
    const uint8_t *p = (const uint8_t *)trk;
    for (i = 0; i < sizeof trk; i++)
        h = (h ^ p[i]) * 16777619u;
    return (((h * 31u + ui.home) * 31u + ui.page) * 31u + song.playing) * 31u + (uint32_t)(fm1_in.notes != 0);
}
static void apply_input(int kind, uint32_t ms)
{
    fm1_ms = ms;
    if (kind == 0) press(B_PLAY);
    else if (kind == 1) press(B_EDIT);
    else if (kind == 2) keys(1u);
    else if (kind == 3) turn(EN_K1 + 1, 3);
    else press(B_HOME);
    ui_frame();
    release_all();
    keys(0);
    ms += 10u;
    at(ms);
    ms += 10u;
    at(ms);
}
static void inputs_at_every_boundary(void)
{
    static const uint32_t bounds[] = {0, 199, 200, 449, 450, 749, 750, 999};
    static const char *const names[] = {"PLAY", "EDIT", "a note", "an encoder turn", "HOME"};
    uint32_t k, b, ok_all = 1, bad = 0;
    for (k = 0; k < 5u; k++) {
        uint32_t base;
        model_boot(0);
        at(1000u);
        apply_input((int)k, 1001u);
        base = outcome_hash();
        for (b = 0; b < sizeof bounds / sizeof bounds[0]; b++) {
            int ok;
            model_boot(1);
            at(1000u);
            if (bounds[b])
                at(1000u + bounds[b]);
            ok = gm_boot_ui.clock.state == GM_BOOT_ACTIVE && gm_boot_ui.has_pixels;
            apply_input((int)k, 1001u + bounds[b]);
            ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && !gm_boot_ui.has_pixels && outcome_hash() == base;
            at(1001u + bounds[b] + 2000u);
            ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && !gm_boot_ui.has_pixels;   /* no restart */
            if (!ok) {
                printf("  %s at %u ms differs\n", names[k], (unsigned)bounds[b]);
                bad++;
            }
        }
    }
    ok_all &= bad == 0;
    check("PLAY, EDIT, a note, an encoder turn and HOME at every phase boundary act as without the presentation", ok_all);
}
static void ends_exactly_at_one_second(void)
{
    uint32_t ok = 1;
    model_boot(1);
    at(1000u);
    at(1999u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE && gm_boot_ui.previous.phase == GM_BOOT_READY;
    at(2000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && !gm_boot_ui.has_pixels;
    at(2001u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && !gm_boot_ui.has_pixels && !gm_boot_ui.previous_valid;
    check("READY lasts to 999 ms, the presentation ends at 1000 ms and does not restart", ok);
}

static void learned_midi_cancels(void)
{
    uint32_t ok = 1, w;
    model_boot(1);
    at(1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE;
    w = ml_qw;
    ml_q[w % ML_QN] = ML_A_NEXT;                       /* a MIDI-learned NEXT TRACK press */
    ml_qw = w + 1u;
    at(1010u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    check("a MIDI-learned action is input: it cancels the presentation", ok);
}

static void boot_loaded_note_keeps_it(void)
{
    uint32_t ok = 1;
    model_boot(1);                                     /* project.c: the power-on load says LOADED, then defers it */
    ui_say("LOADED", "");
    gm_boot_ui_defer_loaded();
    at(1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE && PX(25, 138) == 0x30C3;
    model_boot(1);                                     /* any other message (no deferral) still cancels */
    ui_say("SOMETHING", "");
    at(1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    check("the boot's own LOADED note keeps the presentation; another message cancels it", ok);
}

static void pending_cancel_adds_no_pixels(void)
{
    uint32_t ok = 1, px, wins;
    model_boot(1);
    px = host_fill_px + host_blit_px;
    wins = host_wins;
    gm_boot_ui_cancel();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && px == host_fill_px + host_blit_px && wins == host_wins;
    check("cancelling PENDING adds no LCD traffic (main.c already cleared the title)", ok);
}

static void skipped_frames_and_wrap(void)
{
    uint32_t ok = 1, fills;
    model_boot(1);
    at(1000u);
    fills = host_fill_px;
    at(6000u);                                        /* the loop stalled past the deadline */
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE && host_fill_px > fills && ui.force != 2;
    check("a skipped update past the deadline ends it with one cleanup", ok);

    ok = 1;
    model_boot(1);
    at(0xFFFFFF00u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE;
    at(0xFFFFFF00u + 999u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE && gm_boot_ui.previous.phase == GM_BOOT_READY;
    at(0xFFFFFF00u + 1000u);
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    check("a millisecond counter wrap does not change the one-second duration", ok);
}

/* the shards' geometry comes from the session: the same start time draws the same shards, another start time other ones (the seed is
 * taken once, when the presentation starts, from the UI clock) */
static void session_seed(void)
{
    static uint16_t a[GM_BOOT_FX_W * GM_BOOT_FX_H], b[GM_BOOT_FX_W * GM_BOOT_FX_H], c[GM_BOOT_FX_W * GM_BOOT_FX_H];
    uint16_t *out[3] = {a, b, c};
    uint32_t starts[3] = {1000u, 1000u, 1037u}, ok = 1, i, x, y, ab = 0, ac = 0;
    for (i = 0; i < 3u; i++) {
        model_boot(1);
        at(starts[i]);
        at(starts[i] + 700u);                           /* the fracture */
        ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE;
        for (y = 0; y < GM_BOOT_FX_H; y++)
            for (x = 0; x < GM_BOOT_FX_W; x++)
                out[i][y * GM_BOOT_FX_W + x] = PX(GM_BOOT_FX_X + x, GM_BOOT_FX_Y + y);
    }
    for (i = 0; i < GM_BOOT_FX_W * GM_BOOT_FX_H; i++) {
        ab += a[i] != b[i];
        ac += a[i] != c[i];
    }
    ok &= ab == 0u;                                     /* the same session start: the same picture */
    ok &= ac > 50u;                                     /* another start: other shards */
    check("the shards follow the session: the same start draws the same, another start time draws other ones", ok);
}
static void keeps_native_state(void)
{
    uint32_t ok = 1, page, home, theme;
    model_boot(0);
    at(1000u);
    page = ui.page;
    home = ui.home;
    theme = settings.palette;
    model_boot(1);
    at(1000u);
    at(1100u);
    at(1500u);
    ok &= ui.page == page && ui.home == home && settings.palette == theme;
    check("page, HOME and theme are what they were", ok);
}
#endif

static void off_build(void)
{
    uint32_t ok = 1, fills;
    ui_host_init();
    draw_boot_title();                                 /* the existing HORTATOR title */
    fills = host_wins;
    ok &= fills > 0;
    check("GRIND_NATIVE=0: the existing title and nothing else", ok);
}

int main(void)
{
    off_build();
#if GRIND_NATIVE
    natural_run();
    input_cancels_and_counts_once();
    play_in_boot_phases();
    held_play_is_one_action();
    inputs_at_every_boundary();
    ends_exactly_at_one_second();
    learned_midi_cancels();
    boot_loaded_note_keeps_it();
    pending_cancel_adds_no_pixels();
    skipped_frames_and_wrap();
    session_seed();
    keeps_native_state();
#endif
    printf(fails ? "test_boot_ui: %d FAILED\n" : "test_boot_ui: all passed\n", fails);
    return fails != 0;
}
