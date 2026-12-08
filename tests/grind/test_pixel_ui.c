/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE on the native UI: the snapshot reads what is really committed, the peak sampler is the one place a track's
 * peak is taken, and none of it writes to the music. Built for GRIND_NATIVE 0 and 1. */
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
static void settle(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        gm_runtime_poll();
}
static void fresh(void)
{
    gm_pattern p;
    ui_host_init();
    song.g[G_BPM] = 120;
    gm_runtime_reset();
    assert(gm_factory_pattern(1, &p) == GM_OK);
    assert(gm_native_publish(&p) == GM_OK);
    gm_runtime_reset();
    pf_ui_reset(1000u);
}
/* a style, by UI index, published through the real request path (stopped: at once) */
static int commit_style(uint32_t ui_idx)
{
    gm_config c;
    uint32_t before = gm_runtime_commits();
    if (gm_ui_style_config(ui_idx, &c) != GM_OK)
        return 0;
    if (gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) != GM_OK)
        return 0;
    settle();
    return gm_runtime_commits() == before + 1u && be_cfg_known;
}

static void snapshot_origin(void)
{
    pf_snapshot s;
    uint32_t ok = 1;
    fresh();
    pf_ui_snapshot(&s, 100u);
    ok &= !s.origin_known && s.algorithm == 0u && s.now_ms == 100u;
    ok &= commit_style(9);                              /* BRUT: UI index 9 is the core id 10 */
    pf_ui_snapshot(&s, 150u);
    ok &= s.origin_known && s.algorithm == 10u && s.commits == 1u && s.bpm == 120u;
    ok &= gm_runtime_undo() == 1;
    pf_ui_snapshot(&s, 200u);
    ok &= !s.origin_known && s.algorithm == 0u;         /* back to the pattern that no style made */
    check("snapshot: the origin is the committed style, and unknown again after UNDO", ok);
}

static void tech_vs_math(void)
{
    pf_snapshot a, b;
    uint32_t ok = 1;
    fresh();
    ok &= commit_style(8);                              /* TECH: algorithm 9, grid 4/4 */
    pf_ui_snapshot(&a, 10u);
    ok &= commit_style(22);                             /* MATH: algorithm 9, grid 7/4 */
    pf_ui_snapshot(&b, 20u);
    ok &= a.algorithm == 9u && b.algorithm == 9u && a.grid_num == 4u && b.grid_num == 7u && b.grid_den == 4u;
    ok &= b.commits == a.commits + 1u && b.native_revision != a.native_revision;
    check("snapshot: TECH and MATH share algorithm 9 and differ by the grid", ok);
}

static void queued_waits_for_the_commit(void)
{
    pf_snapshot s;
    gm_config c;
    uint32_t ok = 1;
    uint8_t want;
    fresh();
    ok &= commit_style(9);                              /* BRUT is live */
    song.playing = 1;
    ok &= gm_ui_style_config(19, &c) == GM_OK;          /* a WHEN style queues for the END of the pattern */
    want = c.algorithm;
    ok &= gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY;
    pf_ui_snapshot(&s, 100u);
    ok &= s.origin_known && s.algorithm == 10u;         /* still BRUT: nothing published */
    gm_runtime_cancel();
    pf_ui_snapshot(&s, 110u);
    ok &= s.algorithm == 10u;
    ok &= gm_ui_style_config(19, &c) == GM_OK && gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) == GM_OK;
    gm_runtime_poll();
    ok &= gm_runtime_commit() == 0;                     /* the boundary: the ISR's publish */
    pf_ui_snapshot(&s, 120u);
    ok &= s.algorithm == want && want != 10u;
    song.playing = 0;
    check("snapshot: a queued style changes it only at the commit; cancel keeps the live one", ok);
}

static void manual_edit_and_context(void)
{
    pf_snapshot a, b;
    uint32_t ok = 1;
    fresh();
    ok &= commit_style(9);
    pf_ui_snapshot(&a, 10u);
    fm1_irq_off();
    gm_touch();                                         /* a manual edit: a new revision, the origin is still said */
    fm1_irq_on();
    pf_ui_snapshot(&b, 20u);
    ok &= b.native_revision != a.native_revision && b.origin_known && b.algorithm == 10u;
    be_context_reset();                                 /* a project load / cue switch: no origin */
    pf_ui_snapshot(&b, 30u);
    ok &= !b.origin_known && b.algorithm == 0u;
    check("snapshot: a manual edit moves the revision; a context switch forgets the origin", ok);
}

static void lengths_and_transport(void)
{
    pf_snapshot s;
    uint32_t ok = 1, k;
    fresh();
    trk[2].p[P_SLEN] = 7;
    trk[3].p[P_SLEN] = 0;                               /* an invalid length is clamped, never 0 */
    trk[4].seq_cnt = 70000u;
    trk[4].seq_idx = 3;
    song.playing = 1;
    song.cpu_q8 = 300u;
    song.sheds = 4u;
    pf_ui_snapshot(&s, 5u);
    for (k = 0; k < PF_ROLES; k++)
        ok &= s.length[k] >= 1u;
    ok &= s.length[2] == 7u && s.step_count[4] == 70000u && s.playing && s.cpu_q8 == 300u && s.sheds == 4u;
    song.playing = 0;
    check("snapshot: lengths clamp, counters and load are copied", ok);
}

static void peaks(void)
{
    pf_snapshot s;
    uint32_t ok = 1;
    fresh();
    trk[1].peak = 20000;
    trk[2].peak = 20000;
    trk[2].p[P_MUTE] = 1;
    trk[3].peak = 20000;
    trk[3].p[P_LEVEL] = 0;
    pf_ui_sample_peaks(0);
    pf_ui_snapshot(&s, 10u);
    ok &= s.peak[1] > 0 && s.peak[2] == 0 && s.peak[3] == 0 && s.peak[0] == 0;
    ok &= trk[1].peak == 20000;                         /* a read that does not consume leaves the audio's value */
    pf_ui_snapshot(&s, 11u);
    ok &= s.peak[1] > 0;                                /* and the snapshot itself never takes anything */
    pf_ui_sample_peaks(1);
    ok &= trk[1].peak == 0;                             /* the visualizer is the one consumer when it owns the page */
    pf_ui_snapshot(&s, 12u);
    ok &= s.peak[1] > 0;                                /* the latched sample stays for this tick's draws */
    pf_ui_sample_peaks(1);
    pf_ui_snapshot(&s, 13u);
    ok &= s.peak[1] == 0;                               /* the next tick without new audio: nothing stale */
    check("peaks: normalised, muted and level 0 are silent, consumed exactly once", ok);
}

static void nothing_written(void)
{
    static uint8_t steps[NTRK][sizeof trk[0].step];
    int16_t p[NTRK][P_COUNT], g[G_COUNT];
    pf_snapshot s;
    uint32_t k, ok = 1, rev, undo;
    fresh();
    ok &= commit_style(9);
    for (k = 0; k < NTRK; k++) {
        memcpy(steps[k], trk[k].step, sizeof trk[k].step);
        memcpy(p[k], trk[k].p, sizeof p[k]);
    }
    memcpy(g, song.g, sizeof g);
    rev = gmrt.ctl.native_revision;
    undo = gmrt.undo_id;
    trk[0].peak = 9000;
    pf_ui_sample_peaks(0);
    pf_ui_snapshot(&s, 77u);
    pf_ui_tick(99u, 0);
    pf_ui_tick(200u, 1);
    for (k = 0; k < NTRK; k++)
        ok &= !memcmp(steps[k], trk[k].step, sizeof trk[k].step) && !memcmp(p[k], trk[k].p, sizeof p[k]);
    ok &= !memcmp(g, song.g, sizeof g) && gmrt.ctl.native_revision == rev && gmrt.undo_id == undo && be_cfg_known;
    check("sampling the snapshot, the peaks and the scene writes nothing musical", ok);
}

static void tick_makes_the_scene(void)
{
    const pf_scene *a, *b;
    uint32_t ok = 1, seed;
    uint8_t phase;
    fresh();
    pf_ui_tick(1000u, 0);
    a = pf_ui_scene();
    ok &= a->form == PF_VOID_RINGS && a->palette == PF_VOID && a->quality == PF_FULL;
    seed = a->visual_seed;
    ok &= commit_style(9);
    pf_ui_tick(1100u, 0);
    b = pf_ui_scene();
    ok &= b->form == PF_FRACTURE && b->palette == PF_BLOOD && b->visual_seed != seed;   /* BRUT */
    phase = b->phase;
    pf_ui_tick(1100u + 500u, 0);
    ok &= pf_ui_scene()->phase == (uint8_t)((1600u / 250u) & 15u) && phase == (uint8_t)((1100u / 250u) & 15u);   /* STOP: the
                                                         * quiet phase follows the UI time */
    pf_ui_tick(3000u, 1);                               /* blocked: the scene is still made, no optional budget */
    ok &= !pf_budget_take(&pfu.bud, 1u);
    if (!ok)
        printf("dbg form %u pal %u q %u seed %x/%x phase %u\n", b->form, b->palette, b->quality, b->visual_seed, seed, b->phase);
    check("tick: one scene per call from the real style; a modal blocks the budget", ok);
}
/* ---- the PIXEL FORGE page: navigation and a read-only panel */
static void tap(uint32_t b)
{
    press(b);
    ui_frame();
    release_all();
    ui_frame();
}
static void frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        ui_frame();
}
static int open_pixel(void)                             /* ARP, then ARP again until the page shows */
{
    uint32_t i;
    for (i = 0; i < 14u && cur_page()->graph != GR_PIXEL; i++)
        tap(B_ARP);
    return cur_page()->graph == GR_PIXEL;
}
static uint32_t music_sig(void)                         /* every track's steps, parameters and the globals */
{
    uint32_t h = 2166136261u, k, i;
    for (k = 0; k < NTRK; k++) {
        const uint8_t *b = (const uint8_t *)trk[k].step;
        for (i = 0; i < sizeof trk[k].step; i++)
            h = (h ^ b[i]) * 16777619u;
        for (i = 0; i < P_COUNT; i++)
            h = (h ^ (uint16_t)trk[k].p[i]) * 16777619u;
    }
    for (i = 0; i < G_COUNT; i++)
        h = (h ^ (uint16_t)song.g[i]) * 16777619u;
    return h;
}

static void page_navigation(void)
{
    uint32_t ok = 1, k, n = 0;
    int16_t *hv;
    fresh();
    ok &= NPAGES == 48u;                                /* the 47 of the native build (BRUTAL and MORPH included) and the twelfth ARP page */
    ok &= open_pixel() && str_eq(cur_page()->title, "PIXEL FORGE") && cur_page()->scope == SC_GRIND;
    for (k = 0; k < 4u; k++)
        ok &= page_desc(cur_page(), k, &hv) == 0;       /* no knob column: nothing to turn */
    ok &= !ui.home && !ui.menu;
    {
        uint32_t pos, np = fam_pages(cur_page()->fam, &pos);   /* the breadcrumb's "n/m": the twelfth of twelve */
        ok &= np == 12u && pos == 12u;
    }
    frames(2);
    for (k = 0; k < 240u * (PF_FIELD_Y - H_HEAD); k++)
        n += fb[H_HEAD * 240u + k] == PF_INK;
    ok &= n > 50u;
    tap(B_ARP);                                         /* ARP wraps on to the first page of the family */
    ok &= cur_page()->graph != GR_PIXEL;
    ok &= open_pixel();
    tap(B_HOME);                                        /* HOME leaves */
    ok &= ui.home;
    check("page: the twelfth ARP page is PIXEL FORGE, no knob columns, ARP wraps, HOME leaves", ok);
}

#define CK(x) do { uint32_t c_ = (x) ? 1u : 0u; if (!c_) printf("  line %d\n", __LINE__); ok &= c_; } while (0)
static void rec_pressed_here_is_no_tap(void)           /* REC goes down on the page, the page is left, REC comes up elsewhere */
{
    uint32_t ok = 1, rec0, i;
    fresh();
    CK(open_pixel());
    frames(2);
    rec0 = song.rec;
    press(B_REC);
    frames(3);
    for (i = 0; i < NPAGES && PAGES[i].graph == GR_PIXEL; i++)
        ;
    ui.page = (uint8_t)i;                               /* away, with REC still down */
    ui.home = 0;
    frames(2);
    CK(cur_page()->graph != GR_PIXEL);
    release_all();
    frames(3);
    CK(song.rec == rec0 && !ui.rec_all);                /* no arm, no REC ALL from the release */
    check("page: a REC pressed on PIXEL FORGE is no tap when released on another page", ok);
}
static void rec_in_the_exit_poll(void)                 /* REC goes down in the very poll that leaves the page (FX up, REC down) */
{
    uint32_t ok = 1, rec0;
    fresh();
    CK(open_pixel());
    frames(2);
    rec0 = song.rec;
    press(B_FX);
    ui_input();                                         /* FX is held on the page ... */
    fm1_in.buttons = 0;
    press(B_REC);                                       /* ... and in one poll FX comes up (the layer opens) and REC goes down */
    ui_input();
    CK(cur_page()->graph != GR_PIXEL || ui.layer);      /* the page was left in this poll */
    release_all();
    frames(3);
    CK(song.rec == rec0 && !ui.rec_all);                /* its release is no tap: no arm, no REC ALL */
    check("page: a REC pressed in the poll that leaves PIXEL FORGE is no tap on its release", ok);
}
static void keys_phrase_ends_on_the_page(void)         /* a held KEYS phrase does not resume (and write a TIE) after a PIXEL FORGE visit */
{
    uint32_t ok = 1;
    fresh();
    CK(open_pixel());
    frames(2);
    CK(song.seq_mode == PF_SEQ_AUDITION);
    kz.rec = 1;                                         /* a phrase was recording when the page opened */
    kz.last = 2;
    kz.first = 0;
    kz.trk = 0;
    keyboard_block();
    CK(kz.rec == 0u);                                   /* it ended on the page: nothing can resume it later */
    check("page: a KEYS phrase held across a visit ends there and does not resume", ok);

    ok = 1;                                             /* the two published values are stored one after the other: the ISR may see either first */
    fresh();
    CK(open_pixel());
    frames(2);
    {
        uint32_t sig = music_sig();
        track_t *t = &trk[0];
        song.sel = 0;
        song.playing = 1;                               /* (faked: no frame runs while it is) */
        song.rec = 1u;
        t->p[P_SLEN] = 16;
        t->seq_idx = 3;                                 /* the phrase's next step is due: keys_tie would write its TIE */
        t->seq_pos = 5000000u;
        pf_audit = 0;                                   /* seq_mode already says audition, pf_audit not yet (page_entered's two stores) */
        kz.rec = 1; kz.last = 2; kz.first = 0; kz.trk = 0;
        keyboard_block();
        CK(kz.rec == 0u && music_sig() == sig);
        pf_audit = 1;                                   /* and the other way round: pf_audit set, seq_mode still the old value */
        song.seq_mode = 0;
        kz.rec = 1; kz.last = 2; kz.first = 0;
        keyboard_block();
        CK(kz.rec == 0u && music_sig() == sig);
        song.playing = 0;
        song.rec = 0;
    }
    check("page: a KEYS phrase ends whichever of the two published values the audio block sees", ok);
}
static void fill_ends_on_release(void)
{
    uint32_t ok = 1, i;
    fresh();
    CK(cur_page()->graph != GR_PIXEL);
    press(B_REC);                                       /* REC held on an ordinary page: FILL starts */
    for (i = 0; i < 60u; i++) {
        host_ticks += 10u * 1000u * FM1_TICKS_PER_US;
        fm1_in.buttons |= 1u << panel.btn[B_REC];
        ui_frame();
    }
    CK(fill_on);
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_PIXEL; i++)
        ;
    CK(i < NPAGES);
    ui.page = (uint8_t)i;                               /* the page changes while REC is still down */
    ui.home = 0;
    frames(2);
    CK(cur_page()->graph == GR_PIXEL);
    release_all();
    frames(2);
    CK(!fill_on);                                       /* the release ended it although the page changed meanwhile */
    check("page: a FILL begun on another page ends with the REC release on PIXEL FORGE", ok);
}
/* a pad edge that arrives with an overlay or page transition keeps the owner it had (Q31): nothing is recorded, nothing edited */
static void pad_prepare(uint32_t *rev0, uint32_t *sig0, int silent)
{
    fresh();
    trk[0].step[4].on = silent ? 0u : 1u;
    tap(B_REC);                                         /* a track armed ... */
    tap(B_PLAY);                                        /* ... and playing */
    (void)open_pixel();
    frames(3);
    *rev0 = gmrt.ctl.native_revision;
    *sig0 = music_sig();
}
static void pad_ownership(void)
{
    uint32_t ok = 1, rev0, sig0, age, k;
    pad_prepare(&rev0, &sig0, 0);
    press(B_FX);                                        /* FX held until PERFORM is up ... */
    for (k = 0; k < 800u; k++)
        ui_input();
    CK(ui.layer);
    age = dvage;
    release_all();                                      /* ... FX let go and a pad struck: the audio block comes first */
    keys(1u << KEY_TRK_KEY[0]);
    render_mix(0, 0, CTL);                              /* (the ISR runs before the main loop's next poll sees FX let go) */
    ui_frame();
    frames(3);
    keys(0);
    frames(3);
    CK(dvage > age);                                    /* it sounded */
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* and recorded nothing */
    check("page: a pad struck in the poll that lets FX go is still an audition (nothing recorded)", ok);

    for (k = 0; k < 2u; k++) {                          /* a pad struck in the poll that leaves the page (STEPS on or off before) */
    ok = 1;
    pad_prepare(&rev0, &sig0, 1);                       /* (a silent pattern: only the pad can start a voice) */
    ui.env = (uint8_t)k;                                /* (STEPS: the next page's grid would take the key as a step) */
    ui.keys = 0;
    song.seq_mode = seq_mode_now();
    sig0 = music_sig();
    age = dvage;
    press(B_ARP);                                       /* ARP leaves PIXEL FORGE (the next ARP page) ... */
    keys(1u << KEY_TRK_KEY[0]);                         /* ... with a pad struck in the same poll */
    ui_frame();
    ui_frame();
    keys(0);                                            /* held through the exit, let go later */
    release_all();
    frames(4);
    CK(dvage > age);                                    /* it sounds in both cases: the press belongs to the page it began on */
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);
    keys(1u << KEY_TRK_KEY[0]);                         /* and now, off the page, it is an ordinary pad again */
    frames(3);
    keys(0);
    frames(3);
    check("page: a pad struck in the poll that leaves the page is still an audition, held or let go", ok);
    }
}

/* the page's ownership of the plain pads is advanced by every poll (the menu's early return included), seen by the audio block whatever mode
 * the poll has published, and its modes are not shown as active on the page */
static void pad_ownership_more(void)
{
    uint32_t ok = 1, rev0, sig0, age, k, hm;
    char m[24];
    pad_prepare(&rev0, &sig0, 1);                       /* (1) the menu: its polls do not extend the grace */
    CK(pf_audit == 1u);
    press(B_HOME);
    for (k = 0; k < 900u; k++)
        ui_input();                                     /* HOME held: the menu opens */
    release_all();
    CK(ui.menu);
    for (k = 0; k < 4u; k++)
        ui_input();
    CK(pf_audit == 1u && pf_audit_grace == 1u);         /* left: held for the audio block, however many menu polls ran ... */
    render_mix(0, 0, CTL);
    CK(pf_audit == 0u && pf_audit_grace == 0u);         /* ... and spent by the first block that handled the keys */
    check("page: the page's ownership of the pads ends with the audio block that handled them, not with a poll count", ok);

    ok = 1;                                             /* (2) KEYS on before the visit: a pad in the exit poll is the page's, not KEYS' */
    pad_prepare(&rev0, &sig0, 1);
    ui.keys = 1u;
    ui.env = 0u;
    song.seq_mode = seq_mode_now();
    age = dvage;
    press(B_HOME);
    ui_frame();
    release_all();                                      /* HOME let go: its tap leaves the page in the next poll ... */
    keys(1u << KEY_TRK_KEY[0]);                         /* ... which also brings the pad edge; the audio block runs after the poll */
    ui_frame();
    CK(ui.home || cur_page()->graph != GR_PIXEL);       /* (the page was left in that poll) */
    keys(0);
    frames(3);
    CK(dvage > age);
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* keys_on recorded no step */
    check("page: with KEYS on, a pad struck in the poll that leaves PIXEL FORGE is an audition, not a KEYS note", ok);

    ok = 1;                                             /* (2b) entering the page: seq_mode is published before pf_audit; the audio block may see that */
    pad_prepare(&rev0, &sig0, 1);
    pf_audit = 0;                                       /* the state between the two stores of page_entered() */
    song.seq_mode = PF_SEQ_AUDITION;
    age = dvage;
    keys(1u << KEY_TRK_KEY[0]);
    render_mix(0, 0, CTL);
    keys(0);
    CK(dvage > age);                                    /* the audition mode alone is an audition ... */
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* ... never a recording */
    check("page: the audio block never records in audition mode, whichever of the two published values it sees first", ok);

    ok = 1;                                             /* (3) the header shows neither KEYS nor STEPS on the page, both again after it */
    fresh();
    ui.keys = 1u;
    CK(open_pixel());
    frames(2);
    CK(!head_mode(m) && !UI_KEYS_SHOWN);
    ui.keys = 0u;
    ui.env = 1u;
    CK(!UI_ENV_SHOWN);
    tap(B_HOME);
    frames(2);
    CK(UI_ENV_SHOWN);
    ui.env = 0u;
    ui.keys = 1u;
    CK(head_mode(m) && !strncmp(m, "KEYS", 4));
    hm = 0;
    (void)hm;
    check("page: the header does not show KEYS or STEPS on PIXEL FORGE (the stored modes return with the page)", ok);
}
/* review: the lock on the pads lasts until the audio block has handled them (however many polls run first), and a knob turned in the poll
 * that leaves the page edits nothing on the page that comes next */
/* the hand-over covers the pad edges that were pending in the poll that left the page, not the ones that arrive after it, however many
 * polls run before the audio block (the snapshot is taken once) */
static void pad_after_exit_is_the_new_pages(void)
{
    uint32_t ok = 1, rev0, sig0, age, polls, n;
    for (polls = 0; polls < 3u; polls++) {
        pad_prepare(&rev0, &sig0, 1);                   /* a track armed, the transport running, on PIXEL FORGE */
        age = dvage;
        press(B_ARP);
        ui_input();                                     /* the page is left, no pad is down */
        CK(cur_page()->graph != GR_PIXEL && pf_audit == 1u && pf_audit_grace == 1u);
        release_all();
        keys(1u << KEY_TRK_KEY[0]);                     /* a pad struck after the exit poll ... */
        for (n = 0; n < polls; n++)
            ui_input();                                 /* ... more polls ... */
        render_mix(0, 0, CTL);                          /* ... before the audio block */
        CK(dvage > age);                                /* it sounds ... */
        CK(gmrt.ctl.native_revision != rev0 || music_sig() != sig0);   /* ... and the armed, running track records it: not the page's */
        keys(0);
        render_mix(0, 0, CTL);
        CK(pf_audit == 0u && pf_audit_grace == 0u);
    }
    check("page: a pad struck after the exit poll belongs to the page that comes next (and is recorded), with any number of polls before the audio block", ok);

    ok = 1;                                             /* KEYS was on before the visit: a key struck after the exit poll plays as KEYS (no phrase running) */
    for (polls = 0; polls < 2u; polls++) {
        pad_prepare(&rev0, &sig0, 1);
        ui.keys = 1u;
        ui.env = 0u;
        song.seq_mode = seq_mode_now();
        kz.key = 0;
        press(B_ARP);
        ui_input();
        CK(cur_page()->graph != GR_PIXEL && song.seq_mode == 3u);
        release_all();
        keys(1u << 1);                                  /* a key that is no drum pad */
        for (n = 0; n < polls; n++)
            ui_input();
        render_mix(0, 0, CTL);
        CK(kz.key != 0u);                               /* the KEYS note sounded */
        keys(0);
        render_mix(0, 0, CTL);
    }
    check("page: a KEYS key struck after the exit poll plays as KEYS, with and without an extra poll before the audio block", ok);
}
static void exit_audio_hook(void) { render_mix(0, 0, CTL); }   /* the audio ISR, at the moment the main loop lets the IRQ back in */
/* the page's ownership of the pads is handed over in one IRQ-off step: the audio block (the ISR) can run only before or after it, never
 * between the checks and the two snapshots. The ISR is run exactly where the IRQ comes back on; a pad edge of the exit poll is audition */
static void exit_handover_is_one_step(void)
{
    uint32_t ok = 1, rev0, sig0, age, irq0;
    pad_prepare(&rev0, &sig0, 1);
    age = dvage;
    irq0 = host_irq_on;
    press(B_ARP);
    keys(1u << KEY_TRK_KEY[0]);                         /* a pad edge of the exit poll ... */
    host_irq_hook = exit_audio_hook;                    /* ... and the audio block the moment the IRQ is back on */
    ui_input();
    host_irq_hook = 0;
    CK(host_irq_on > irq0);                             /* the hand-over took the IRQ off and gave it back */
    CK(cur_page()->graph != GR_PIXEL);
    CK(pf_audit == 0u && pf_audit_grace == 0u);         /* the audio block ran after the hand-over and retired it */
    CK(dvage > age);                                    /* the page's pad sounded ... */
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* ... and edited nothing, nothing recorded */
    keys(0);
    release_all();
    frames(3);
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* no step either: the edge was the page's */
    check("page: the pad hand-over is one IRQ-off step (the audio block runs after it and retires it, the exit edge stays the page's)", ok);
}
static void late_pad_press(void) { keys(1u << STEP_KEY[4]); }   /* the panel's IRQ: a pad edge in the middle of a poll */
static void audio_retires_page(void)                   /* what keyboard_block does once it has handled the keys */
{
    if (cur_page()->graph == GR_PIXEL) {                /* (an earlier guard of the same poll: the page is not left yet; wait for the hand-over's) */
        host_irq_off_hook = audio_retires_page;
        return;
    }
    pf_audit_grace = 0;
    pf_audit = 0;
}
/* the audio block retires the page between the first check of pf_audit_publish() and the IRQ being masked: the hand-over must notice (it
 * re-checks pf_audit inside the masked step) and publish nothing, so no edge pending for the UI is later taken for the page's */
static void handover_rechecks_after_retirement(void)
{
    uint32_t ok = 1, rev0, sig0;
    pad_prepare(&rev0, &sig0, 1);
    pf_ui_late = 0;
    press(B_ARP);
    host_ticks_hook = late_pad_press;                   /* a pad edge the UI has not taken when the page is left ... */
    host_irq_off_hook = audio_retires_page;             /* ... and the audio block retired the page just before the IRQ was masked */
    ui_input();
    host_irq_off_hook = 0;
    CK(cur_page()->graph != GR_PIXEL);
    CK(host_note_edges != 0u);                          /* (the edge is still pending) */
    CK(pf_audit == 0u && pf_audit_grace == 0u);         /* the page is retired, nothing was handed over after that ... */
    CK(pf_ui_late == 0u);                               /* ... so the pending edge is not marked as the page's */
    check("page: the pad hand-over re-checks the page inside the IRQ-off step (the audio block retired it just before)", ok);
}
/* a pad edge the UI had not taken when the page was left is the page's: it grabs and toggles no step on the next page (STEPS on), in both
 * orders of the audio block and the next poll; a fresh press afterwards is an ordinary step key (positive control) */
static void late_edge_is_not_a_step(void)
{
    uint32_t ok = 1, rev0, sig0, order, n, age;
    for (order = 0; order < 2u; order++) {
        pad_prepare(&rev0, &sig0, 1);
        ui.env = 1u;                                    /* STEPS: the next page's grid takes the white keys as steps */
        ui.keys = 0;
        song.seq_mode = seq_mode_now();
        sig0 = music_sig();
        rev0 = gmrt.ctl.native_revision;
        age = dvage;
        press(B_ARP);
        host_ticks_hook = late_pad_press;               /* after the poll took its edges, before the page changes */
        ui_input();
        CK(cur_page()->graph != GR_PIXEL);
        CK(host_note_edges != 0u);                      /* (the edge is still pending for the UI) */
        release_all();
        if (order == 0u)
            render_mix(0, 0, CTL);
        for (n = 0; n < 3u; n++)
            ui_input();
        if (order == 1u)
            render_mix(0, 0, CTL);
        keys(0);
        for (n = 0; n < 3u; n++)
            ui_input();
        render_mix(0, 0, CTL);
        CK(dvage > age);                                /* it sounded (the audition) ... */
        CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* ... and edited nothing */
        keys(1u << STEP_KEY[4]);                        /* a fresh press on the page that came next: a step key again */
        ui_input();
        keys(0);
        ui_input();
        ui_input();
        CK(gmrt.ctl.native_revision != rev0 || music_sig() != sig0);
    }
    check("page: a pad edge pending when PIXEL FORGE was left edits no step, a fresh press does", ok);
}
static void exit_poll_edges(void)
{
    uint32_t ok = 1, rev0, sig0, age, k;
    be_recipe rec0;
    pad_prepare(&rev0, &sig0, 1);                       /* a track armed, the transport running, on PIXEL FORGE */
    age = dvage;
    press(B_ARP);                                       /* leave the page ... */
    keys(1u << KEY_TRK_KEY[0]);                         /* ... with a pad edge the audio block has not seen yet */
    ui_input();
    CK(cur_page()->graph != GR_PIXEL);
    release_all();
    for (k = 0; k < 4u; k++)
        ui_input();                                     /* the main loop polls again before the next audio block */
    CK(pf_audit == 1u);                                 /* still the page's */
    render_mix(0, 0, CTL);
    keys(0);
    render_mix(0, 0, CTL);
    CK(dvage > age);                                    /* it sounds ... */
    CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);   /* ... and writes nothing into the pattern */
    CK(pf_audit == 0u);
    check("page: a pad edge pending when several polls ran after leaving PIXEL FORGE is still an audition", ok);

    ok = 1;
    pad_prepare(&rev0, &sig0, 1);
    keys(1u << KEY_TRK_KEY[0]);
    ui_input();                                         /* on the page: the pad is the page's */
    CK(pf_audit == 1u);
    keys(0);
    render_mix(0, 0, CTL);
    CK(pf_audit == 1u && pf_audit_grace == 0u);         /* no grace is spent while the page is current */
    check("page: the audio block does not end the ownership of a page that is still current", ok);

    ok = 1;
    pad_prepare(&rev0, &sig0, 1);
    drum_set_model(&trk[song.sel % NTRK], DM_FM);       /* (an FM track: its recipe knobs would take a turn, so an unchanged recipe proves the drop) */
    sig0 = music_sig();                                 /* (the model is part of the music signature) */
    rec0 = be_act[song.sel % NTRK];
    {
        uint32_t k = song.sel % NTRK, pos0 = be_mpos[k];
        be_endpoint ep0 = be_ep[k][0];
        turn(EN_SELECT, -1);                            /* SELECT leaves for MORPH ... */
        turn(EN_K1, 3);                                 /* ... and its POS knob and its CAP A (a right detent: it would capture) were counted in the same poll */
        turn(EN_K1 + 1, 1);
        ui_input();
        CK(cur_page()->graph == GR_GMORPH);             /* (the page changed in that poll) */
        ui_frame();
        CK(gmrt.ctl.native_revision == rev0 && music_sig() == sig0);
        CK(memcmp(&be_act[k], &rec0, sizeof rec0) == 0);   /* no recipe changed */
        CK(be_mpos[k] == pos0 && memcmp(&be_ep[k][0], &ep0, sizeof ep0) == 0);   /* no POS turn, no capture */
        ui_frame();
        turn(EN_K1, 3);                                 /* control: the same knob, settled, does move POS */
        ui_frame();
        ui_frame();
        CK(be_mpos[k] == pos0 + 3u);
    }
    check("page: knob turns counted in the poll that leaves PIXEL FORGE are not applied on the page that follows", ok);

    ok = 1;                                             /* the PRESETS encoder is one of the controls dropped in the leaving poll */
    pad_prepare(&rev0, &sig0, 1);
    {
        uint32_t ref;                                   /* (the same detent on an ordinary page does load a preset: the check below is not vacuous) */
        uint32_t pg;
        fresh();
        for (pg = 0; pg < NPAGES && PAGES[pg].graph != GR_FILTER; pg++)
            ;
        ui.home = 0;
        ui.menu = 0;
        ui.page = (uint8_t)pg;
        page_entered();
        ref = music_sig();
        turn(EN_PRESET, 1);
        ui_frame();
        CK(music_sig() != ref);
    }
    pad_prepare(&rev0, &sig0, 1);
    press(B_ARP);                                       /* a family key leaves the page before the encoders are read ... */
    turn(EN_PRESET, 1);                                 /* ... and a detent was counted in the same poll */
    ui_input();
    CK(cur_page()->graph != GR_PIXEL);
    ui_frame();
    CK(music_sig() == sig0 && gmrt.ctl.native_revision == rev0);   /* no preset was loaded into the track */
    check("page: a PRESETS detent counted in the poll that leaves PIXEL FORGE loads nothing", ok);
}
static void panel_is_read_only(void)
{
    uint32_t ok = 1, sig0, rev0, age, rec0;
    uint8_t st;
    fresh();
    trk[0].step[4].on = 1;
    tap(B_REC);                                         /* the real REC path: armed */
    CK(song.rec != 0u);
    rec0 = song.rec;
    tap(B_PLAY);
    CK(song.playing);
    ui.keys = 1;                                        /* KEYS was on before: it must be back afterwards */
    CK(open_pixel());
    frames(2);
    CK(song.seq_mode == PF_SEQ_AUDITION && !keys_mode() && !step_keys());
    sig0 = music_sig();
    rev0 = gmrt.ctl.native_revision;
    age = dvage;
    keys(1u << KEY_TRK_KEY[0]);                         /* a physical tap on the armed track's pad */
    frames(3);
    CK(dvage > age);                                  /* it sounds: the audio path ran */
    keys(0);
    frames(3);
    st = trk[0].step[0].on;
    (void)st;
    CK(music_sig() == sig0 && gmrt.ctl.native_revision == rev0);   /* nothing recorded, nothing edited */
    CK(song.rec == rec0);                             /* the arm mask is as it was */
    turn(EN_K1, 5);
    turn(EN_K3, -4);
    turn(EN_PRESET, 3);
    frames(2);
    CK(music_sig() == sig0 && gmrt.ctl.native_revision == rev0);   /* the knobs and PRESETS do nothing here */
    tap(B_REC);                                         /* REC does not disarm or arm on this page */
    CK(song.rec == rec0);
    press(B_REC);                                       /* REC held 0.6 s: no FILL either (it filters the playing pattern) */
    for (age = 0; age < 60u; age++) {
        host_ticks += 10u * 1000u * FM1_TICKS_PER_US;
        fm1_in.buttons |= 1u << panel.btn[B_REC];
        ui_frame();
    }
    CK(!fill_on && song.rec == rec0);
    release_all();
    frames(2);
    CK(!fill_on && song.rec == rec0);
    press(B_ENV);                                       /* ENV held: no steps mode, no lock, no edit */
    keys(1u << KEY_TRK_KEY[1] | 1u << 5);
    frames(3);
    keys(0);
    release_all();
    frames(3);
    CK(music_sig() == sig0 && gmrt.ctl.native_revision == rev0);
    tap(B_HOME);                                        /* leaving: the old ownership is back */
    CK(ui.home && ui.keys == 1u && song.seq_mode == 3u);
    check("page: pad audition sounds, records nothing, knobs / PRESETS / REC / ENV change nothing, KEYS is back", ok);
}
/* ---- the transient profile in the system menu */
static void hold(uint32_t label)                        /* a button held 0.8 s (1 ms per tick), then let go */
{
    uint32_t k;
    press(label);
    for (k = 0; k < 800; k++)
        ui_input();
    release_all();
    ui_frame();
}
static void menu_to(uint32_t row)
{
    uint32_t i;
    for (i = 0; i < MI_COUNT + 2u && ui.menu_sel != row; i++) {
        turn(EN_SELECT, 1);
        ui_frame();
    }
}
static uint32_t lit_rows(uint32_t y0, uint32_t y1)     /* drawn pixels in screen rows y0 .. y1 (inside the menu window) */
{
    uint32_t x, y, n = 0;
    for (y = y0; y <= y1; y++)
        for (x = 12; x < 228; x++)
            n += fb[y * 240u + x] != C_BG;
    return n;
}
static void octup(void)
{
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
}
static void motion_row(void)
{
    uint32_t ok = 1, i;
    uint8_t set0[sizeof settings];
    uint32_t sig0;
    fresh();
    CK(pfu.bud.requested == PF_FULL);                   /* a cold start asks for FULL */
    CK(MI_COUNT == 13u);
    hold(B_HOME);
    CK(ui.menu == 1u);
    menu_to(MI_MOTION);
    CK(ui.menu_sel == MI_MOTION && MI_MOTION == MI_COUNT - 3u);   /* before ABOUT and BACK */
    memcpy(set0, &settings, sizeof set0);
    sig0 = music_sig();
    turn(EN_K1, -1);
    ui_frame();
    CK(pfu.bud.requested == PF_REDUCED);
    turn(EN_K1, -1);
    ui_frame();
    turn(EN_K1, -1);
    ui_frame();
    CK(pfu.bud.requested == PF_OFF);                    /* KNOB 1 stops at the ends */
    pf_ui_tick(5000u, 0);
    CK(pfu.bud.effective == PF_OFF && pf_ui_scene()->quality == PF_OFF);
    for (i = 0; i < 4u; i++) {
        turn(EN_K1, 1);
        ui_frame();
    }
    CK(pfu.bud.requested == PF_FULL);
    octup();                                            /* OCT+ steps and wraps: FULL -> OFF -> REDUCED */
    CK(pfu.bud.requested == PF_OFF);
    octup();
    CK(pfu.bud.requested == PF_REDUCED);
    CK(!memcmp(set0, &settings, sizeof set0) && music_sig() == sig0);   /* nothing stored, nothing musical */
    CK(ui.menu == 1u);
    hold(B_HOME);
    CK(ui.menu == 0u && pfu.bud.requested == PF_REDUCED);     /* the choice outlives the menu */
    hold(B_HOME);
    menu_to(MI_DEFAULTS);                               /* RESET TO DEFAULT: FULL again */
    octup();
    octup();
    CK(pfu.bud.requested == PF_FULL);
    pfu.bud.requested = PF_OFF;
    pf_ui_reset(7u);                                    /* a cold reset: FULL */
    CK(pfu.bud.requested == PF_FULL);
    check("menu: MOTION is a session-only row before ABOUT: KNOB 1 clamps, OCT+ wraps, nothing stored, DEFAULT and cold reset give FULL", ok);
}

static void menu_window(void)
{
    uint32_t ok = 1, sel, first;
    fresh();
    hold(B_HOME);
    CK(ui.menu == 1u);
    for (sel = 0; sel < MI_COUNT; sel++) {              /* the 12-row window follows the cursor: the 13th row is reachable */
        first = sel >= 12u ? sel - 11u : 0u;
        ui.menu_sel = (uint8_t)sel;
        ui.force = 1;
        ui_frame();
        CK(menu_first() == first);
        CK(lit_rows(MENU_Y0 + (sel - first) * MENU_DY, MENU_Y0 + (sel - first) * MENU_DY + 8u) > 40u);   /* the cursor row is drawn */
    }
    CK(MENU_Y0 + 11u * MENU_DY + 9u < MENU_HY);         /* the last visible row ends above the hints */
    CK(lit_rows(MENU_HY, MENU_HY + 8u) > 40u);          /* and the hints are still there */
    check("menu: the window scrolls to the 13th row (BACK) and leaves the hints alone", ok);
}

/* ---- the art: bounded tiles in the existing LCD windows */
static void tick_frames(uint32_t n, uint32_t dt)      /* real UI frames on a fake clock */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_ms += dt;
        ui_frame();
    }
}
/* Independent reference for the complete art region. */
static uint16_t roi_want(const pf_scene *s, uint32_t x, uint32_t y)
{
    uint8_t v = pf_cell(s, (uint8_t)(x / 10u), (uint8_t)(y / 8u));
    return pf_palette_color(s->palette, v, PF_BG);
}
static uint32_t roi_diff(const pf_scene *s)           /* pixels of the art region that differ from the reference image */
{
    uint32_t x, y, n = 0;
    for (y = 0; y < PF_ROI_H; y++)
        for (x = 0; x < PF_ROI_W; x++)
            n += fb[(PF_ROI_Y + y) * 240u + PF_ROI_X + x] != roi_want(s, x, y);
    return n;
}
static uint32_t roi_lit(void)
{
    uint32_t x, y, n = 0;
    for (y = 0; y < PF_ROI_H; y++)
        for (x = 0; x < PF_ROI_W; x++)
            n += fb[(PF_ROI_Y + y) * 240u + PF_ROI_X + x] != PF_BG;
    return n;
}
static uint32_t lcd_px(void) { return host_fill_px + host_blit_px; }

static void art_settle(uint32_t dt)                    /* the page drawn, its dissolve over */
{
    uint32_t i;
    for (i = 0; i < 300u && (i < 4u || gx_trans || ui.msg_t || ui.bpm_t); i++)
        tick_frames(1, dt);
    tick_frames(2, dt);
}
static uint32_t art_until_done(uint32_t dt, uint32_t max_frames, uint32_t *maxd)   /* frames until a sweep has just finished */
{
    uint32_t i, before, d;
    for (i = 0; i < max_frames; i++) {
        before = lcd_px();
        tick_frames(1, dt);
        d = lcd_px() - before;
        if (maxd && gx_trans == 0u && d > *maxd)
            *maxd = d;
        if (!pfr.sweeping && pfr.art)
            return 1;
    }
    return 0;
}

static void menu_returns_to_pixel(void)
{
    uint32_t ok = 1, pattern;
    fresh();
    CK(open_pixel());
    tap(B_PLAY);
    art_settle(70u);
    CK(song.playing && art_until_done(70u, 70u, 0) && roi_lit() > 0u);
    pattern = music_sig();

    hold(B_HOME);
    CK(ui.menu == 1u);
    press(B_OCTDN);
    ui_frame();
    CK(!ui.menu && pf_visualizer_active() && song.seq_mode == PF_SEQ_AUDITION);
    release_all();
    CK(art_until_done(70u, 70u, 0) && roi_lit() > 0u && roi_diff(&pfr.sweep) == 0u);
    CK(song.playing && music_sig() == pattern);
    check("page: menu BACK restores PIXEL FORGE and pad audition while playback and the pattern continue", ok);
}

/* (at STOP the scene moves on slowly with the UI time, so a sweep is never "the last": a finished sweep is checked at the
 * frame it finishes, before the next one starts) */
static void art_sweep(void)
{
    uint32_t ok = 1, maxd = 0;
    fresh();
    CK(commit_style(9));                                /* BRUT: FRACTURE in BLOOD */
    CK(open_pixel());
    fm1_ms = 5000u;
    art_settle(70u);
    CK(gx_trans == 0u);
    CK(art_until_done(70u, 40u, &maxd));
    CK(roi_lit() > 100u);
    CK(roi_diff(&pfr.sweep) == 0u);                     /* the finished sweep is the complete reference image */
    CK(PF_ROI_W == 160 && PF_ROI_H == 128 && PF_ROI_Y < Y_GRAPH);
    for (uint32_t y = PF_FIELD_Y; y < Y_TRIG; y++)
        CK(fb[y * 240u + PF_ROI_X - 1u] == PF_BG && fb[y * 240u + PF_ROI_X + PF_ROI_W] == PF_BG);
    CK(pfr.sweep.form == PF_FRACTURE && pfr.sweep.palette == PF_BLOOD && pfr.sweep.quality == PF_FULL);
    CK(maxd <= PF_FULL_PIXELS);
    check("art: a sweep of bounded tiles ends as the complete reference image, within the budget", ok);
}

static void row_does_not_starve_sweep(void)           /* REDUCED: one 256 px grant a window, the track row must not eat all of them */
{
    uint32_t ok = 1, i, done = 0;
    fresh();
    CK(commit_style(9));
    CK(open_pixel());
    fm1_ms = 5000u;
    art_settle(70u);
    pf_ui_request(PF_REDUCED);
    tick_frames(2, 160u);
    CK(pfr.sweeping || pfr.art);
    for (i = 0; i < 140u && !done; i++) {               /* a row whose picture changes in every window */
        uint32_t k;
        for (k = 0; k < NTRK; k++)
            pfu.peak[k] = (uint8_t)((i & 1u) ? 0u : 100u);
        pfq.lv[0] = (uint8_t)((i & 1u) ? 0u : 100u);
        tick_frames(1, 160u);
        done = !pfr.sweeping && pfr.art;
    }
    CK(done);
    check("art: in REDUCED a track row that changes every window does not stop the sweep", ok);
}

static uint32_t sweep_with_row_period(uint32_t half)   /* 15 ms UI frames; the row's picture flips every `half` frames */
{
    uint32_t i, done = 0;
    fresh();
    (void)commit_style(9);
    (void)open_pixel();
    fm1_ms = 5000u;
    art_settle(70u);
    pf_ui_request(PF_REDUCED);
    tick_frames(2, 160u);
    for (i = 0; i < 2400u && !done; i++) {
        uint32_t k;
        for (k = 0; k < NTRK; k++)
            pfq.lv[k] = (uint8_t)(((i / half) & 1u) ? 0u : 100u);   /* (the row's smoothed levels: silent / sounding, as a gappy part makes them) */
        tick_frames(1, 15u);
        done = !pfr.sweeping && pfr.art;
    }
    return done;
}
static void row_does_not_starve_sweep_short_frames(void)   /* the 150 ms windows hold ten 15 ms frames; a row that flips at any rhythm */
{
    uint32_t ok = 1, half;
    for (half = 4; half <= 14u; half++) {
        uint32_t done = sweep_with_row_period(half);
        if (!done)
            printf("  (row period %u frames: the sweep never finished)\n", half);
        CK(done);
    }
    check("art: in REDUCED with 15 ms frames a track row that flips at any rhythm does not stop the sweep", ok);
}

static void art_profiles(void)
{
    uint32_t ok = 1, maxd = 0, before;
    fresh();
    CK(commit_style(9));
    CK(open_pixel());
    fm1_ms = 5000u;
    art_settle(70u);
    pf_ui_request(PF_REDUCED);
    tick_frames(2, 160u);
    CK(art_until_done(160u, 120u, &maxd));
    CK(maxd > 0u && maxd <= PF_REDUCED_PIXELS && pfr.sweep.quality == PF_REDUCED);
    CK(roi_diff(&pfr.sweep) == 0u && roi_lit() > 0u);
    pf_ui_request(PF_OFF);                              /* OFF: the art goes at once, once, and nothing is sent after */
    tick_frames(2, 70u);
    CK(roi_lit() == 0u && !pfr.art && !pfr.sweeping);
    before = lcd_px();
    tick_frames(8, 70u);
    CK(lcd_px() == before);
    check("art: REDUCED finishes within the transfer budget; OFF clears once", ok);
}

static void art_skips_and_modals(void)
{
    uint32_t ok = 1, tile;
    fresh();
    CK(commit_style(9));
    CK(open_pixel());
    fm1_ms = 5000u;
    art_settle(70u);
    pfr.stale = 1;                                      /* a repainted strip: a new sweep */
    memset(pfr.cells, 0xff, sizeof pfr.cells);            /* all tiles need repair */
    tick_frames(2, 70u);
    CK(pfr.sweeping && pfr.tile > 0u && pfr.tile < PF_TILES);
    tile = pfr.tile;
    tick_frames(5, 1u);                                 /* no new window: the budget is spent, the sweep waits */
    CK(pfr.sweeping && pfr.tile == tile);
    ui.msg_t = 4;                                       /* a message over the page: no art while it shows */
    tick_frames(2, 70u);
    CK(pfr.tile == tile);
    tick_frames(6, 70u);
    CK(pfr.sweeping || pfr.art);                        /* and afterwards the art starts again from the beginning */
    CK(art_until_done(70u, 60u, 0));
    CK(roi_diff(&pfr.sweep) == 0u);                     /* ... and ends as the complete image */
    check("art: a spent budget leaves the sweep where it is; a modal pauses it and the image is complete afterwards", ok);
}

/* ---- the adaptive profile: the real load and shed fields, the UI's own timing */
static uint32_t title_lit(void)                         /* the page's own label: static, never given up */
{
    uint32_t x, y, n = 0;
    for (y = H_HEAD + 4u; y < H_HEAD + 16u; y++)
        for (x = 4; x < 100u; x++)
            n += fb[y * 240u + x] == PF_INK;
    return n;
}
static void policy_settle(void)
{
    fresh();
    commit_style(9);
    open_pixel();
    fm1_ms = 5000u;
    art_settle(70u);
    song.cpu_q8 = 100u;
    tick_frames(2, 70u);
}

static void load_and_sheds(void)
{
    uint32_t ok = 1, i, d, maxd = 0, before, t0, title;
    policy_settle();
    CK(pfu.bud.effective == PF_FULL);
    title = title_lit();
    CK(title > 20u);
    song.cpu_q8 = 180u;                                 /* 70 %: REDUCED */
    tick_frames(2, 70u);
    CK(pfu.bud.effective == PF_REDUCED && pfr.sweep.quality == PF_REDUCED);
    for (i = 0; i < 10u; i++) {
        before = lcd_px();
        tick_frames(1, 160u);
        d = lcd_px() - before;
        if (d > maxd)
            maxd = d;
    }
    CK(maxd <= PF_REDUCED_PIXELS);
    song.sheds++;                                       /* a shed: OFF before the next optional transfer */
    before = lcd_px();
    tick_frames(1, 70u);
    CK(pfu.bud.effective == PF_OFF && roi_lit() == 0u);
    CK(lcd_px() - before <= (uint32_t)PF_ROI_W * PF_ROI_H + PF_ROLES_W * 4u + 240u * H_HEAD);   /* the one static clear of the art region and of the tracks'
                                                         * row, and the top bar's CPU warning the shed raises: nothing optional */
    tick_frames(2, 70u);                                /* (the page's status line says OFF a frame after the controller: one redraw) */
    before = lcd_px();
    tick_frames(6, 70u);
    CK(lcd_px() == before && title_lit() == title);     /* nothing optional, and the page's own drawing is intact */
    song.cpu_q8 = 100u;                                 /* calm again: a step up only after 2 s, one step at a time */
    t0 = fm1_ms;
    tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_OFF);
    while (fm1_ms - t0 < 1800u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_OFF);
    while (fm1_ms - t0 < 2400u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_REDUCED);
    while (fm1_ms - t0 < 3900u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_REDUCED);
    while (fm1_ms - t0 < 4900u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_FULL);
    check("policy: 70 % load gives REDUCED, a shed gives OFF at once, recovery takes 2 s a step; the page's own drawing stays", ok);
}

static void requested_is_a_ceiling(void)
{
    uint32_t ok = 1, t0;
    policy_settle();
    pf_ui_request(PF_REDUCED);
    tick_frames(2, 70u);
    song.sheds++;
    tick_frames(1, 70u);
    CK(pfu.bud.effective == PF_OFF);
    t0 = fm1_ms;
    while (fm1_ms - t0 < 9000u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_REDUCED && pfu.bud.requested == PF_REDUCED);   /* never FULL */
    pf_ui_request(PF_OFF);
    tick_frames(2, 70u);
    CK(pfu.bud.effective == PF_OFF);
    check("policy: a requested REDUCED is never raised to FULL, an explicit OFF stays OFF", ok);
}

static void modal_and_input_and_ticks(void)
{
    uint32_t ok = 1, t, before, tile0;
    policy_settle();
    tile0 = pfr.tile;
    pfr.stale = 1;                                      /* a modal: no optional budget, no tiles, then a fresh sweep */
    ui.msg_t = 6;
    tick_frames(3, 70u);
    CK(pfu.bud.due == 0u && pfr.tile == tile0);        /* (the restart waits for the modal to go) */
    ui.msg_t = 0;
    pfr.stale = 1;                                      /* input waiting at the draw: the tiles wait, the turn is taken */
    fm1_ms += 70u;
    host_enc[panel.enc[EN_K1]] += 1;
    pf_ui_frame();
    CK(pfr.tile == tile0);
    host_enc[panel.enc[EN_K1]] = 0;
    fm1_ms += 70u;
    pf_ui_frame();
    CK(pfr.tile > 0u);
    pfr.stale = 1;                                      /* many draws in one tick: one window's budget, not more */
    fm1_ms += 70u;
    before = lcd_px();
    for (t = 0; t < 6u; t++)
        pf_ui_frame();
    CK(lcd_px() - before <= PF_FULL_PIXELS);
    pfr.stale = 1;                                      /* the clock wraps inside a sweep */
    fm1_ms = 0xFFFFFFC0u;
    CK(art_until_done(70u, 60u, 0) && roi_diff(&pfr.sweep) == 0u);
    before = fm1_ms;
    CK(before < 5000u);                                  /* (it did wrap) */
    check("policy: a modal pauses, a waiting input holds the tiles, one tick is one window, the clock may wrap", ok);
}

static void draw_overrun(void)
{
    uint32_t ok = 1, t0;
    policy_settle();
    pf_host_step = 0u;                                  /* a clock that stands still: no overrun, ever */
    pfr.stale = 1;
    memset(pfr.cells, 0xff, sizeof pfr.cells);
    fm1_ms += 70u;
    pf_ui_frame();
    CK(pfr.tile > 0u && pfr.tile < PF_TILES && pfu.bud.effective == PF_FULL);
    pf_host_step = 2u * 24000u;                         /* every look at the clock costs 2 ms */
    pfr.stale = 1;
    memset(pfr.cells, 0xff, sizeof pfr.cells);
    fm1_ms += 70u;
    pf_ui_frame();
    CK(pfr.tile > 0u && pfr.tile < 4u && pfu.bud.effective == PF_REDUCED);
    pf_host_step = 8u * 24000u;
    fm1_ms += 160u;
    pf_ui_frame();
    fm1_ms += 160u;
    pf_ui_frame();
    CK(pfu.bud.effective == PF_OFF);
    pf_host_step = 0u;                                  /* healthy again: back one step after 2 s of quiet */
    t0 = fm1_ms;
    while (fm1_ms - t0 < 2400u)
        tick_frames(1, 100u);
    CK(pfu.bud.effective == PF_REDUCED);
    check("policy: a draw that runs over its time lowers the quality through the same controller and recovers like a load", ok);
}

/* ---- the page dissolve follows the profile (one Bayer reveal, ui_draw.c gx_tick / gx_mask) */
static uint32_t strip_lit(void)
{
    uint32_t x, y, n = 0;
    for (y = Y_GRAPH; y < Y_GRAPH + H_GRAPH; y++)
        for (x = 0; x < 240u; x++)
            n += fb[y * 240u + x] != C_BG;
    return n;
}
static uint32_t strip_hash(void)                        /* (without the frame's two edge columns: their colour follows the UI clock) */
{
    uint32_t x, y, h = 2166136261u;
    for (y = Y_GRAPH; y < Y_GRAPH + H_GRAPH; y++)
        for (x = 1; x < 239u; x++)
            h = (h ^ fb[y * 240u + x]) * 16777619u;
    return h;
}
static void grind_first(void)                           /* the first GRIND knob page, from HOME */
{
    uint32_t i;
    for (i = 0; i < 14u && !(cur_page()->scope == SC_GRIND && cur_page()->id[0] == GU_STYLE); i++)
        tap(B_ARP);
}
/* a profile's dissolve: the levels it showed (distinct gx_trans values seen after a page change), and the picture it
 * started with against the settled one */
static void dissolve_of(uint8_t profile, uint32_t *levels, uint32_t *first, uint32_t *settled)
{
    uint32_t i, last = 99u, n = 0;
    fresh();
    pf_ui_request(profile);
    pf_ui_tick(2000u, 0);
    pf_ui_tick(2100u, 0);
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    *first = 0;
    for (i = 0; i < 160u; i++) {
        if (gx_trans != last) {
            last = gx_trans;
            n += gx_trans != 0u;
        }
        if (i == 0u)
            *first = strip_hash();
        fm1_ms += 35u;                                  /* the UI clock runs: the budget's windows come round */
        ui_frame();
    }
    *levels = n;
    *settled = strip_hash();

}
static void dissolve_profiles(void)
{
    uint32_t ok = 1, lf, ff, sf, lr, fr, sr, lo, fo, so;
    dissolve_of(PF_FULL, &lf, &ff, &sf);
    dissolve_of(PF_REDUCED, &lr, &fr, &sr);
    dissolve_of(PF_OFF, &lo, &fo, &so);
    CK(lf >= 6u && lf <= 7u);                           /* FULL: the seven levels of the existing dissolve */
    CK(lr >= 1u && lr <= 2u && lr < lf);                /* REDUCED: two */
    CK(lo == 0u);                                       /* OFF: none ... */
    CK(fo == so && strip_lit() > 100u);                 /* ... and the first picture is the final graph */
    CK(ff != sf && fr != sr);                           /* FULL and REDUCED start with a part of it */
    CK(sf == sr && sr == so);                           /* every profile settles on the same picture */
    check("dissolve: FULL keeps its seven levels, REDUCED has two, OFF shows the final graph at once; all settle alike", ok);
}

/* review: a dissolve picture is a whole extra repaint of the graph (28,800 px against grants of 256 / 1,024): it is paid from the
 * optional budget, one picture per free window, and the final graph comes at once when there is none */
static void dissolve_is_paid(void)
{
    uint32_t ok = 1, a, b;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    for (a = 0; a < NPAGES && PAGES[a].graph != GR_GKEEP; a++)
        ;
    for (b = 0; b < NPAGES && PAGES[b].graph != GR_GLOCK; b++)
        ;
    ui.page = (uint8_t)a;
    gx_tick();
    ui.page = (uint8_t)b;
    gx_tick();
    CK(gx_trans == 7u);                                 /* the dissolve began: its first picture is the page's own repaint, free */
    ui.frame = 100;                                     /* an even frame: a step is due */
    pfu.bud.due = 1;
    pfu.bud.pixels_left = 0;                            /* the window is spent (a mark band, a tile ...) */
    gx_tick();
    CK(gx_trans == 7u);                                 /* no repaint on credit: the step waits for the next window ... */
    ui.frame = 102;
    gx_tick();
    ui.frame = 104;
    gx_tick();
    CK(gx_trans == 7u);
    ui.frame = 106;
    gx_tick();
    CK(gx_trans == 0u);                                 /* ... but not for ever: three windows without one, the final graph */
    gx_page = 0xFFu;
    ui.page = (uint8_t)b;
    gx_tick();
    CK(gx_trans == 7u);
    ui.frame = 108;
    pfu.bud.due = 1;
    pfu.bud.pixels_left = PF_FULL_PIXELS;               /* a fresh FULL window */
    gx_tick();
    CK(gx_trans == 6u && pfu.bud.pixels_left == 0u);    /* one picture, and it spent the whole window */
    ui.frame = 110;
    gx_tick();
    CK(gx_trans == 6u);                                 /* the same window cannot pay a second one: it waits */
    gx_page = 0xFFu;
    ui.page = (uint8_t)b;
    gx_tick();
    ui.frame = 112;
    pfu.bud.due = 0;                                    /* a popup / message: no optional budget at all */
    gx_tick();
    CK(gx_trans == 0u);
    gx_page = 0xFFu;
    ui.page = (uint8_t)b;
    gx_tick();
    ui.frame = 114;
    pfu.bud.due = 1;
    pfu.bud.pixels_left = PF_FULL_PIXELS;
    song.sheds++;                                       /* an overload the load control has not seen yet: no decoration against it */
    gx_tick();
    CK(gx_trans == 0u);
    check("dissolve: every picture before the last is paid from the optional budget; none, the final graph at once", ok);
}

/* a strip of a dissolve picture is a decoration like any other optional window: a shed the audio recorded since the last strip ends
 * the dissolve before the next one (the final graph, no more optional pixels), and a strip that runs over its time lowers the quality */
static void dissolve_strip_guards(void)
{
    uint32_t ok = 1, f;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    for (f = 0; f < 60u && gx_pend != GX_STRIPS - 1u; f++) {   /* up to the first strip of a picture */
        fm1_ms += 35u;
        ui_frame();
    }
    CK(gx_trans > 1u && gx_pend == GX_STRIPS - 1u);
    song.sheds++;                                       /* the audio shed since the last strip; the load control has not ticked yet */
    fm1_ms += 35u;
    ui_frame();
    CK(gx_trans == 0u && gx_pend == 0u);                /* the dissolve is over: no further strip */
    for (f = 0; f < 60u; f++) {                         /* it settles on the final graph: nothing of the mask is left */
        fm1_ms += 35u;
        ui_frame();
    }
    CK(strip_lit() > 100u && gx_trans == 0u);
    /* the timing: every strip is measured; one over 3 ms lowers the quality, which ends the dissolve */
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    for (f = 0; f < 60u && gx_pend != GX_STRIPS - 1u; f++) {
        fm1_ms += 35u;
        ui_frame();
    }
    CK(gx_pend == GX_STRIPS - 1u && pfu.bud.effective == PF_FULL);
    pf_host_step = 4u * 1000u * FM1_TICKS_PER_US;       /* every call of the draw clock is 4 ms later */
    fm1_ms += 35u;
    ui_frame();                                         /* exactly the next frame: it paints the next strip, which must be the one that is timed */
    pf_host_step = 0u;
    CK(pfu.bud.effective != PF_FULL);                   /* the strip's time was measured (not a later one's) */
    check("dissolve strips: a shed between two strips ends the dissolve, a strip over 3 ms lowers the quality", ok);
}

/* a dissolve picture is painted in strips on consecutive frames: no frame sends more than one strip, and the finished picture is
 * exactly the picture a whole repaint at that level gives (the Bayer phase does not depend on the strip) */
static void dissolve_in_strips(void)
{
    static uint16_t strips[240 * H_GRAPH], whole_pic[240 * H_GRAPH];
    uint32_t ok = 1, i, f, worst = 0, checked = 0, before, d;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    for (f = 0; f < 120u && (f < 2u || gx_trans); f++) {
        uint32_t was_pend = gx_pend;
        before = lcd_px();
        fm1_ms += 35u;
        ui_frame();
        d = lcd_px() - before;
        if (f > 0u && gx_trans > 0u && (was_pend > 0u || gx_pend > 0u) && d > worst)
            worst = d;                                  /* the frames that paint a strip (a picture's first one too: it is scheduled and painted in one frame) */
        if (gx_trans > 0u && gx_trans < 7u && gx_pend == 0u && was_pend > 0u && checked < 3u) {   /* a picture just completed */
            uint32_t fr = ui.frame, keep_sig = ui.graph_sig;
            for (i = 0; i < H_GRAPH; i++)
                memcpy(&strips[i * 240u], &fb[(Y_GRAPH + i) * 240u], 240u * sizeof fb[0]);
            ui.frame |= 1u;                             /* (an odd frame: no step in the tick of the repaint) */
            ui.force = 1;
            draw_graph();                               /* the same level, whole */
            ui.force = 0;
            ui.frame = fr;
            ui.graph_sig = keep_sig;
            for (i = 0; i < H_GRAPH; i++)
                memcpy(&whole_pic[i * 240u], &fb[(Y_GRAPH + i) * 240u], 240u * sizeof fb[0]);
            CK(memcmp(strips, whole_pic, sizeof strips) == 0);
            checked++;
        }
    }
    CK(checked >= 2u);                                  /* (levels were really compared) */
    CK(worst > 0u && worst <= 240u * GX_STRIP_H + 2u * 1024u);   /* one strip (7,680 px) and the other optional work of its frame */
    check("dissolve: each picture is painted in strips of at most 40 rows and equals the whole repaint at its level", ok);
}

static void dissolve_stops_on_automatic_off(void)      /* the quality control drops to OFF under load while a dissolve runs */
{
    uint32_t ok = 1, a, b;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    for (a = 0; a < NPAGES && PAGES[a].graph != GR_GKEEP; a++)
        ;
    for (b = 0; b < NPAGES && PAGES[b].graph != GR_GLOCK; b++)
        ;
    ui.page = (uint8_t)a;
    gx_tick();
    ui.page = (uint8_t)b;
    gx_tick();
    CK(gx_trans > 0u);                                  /* a dissolve is running (FULL) */
    pfu.bud.effective = PF_REDUCED;                     /* what pf_budget_tick does above 70 % load */
    gx_tick();
    CK(gx_trans == 0u);                                 /* ... the final graph now, not the rest of the seven repaints */
    gx_page = 0xFFu;                                    /* and again: OFF (a shed, or above 85 % load) */
    pfu.bud.effective = PF_FULL;
    gx_tick();
    CK(gx_trans > 0u);
    pfu.bud.effective = PF_OFF;
    gx_tick();
    CK(gx_trans == 0u);
    check("dissolve: a drop to REDUCED or OFF by the load control ends a running dissolve", ok);
}

static void dissolve_not_on_edit_frame(void)           /* SELECT opens a page and a knob edits it in the same frame: no mask over the edit */
{
    uint32_t ok = 1, a, b;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    for (a = 0; a < NPAGES && PAGES[a].graph != GR_GKEEP; a++)
        ;
    for (b = 0; b < NPAGES && PAGES[b].graph != GR_GLOCK; b++)
        ;
    ui.page = (uint8_t)a;
    gx_tick();
    gx_trans = 0;                                       /* (that page's own dissolve is not the subject) */
    ui.hot_t = 1;                                       /* a knob touched in this frame */
    ui.page = (uint8_t)b;
    gx_tick();
    CK(gx_page == b && gx_trans == 0u);                 /* the page is the new one, its graph at once */
    ui.hot_t = 0;
    ui.page = (uint8_t)a;
    gx_tick();
    CK(gx_trans > 0u);                                  /* a page change without an edit still dissolves */
    check("dissolve: a knob edit in the frame that opens the page shows the graph at once, a plain page change still dissolves", ok);
}

static void dissolve_cancelled(void)
{
    uint32_t ok = 1, ref, i;
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    for (i = 0; i < 60u; i++)
        ui_frame();
    ref = strip_hash();                                 /* the settled picture of that page */
    fresh();
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    ui_frame();
    CK(gx_trans > 0u);                                  /* mid dissolve */
    turn(EN_K2, 1);                                     /* a knob turn: the final graph now */
    ui_frame();
    ui_frame();
    CK(gx_trans == 0u);
    for (i = 0; i < 60u; i++)
        ui_frame();
    CK(strip_hash() != 0u);
    ui.msg_t = 0;
    fresh();                                            /* a new page replaces a running dissolve: no stale pixels */
    ui.home = 0;
    ui.hmode = 0;
    grind_first();
    ui_frame();
    tap(B_ARP);
    tap(B_ARP);
    for (i = 0; i < 14u && cur_page()->id[0] != GU_STYLE; i++)
        tap(B_ARP);
    for (i = 0; i < 60u; i++)
        ui_frame();
    CK(strip_hash() == ref);                            /* back on the first page, settled: exactly its picture */
    CK(gx_trans == 0u);
    check("dissolve: a turn ends it, a new page replaces it, nothing stale stays", ok);
}

/* ---- T15: the accents of the existing views. Each view is drawn twice from the same state, FULL and OFF: the pictures
 * may differ only inside the accent's own rectangle(s), and must differ there; REDUCED draws less; nothing is left once
 * the cause is gone */
static uint16_t fxa[240 * 240], fxb[240 * 240], fxc[240 * 240];
typedef int (*fx_rect_fn)(uint32_t x, uint32_t y);   /* 1: the pixel belongs to the accent's allowed area */
static uint32_t fx_diff(const uint16_t *a, const uint16_t *b, fx_rect_fn in, uint32_t *outside)
{
    uint32_t i, n = 0;
    *outside = 0;
    for (i = 0; i < 240u * 240u; i++)
        if (a[i] != b[i] && i % 240u != 0u && i % 240u != 239u) {   /* (the frame's edge columns follow the UI clock) */
            if (in(i % 240u, i / 240u))
                n++;
            else
                (*outside)++;
        }
    return n;
}
static void fx_frames(uint32_t n, void (*cause)(void))
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_ms += 70u;
        if (cause)
            cause();
        ui_frame();
    }
}
static void peak_cause(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        trk[k].peak = 20000 + (int32_t)k * 1500;
}
static void go_page(uint32_t graph)
{
    uint32_t i;
    ui.home = 0;
    ui.menu = 0;
    for (i = 0; i < NPAGES && PAGES[i].graph != graph; i++)
        ;
    ui.page = (uint8_t)i;
    ui.force = 1;
    page_entered();
}
static void home_setup(void) { ui.home = 1; ui.hmode = 1; ui.force = 1; }
static void tracks_setup(void) { go_page(GR_MIX); ui.pads = 0; }
static void pads_setup(void) { go_page(GR_MIX); ui.pads = 1; }
/* a view in a profile, after a cause for n frames, its settled framebuffer in out */
static void fx_view(uint8_t profile, void (*setup)(void), void (*cause)(void), uint32_t n, uint16_t *out)
{
    fresh();
    setup();
    fm1_ms = 3000u;
    pf_ui_request(profile);
    fx_frames(40, 0);                                   /* (the page, its dissolve, no cause) */
    {
        uint32_t w;
        for (w = 0; w < 200u && gx_trans; w++)
            fx_frames(1, 0);
        fx_frames(2, 0);
    }
    fx_frames(n, cause);
    if (cause && n < 20u) {                             /* (a message holds the graph still: the marks come when it is gone) */
        uint32_t w;
        for (w = 0; w < 300u && (ui.msg_t || ui.bpm_t); w++)
            fx_frames(1, 0);
        fx_frames(2, 0);
    }
    memcpy(out, fb, sizeof fxa);
}
static int in_home_bar(uint32_t x, uint32_t y) { return x >= 164u && x < 228u && y >= 69u + 2u && y < 69u + 5u; }
static int in_track_marks(uint32_t x, uint32_t y)
{
    uint32_t c;
    for (c = 0; c < NTRK; c++)
        if (x >= MX_LX + 1u && x < MX_LX + MX_LW && y >= MX_ROW_Y(c) + 2u && y < MX_ROW_Y(c) + 11u)
            return 1;
    return 0;
}
static int in_pad_bars(uint32_t x, uint32_t y)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (x >= PD_X(k) + 3u && x < PD_X(k) + 3u + PD_BAR_W && y >= PD_Y(k) + PD_BAR_Y && y < PD_Y(k) + PD_BAR_Y + 6u)
            return 1;
    return 0;
}
static void fx_check(const char *name, void (*setup)(void), void (*cause)(void), fx_rect_fn in)
{
    uint32_t ok = 1, inside, outside, inr, outr;
    char msg[160];
    fx_view(PF_FULL, setup, cause, 6, fxa);
    fx_view(PF_OFF, setup, cause, 6, fxb);
    inside = fx_diff(fxa, fxb, in, &outside);
    CK(inside > 0u);                                    /* the accent is there ... */
    CK(outside == 0u);                                  /* ... and touches nothing else of the view */
    fx_view(PF_REDUCED, setup, cause, 6, fxc);
    inr = fx_diff(fxa, fxc, in, &outr);                 /* REDUCED: a simpler accent, in the same place */
    CK(outr == 0u);
    CK(inr > 0u);
    CK(fx_diff(fxb, fxc, in, &outr) > 0u);              /* ... and not the OFF picture: the accent stays visible */
    CK(outr == 0u);
    fx_view(PF_FULL, setup, 0, 0, fxa);                 /* no cause: FULL and OFF are the same picture */
    fx_view(PF_OFF, setup, 0, 0, fxb);
    inside = fx_diff(fxa, fxb, in, &outside);
    CK(inside == 0u && outside == 0u);
    snprintf(msg, sizeof msg, "fx %s: the accent only in its own rectangle, simpler in REDUCED, absent in OFF and without its cause", name);
    check(msg, ok);
}
static void fx_home_tracks_pads(void)
{
    fx_check("HOME pulse field", home_setup, peak_cause, in_home_bar);
    fx_check("TRACKS dynamic peak", tracks_setup, peak_cause, in_track_marks);
    fx_check("PADS pixel burst", pads_setup, peak_cause, in_pad_bars);
}

/* ---- T15, the views a commit, a keep toggle, a lock or a macro moves */
static uint32_t fx_once_flag;
static gm_result submit_style_idx(uint32_t ui_idx);
static void commit_cause(void)                          /* one real commit (stopped: published at once) */
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        if (submit_style_idx(9) != GM_OK)
            printf("  (submit failed)\n");
        settle();
    }
}
static gm_result submit_style_idx(uint32_t ui_idx)
{
    gm_config c;
    gm_result r = gm_ui_style_config(ui_idx, &c);
    return r != GM_OK ? r : gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE);
}
static void commit_cause_knobs(void)                    /* the same commit as the page's own: the request the knobs describe */
{
    if (!fx_once_flag) {
        gm_config c;
        fx_once_flag = 1;
        gm_v[GU_STYLE] = 9;
        gm_ui_changed(GU_STYLE);
        if (gm_ui_config(&c) != GM_OK || gm_runtime_submit(&c, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE) != GM_OK)
            printf("  (submit failed)\n");
        settle();
    }
}
static void commit_then_new_candidate_cause(void)      /* a new candidate (a knob moved after the commit; HUMAN: timing, not the rhythm bits) */
{
    static uint32_t phase;
    if (!fx_once_flag) {
        commit_cause_knobs();
        phase = 0;
    }
    if (++phase == 3u)
        gm_v[GU_HUMAN] = (int16_t)(gm_v[GU_HUMAN] > 50 ? 5 : 95);   /* HUMAN moves timing, not the rhythm bits: another candidate */
}
static void commit_then_knob_before_first_candidate(void)   /* the knob moves in the frame of the commit: the first candidate is not the commit's */
{
    if (!fx_once_flag) {
        commit_cause_knobs();
        gm_v[GU_HUMAN] = (int16_t)(gm_v[GU_HUMAN] > 50 ? 5 : 95);
    }
}
/* a gesture begun elsewhere or here does not act on / through the read-only page (T09 / Q31) */
static void held_gestures(void)
{
    uint32_t ok = 1, k, m;
    int16_t v;
    fresh();                                            /* (1) OCT- held with a step, the page changes to PIXEL FORGE meanwhile */
    ui.home = 0;
    ui.env = 1;                                         /* STEPS */
    ui.keys = 0;
    tap(B_EDIT);
    song.seq_mode = seq_mode_now();
    lock_set(0, 4, P_E1, 100);
    keys(1u << STEP_KEY[4]);
    for (k = 0; k < 40u; k++)
        ui_input();
    press(B_OCTDN);
    ui_frame();                                         /* the gesture starts (ocd_t0) */
    CK(ui.ocd_t0 != 0u);
    for (k = 0; k < NPAGES && PAGES[k].graph != GR_PIXEL; k++)
        ;
    ui.page = (uint8_t)k;                               /* PIXEL FORGE, before the clear deadline, the buttons still down */
    ui.home = 0;
    page_entered();
    for (k = 0; k < 900u; k++) {                        /* the hold goes on past LOCK_CLR_MS and beyond */
        host_ticks += 1000u * FM1_TICKS_PER_US;
        ui_input();
    }
    CK(lock_get(0, 4, P_E1, &v));                       /* the lock was not cleared on the read-only page */
    release_all();
    keys(0);
    frames(3);
    CK(lock_get(0, 4, P_E1, &v));                       /* nor on the release */
    check("page: an OCT- clear begun elsewhere is cancelled on PIXEL FORGE (held past its deadline, or let go)", ok);

    for (m = 0; m < 2u; m++) {                          /* (2) ENV pressed on the page, the page left, ENV let go: KEYS / STEPS as they were */
        ok = 1;
        fresh();
        ui.keys = m == 0u ? 1u : 0u;
        ui.env = m == 1u ? 1u : 0u;
        song.seq_mode = seq_mode_now();
        CK(open_pixel());
        frames(2);
        press(B_ENV);
        ui_frame();
        for (k = 0; k < NPAGES && PAGES[k].graph == GR_PIXEL; k++)
            ;
        ui.page = (uint8_t)k;                           /* away, ENV still down */
        ui.home = 0;
        page_entered();
        frames(2);
        release_all();
        frames(3);
        CK(ui.keys == (m == 0u ? 1u : 0u) && ui.env == (m == 1u ? 1u : 0u));
        check("page: an ENV pressed on PIXEL FORGE and let go elsewhere toggles nothing (KEYS and STEPS as they were)", ok);
    }
}
static void scl_keeps_the_mode_on_the_page(void)       /* SCL on the visualizer changes neither KEYS nor STEPS (the page masks both) */
{
    uint32_t ok = 1, m;
    for (m = 0; m < 2u; m++) {                          /* m 0: KEYS was on, m 1: STEPS was on */
        uint8_t keys0, env0;
        fresh();
        ui.keys = m == 0u ? 1u : 0u;
        ui.env = m == 1u ? 1u : 0u;
        song.seq_mode = seq_mode_now();
        keys0 = ui.keys;
        env0 = ui.env;
        CK(open_pixel());
        frames(2);
        tap(B_SCL);                                     /* the real SCL path on the page */
        frames(2);
        CK(cur_page()->graph == GR_PIXEL);
        tap(B_HOME);                                    /* leaving: the player's mode is back */
        frames(2);
        CK(ui.keys == keys0 && ui.env == env0);
    }
    check("page: SCL on PIXEL FORGE keeps the prior KEYS or STEPS mode for the way back", ok);
}
static void layer_commit_binds_to_its_own_tempo(void)    /* a real layer request: its tempo, not the restored config's */
{
    uint32_t ok = 1;
    gm_config panel;
    fresh();
    CK(open_pixel());
    song.g[G_BPM] = 120;
    fx_once_flag = 0;
    commit_cause_knobs();                               /* the style commit at 120 */
    fx_frames(3, 0);
    song.g[G_BPM] = 140;                                /* the tempo changes before the layer request: valid */
    CK(gm_ui_config(&panel) == GM_OK && panel.bpm == 140u);
    CK(be_submit_cfg(song.sel, BE_RHY | BE_TIME, &panel) == GM_OK);
    settle();
    fx_frames(3, 0);
    CK(pfn.kind == GM_REQUEST_BE_LAYER && pfn.bpm == 140u);   /* the request's tempo is the identity ... */
    CK(gmrt.ctl.active_config.bpm == 120u);             /* ... although the earlier config (and its 120) is back */
    CK(!pfn.active || pf_fx_pv_is_committed());         /* the knobs describe it (the pulse may have ended: no claim then) */
    pfn.active = 1;
    CK(pf_fx_pv_is_committed());
    song.g[G_BPM] = 160;                                /* after the commit, before the first binding: not that candidate */
    CK(!pf_fx_pv_is_committed());
    check("fx GENERATE: a layer commit's marks bind to the tempo of its own request, not to a later one", ok);
}
static void commit_then_knob_cause(void)                /* ... and a knob moved afterwards: the preview is another candidate */
{
    static uint32_t phase;
    if (!fx_once_flag) {
        commit_cause_knobs();
        phase = 0;
    }
    if (++phase == 3u) {                                 /* the picture becomes another candidate (a knob moved, rev unchanged) */
        uint32_t r, b;
        for (r = 0; r < NTRK; r++)
            for (b = 0; b < 2u; b++)
                gm_pv.on[r][b] = (uint8_t)~gm_pv.on[r][b];
    }
}
static void keep_cause(void) { if (!fx_once_flag) { fx_once_flag = 1; gm_keep_set(song.sel, 2, 1); gm_keep_set(song.sel, 5, 1); } }
static void lock_cause(void) { if (!fx_once_flag) { fx_once_flag = 1; be_lock_set(1, BE_RHY, 1); be_lock_set(3, BE_TIME, 1); be_lock_set(5, BE_TMBR, 1); } }
static void macro_cause(void) { if (!fx_once_flag) { fx_once_flag = 1; gm_v[GU_SINK] = 60; gm_v[GU_SWELL] = 30; } }
static void steps_setup(void) { go_page(GR_STEPS); fx_once_flag = 0; }
static void glive_setup(void) { go_page(GR_GLIVE); fx_once_flag = 0; }
static void keep_setup(void) { go_page(GR_GKEEP); fx_once_flag = 0; }
static void locks_setup(void) { go_page(GR_GLOCK); fx_once_flag = 0; }
static void macros_setup(void) { go_page(GR_GMACRO); fx_once_flag = 0; gm_v[GU_SINK] = 10; gm_v[GU_SWELL] = 10; }

static int in_step_dots(uint32_t x, uint32_t y)         /* STEP: 2 x 2 above each step of the 4 x 16 grid */
{
    uint32_t c, r, ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    for (r = 0; r < 4u; r++)
        if (ly >= 6u + r * 24u - 5u && ly < 6u + r * 24u - 1u)
            for (c = 0; c < 16u; c++)
                if (x + 1u >= 6u + c * 14u + c / 4u * 4u && x < 6u + c * 14u + c / 4u * 4u + 2u)
                    return 1;
    return 0;
}
static int in_glive_marks(uint32_t x, uint32_t y)       /* GENERATE / HUMAN / MUT: a corner of each preview step */
{
    uint32_t r, i, ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    for (r = 0; r < 8u; r++)
        if (ly >= 2u + r * 9u && ly < 2u + r * 9u + 4u)
            for (i = 0; i < 16u; i++)
                if (x >= 16u + i * 13u + i / 4u * 3u + 6u && x < 16u + i * 13u + i / 4u * 3u + 10u)
                    return 1;
    return 0;
}
static int in_keep_marks(uint32_t x, uint32_t y)
{
    uint32_t r, i, ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    for (r = 0; r < 8u; r++)
        if (ly >= 3u + r * 10u + 2u && ly < 3u + r * 10u + 6u)
            for (i = 0; i < 16u; i++)
                if (x >= 18u + i * 13u + i / 4u * 3u + 3u && x < 18u + i * 13u + i / 4u * 3u + 7u)
                    return 1;
    return 0;
}
static int in_lock_marks(uint32_t x, uint32_t y)
{
    uint32_t r, l, ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    for (r = 0; r < 8u; r++)
        if (ly >= 11u + r * 10u + 2u && ly < 11u + r * 10u + 6u)
            for (l = 0; l < 3u; l++)
                if (x >= 36u + l * 64u + 4u && x < 36u + l * 64u + 52u)
                    return 1;
    return 0;
}
static int in_macro_caps(uint32_t x, uint32_t y)
{
    uint32_t ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    return ((ly >= 22u && ly < 30u) || (ly >= 58u && ly < 66u)) && x >= 6u && x < 232u;
}
static void fx_check_n(const char *name, void (*setup)(void), void (*cause)(void), uint32_t n, fx_rect_fn in)
{
    uint32_t ok = 1, inside, outside, outr;
    char msg[160];
    fx_view(PF_FULL, setup, cause, n, fxa);
    fx_view(PF_OFF, setup, cause, n, fxb);
    inside = fx_diff(fxa, fxb, in, &outside);
    CK(inside > 0u);
    CK(outside == 0u);
    fx_view(PF_REDUCED, setup, cause, n, fxc);
    fx_diff(fxa, fxc, in, &outr);
    CK(outr == 0u);
    CK(fx_diff(fxb, fxc, in, &outr) > 0u);              /* REDUCED still shows the mark: it is not the OFF picture */
    CK(outr == 0u);
    fx_view(PF_FULL, setup, cause, 40, fxa);            /* long after: the mark is gone, FULL and OFF are alike again */
    fx_view(PF_OFF, setup, cause, 40, fxb);
    inside = fx_diff(fxa, fxb, in, &outside);
    CK(inside == 0u && outside == 0u);
    snprintf(msg, sizeof msg, "fx %s: a mark only in its own rectangle, none in OFF, none once its pulse is over", name);
    check(msg, ok);
}
/* ---- the transfer count of a mark that starts and ends: banded and within the optional budget, not a whole graph */
static void marks_are_banded(void)
{
    static const uint8_t PROF[3] = {PF_FULL, PF_REDUCED, PF_OFF};
    uint32_t p, i;
    for (p = 0; p < 3u; p++) {
        uint32_t d[60], before, was = 0, on_at = 99, gone = 99, msg, prev_msg = 0;
        fresh();
        steps_setup();
        fm1_ms = 3000u;
        pf_ui_request(PROF[p]);
        fx_frames(40, 0);
        fx_once_flag = 0;
        for (i = 0; i < 60u; i++) {
            msg = ui.msg_t || ui.bpm_t;
            if (gone == 99u && prev_msg && !msg)
                gone = i;                               /* the first frame without the commit's message: the page's own repaint, named by what happened, not by its size */
            prev_msg = msg;
            before = lcd_px();
            fx_frames(1, i == 0u ? commit_cause : 0);
            d[i] = lcd_px() - before;
            if (pfn.active && !was) {
                was = 1;
                on_at = i;
            }
        }
        {
            uint32_t m, after = 0, maxafter = 0, ok = 1, b, nb;
            int32_t x, y, w, h;
            char text[120];
            CK(gone < 60u && on_at < 60u);
            m = gone < 60u ? gone : 0u;
            CK(d[m] >= 20000u);                         /* the page's own repaint when the commit message is gone ... */
            for (i = m + 1u; i < 60u; i++) {            /* ... and then, with stationary base content, only bands */
                after += d[i];
                if (d[i] > maxafter)
                    maxafter = d[i];
            }
            CK(maxafter <= PF_FULL_PIXELS);             /* no frame transfers more than the FULL grant: a band is cut into pieces of that size (it was 1,160 px; the old expiry 24,000) */
            if (PROF[p] == PF_OFF)
                CK(after == 0u);                        /* OFF: no optional transfer at all */
            else
                CK(after > 0u && after <= 2400u);       /* the mark's end repainted its band(s), within the budget's one-window rule */
            nb = pfb_count(cur_page()->graph);
            for (b = 0; b < nb; b++)
                CK(pfb_band(cur_page()->graph, b, &x, &y, &w, &h) == pfb.sig[b]);   /* nothing left dirty: the screen shows the marks as they are */
            snprintf(text, sizeof text, "marks: a mark's start and end transfer bands within the budget, not the whole graph (profile %u)", PROF[p]);
            check(text, ok);
        }
    }
}
/* a mark that ends while its band is half repainted: the rows already painted with the mark are painted again from the current state,
 * also when the window of the expiry frame is already spent (the band's bookkeeping must not say "shown" while its rows are not) */
static void mark_expires_under_repair(void)
{
    static uint16_t shown[240 * H_GRAPH], whole_pic[240 * H_GRAPH];
    uint32_t ok = 1, i, b, nb, half = 99u, bad = 0;
    fresh();
    steps_setup();
    fm1_ms = 3000u;
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    for (i = 0; i < 300u && (gx_trans || ui.msg_t || ui.bpm_t); i++)
        fx_frames(1, 0);
    fx_frames(2, 0);
    fx_once_flag = 0;
    nb = pfb_count(cur_page()->graph);
    fx_frames(1, commit_cause);
    for (i = 0; i < 80u && !(pfn.active && !ui.msg_t && !ui.bpm_t && pfb.sig[0] + pfb.sig[1] + pfb.sig[2] + pfb.sig[3]); i++)
        fx_frames(1, 0);                                  /* the mark is on the screen, painted with the page */
    CK(i < 80u);
    for (i = 0; i < 40u && half == 99u; i++) {            /* its end repaints the bands, a piece a window: until one is half way */
        fx_frames(1, 0);
        for (b = 0; b < nb; b++)
            if (pfb.off[b] && half == 99u)
                half = b;
    }
    CK(half != 99u && !pfn.active);
    pfn.active = 1;                                       /* the same mark comes again (a new commit with the same steps) while that repair is half done */
    pfn.t0 = fm1_ms;
    pfu.bud.due = 0;                                      /* no optional window left in this frame: the band's take is refused */
    fm1_ms += 3u;
    ui_frame();
    fx_frames(2, 0);
    CK(pfn.active);
    for (b = 0; b < nb; b++) {
        int32_t x, y, w, h;
        CK(pfb_band(cur_page()->graph, b, &x, &y, &w, &h) == pfb.sig[b]);
    }
    for (i = 0; i < H_GRAPH; i++)
        memcpy(&shown[i * 240u], &fb[(Y_GRAPH + i) * 240u], 240u * sizeof fb[0]);
    {
        uint32_t keep_sig = ui.graph_sig;
        ui.force = 1;
        draw_graph();                                     /* the same page painted whole, with the mark */
        ui.force = 0;
        ui.graph_sig = keep_sig;
    }
    for (i = 0; i < H_GRAPH; i++)
        memcpy(&whole_pic[i * 240u], &fb[(Y_GRAPH + i) * 240u], 240u * sizeof fb[0]);
    for (i = 0; i < 240u * H_GRAPH; i++)
        bad += shown[i] != whole_pic[i];
    CK(bad == 0u);                                        /* every row shows the mark: none was left painted without it */
    check("marks: a mark that comes back while its band is half repainted shows in every row", ok);
}
/* what one run of a marked view measured. A frame that changed the page's content (its graph signature) is the page's own repaint: it is
 * NOT dropped from the check but bounded by what a repaint costs (the whole graph) plus one optional grant, so an optional repaint in the
 * same frame shows. All other frames are optional work. The optional work of one budget window (frames that share pfu.bud.window_ms) is
 * counted together: more than the grant means one oversized piece, which must then be the only optional LCD window of its budget window */
typedef struct {
    uint32_t opt_worst;        /* the largest transfer of a frame that did not change the page's content */
    uint32_t mand_worst;       /* the largest transfer of a frame that did (the page's own repaint, with whatever shared the frame) */
    uint32_t mand_frames;      /* how many such frames there were (the cause really changed the page) */
    uint32_t win_px_worst;     /* the optional pixels of the busiest budget window */
    uint32_t win_wins_worst;   /* the optional LCD windows of the busiest budget window that moved more than one grant */
    uint32_t clean;            /* every band ended up showing the marks as they are */
} band_run;
enum { INJ_NONE, INJ_OPT_FRAME, INJ_MAND_FRAME, INJ_TWO_PIECES };
static void bands_measure(void (*set)(void), void (*cause)(void), uint8_t prof, int inject, band_run *r)
{
    uint32_t i, b, nb, grant = prof == PF_REDUCED ? PF_REDUCED_PIXELS : PF_FULL_PIXELS;
    uint32_t win = 0, win_px = 0, win_wins = 0, have = 0, pieces = 0, inj_win = 0, prev_win = 0;
    int32_t x, y, w, h;
    memset(r, 0, sizeof *r);
    fresh();
    set();
    fm1_ms = 3000u;
    pf_ui_request(prof);
    fx_frames(40, 0);
    for (i = 0; i < 300u && (gx_trans || ui.msg_t || ui.bpm_t); i++)
        fx_frames(1, 0);                                /* (the page's dissolve and its name message are over) */
    fx_frames(2, 0);
    for (i = 0; i < 40u; i++) {
        uint32_t sig = ui.graph_sig, px0 = lcd_px(), w0 = host_wins, d, dw, wnd = pfu.bud.window_ms;   /* (the budget tick runs after the draw: a frame's bands are paid from the window open at its start) */
        int mand;
        fx_frames(1, i == 0u ? cause : 0);
        mand = ui.graph_sig != sig;
        if (inject == INJ_MAND_FRAME && i == 0u)
            lcd_fill(0, Y_GRAPH + G_OY, 240, 6, C_BG);  /* 1,440 px (more than one grant, far less than a repaint) inside the page's own repaint frame */
        if (inject == INJ_OPT_FRAME && i == 20u) {      /* an optional whole-graph repaint, outside any grant */
            uint32_t keep = ui.graph_sig;
            ui.force = 1;
            draw_graph();
            ui.force = 0;
            ui.graph_sig = keep;
        }
        if (inject == INJ_TWO_PIECES && i >= 20u && pieces < 2u && (pieces == 0u ? wnd != prev_win : wnd == inj_win)) {   /* the first one in the first frame of a window (the next frame, 70 ms on, is still in it) */
            lcd_fill(4, Y_GRAPH + G_OY + 6, 232, 4, C_BG);   /* a band-sized piece (928 px, more than a REDUCED grant); the second one in a later frame of the SAME budget window */
            inj_win = wnd;
            pieces++;
        }
        d = lcd_px() - px0;
        dw = host_wins - w0;
        prev_win = wnd;
        if (mand && !(inject == INJ_OPT_FRAME && i == 20u)) {
            r->mand_frames++;
            if (d > r->mand_worst)
                r->mand_worst = d;
            continue;                                   /* (bounded below by the repaint's own size, not part of the optional windows) */
        }
        if (d > r->opt_worst)
            r->opt_worst = d;
        if (!have || wnd != win) {                      /* a new budget window: close the one before */
            if (have && win_px > r->win_px_worst)
                r->win_px_worst = win_px;
            if (have && win_px > grant && win_wins > r->win_wins_worst)
                r->win_wins_worst = win_wins;
            win = wnd;
            win_px = win_wins = 0;
            have = 1;
        }
        win_px += d;
        win_wins += dw;
    }
    if (have && win_px > r->win_px_worst)
        r->win_px_worst = win_px;
    if (have && win_px > grant && win_wins > r->win_wins_worst)
        r->win_wins_worst = win_wins;
    r->clean = r->mand_frames > 0u;                     /* (the cause really changed the page) */
    nb = pfb_count(cur_page()->graph);
    for (b = 0; b < nb; b++)
        r->clean &= pfb_band(cur_page()->graph, b, &x, &y, &w, &h) == pfb.sig[b] && pfb.off[b] == 0u && !(pfb.dirty >> b & 1u);
}
static void mark_bands_within_the_grant(void)
{
    static void (*const SET[3])(void) = {keep_setup, locks_setup, macros_setup};
    static void (*const CAUSE[3])(void) = {keep_cause, lock_cause, macro_cause};
    static const uint8_t PROF[2] = {PF_FULL, PF_REDUCED};
    uint32_t v, p, ok = 1;
    band_run r, ref;
    for (v = 0; v < 3u; v++)
        for (p = 0; p < 2u; p++) {
            uint32_t grant = PROF[p] == PF_REDUCED ? PF_REDUCED_PIXELS : PF_FULL_PIXELS;
            bands_measure(SET[v], CAUSE[v], PF_OFF, INJ_NONE, &ref);   /* the reference: the same cause with no optional drawing at all (the page's own repaint alone) */
            CK(ref.mand_frames > 0u && ref.opt_worst == 0u);
            bands_measure(SET[v], CAUSE[v], PROF[p], INJ_NONE, &r);
            CK(r.opt_worst <= PF_FULL_PIXELS);          /* optional work: never above the FULL grant a frame (in REDUCED a one-item piece) */
            CK(r.mand_worst <= ref.mand_worst + PF_FULL_PIXELS);   /* the page's own repaint frame: its reference size plus at most one optional grant */
            CK(r.win_px_worst <= PF_FULL_PIXELS);       /* a budget window: one grant, or in REDUCED one oversized piece (up to the FULL grant) ... */
            CK(r.win_wins_worst <= 1u);                 /* ... which is then the only optional LCD window of that budget window */
            CK(r.clean);
            (void)grant;
            bands_measure(SET[v], CAUSE[v], PROF[p], INJ_OPT_FRAME, &r);
            CK(r.opt_worst > PF_FULL_PIXELS);           /* negative probe 1: an oversized optional repaint as the largest transfer is seen */
            bands_measure(SET[v], CAUSE[v], PROF[p], INJ_MAND_FRAME, &r);
            CK(r.mand_worst > ref.mand_worst + PF_FULL_PIXELS);   /* negative probe 2: a 1,440 px piece (more than a grant) in the page's own repaint frame is seen too */
            if (PROF[p] == PF_REDUCED) {
                bands_measure(SET[v], CAUSE[v], PROF[p], INJ_TWO_PIECES, &r);
                CK(r.win_px_worst > PF_FULL_PIXELS || r.win_wins_worst > 1u);   /* negative probe 3: two oversized pieces in one REDUCED window are seen */
            }
        }
    check("marks: KEEP, LOCKS and LIVE bands: optional work within the grant per frame and per budget window (one oversized piece alone in REDUCED), the page's own repaint bounded, probes seen", ok);
}
/* ---- every optional window yields to a waiting input and counts against the time limit: the row, the strip, a band of marks */
static uint32_t optional_px_with_pending(void (*setup)(void), void (*make_dirty)(void), int pending)
{
    uint32_t before, d;
    fresh();
    setup();
    fm1_ms = 3000u;
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    {
        uint32_t w;
        for (w = 0; w < 300u && (ui.msg_t || ui.bpm_t || gx_trans); w++)
            fx_frames(1, 0);                            /* (the page's name message and its dissolve are over) */
    }
    fx_frames(4, make_dirty);                           /* the cause moves; settled drawing */
    make_dirty();
    fm1_ms += 200u;                                     /* (a fresh budget window) */
    if (pending)
        turn(EN_K1, 1);                                 /* an encoder detent is waiting when the frame is drawn */
    before = lcd_px();
    ui_draw();
    d = lcd_px() - before;
    release_all();
    return d;
}
static void row_cause(void)
{
    static uint8_t flip;
    uint32_t k;
    flip ^= 1u;
    for (k = 0; k < NTRK; k++)
        trk[k].peak = flip ? 30000 : 0;
}
static void pixel_page(void) { go_page(GR_PIXEL); }
static void sound_page(void) { go_page(GR_MODEL); }
static void optional_windows_yield(void)
{
    uint32_t ok = 1, free_px, held_px;
    free_px = optional_px_with_pending(pixel_page, row_cause, 0);
    held_px = optional_px_with_pending(pixel_page, row_cause, 1);
    CK(free_px > 0u);                                   /* (the row, or a tile, goes out when nothing waits) */
    CK(held_px == 0u);                                  /* the tracks' row and the art wait for the input */
    free_px = optional_px_with_pending(sound_page, row_cause, 0);
    held_px = optional_px_with_pending(sound_page, row_cause, 1);
    CK(free_px > 0u);                                   /* the SOUND strip draws ... */
    CK(held_px == 0u);                                  /* ... unless an input waits (it stays dirty) */
    check("policy: the track row, the art tiles and the SOUND strip hold while an input waits", ok);

    ok = 1;                                             /* an overrun in the row / strip lowers the quality like a tile's */
    {
        uint32_t p;
        for (p = 0; p < 2u; p++) {
            fresh();
            (p ? sound_page : pixel_page)();
            fm1_ms = 3000u;
            pf_ui_request(PF_FULL);
            fx_frames(40, 0);
            {
                uint32_t w;
                for (w = 0; w < 300u && (ui.msg_t || ui.bpm_t || gx_trans); w++)
                    fx_frames(1, 0);
            }
            CK(pfu.bud.effective == PF_FULL);
            pf_host_step = 0u;
            row_cause();
            fm1_ms += 200u;
            pf_host_step = 4u * 24000u;                 /* every look at the clock costs 4 ms: the window is over 3 ms */
            ui_draw();
            pf_host_step = 0u;
            CK(pfu.bud.effective == PF_REDUCED);        /* one step lower, through the shared controller */
        }
    }
    check("policy: an overrun of the track row or the SOUND strip lowers the quality like a tile's", ok);
}
static void fx_rest(void)
{
    fx_check_n("STEP step pulse", steps_setup, commit_cause, 2, in_step_dots);
    fx_check_n("GENERATE / HUMAN / MUT shape marks", glive_setup, commit_cause_knobs, 2, in_glive_marks);
    fx_check_n("KEEP highlight", keep_setup, keep_cause, 2, in_keep_marks);
    fx_check_n("LOCKS layer pulse", locks_setup, lock_cause, 2, in_lock_marks);
    fx_check_n("LIVE macro cap", macros_setup, macro_cause, 2, in_macro_caps);
}

/* the style browser: the browsed style's palette as a line under the preview; only while the preview is valid, and only
 * a look: the live style's palette is not touched */
static void style_setup(void) { go_page(GR_GRINDPV); gm_v[GU_BROWSE] = 9; }
static int in_style_line(uint32_t x, uint32_t y) { return y == Y_GRAPH + G_OY + 74u && x >= 16u && x < 16u + 5u * 43u; }
static void fx_style(void)
{
    uint32_t ok = 1, inside, outside, i, y = Y_GRAPH + G_OY + 74u;
    uint8_t form, pal;
    gm_config c;
    fx_view(PF_FULL, style_setup, 0, 0, fxa);
    CK(gm_pv.state == PV_READY);
    fx_view(PF_OFF, style_setup, 0, 0, fxb);
    inside = fx_diff(fxa, fxb, in_style_line, &outside);
    CK(inside > 100u && outside == 0u);                 /* a line in the preview's gap, nothing else */
    CK(gm_ui_style_config(gm_pv.idx, &c) == GM_OK);
    pf_style_map(1u, c.algorithm, c.grid.num, c.grid.den, &form, &pal);
    for (i = 0; i < 5u; i++)                            /* its five steps are the browsed style's palette */
        CK(fxa[y * 240u + 16u + i * 43u + 20u] == pf_palette_color(pal, i + 1u, C_BG));
    fx_view(PF_FULL, style_setup, 0, 0, fxa);
    gm_pv.state = PV_FAIL;                              /* no valid preview: no line, and nothing else changes */
    ui.force = 1;
    fx_frames(3, 0);
    memcpy(fxa, fb, sizeof fxa);
    fx_view(PF_OFF, style_setup, 0, 0, fxb);
    gm_pv.state = PV_FAIL;
    ui.force = 1;
    fx_frames(3, 0);
    memcpy(fxb, fb, sizeof fxb);
    inside = fx_diff(fxa, fxb, in_style_line, &outside);
    CK(inside == 0u && outside == 0u);
    check("fx STYLE browser: the browsed style's palette under a valid preview only, the live palette untouched", ok);
}

/* ---- T15, the exact marks (review): which cell, which colour, from which data; REDUCED drawing less; the cases that must
 * draw nothing */
static uint32_t rect_diff(const uint16_t *a, const uint16_t *b, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)
{
    uint32_t x, y, n = 0;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += a[y * 240u + x] != b[y * 240u + x];
    return n;
}
static uint32_t total_diff(const uint16_t *a, const uint16_t *b)
{
    uint32_t outside = 0u, inside;
    inside = fx_diff(a, b, in_home_bar, &outside);              /* (a statement of its own: `outside` is set before it is read) */
    return inside + outside;                                    /* everything but the frame's edge columns */
}
/* FULL then OFF then REDUCED of one scene; the data oracle `expect` is read in between (the state is the FULL run's) */
static void exact_views(void)
{
    uint32_t ok = 1, i, r, k, sig0, want_cells, got_cells, col, nf, nr;
    uint16_t colour5;

    /* STEP: a dot exactly over each step the commit changed, in the style's palette */
    fx_view(PF_FULL, steps_setup, commit_cause, 2, fxa);
    colour5 = pf_fx_color(5);
    {
        uint8_t exp_[NSTEP];
        for (i = 0; i < NSTEP; i++)
            exp_[i] = (uint8_t)pf_step_diff(&gmrt.undo.st[song.sel][i], &trk[song.sel].step[i]);
        fx_view(PF_OFF, steps_setup, commit_cause, 2, fxb);
        fx_view(PF_REDUCED, steps_setup, commit_cause, 2, fxc);
        for (i = 0; i < NSTEP; i++) {
            uint32_t x = 6u + (i % 16u) * 14u + (i % 16u) / 4u * 4u, y = Y_GRAPH + G_OY + 6u + (i / 16u) * 24u - 3u;
            uint32_t d = rect_diff(fxa, fxb, x, y, 2u, 2u), dt = rect_diff(fxa, fxb, x - 1u, y - 2u, 3u, 1u);
            CK((exp_[i] & BE_RHY) ? d == 4u : d == 0u);      /* RHY: a burst (a 2 x 2 dot) where the rhythm changed, never elsewhere */
            CK((exp_[i] & BE_TIME) ? dt == 2u : dt == 0u);   /* TIME: a dotted line (two pixels) where the timing changed */
            if (exp_[i] & BE_RHY) {
                CK(fxa[y * 240u + x] == colour5);
                CK(rect_diff(fxc, fxb, x, y, 2u, 2u) < d);   /* REDUCED: a smaller dot */
            }
        }
    }
    check("fx STEP: a dot over exactly the steps the commit changed, in the style's colour, smaller in REDUCED", ok);

    ok = 1;
    /* GENERATE / HUMAN / MUT: a corner mark on exactly the changed steps of the preview */
    fx_view(PF_FULL, glive_setup, commit_cause_knobs, 2, fxa);
    {
        uint8_t exp_[NTRK][16];
        for (r = 0; r < NTRK; r++)
            for (i = 0; i < 16u; i++)
                exp_[r][i] = (uint8_t)pf_step_diff(&gmrt.undo.st[r][i], &trk[r].step[i]);
        fx_view(PF_OFF, glive_setup, commit_cause_knobs, 2, fxb);
        for (r = 0; r < NTRK; r++)
            for (i = 0; i < 16u; i++) {
                uint32_t x = 16u + i * 13u + i / 4u * 3u + 8u, y = Y_GRAPH + G_OY + 2u + r * 9u;
                uint32_t d = rect_diff(fxa, fxb, x, y, 2u, 2u), dt = rect_diff(fxa, fxb, x - 2u, y + 3u, 3u, 1u);
                CK((exp_[r][i] & BE_RHY) ? d > 0u : d == 0u);
                CK((exp_[r][i] & BE_TIME) ? dt > 0u : dt == 0u);
            }
    }
    check("fx GENERATE / HUMAN / MUT: a mark on exactly the preview steps that changed", ok);
    ok = 1;                                                    /* a knob moves after the commit: the picture is another candidate */
    {
        uint32_t n0, n1;
        fx_view(PF_FULL, glive_setup, commit_cause_knobs, 8, fxa);
        fx_view(PF_OFF, glive_setup, commit_cause_knobs, 8, fxb);
        n0 = total_diff(fxa, fxb);
        fx_view(PF_FULL, glive_setup, commit_then_knob_cause, 8, fxa);
        fx_view(PF_OFF, glive_setup, commit_then_knob_cause, 8, fxb);
        n1 = total_diff(fxa, fxb);
        printf("  marks (px): %u before the knob, %u after\n", n0, n1);
        CK(n0 > 0u && n1 < n0);                                /* the marks went where the picture no longer shows the commit */
    }
    {
        uint32_t n0, n1;
        fx_view(PF_FULL, glive_setup, commit_cause_knobs, 8, fxa);
        fx_view(PF_OFF, glive_setup, commit_cause_knobs, 8, fxb);
        n0 = total_diff(fxa, fxb);
        fx_view(PF_FULL, glive_setup, commit_then_new_candidate_cause, 8, fxa);
        fx_view(PF_OFF, glive_setup, commit_then_new_candidate_cause, 8, fxb);
        n1 = total_diff(fxa, fxb);
        CK(n0 > 0u && n1 == 0u);                        /* the same bits, another candidate: the marks (TIME included) go whole */
    }
    {
        uint32_t n0, n1;
        fx_view(PF_FULL, glive_setup, commit_cause_knobs, 8, fxa);
        CK(pfn.pv_set && pfn.pv_sig == gm_pv.sig && gm_pv.rev == pfn.rev);   /* the candidate the marks belong to: made for the commit */
        fx_view(PF_OFF, glive_setup, commit_cause_knobs, 8, fxb);
        n0 = total_diff(fxa, fxb);
        fx_view(PF_FULL, glive_setup, commit_then_knob_before_first_candidate, 8, fxa);
        CK(!pfn.pv_set);                                /* never bound: that candidate was made from other knobs than the commit */
        fx_view(PF_OFF, glive_setup, commit_then_knob_before_first_candidate, 8, fxb);
        n1 = total_diff(fxa, fxb);
        CK(n0 > 0u && n1 == 0u);
    }
    check("fx GENERATE: a commit's marks do not stay on a preview that is another candidate", ok);

    ok = 1;
    /* KEEP: exactly the two toggled steps of the selected track */
    fx_view(PF_FULL, keep_setup, keep_cause, 2, fxa);
    colour5 = pf_fx_color(5);
    fx_view(PF_OFF, keep_setup, keep_cause, 2, fxb);
    nf = 0;
    for (r = 0; r < NTRK; r++)
        for (i = 0; i < 16u; i++) {
            uint32_t x = 18u + i * 13u + i / 4u * 3u + 3u, y = Y_GRAPH + G_OY + 3u + r * 10u + 2u;
            uint32_t d = rect_diff(fxa, fxb, x, y, 4u, 4u);
            CK((r == song.sel && (i == 2u || i == 5u)) ? d > 0u : d == 0u);
            if (d)
                CK(fxa[y * 240u + x] == colour5);
            nf += d;
        }
    fx_view(PF_REDUCED, keep_setup, keep_cause, 2, fxc);
    CK(rect_diff(fxc, fxb, 0, 0, 240, 240) < nf + 1000000u && total_diff(fxc, fxb) < total_diff(fxa, fxb));
    check("fx KEEP: a mark on exactly the toggled steps, smaller in REDUCED", ok);

    ok = 1;
    /* LOCKS: exactly the two cells whose locks changed */
    fx_view(PF_FULL, locks_setup, lock_cause, 2, fxa);
    colour5 = pf_fx_color(5);
    fx_view(PF_OFF, locks_setup, lock_cause, 2, fxb);
    for (r = 0; r < NTRK; r++)
        for (k = 0; k < 3u; k++) {
            uint32_t x = 36u + k * 64u + 4u, y = Y_GRAPH + G_OY + 11u + r * 10u + 2u;
            uint32_t d = rect_diff(fxa, fxb, x, y, 48u, 4u);
            /* each layer has its own form: RHY a solid bar (2 rows), TIME a dotted line (every other pixel), TMBR a contour (two
             * lines round the bar's place) */
            CK((r == 1u && k == 0u) ? d == 96u : (r == 3u && k == 1u) ? d == 24u : (r == 5u && k == 2u) ? d == 96u : d == 0u);
            if (r == 1u && k == 0u)
                CK(fxa[(y + 1u) * 240u + x + 5u] == colour5);
        }
    fx_view(PF_REDUCED, locks_setup, lock_cause, 2, fxc);
    CK(total_diff(fxc, fxb) < total_diff(fxa, fxb));
    check("fx LOCKS: a bar in exactly the cells whose lock changed, thinner in REDUCED", ok);

    ok = 1;
    /* LIVE: a cap on each bar whose value moved, at the bar's end */
    fx_view(PF_FULL, macros_setup, macro_cause, 2, fxa);
    colour5 = pf_fx_color(5);
    fx_view(PF_OFF, macros_setup, macro_cause, 2, fxb);
    {
        uint32_t x1 = 6u + 60u * 224u / 100u - 3u, x2 = 6u + 30u * 224u / 100u - 3u;
        CK(rect_diff(fxa, fxb, x1, Y_GRAPH + G_OY + 22u, 3u, 8u) == 24u);
        CK(rect_diff(fxa, fxb, x2, Y_GRAPH + G_OY + 58u, 3u, 8u) == 24u);
        CK(fxa[(Y_GRAPH + G_OY + 22u) * 240u + x1] == colour5);
        CK(total_diff(fxa, fxb) == 48u);                    /* and nothing else */
    }
    fx_view(PF_REDUCED, macros_setup, macro_cause, 2, fxc);
    CK(total_diff(fxc, fxb) < total_diff(fxa, fxb));
    check("fx LIVE: a cap at exactly the end of each bar that moved, shorter in REDUCED", ok);

    ok = 1;
    /* HOME: as many cells as the level meter says; REDUCED fewer pixels */
    fx_view(PF_FULL, home_setup, peak_cause, 6, fxa);
    want_cells = ((uint32_t)(ui.lev_m > 35u ? 35u : ui.lev_m) * 8u + 17u) / 35u;
    fx_view(PF_OFF, home_setup, peak_cause, 6, fxb);
    got_cells = 0;
    for (i = 0; i < 8u; i++)
        got_cells += rect_diff(fxa, fxb, 164u + i * 8u, 69u + 2u, 7u, 3u) > 0u;
    CK(want_cells > 0u && got_cells == want_cells);
    col = fxa[(69u + 3u) * 240u + 164u + 3u];
    CK(col == pf_fx_color(1));
    fx_view(PF_REDUCED, home_setup, peak_cause, 6, fxc);
    CK(total_diff(fxc, fxb) < total_diff(fxa, fxb));
    check("fx HOME: as many cells as the meter says, from the style's palette, fewer pixels in REDUCED", ok);

    ok = 1;
    /* PADS: REDUCED a narrower tip; TRACKS: REDUCED one colour (the gradient is gone) */
    fx_view(PF_FULL, pads_setup, peak_cause, 6, fxa);
    fx_view(PF_OFF, pads_setup, peak_cause, 6, fxb);
    fx_view(PF_REDUCED, pads_setup, peak_cause, 6, fxc);
    CK(total_diff(fxc, fxb) < total_diff(fxa, fxb));
    fx_view(PF_FULL, tracks_setup, peak_cause, 6, fxa);
    fx_view(PF_REDUCED, tracks_setup, peak_cause, 6, fxc);
    CK(total_diff(fxc, fxa) > 0u);
    check("fx PADS / TRACKS: REDUCED really draws something simpler", ok);

    ok = 1;
    fresh();                                            /* none of it writes to the music: the baseline is taken before the KEEP
                                                         * change and the first mark are drawn */
    keep_setup();
    fm1_ms = 3000u;
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    sig0 = music_sig();
    fx_frames(2, keep_cause);                           /* the change, and the first paint of its mark */
    CK(music_sig() == sig0);
    fx_frames(20, 0);
    CK(music_sig() == sig0);
    check("fx: drawing the marks changes nothing musical", ok);
}

/* the cases that must draw nothing, and the ones that must clear */
static void rejected_cause(void)
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        be_lock_set(2, BE_RHY, 1);
        be_lock_set(2, BE_TIME, 1);
        (void)be_submit_cfg(2, BE_RHY | BE_TIME, &gmrt.ctl.active_config);   /* every layer locked: GM_NO_CHANGE */
        (void)be_submit_cfg(2, BE_TMBR, &gmrt.ctl.active_config);             /* TMBR alone: GM_UNSUPPORTED */
        settle();
    }
}
static void commit_then_edit_cause(void)
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        (void)submit_style_idx(9);
        settle();
        fm1_irq_off();
        gm_touch();                                     /* a manual edit before the UI looks: the marks are not true */
        fm1_irq_on();
    }
}
static void commit_then_undo_cause(void)
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        (void)submit_style_idx(9);
        settle();
        (void)gm_runtime_undo();
    }
}
static void switching_cause(void)                       /* a mark alive, the page changes and changes back */
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        be_lock_set(1, BE_RHY, 1);
    }
}
static void muted_cause(void)
{
    trk[2].p[P_MUTE] = 1;
    peak_cause();
}
static void nothing_cases(void)
{
    uint32_t ok = 1, x, y;
    fx_view(PF_FULL, glive_setup, rejected_cause, 2, fxa);
    fx_view(PF_OFF, glive_setup, rejected_cause, 2, fxb);
    CK(total_diff(fxa, fxb) == 0u);                     /* a request that did not publish: no mark (rejected, locked, TMBR) */
    fx_view(PF_FULL, steps_setup, commit_then_edit_cause, 2, fxa);
    fx_view(PF_OFF, steps_setup, commit_then_edit_cause, 2, fxb);
    CK(total_diff(fxa, fxb) == 0u);                     /* an edit before the look: no mark */
    fx_view(PF_FULL, glive_setup, commit_then_undo_cause, 2, fxa);
    fx_view(PF_OFF, glive_setup, commit_then_undo_cause, 2, fxb);
    CK(total_diff(fxa, fxb) == 0u);                     /* an undo before the look: no mark */
    fx_view(PF_FULL, tracks_setup, muted_cause, 6, fxa);
    fx_view(PF_OFF, tracks_setup, muted_cause, 6, fxb);
    for (y = MX_ROW_Y(2); y < MX_ROW_Y(2) + MX_RH; y++)  /* a muted track: its row keeps no accent, the others have it */
        for (x = MX_LX; x < 240u; x++)
            CK(fxa[y * 240u + x] == fxb[y * 240u + x]);
    CK(rect_diff(fxa, fxb, MX_LX, MX_ROW_Y(0), 36u, MX_RH) > 0u);
    check("fx: no mark for a request that did not publish, an edit or an undo before the look, or a muted track", ok);

    ok = 1;
    fx_view(PF_FULL, locks_setup, switching_cause, 2, fxa);   /* a mark alive on LOCKS ... */
    go_page(GR_GKEEP);
    fx_frames(3, 0);
    go_page(GR_GLOCK);
    fx_frames(40, 0);                                   /* ... a page away and back, the pulse long over */
    memcpy(fxc, fb, sizeof fxc);
    fx_view(PF_OFF, locks_setup, switching_cause, 2, fxb);
    fx_frames(40, 0);
    CK(total_diff(fxc, fb) == 0u);                      /* nothing stale: the same picture as a run that never had marks */
    check("fx: a page change in the middle of a mark leaves nothing behind", ok);
}

/* a profile change redraws the page once: the style line (and a mark's colour) follow it */
static void profile_follows(void)
{
    uint32_t ok = 1;
    uint16_t c3;
    fresh();
    c3 = pf_fx_color(3);                                /* the live style's colour before any browsing */
    fx_view(PF_FULL, style_setup, 0, 0, fxa);
    CK(gm_pv.state == PV_READY && pf_fx_color(3) == c3);   /* browsing never touches the live palette */
    pf_ui_request(PF_OFF);                              /* the shed: OFF, no other change on the page */
    fx_frames(4, 0);
    memcpy(fxc, fb, sizeof fxc);
    fx_view(PF_OFF, style_setup, 0, 0, fxb);
    CK(total_diff(fxc, fxb) == 0u);                     /* the line is gone */
    pf_ui_request(PF_FULL);
    check("fx STYLE: a drop to OFF removes the line at once, the live palette is the one it was", ok);
}

/* ---- T16: sound, FX, LFO and SONG */
static void sound_setup(void) { go_page(GR_MODEL); }
static void filter_on_setup(void) { go_page(GR_FILTER); trk[song.sel].p[P_FTYPE] = 1; }
static void filter_off_setup(void) { go_page(GR_FILTER); trk[song.sel].p[P_FTYPE] = 0; }
static void lfo_on_setup(void) { go_page(GR_LFO); trk[song.sel].lon = 1; }
static void lfo_off_setup(void) { go_page(GR_LFO); trk[song.sel].lon = 0; }
static int in_strip(uint32_t x, uint32_t y) { return x >= PF_STRIP_X && x < PF_STRIP_X + 64u && y >= PF_STRIP_Y && y < PF_STRIP_Y + 4u; }
static int in_lfo_left(uint32_t x, uint32_t y) { return x < 120u && y >= Y_GRAPH + G_OY && y < Y_GRAPH + H_GRAPH; }
static int in_nowhere(uint32_t x, uint32_t y) { (void)x; (void)y; return 0; }
static void peak_strip_cause(void) { trk[song.sel].peak = 24000; }

static void fx_sound_fx_lfo(void)
{
    uint32_t ok = 1, i, lit, outside, d;
    /* SOUND: the strip above the graph, as many cells as the selected track's latched peak says */
    fx_view(PF_FULL, sound_setup, peak_strip_cause, 6, fxa);
    lit = ((uint32_t)pfs.level * 8u + 50u) / 100u;       /* (the strip's smoothed level at the capture) */
    fx_view(PF_OFF, sound_setup, peak_strip_cause, 6, fxb);
    CK(lit > 0u && fx_diff(fxa, fxb, in_strip, &outside) > 0u && outside == 0u);
    for (i = 0; i < 8u; i++) {
        d = rect_diff(fxa, fxb, PF_STRIP_X + i * 8u, PF_STRIP_Y, 7u, 4u);
        CK(i < lit ? d > 0u : d == 0u);
    }
    fx_view(PF_REDUCED, sound_setup, peak_strip_cause, 6, fxc);
    CK(total_diff(fxc, fxb) < total_diff(fxa, fxb));      /* REDUCED: fewer cells */
    fx_view(PF_FULL, sound_setup, 0, 0, fxa);
    fx_view(PF_OFF, sound_setup, 0, 0, fxb);
    CK(total_diff(fxa, fxb) == 0u);                       /* no sound, no strip */
    check("fx SOUND: a strip of exactly as many cells as the peak says, fewer in REDUCED, none without sound or in OFF", ok);

    ok = 1;
    /* FX: a flow while the effect is on for the track; nothing when it is not (the filter TYPE is 0) */
    fx_view(PF_FULL, filter_on_setup, peak_strip_cause, 6, fxa);
    fx_view(PF_OFF, filter_on_setup, peak_strip_cause, 6, fxb);
    CK(fx_diff(fxa, fxb, in_strip, &outside) > 0u && outside == 0u);
    fx_view(PF_FULL, filter_off_setup, peak_strip_cause, 6, fxa);
    fx_view(PF_OFF, filter_off_setup, peak_strip_cause, 6, fxb);
    CK(total_diff(fxa, fxb) == 0u);                       /* the effect is off: neutral */
    check("fx FX: a flow strip only while the effect is on for the track", ok);

    ok = 1;
    /* LFO: the running LFO's marker in the palette; an LFO that is off keeps the plain mark */
    fx_view(PF_FULL, lfo_on_setup, 0, 0, fxa);
    fx_view(PF_OFF, lfo_on_setup, 0, 0, fxb);
    CK(fx_diff(fxa, fxb, in_lfo_left, &outside) > 0u && outside == 0u);   /* LFO 1 only: LFO 2 is not running */
    CK(total_diff(fxa, fxb) <= 25u);                       /* a 5 x 5 marker, nothing else */
    fx_view(PF_FULL, lfo_off_setup, 0, 0, fxa);
    fx_view(PF_OFF, lfo_off_setup, 0, 0, fxb);
    CK(total_diff(fxa, fxb) == 0u);
    check("fx LFO: the running LFO's marker in the style's colour, the one that is off stays plain", ok);

}

/* SONG: the playing row's edge. The row is faked (chain.running), so the graph is drawn directly, no UI frames run */
static uint16_t song_picture(uint8_t profile, int running)
{
    static uint16_t dummy;
    fresh();
    pf_ui_request(profile);
    pf_ui_tick(2000u, 0);
    go_page(GR_SONG);
    ui.song_row = 0;
    chain.cfg.count = 2;
    chain.cfg.row[0].slot = 0;
    chain.cfg.row[0].repeat = 1;
    chain.cfg.row[1].slot = 1;
    chain.cfg.row[1].repeat = 2;
    chain.running = (uint8_t)running;
    chain.row = 1;
    chain.left = 2;
    ui.force = 1;
    graph_song();
    chain.running = 0;
    return dummy;
}
static void fx_song(void)
{
    uint32_t ok = 1, outside, d;
    (void)song_picture(PF_FULL, 1);
    memcpy(fxa, fb, sizeof fxa);
    (void)song_picture(PF_OFF, 1);
    memcpy(fxb, fb, sizeof fxb);
    (void)song_picture(PF_FULL, 0);
    memcpy(fxc, fb, sizeof fxc);
    {
        uint32_t y1 = Y_GRAPH + 6u + 28u - 3u;            /* the playing row 2 (index 1): its edge, 2 px wide, 16 high */
        d = rect_diff(fxa, fxb, 1u, y1, 2u, 16u);
        CK(d == 32u);
        CK(fxa[(y1 + 4u) * 240u + 1u] == pf_palette_color(PF_NEUTRAL, 4u, C_BG));
        CK(rect_diff(fxa, fxb, 1u, Y_GRAPH + 6u - 3u, 2u, 16u) == 0u);    /* the row that is not playing: no mark */
        CK(fx_diff(fxa, fxb, in_nowhere, &outside) == 0u && outside == 32u);   /* and nothing else changed */
        CK(rect_diff(fxc, fxb, 1u, y1, 2u, 16u) == 0u);   /* STOP (not running): no mark in FULL either */
    }
    check("fx SONG: the playing row's edge in the palette, the other rows and a stopped song without it, nothing else changes", ok);
}

/* ---- T17: coverage gaps found while writing the matrix: the other SOUND page, the other FX pages, and the LOCKS pulse for a
 * layer commit (not a lock toggle) */
static void layer_setup(void) { go_page(GR_LAYER); }
static void insert_on_setup(void) { go_page(GR_INSERT); trk[song.sel].p[P_ITYPE] = IT_SOFT; trk[song.sel].p[P_IMIX] = 64; }
static void insert_off_setup(void) { go_page(GR_INSERT); trk[song.sel].p[P_ITYPE] = IT_SOFT; trk[song.sel].p[P_IMIX] = 0; }   /* (MIX 0) */
static void insert_type_off_setup(void) { go_page(GR_INSERT); trk[song.sel].p[P_ITYPE] = IT_OFF; trk[song.sel].p[P_IMIX] = 127; }   /* (the default MIX, no TYPE) */
static void reson_on_setup(void) { go_page(GR_RESON); trk[song.sel].p[P_RMODEL] = 1; }
static void reson_off_setup(void) { go_page(GR_RESON); trk[song.sel].p[P_RMODEL] = 0; }
static void slicer_on_setup(void) { go_page(GR_SLCR); trk[song.sel].p[P_SLCR] = 1; }
static void slicer_off_setup(void) { go_page(GR_SLCR); trk[song.sel].p[P_SLCR] = 0; }
static void fxsend_on_setup(void) { go_page(GR_FX); trk[song.sel].p[P_CHOR] = 0; trk[song.sel].p[P_REV] = 0; trk[song.sel].p[P_DLY] = 40; }
static void fxsend_off_setup(void) { go_page(GR_FX); trk[song.sel].p[P_CHOR] = 0; trk[song.sel].p[P_REV] = 0; trk[song.sel].p[P_DLY] = 0; }
static void layer_commit_cause(void)
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        (void)submit_style_idx(9);
        settle();
        (void)be_submit_cfg(2, BE_RHY, &gmrt.ctl.active_config);
        settle();
    }
}
static void layer_locks_setup(void) { go_page(GR_GLOCK); fx_once_flag = 0; }
static void fx_matrix_gaps(void)
{
    static const struct { const char *name; void (*on)(void); void (*off)(void); } FXP[] = {
        {"INSERT", insert_on_setup, insert_off_setup}, {"RESON", reson_on_setup, reson_off_setup},
        {"SLICER", slicer_on_setup, slicer_off_setup}, {"FX sends", fxsend_on_setup, fxsend_off_setup}};
    uint32_t ok = 1, i, outside;
    char msg[96];
    fx_view(PF_FULL, layer_setup, peak_strip_cause, 6, fxa);          /* the SOUND layer page has the strip too */
    fx_view(PF_OFF, layer_setup, peak_strip_cause, 6, fxb);
    CK(fx_diff(fxa, fxb, in_strip, &outside) > 0u && outside == 0u);
    check("fx SOUND (layer page): the same peak strip as the model page", ok);
    for (i = 0; i < 4u; i++) {                                         /* every FX page: a strip only while its effect is on */
        ok = 1;
        fx_view(PF_FULL, FXP[i].on, peak_strip_cause, 6, fxa);
        fx_view(PF_OFF, FXP[i].on, peak_strip_cause, 6, fxb);
        CK(fx_diff(fxa, fxb, in_strip, &outside) > 0u && outside == 0u);
        fx_view(PF_FULL, FXP[i].off, peak_strip_cause, 6, fxa);
        fx_view(PF_OFF, FXP[i].off, peak_strip_cause, 6, fxb);
        CK(total_diff(fxa, fxb) == 0u);
        snprintf(msg, sizeof msg, "fx FX (%s page): a flow strip only while the effect is on", FXP[i].name);
        check(msg, ok);
    }
    ok = 1;                                                            /* INSERT with TYPE OFF and the default MIX 127: no flow */
    fx_view(PF_FULL, insert_type_off_setup, peak_strip_cause, 6, fxa);
    fx_view(PF_OFF, insert_type_off_setup, peak_strip_cause, 6, fxb);
    CK(total_diff(fxa, fxb) == 0u);
    check("fx FX (INSERT page, TYPE OFF, MIX 127): no strip, the insert is disabled", ok);
    ok = 1;                                                            /* LOCKS: a layer commit marks its cell, no lock was toggled */
    fx_view(PF_FULL, layer_locks_setup, layer_commit_cause, 2, fxa);
    fx_view(PF_OFF, layer_locks_setup, layer_commit_cause, 2, fxb);
    for (i = 0; i < NTRK; i++) {
        uint32_t l;
        for (l = 0; l < 3u; l++) {
            uint32_t d = rect_diff(fxa, fxb, 36u + l * 64u + 4u, Y_GRAPH + G_OY + 11u + i * 10u + 2u, 48u, 4u);
            CK((i == 2u && l == 0u) ? d == 96u : d == 0u);             /* exactly the layer that really changed, on its track */
        }
    }
    check("fx LOCKS: an accepted layer commit marks exactly its track's layer cell", ok);
}

/* ---- P2: the global effect pages, DEST and CUT */
static void dly_on_setup(void) { go_page(GR_DLY); song.g[G_DMIX] = 90; trk[0].p[P_DLY] = 40; }
static void dly_off_setup(void) { go_page(GR_DLY); song.g[G_DMIX] = 90; trk[0].p[P_DLY] = 0; }
static void rev_on_setup(void) { go_page(GR_REV); trk[0].p[P_REV] = 40; }
static void rev_off_setup(void) { go_page(GR_REV); trk[0].p[P_REV] = 0; }
static void cho_on_setup(void) { go_page(GR_CHO); song.g[G_CDEPTH] = 60; trk[0].p[P_CHOR] = 40; }
static void cho_off_setup(void) { go_page(GR_CHO); song.g[G_CDEPTH] = 0; trk[0].p[P_CHOR] = 40; }   /* a send into a closed bus */
static void dest_setup(void)
{
    trk[song.sel].p[LS_ID[0][LS_DEST]] = 1;                    /* slot 1 feeds a target from LFO 1 ... */
    trk[song.sel].p[LS_ID[0][LS_DEPTH]] = 40;
    trk[song.sel].p[LS_ID[0][LS_SRC]] = 0;
    trk[song.sel].lfo[0].out = 20000;                          /* ... which is at a value; slot 2 has no target */
    go_page(GR_LDEST);
}
static void lfo_out_cause(void) { trk[song.sel].lfo[0].out = 20000; }   /* (the LFO engine would set it each block; the host has none running) */
static void dest_idle_setup(void)
{
    trk[song.sel].lfo[0].out = 20000;                          /* an LFO with a value but no slot routed to it */
    go_page(GR_LDEST);
}
static int in_dest_meters(uint32_t x, uint32_t y)
{
    uint32_t s, ly = y - (Y_GRAPH + G_OY);
    if (y < Y_GRAPH + G_OY)
        return 0;
    for (s = 0; s < LS_N; s++)
        if (ly >= 6u + s * 24u + 2u && ly < 6u + s * 24u + 9u && x >= 194u && x < 236u)
            return 1;
    return 0;
}
static void cut_setup_running(void) { go_page(GR_GMACRO); fx_once_flag = 0; tap(B_PLAY); }
static void cut_setup_idle(void) { go_page(GR_GMACRO); fx_once_flag = 0; }
static void cut_setup_retired(void) { go_page(GR_GMACRO); fx_once_flag = 0; }
static void cut_cause(void);
static void cut_cause_queued_play(void)                  /* PLAY asked for, not yet taken by the audio block, then CUT */
{
    if (!fx_once_flag)
        transport_req = 1;
    cut_cause();
}
static void cut_cause_retired(void)                      /* a done commit that has not been reconciled yet */
{
    if (!fx_once_flag)
        gmrt.ctl.stage_state = GM_STAGE_RETIRED;
    cut_cause();
}
static void cut_cause(void)
{
    if (!fx_once_flag) {
        fx_once_flag = 1;
        gm_v[GU_CUT] = 1;                                      /* the CUT knob, through the page's own handler */
        gm_ui_changed(GU_CUT);
    }
}
static int in_cut_underline(uint32_t x, uint32_t y)
{
    uint32_t x0 = 4u + (uint32_t)md_text_w(&MD_F3, 1, "SINK DARKENS  SWELL OPENS DLY+REV  ");
    return y == Y_GRAPH + G_OY + 84u + 7u && x >= x0 && x < x0 + (uint32_t)md_text_w(&MD_F3, 1, "CUT STOPS");
}
static void fx_p2(void)
{
    static const struct { const char *name; void (*on)(void); void (*off)(void); } BUS[] = {
        {"DELAY", dly_on_setup, dly_off_setup}, {"REVERB", rev_on_setup, rev_off_setup}, {"CHORUS", cho_on_setup, cho_off_setup}};
    uint32_t ok, i, outside, inside;
    char msg[96];
    for (i = 0; i < 3u; i++) {                                 /* a flow strip while a track sends into an open bus */
        ok = 1;
        fx_view(PF_FULL, BUS[i].on, peak_cause, 6, fxa);
        fx_view(PF_OFF, BUS[i].on, peak_cause, 6, fxb);
        CK(fx_diff(fxa, fxb, in_strip, &outside) > 0u && outside == 0u);
        fx_view(PF_FULL, BUS[i].off, peak_cause, 6, fxa);
        fx_view(PF_OFF, BUS[i].off, peak_cause, 6, fxb);
        CK(total_diff(fxa, fxb) == 0u);                        /* no send, or a closed bus: neutral */
        snprintf(msg, sizeof msg, "fx %s page: a flow strip only while a track sends into an open bus", BUS[i].name);
        check(msg, ok);
    }
    ok = 1;                                                    /* DEST: a modulating slot's meter in the palette */
    fx_view(PF_FULL, dest_setup, lfo_out_cause, 6, fxa);
    fx_view(PF_OFF, dest_setup, lfo_out_cause, 6, fxb);
    inside = fx_diff(fxa, fxb, in_dest_meters, &outside);
    CK(inside > 0u && outside == 0u);
    CK(rect_diff(fxa, fxb, 194u, Y_GRAPH + G_OY + 6u + 24u, 42u, 18u) == 0u);   /* slot 2 has no target: its row is as it was */
    fx_view(PF_FULL, dest_idle_setup, lfo_out_cause, 6, fxa);
    fx_view(PF_OFF, dest_idle_setup, lfo_out_cause, 6, fxb);
    CK(total_diff(fxa, fxb) == 0u);                            /* an LFO with a value but no routed slot: nothing */
    check("fx DEST: a modulating slot's meter in the palette, an unrouted LFO stays plain", ok);
    ok = 1;                                                    /* CUT: only a CUT that stopped something */
    fx_view(PF_FULL, cut_setup_running, cut_cause, 2, fxa);
    CK(song.playing == 0u);                                    /* it did stop the transport */
    fx_view(PF_OFF, cut_setup_running, cut_cause, 2, fxb);
    inside = fx_diff(fxa, fxb, in_cut_underline, &outside);
    CK(inside > 0u && outside == 0u);
    fx_view(PF_FULL, cut_setup_idle, cut_cause, 2, fxa);       /* nothing playing, nothing pending, no voice: no mark */
    fx_view(PF_OFF, cut_setup_idle, cut_cause, 2, fxb);
    CK(total_diff(fxa, fxb) == 0u);
    fx_view(PF_FULL, cut_setup_retired, cut_cause_queued_play, 2, fxa);   /* a queued PLAY that CUT cancels is something stopped */
    fx_view(PF_OFF, cut_setup_retired, cut_cause_queued_play, 2, fxb);
    CK(fx_diff(fxa, fxb, in_cut_underline, &outside) > 0u && outside == 0u);
    fx_view(PF_FULL, cut_setup_retired, cut_cause_retired, 2, fxa);    /* a RETIRED stage is finished work: nothing to stop, no mark */
    fx_view(PF_OFF, cut_setup_retired, cut_cause_retired, 2, fxb);
    CK(total_diff(fxa, fxb) == 0u);
    check("fx LIVE CUT: \"CUT STOPS\" underlined only after a CUT that really stopped something", ok);
}

/* ---- AC02: the visual seed, the profile and the page have no influence on the music: the same inputs give the same audio,
 * the same random state and the same pattern whatever PIXEL FORGE shows */
static void page_pixel(void) { go_page(GR_PIXEL); }
static void page_home(void) { home_setup(); }
static void page_sound(void) { go_page(GR_MODEL); }
static uint32_t music_run(uint8_t profile, uint32_t seed, void (*page)(void))
{
    static int32_t l[4096], r[4096], fl[CTL], fr[CTL];
    uint32_t i, j, h = 2166136261u, k;
    fresh();
    pf_ui_reset(seed);                                  /* another session: another visual seed */
    pf_ui_request(profile);
    (void)commit_style(9);
    page();
    fm1_ms = 4000u;
    for (i = 0; i < 70u; i++) {
        fm1_ms += 70u;
        if (i % 7u == 0u)
            drum_hit(&trk[i % NTRK], 70u + i % 50u);
        ui_input();                                     /* a UI frame, its audio block kept (ui_frame renders to null outputs) */
        ui_leds();
        ui_draw();
        render_mix(fl, fr, CTL);
        for (j = 0; j < CTL; j++)
            h = (h ^ (uint32_t)fl[j]) * 16777619u, h = (h ^ (uint32_t)fr[j]) * 16777619u;
    }
    render_mix(l, r, 4096);
    for (i = 0; i < 4096u; i++)
        h = (h ^ (uint32_t)l[i]) * 16777619u, h = (h ^ (uint32_t)r[i]) * 16777619u;
    h = (h ^ dvage) * 16777619u;
    for (k = 0; k < NTRK; k++)
        h = (h ^ (uint32_t)trk[k].rng ^ (uint32_t)trk[k].lrng) * 16777619u;
    return (h ^ music_sig()) * 16777619u;
}
static void audio_identity(void)
{
    uint32_t ok = 1, a, b, c, d;
    a = music_run(PF_FULL, 11u, page_pixel);
    b = music_run(PF_OFF, 22u, page_home);
    c = music_run(PF_REDUCED, 33u, page_sound);
    d = music_run(PF_FULL, 11u, page_pixel);             /* and a run is repeatable */
    CK(a == b && b == c && a == d);
    check("AC02: audio, random state and pattern are the same for any profile, seed and page", ok);
}

/* ---- the PIXEL FORGE page's own text and the tracks' row (design 6.1) */
static void pixel_setup(void) { go_page(GR_PIXEL); }
static uint32_t band_hash(uint32_t x0, uint32_t w)
{
    uint32_t x, y, h = 2166136261u;
    for (y = H_HEAD + 17u; y < PF_FIELD_Y; y++)
        for (x = x0; x < x0 + w; x++)
            h = (h ^ fb[y * 240u + x]) * 16777619u;
    return h;
}
static uint32_t band_lit(uint32_t x0, uint32_t w)
{
    uint32_t x, y, n = 0;
    for (y = H_HEAD + 17u; y < PF_FIELD_Y; y++)
        for (x = x0; x < x0 + w; x++)
            n += fb[y * 240u + x] == PF_INK;
    return n;
}
static void page_text(void)
{
    uint32_t ok = 1, hm, hb, hx, hm2;
    char st[24];
    fresh();
    pixel_setup();
    fx_frames(60, 0);
    CK(!strcmp(pf_page_origin(), "MANUAL"));              /* no style made the pattern */
    hm = band_hash(4, 60);
    CK(band_lit(4, 60) > 10u);
    CK(commit_style(9));                                  /* BRUT */
    fx_frames(80, 0);
    CK(!strcmp(pf_page_origin(), "BRUT"));
    hb = band_hash(4, 60);
    CK(commit_style(22));                                 /* MATH: TECH's algorithm on the 7/4 grid */
    fx_frames(80, 0);
    CK(!strcmp(pf_page_origin(), "MATH"));
    hx = band_hash(4, 60);
    CK(hm != hb && hb != hx && hm != hx);                 /* three origins, three pictures */
    fresh();
    pixel_setup();
    fx_frames(60, 0);
    hm2 = band_hash(4, 60);
    CK(hm2 == hm);                                        /* and the same origin the same picture */
    pf_page_status(st, sizeof st);
    CK(!strcmp(st, "STOP FULL"));
    pf_ui_request(PF_REDUCED);
    pf_page_status(st, sizeof st);
    CK(!strcmp(st, "STOP REDUCED"));
    pf_ui_request(PF_FULL);
    song.cpu_q8 = 200u;                                   /* 78 %: the motion is held below the chosen profile */
    fx_frames(4, 0);
    pf_page_status(st, sizeof st);
    CK(!strcmp(st, "STOP FULL>REDUCED"));
    hm = band_hash(100, 136);
    song.cpu_q8 = 0u;
    tap(B_PLAY);                                          /* the real transport */
    fx_frames(4, 0);
    pf_page_status(st, sizeof st);
    CK(!strncmp(st, "PLAY ", 5));
    CK(band_hash(100, 136) != hm);                        /* the status line is drawn from it */
    check("page: the origin label (MANUAL / BRUT / MATH) and the status line (PLAY / STOP, the profile) from the real state", ok);
}

/* a palette change after a finished sweep, and one that interrupts a running sweep: cells whose level did not change still
 * change their colour, so the cache of the last-sent levels must not skip them */
static void palette_change_repaints(void)
{
    uint32_t ok = 1, i;
    fresh();
    pixel_setup();
    art_settle(70u);
    CK(commit_style(0));                                   /* INFERNO */
    CK(art_until_done(70u, 400u, 0) && pfr.sweep.palette == PF_INFERNO && roi_diff(&pfr.sweep) == 0u);
    CK(commit_style(9));                                   /* BLOOD, after a finished sweep */
    for (i = 0; i < 400u && !(pfr.sweep.palette == PF_BLOOD && !pfr.sweeping); i++)
        tick_frames(1, 70u);
    CK(pfr.sweep.palette == PF_BLOOD && !pfr.sweeping);
    CK(roi_diff(&pfr.sweep) == 0u);
    CK(commit_style(0));                                   /* and back, interrupted after two frames of the sweep */
    for (i = 0; i < 400u && pfr.sweep.palette != PF_INFERNO; i++)
        tick_frames(1, 70u);
    CK(pfr.sweeping && pfr.tile > 0u);
    CK(commit_style(9));
    for (i = 0; i < 400u && !(pfr.sweep.palette == PF_BLOOD && !pfr.sweeping); i++)
        tick_frames(1, 70u);
    CK(pfr.sweep.palette == PF_BLOOD && !pfr.sweeping);
    CK(roi_diff(&pfr.sweep) == 0u);
    check("page: a palette change repaints every tile, after a finished sweep and in the middle of one", ok);
}

static void dark_field_and_style_switch(void)
{
    uint32_t ok = 1, i, x, y;
    fresh();
    pixel_setup();
    art_settle(70u);
    for (i = 0; i < NTHEMES; i++) {
        theme_set(THEME_TAG | i);
        ui.force = 1;
        tick_frames(1, 70u);
        CK(art_until_done(70u, 70u, 0));
        CK(roi_lit() > 0u && roi_diff(&pfr.sweep) == 0u);
        CK(fb[50u * 240u + 12u] == PF_BG);
        CK(band_lit(12, 60) > 10u);
    }
    CK(commit_style(9));
    {
        uint32_t before, worst = 0, d, flipped = 0;
        for (i = 0; i < 400u && !(flipped && !pfr.sweeping); i++) {   /* from the commit to the end of the new palette's sweep */
            before = lcd_px();
            tick_frames(1, 70u);
            d = lcd_px() - before;
            if (pfr.sweep.palette == PF_BLOOD)
                flipped = 1;
            if (flipped && d > worst)                   /* (the commit's message is over by the time the sweep has its palette) */
                worst = d;
        }
        CK(flipped);
        CK(worst <= PF_FULL_PIXELS + PF_ROLES_W * 4u + 240u * H_HEAD);   /* no clear of the 160 x 128 field outside the grant */
    }
    CK(art_until_done(70u, 70u, 0) && roi_diff(&pfr.sweep) == 0u);
    for (y = 0; y < PF_ROI_H; y += PF_CELL_H)           /* finished: not a pixel of the old palette is left */
        for (x = 0; x < PF_ROI_W; x += PF_CELL_W) {
            uint16_t color = fb[(PF_ROI_Y + y) * 240u + PF_ROI_X + x];
            uint32_t level;
            for (level = 1u; level < PF_PALETTE_LEVELS && color != pf_palette_color(PF_BLOOD, level, PF_BG); level++)
                ;
            CK(color == PF_BG || level < PF_PALETTE_LEVELS);
        }
    check("page: six system themes preserve the dark field; a new style clears all obsolete palette pixels", ok);
}

/* a drop to OFF while the cause stays and nothing else moves: the view must come out as one that was OFF all along */
static void drop_to_off_repaints(void)
{
    static const struct { const char *name; void (*setup)(void); void (*cause)(void); } V[] = {
        {"TRACKS", tracks_setup, peak_cause}, {"PADS", pads_setup, peak_cause}, {"LFO", lfo_on_setup, lfo_out_cause},
    };
    uint32_t i, ok;
    char msg[96];
    for (i = 0; i < 3u; i++) {
        ok = 1;
        fresh();
        V[i].setup();
        fm1_ms = 3000u;
        pf_ui_request(PF_FULL);
        fx_frames(40, 0);
        fx_frames(30, V[i].cause);                       /* the accent is up and steady */
        pf_ui_request(PF_OFF);
        fx_frames(12, V[i].cause);
        memcpy(fxa, fb, sizeof fxa);
        fx_view(PF_OFF, V[i].setup, V[i].cause, 42, fxb);
        CK(total_diff(fxa, fxb) == 0u);
        snprintf(msg, sizeof msg, "fx %s: a drop to OFF repaints a mark that did not move", V[i].name);
        check(msg, ok);
    }
}

static void grids_phase(void)                            /* a GRIDS-driven track: the phase follows its position, not the native counter */
{
    uint32_t ok = 1;
    pf_snapshot a;
    pf_motion m;
    pf_scene x;
    fresh();
    trk[0].p[P_SRC] = 1;                                /* track 1 plays Grids channel 1 */
    song.g[G_GMODE] = 1;
    grids.elast[0] = 2u;                                /* the Grids engine is at position 2 ... */
    trk[0].seq_cnt = 0u;                                /* ... while the native counter has not moved */
    song.playing = 1;
    pf_ui_snapshot(&a, 1000u);
    CK(a.length[0] == view_len(&trk[0]) && a.step[0] == view_idx(&trk[0]));
    CK(a.step[0] == 2u % grids_elen(0) && a.step_count[0] == 0u);
    pf_motion_reset(&m);
    pf_scene_sample(&m, &a, 1u, PF_FULL, &x);
    CK(x.phase == (uint8_t)((a.step[0] % a.length[0]) * 16u / a.length[0]));   /* the source's phase */
    song.playing = 0;
    check("snapshot: a GRIDS track's phase follows the Grids position (the native counter is only an event count)", ok);
}
static void song_origin(void)                            /* a SONG plays its slots' steps: the local style is not their origin */
{
    uint32_t ok = 1, local;
    uint16_t local_col;
    pf_snapshot a, b, c;
    char name[16];
    fresh();
    CK(commit_style(9));                                /* the local pattern is made by a style */
    pf_ui_snapshot(&a, 1000u);
    CK(a.origin_known && strcmp(pf_page_origin(), "MANUAL") != 0);
    local = a.algorithm;
    str_cpy(name, pf_page_origin(), sizeof name);
    local_col = pf_fx_color(5);                         /* the accent colour of the local style */
    chain.running = 1;                                  /* a song plays another slot (no frames while it is faked) */
    pf_ui_snapshot(&b, 1000u);
    CK(!b.origin_known && b.algorithm == 0u && b.origin_seed == 0u);   /* the neutral, unknown representation */
    CK(!strcmp(pf_page_origin(), "MANUAL"));
    CK(pf_fx_color(5) == pf_palette_color(PF_NEUTRAL, 5u, C_BG) && pf_fx_color(5) != local_col);   /* the accents turn neutral too */
    chain.running = 0;
    CK(pf_fx_color(5) == local_col);                                  /* back to the local pattern: its origin is said again */
    pf_ui_snapshot(&c, 1000u);
    CK(c.origin_known && c.algorithm == local && !strcmp(pf_page_origin(), name));
    check("page: during SONG playback the origin is the neutral one, the local style again after it", ok);
}
/* an overload the load control has not ticked yet must not be answered with decoration; a drop to OFF takes the track row with it at once */
static void overload_and_off(void)
{
    uint32_t ok = 1, k, x, y = PF_ROLES_Y + 1u;
    fresh();
    pf_ui_request(PF_FULL);
    pf_ui_tick(3000u, 0);
    CK(pf_mark_take(100u));                             /* a fresh window, no overload: the band is paid */
    pf_ui_tick(3200u, 0);
    song.sheds++;                                       /* a shed since the last tick (the audio ISR counted it) */
    CK(!pf_mark_take(100u));
    pf_ui_tick(3400u, 0);                               /* (the tick sees it: OFF) */
    pf_ui_request(PF_FULL);
    pf_ui_reset(5000u);
    pf_ui_tick(5000u, 0);
    pf_ui_tick(5200u, 0);
    song.cpu_q8 = 230u;                                 /* above 85 % and not ticked yet */
    CK(!pf_mark_take(100u));
    song.cpu_q8 = 0u;
    check("marks: no band is paid against an overload the load control has not seen yet", ok);

    ok = 1;
    fresh();
    CK(open_pixel());
    fm1_ms = 3000u;
    fx_frames(40, 0);
    {
        uint32_t w;
        for (w = 0; w < 300u && (ui.msg_t || ui.bpm_t || gx_trans); w++)
            fx_frames(1, 0);
    }
    fx_frames(6, peak_cause);                           /* the row is lit */
    for (k = 0; k < NTRK; k++) {
        x = PF_ROLES_X + k * PF_ROLE_W + 1u;
        CK(fb[y * 240u + x] != PF_BG);
    }
    song.sheds++;                                       /* an overload: the quality goes to OFF in this frame's tick */
    fx_frames(1, peak_cause);
    CK(pfu.bud.effective == PF_OFF);
    for (k = 0; k < NTRK; k++) {
        x = PF_ROLES_X + k * PF_ROLE_W + 1u;
        CK(fb[y * 240u + x] == PF_BG);                  /* the row is gone in the same frame */
    }
    check("page: a drop to OFF by the load control clears the tracks' row in the same frame", ok);
}
static void tracks_row(void)
{
    uint32_t ok = 1, k, lv, x, y = PF_ROLES_Y + 1u;
    fx_view(PF_FULL, pixel_setup, peak_cause, 6, fxa);
    for (k = 0; k < NTRK; k++) {
        x = PF_ROLES_X + k * PF_ROLE_W + 1u;
        lv = pfq.lv[k] ? (pfq.lv[k] + 19u) / 20u : 0u;
        CK(lv ? fxa[y * 240u + x] == pf_palette_color(PF_VOID, lv, PF_BG) : fxa[y * 240u + x] == PF_BG);
    }
    CK(pfq.lv[0] > 0u);                                    /* (the cause gave every track a peak) */
    fx_view(PF_REDUCED, pixel_setup, peak_cause, 6, fxa);
    for (k = 0; k < NTRK; k++)
        CK(!pfq.lv[k] || fxa[y * 240u + PF_ROLES_X + k * PF_ROLE_W + 1u] == pf_palette_color(PF_VOID, 3u, PF_BG));
    fx_view(PF_OFF, pixel_setup, peak_cause, 6, fxa);
    for (k = 0; k < NTRK; k++)
        CK(fxa[y * 240u + PF_ROLES_X + k * PF_ROLE_W + 1u] == PF_BG);
    fx_view(PF_FULL, pixel_setup, 0, 0, fxa);
    for (k = 0; k < NTRK; k++)
        CK(fxa[y * 240u + PF_ROLES_X + k * PF_ROLE_W + 1u] == PF_BG);
    check("page: the tracks' row lights a cell per sounding track in the palette, one colour in REDUCED, none in OFF", ok);
}

#endif

#if GRIND_NATIVE
/* smoothed levels end with the area that showed them: a popup / message over PIXEL FORGE and a visit to PIXEL FORGE from a strip page both
 * leave no old level to come back after a silence (the real draw path, no new peak at all) */
static void peak_levels_do_not_come_back(void)
{
    uint32_t ok = 1, i, k, lit = 0;
    fresh();
    CK(open_pixel());
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    for (i = 0; i < 4u; i++)
        fx_frames(1, peak_cause);
    for (k = 0; k < PF_ROLES; k++)
        lit += pfq.lv[k];
    CK(lit > 0u);                                         /* the row shows the hits */
    ui.msg_t = 200;                                       /* a message over the page ... */
    fx_frames(40, 0);                                     /* ... for 2.8 s of silence (no new peak) */
    ui.msg_t = 0;
    fx_frames(1, 0);                                      /* the first frame after it */
    for (k = 0, lit = 0; k < PF_ROLES; k++)
        lit += pfq.lv[k];
    CK(lit == 0u);                                        /* nothing of the old hits is shown again */
    for (i = 0; i < 2u; i++)
        fx_frames(1, peak_cause);
    for (k = 0, lit = 0; k < PF_ROLES; k++)
        lit += pfq.lv[k];
    CK(lit > 0u);                                         /* new peaks are shown as ever */
    check("page: the tracks' levels do not come back after a message over the page", ok);

    ok = 1;
    fresh();
    sound_setup();
    song.sel = 0;
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    for (i = 0; i < 4u; i++)
        fx_frames(1, peak_strip_cause);
    CK(pfs.level >= 50u);
    go_page(GR_PIXEL);                                    /* SOUND -> PIXEL FORGE directly (no page in between that would reset it) ... */
    fx_frames(40, 0);                                     /* ... 2.8 s of silence ... */
    go_page(GR_MODEL);                                    /* ... and back to SOUND */
    fx_frames(1, 0);
    CK(pfs.level == 0u);                                  /* the strip starts from nothing */
    for (i = 0; i < 2u; i++)
        fx_frames(1, peak_strip_cause);
    CK(pfs.level >= 50u);                                 /* and shows a new hit */
    check("strip: a visit to PIXEL FORGE drops the strip's level, it does not come back on SOUND", ok);
}

/* Smoothed peaks belong to their source: a silent track selected after a loud one starts at zero, leaving the strip's page or
 * a modal / OFF drops them, and the tracks' row coming back from OFF without new audio shows nothing. */
static void peak_state_is_not_stale(void)
{
    uint32_t ok = 1, i;
    fresh();
    sound_setup();
    song.sel = 0;
    pf_ui_request(PF_FULL);
    fx_frames(40, 0);
    for (i = 0; i < 4u; i++)
        fx_frames(1, peak_strip_cause);
    ok &= pfs.level >= 50u;                             /* the loud track fills the strip */
    song.sel = 1;                                       /* a silent one is selected: no peak of track 0 may be shown for it */
    fx_frames(1, 0);
    ok &= pfs.level == 0u;
    check("strip: a silent track selected after a loud one starts at zero", ok);

    ok = 1;
    song.sel = 0;
    for (i = 0; i < 4u; i++)
        fx_frames(1, peak_strip_cause);
    ok &= pfs.level >= 50u;
    go_page(GR_STEPS);                                  /* a page with no strip at all: the strip's smoothing is dropped (FILTER would be a strip page) */
    ok &= !pf_strip_page();
    fx_frames(2, 0);
    ok &= pfs.level == 0u;
    go_page(GR_MODEL);                                  /* and back, without new audio */
    fx_frames(3, 0);
    ok &= pfs.level == 0u;
    check("strip: leaving the page drops the level, it does not come back", ok);

    ok = 1;
    fresh();
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_PIXEL; i++)
        ;
    ui.home = 0;
    ui.menu = 0;
    ui.page = (uint8_t)i;
    ui.force = 1;
    page_entered();
    pf_ui_request(PF_FULL);
    fm1_ms = 3000u;
    fx_frames(40, 0);
    for (i = 0; i < 4u; i++)
        fx_frames(1, peak_cause);
    ok &= pfq.lv[1] > 40u;                              /* the row follows the loud tracks */
    pf_ui_request(PF_OFF);
    fx_frames(3, 0);
    ok &= pfq.lv[1] == 0u;                              /* OFF: the smoothing goes with the row */
    pf_ui_request(PF_FULL);
    fx_frames(1, 0);                                    /* back, and no new audio */
    ok &= pfq.lv[1] == 0u;
    check("row: OFF then FULL without new audio shows no old peak", ok);
}
#endif

#if GRIND_NATIVE
/* PF05 / T22 step 2: the host drawing work of every page under a fixed replay (a peak on every track each 70 ms frame, no
 * input), per profile. Counters of the host LCD model, not a measured draw time. */
static void drawing_work_table(void)
{
    static const char *const names[3] = {"OFF", "REDUCED", "FULL"};
    static const uint8_t prof[3] = {PF_OFF, PF_REDUCED, PF_FULL};
    uint32_t tot[3] = {0, 0, 0}, wins[3] = {0, 0, 0}, mx[3] = {0, 0, 0}, pix_page_mx[3] = {0, 0, 0}, ok = 1, p, i, k;
    for (p = 0; p < 3u; p++)
        for (i = 0; i < NPAGES; i++) {
            uint32_t px0, w0, page_tot;
            fresh();
            ui.home = 0;
            ui.menu = 0;
            ui.page = (uint8_t)i;
            ui.force = 1;
            page_entered();
            fm1_ms = 3000u;
            pf_ui_request(prof[p]);
            fx_frames(40, 0);
            for (k = 0; k < 200u && gx_trans; k++)
                fx_frames(1, 0);
            fx_frames(2, 0);
            px0 = lcd_px();
            w0 = host_wins;
            for (k = 0; k < 30u; k++) {
                uint32_t b = lcd_px();
                fx_frames(1, peak_cause);
                if (lcd_px() - b > mx[p])
                    mx[p] = lcd_px() - b;
            }
            page_tot = lcd_px() - px0;
            tot[p] += page_tot;
            wins[p] += host_wins - w0;
            if (page_tot > pix_page_mx[p])
                pix_page_mx[p] = page_tot;
        }
    for (p = 0; p < 3u; p++)
        printf("drawing work, %u pages x 30 frames, %-7s: %u px in %u windows, worst page %u px, worst frame %u px\n",
               (unsigned)NPAGES, names[p], (unsigned)tot[p], (unsigned)wins[p], (unsigned)pix_page_mx[p], (unsigned)mx[p]);
    ok &= tot[PF_OFF] <= tot[PF_REDUCED] && tot[PF_REDUCED] <= tot[PF_FULL];       /* OFF <= REDUCED <= FULL */
    for (p = 0; p < 3u; p++)
        ok &= mx[p] <= 240u * 240u;                                             /* no frame beyond the screen, in any profile */
    check("drawing work per profile: OFF <= REDUCED <= FULL and no frame above the screen", ok);
}
#endif

int main(void)
{
#if GRIND_NATIVE
    snapshot_origin();
    tech_vs_math();
    queued_waits_for_the_commit();
    manual_edit_and_context();
    lengths_and_transport();
    peaks();
    nothing_written();
    tick_makes_the_scene();
    page_navigation();
    panel_is_read_only();
    pad_ownership();
    pad_ownership_more();
    exit_poll_edges();
    pad_after_exit_is_the_new_pages();
    late_edge_is_not_a_step();
    exit_handover_is_one_step();
    handover_rechecks_after_retirement();
    fill_ends_on_release();
    keys_phrase_ends_on_the_page();
    rec_pressed_here_is_no_tap();
    rec_in_the_exit_poll();
    motion_row();
    menu_window();
    art_sweep();
    menu_returns_to_pixel();
    art_profiles();
    row_does_not_starve_sweep();
    row_does_not_starve_sweep_short_frames();
    art_skips_and_modals();
    load_and_sheds();
    requested_is_a_ceiling();
    modal_and_input_and_ticks();
    draw_overrun();
    dissolve_profiles();
    dissolve_cancelled();
    dissolve_not_on_edit_frame();
    dissolve_stops_on_automatic_off();
    dissolve_is_paid();
    dissolve_in_strips();
    dissolve_strip_guards();
    fx_home_tracks_pads();
    fx_rest();
    marks_are_banded();
    mark_expires_under_repair();
    mark_bands_within_the_grant();
    optional_windows_yield();
    layer_commit_binds_to_its_own_tempo();
    scl_keeps_the_mode_on_the_page();
    held_gestures();
    fx_style();
    exact_views();
    nothing_cases();
    profile_follows();
    fx_sound_fx_lfo();
    fx_song();
    fx_matrix_gaps();
    fx_p2();
    audio_identity();
    page_text();
    dark_field_and_style_switch();
    palette_change_repaints();
    tracks_row();
    overload_and_off();
    song_origin();
    grids_phase();
    drop_to_off_repaints();
    drawing_work_table();
    peak_state_is_not_stale();
    peak_levels_do_not_come_back();
#else
    check("native off: no PIXEL FORGE page, the stock page list is unchanged (38)", NPAGES == 38u);
    check("native off: the stock menu keeps its 12 rows", MI_COUNT == 12u);
#endif
    printf(fails ? "pixel_ui: %d FAILED\n" : "pixel_ui: all passed\n", fails);
    return fails ? 1 : 0;
}
