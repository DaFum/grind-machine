/* SPDX-License-Identifier: GPL-3.0-only */
/* BE05 T14 part 2: the session revision. Every writer of exported state is run on the real firmware (UI, editor, MIDI
 * learn, sequencer, project, runtime) against an independent oracle: a fingerprint of every byte the session export reads,
 * worked out in this file from the raw state (never from the code under test). The contract per operation:
 *   the fingerprint changed  <=>  the (epoch, revision) token changed,
 * and each operation also says which side it must land on, so a writer that stores the same value, a transient (LFO,
 * motion playback, the playhead) or a read-only preview cannot pass by never moving the revision at all. */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
#define FELUCCA_FLASH 1
#define FELUCCA_OTA 1
#include <stdint.h>
static uint8_t hflash[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)hflash + 0xA0000u + (k) * 0x14000u)
#define VAR_XIP(off) ((const void *)(hflash + (off)))
#define GM_BOOT_UI_DEFER_INCLUDE
static void tl_race(int where);                           /* (ui_tools.c: a paste's windows, below) */
#define BE_TL_RACE_HOOK(w) tl_race(w)
#include "../ui_host.h"
#undef FELUCCA_OTA
#define FELUCCA_OTA 1
static uint8_t wire[65536];
static uint32_t nwire;
static void usb_host_take(void)
{
    while (so_r != so_w) {
        uint32_t pkt = sx_out_q[so_r % SXQ], cin = pkt & 15u, k = cin == 4u || cin == 7u ? 3u : cin - 4u, i;
        for (i = 0; i < k && nwire < sizeof wire; i++)
            wire[nwire++] = (uint8_t)(pkt >> (8u * (i + 1u)));
        so_r++;
    }
}
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { usb_host_take(); }
#include "../../firmware/src/editor_proto.h"
#include "../../firmware/src/editor_pattern.c"
#if GRIND_NATIVE
#include "../../firmware/src/editor_be.c"
#endif
#include "../../firmware/src/editor.c"
#include "../../firmware/src/grind/boot_ui.c"

static int fails, total;
static const char *cur_name;

/* ---- the oracle: every byte the session export reads, hashed here (FNV-1a over a fixed walk) */
static uint32_t H;
static void hb(const void *p, size_t n)
{
    const uint8_t *b = p;
    size_t i;
    for (i = 0; i < n; i++)
        H = (H ^ b[i]) * 16777619u;
}
static void hv(int32_t v) { hb(&v, sizeof v); }
static uint32_t oracle(void)
{
    uint32_t k, id;
    H = 2166136261u;
    for (k = 0; k < NTRK; k++) {
        for (id = 0; id < P_COUNT; id++)                  /* the resting knob, not an LFO's or a lock's value: a knob motion can record */
            hv(motion_param(id) ? motion_rest(k, id) : *motion_slot(&trk[k], id));   /* rests in motion's base, any other in its own byte (the base is a stale copy) */
        hb(trk[k].step, sizeof trk[k].step);              /* every cell, the ones past LEN too */
        hb(&be_act[k], sizeof be_act[k]);
        hb(be_ep[k], sizeof be_ep[k]);
        hv(be_mpos[k]);
        hv(be_mon[k]);
        hv(trk[k].pre);                                   /* the preset the sound came from, and its edited mark */
        hv(trk[k].pre_ed);
    }
    for (id = 0; id < G_COUNT; id++) {                    /* the stored globals; not the readouts, the pickers and the GO buttons */
        if (id == G_MIDI || id == G_INFO || id == G_SLOT || id == G_NAME || id == G_LOAD || id == G_SAVE || id == G_CLRSEQ ||
            id == G_INITSND)
            continue;
        hv(song.g[id]);
    }
    hb(&mo.b, sizeof mo.b);                               /* locks, motion events and the play mask */
    hb(gmrt.lock, sizeof gmrt.lock);                      /* KEEP */
    hv(be_move);                                          /* BE06 T15: MOVE, a session global */
    return H;
}

static uint32_t tok_e, tok_r;
static void token(void) { be_sx_token(&tok_e, &tok_r); }

/* run op; expect = 1 it changes exported bytes (and must move the token), 0 it does not (and must not) */
static int must_hold = 1;
static int run(const char *what, int expect, void (*op)(void))
{
    uint32_t f0 = oracle(), e0, r0, e1, r1, changed, moved;
    int ok;
    be_sx_token(&e0, &r0);
    op();
    be_sx_token(&e1, &r1);
    changed = oracle() != f0;
    moved = e0 != e1 || r0 != r1;
    if (expect == 2)                                      /* a context replacement: the epoch moves whatever the bytes did */
        ok = e1 == e0 + 1u;
    else
        ok = (int)changed == expect && (int)moved == expect;
    total++;
    printf("%s  %s%s%s\n", ok ? "ok  " : "FAIL", cur_name, ": ", what);
    if (!ok) {
        printf("      expected %s; bytes %s, token %s\n", expect ? "a change" : "no change", changed ? "changed" : "same",
               moved ? "moved" : "same");
        fails++;
    }
    (void)must_hold;
    return ok;
}

static int check_(const char *what, int ok)
{
    total++;
    printf("%s  %s: %s\n", ok ? "ok  " : "FAIL", cur_name, what);
    if (!ok)
        fails++;
    return ok;
}

/* ---- setup */
#define K 3u                                               /* the track under test */
static void fresh(const char *name)
{
    cur_name = name;
    ui_host_init();
    gm_runtime_reset();
    song.g[G_BPM] = 120;
    song.sel = K;
    drum_set_model(&trk[K], DM_FM);
    ui.home = 0;
}
static void frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        ui_frame();
}
static const ed_knob_t *knob_of(uint32_t k)
{
    static ed_knob_t x;
    memset(&x, 0, sizeof x);
    x.k = k;
    x.t = &trk[k];
    return &x;
}

/* ---- resting parameters and globals */
static void ed_level_up(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_LEVEL, trk[K].p[P_LEVEL] + 3); }
static void ed_level_same(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_LEVEL, trk[K].p[P_LEVEL]); }
static void ed_bpm_up(void) { ed_set(0, knob_of(K), ED_SC_GLOBAL, G_BPM, song.g[G_BPM] + 5); }
static void ed_bpm_same(void) { ed_set(0, knob_of(K), ED_SC_GLOBAL, G_BPM, song.g[G_BPM]); }
static void ed_len_down(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_SLEN, trk[K].p[P_SLEN] - 1); }
static void ed_len_same(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_SLEN, trk[K].p[P_SLEN]); }
static void ed_model_other(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_MODEL, DM_K808); }
static void ed_model_same(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_MODEL, trk[K].p[P_MODEL]); }
static void ed_e0_up(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_E0, trk[K].p[P_E0] + 4); }
static void ed_level_base(void) { ed_set(0, knob_of(K), ED_SC_TRACK, P_LEVEL, mo.base[K][P_LEVEL]); }
static void ml_level_up(void) { ml_set(&trk[K], P_LEVEL, 17u); }
static void ml_level_same(void) { ml_set(&trk[K], P_LEVEL, 17u); }
static void play_base(void)                                /* motion plays: the base is the resting value */
{
    fm1_irq_off();
    motion_take_base(K);
    mo.base_ok |= (uint8_t)(1u << K);
    fm1_irq_on();
}
static void lfo_wiggle(void)                                /* an LFO's modulation: the knob moves, its resting value does not */
{
    fm1_irq_off();
    mo.base[K][P_LEVEL] = trk[K].p[P_LEVEL];
    mo.base_ok |= (uint8_t)(1u << K);
    trk[K].p[P_LEVEL] = (int16_t)(trk[K].p[P_LEVEL] + 7);       /* what motion_step / lfo_track write to the live knob */
    fm1_irq_on();
}


/* ---- UI writers */
static uint32_t on_page(uint32_t scope)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].scope == scope && !page_hidden(i))
            return i;
    return 0;
}
static void knob_step(int32_t steps)                        /* K1 of the selected track page */
{
    turn(EN_K1, steps);
    frames(2);
}
static void home_turn_up(void) { ui.home = 1; knob_step(1); ui.home = 0; }
static void page_open(uint32_t scope) { ui.home = 0; ui.menu = 0; ui.page = (uint8_t)on_page(scope); frames(2); }
static void page_turn_up(void) { knob_step(1); }
static void page_turn_down(void) { knob_step(-1); }
static void mixer_level_up(void) { tracks_edit(1, 1); }
static void mixer_level_down(void) { tracks_edit(1, -1); }
static void mute_toggle(void) { track_mute_toggle(K); }
static void duck_toggle(void) { track_duck_toggle(K); }
static void model_next(void) { model_step(1); }
static void init_sound(void)
{
    ui.pr.pv = 0;
    ui.arm = G_INITSND;
    page_open(SC_GLOBAL);
}

/* ---- presets */
static void preset_other(void) { preset_load(&trk[K], preset_first_of(DM_FM) + 1u); }
static void preset_again(void) { preset_load(&trk[K], trk[K].pre); }
static void audition_next(void)
{
    ui.pr.cur = (uint16_t)(preset_first_of(DM_FM) + 2u);
    pl_audition(0, 0);
}
static void audition_restore(void) { pl_restore(); }

/* ---- steps */
#define ST 5u
static void tap_step(void) { ui.step_si[0] = ST; step_tap(0); }
static void hold_step(void) { ui.step_si[0] = ST; ui.step_t0[0] = 0; step_hold_on(0); }
static void accent_step(void) { ui.bank = 0; step_accent(ST); }
static void edit_rat_up(void)
{
    ui.held = 0;
    ui.step_t0[0] = 1;
    ui.step_si[0] = ST;
    step_edit(1, 1);
}
static void edit_rat_down(void)
{
    ui.held = 0;
    ui.step_t0[0] = 1;
    ui.step_si[0] = ST;
    step_edit(1, -1);
}
static void srec_rest_on_step(void) { ui.sr_cur = ST; srec_rest(); }
static void srec_note_on_step(void) { ui.sr_cur = ST; ui.sr_key = 0; srec_note(5); }
static void clear_track(void) { track_clear(&trk[K]); }
static void clear_all(void) { seq_clear_all(); }
static void tl_paste_same(void) { step_t x = trk[K].step[ST]; tl_put_step(K, ST, &x, 0, 0, 0, 0); }
static void tl_paste_other(void) { step_t x = trk[K].step[ST]; x.nt = (int8_t)(x.nt + 3); tl_put_step(K, ST, &x, 0, 0, 0, 0); }
static void set_step_on(void) { trk[K].step[ST].on = 1; trk[K].step[ST].nt = 2; }
static void edp_steps_at(uint32_t at, uint32_t same)
{
    uint8_t a[5 + 3];
    step_t *st = &trk[K].step[at];
    a[0] = ED_NONE;
    a[1] = (uint8_t)var_cur;
    a[2] = K;
    a[3] = (uint8_t)at;
    a[4] = 1;
    a[5] = (uint8_t)((st->on ? ED_STEP_ON : 0) | (st->acc ? ED_STEP_ACC : 0) | (st->slide ? ED_STEP_SLIDE : 0) |
                     (st->tie ? ED_STEP_TIE : 0) | (st->rat << ED_STEP_RAT_SHIFT));
    a[6] = st->cond;
    a[7] = (uint8_t)(st->nt + (int32_t)ED_NT_OFFSET + (same ? 0 : 5));
    edp_steps_set(ED_STEPS_SET, a, sizeof a);
}
static void edp_steps(uint32_t same) { edp_steps_at(ST, same); }
static void editor_steps_same(void) { edp_steps(1); }
static void editor_steps_dormant(void) { edp_steps_at(60, 0); }
static void editor_steps_other(void) { edp_steps(0); }
static void arm_rec(void)
{
    song.playing = 1;
    song.rec = (uint8_t)(1u << K);
    trk[K].seq_idx = 2;
    trk[K].seq_pos = 0;
}
static void rec_hit_step(void) { arm_rec(); input_hit(&trk[K], 100u); }
static void tie_blank(void) { }
static void midi_note_rec(void) { arm_rec(); midi_play(&trk[K], 100u, 12); }
static void keys_note_rec(void) { arm_rec(); keys_rec(&trk[K], 12, 0); }
static void lock_put_one(int8_t v) { uint8_t id = P_LEVEL; step_t x = trk[K].step[ST]; tl_put_step(K, ST, &x, &id, &v, 1, 0); }
static void lock_paste(void) { lock_put_one(40); }
static void lock_paste_other(void) { lock_put_one(41); }
static void dup_all(void) { tl_duplicate(); }
static void clip_prep(void) { song.sel = (uint8_t)K; tl_copy_step(ST); tl_copy(K, ST, 1); }
static void paste_step_self(void) { tl_paste_step(ST); }                  /* the buffer onto the step it came from: clear the locks, put them back */
static void paste_step_other_lock(void) { tl.st_v[0] = (int8_t)(tl.st_v[0] + 1); tl_paste_step(ST); }
static void paste_clip_self(void) { tl_clip_in(K, ST, 0); }
static void ctx_isr(void);
static int race_cue;                                       /* the next paste's window (1 before the transaction, 3 after it) holds a real staged slot switch */
static int irq_dup_arm;                                    /* DUPLICATE: the first transaction's guard must stay closed until its writes are done */
static int irq_dup_seen;
static void irq_dup_probe(void)                            /* (the ISR's chance: an IRQ that came back on) */
{
    host_irq_hook = 0;
    irq_dup_seen = trk[0].step[16].nt == 3 ? 2 : 1;        /* 2: the step was written already (the closing on), 1: the guard opened early */
}
static void tl_race(int where)
{
    if (where == 2 && irq_dup_arm) {
        irq_dup_arm = 0;
        host_irq_hook = irq_dup_probe;
        return;
    }
    if (where != race_cue)
        return;
    race_cue = 0;                                          /* a cue's boundary: the ISR's swap, then the main loop files the outgoing slot */
    fm1_irq_off();
    (void)proj_cue_apply();
    fm1_irq_on();
    cue_poll();
}
/* a real slot switch (cue_stage + proj_cue_apply + cue_poll) right after a paste's last write: the paste is in exactly one
 * project, the other keeps its cell and its lock set; slots A and B differ in cell and locks on the pasted step */
static void staged_switch_case(const char *what, int clip, int when)   /* when: 1 the switch comes before the paste, 3 after it */
{
    int16_t v;
    step_t a, b;
    song.sel = (uint8_t)K;
    song.playing = 0;                                      /* (SAVE needs the transport stopped) */
    transport_req = 0;
    memset(&b, 0, sizeof b);
    b.on = 1;
    b.nt = 4;
    trk[K].step[ST] = b;
    lock_clear_step(K, ST, 0);
    lock_set(K, ST, P_PAN, 9);
    lock_set(K, ST, P_DIST, 33);
    project_save_go(1);                                     /* B: cell NT 4, locks {PAN 9, DIST 33} */
    memset(&a, 0, sizeof a);
    a.on = 1;
    a.nt = 1;
    trk[K].step[ST] = a;
    lock_clear_step(K, ST, 0);
    lock_set(K, ST, P_PAN, 5);
    project_save_go(0);                                     /* A: cell NT 1, lock {PAN 5} */
    (void)proj_load(0, 1);
    check_("(slot A is the loaded one)", proj_loaded() == 0);
    memset(&tl, 0, sizeof tl);
    tl.st = b;
    tl.st.nt = 7;
    tl.cs[0] = tl.st;
    tl.cn = 1;
    tl.st_n = 1;
    tl.st_id[0] = P_LEVEL;
    tl.st_v[0] = 40;
    tl.lkn = 1;
    tl.lk[0] = (uint16_t)(0u << 7 | P_LEVEL);
    tl.lv[0] = 40;
    check_("(the switch is staged)", cue_stage(1, 0) == 0);
    cue.q_slot = 2;
    race_cue = when;
    if (clip)
        tl_clip_in(K, ST, 0);
    else
        tl_paste_step(ST);
    cur_name = what;
    check_("the switch happened", race_cue == 0 && proj_loaded() == 1);
    if (when == 3) {
            check_("the incoming slot kept its cell", trk[K].step[ST].nt == 4);
        check_("the incoming slot kept its locks", lock_get(K, ST, P_PAN, &v) && v == 9 && lock_get(K, ST, P_DIST, &v) && v == 33 &&
                                                    !lock_get(K, ST, P_LEVEL, &v));
        check_("the outgoing slot holds the paste: its cell", proj_slot[0].t[K].step[ST].nt == 7);
        check_("the outgoing slot holds the paste: its lock set",
               lk_find(&lk_slot[0], lk_key(K, ST, P_LEVEL), 1) >= 0 && lk_find(&lk_slot[0], lk_key(K, ST, P_PAN), 1) < 0);
    } else {
        check_("the incoming slot holds the paste: its cell", trk[K].step[ST].nt == 7);
        check_("the incoming slot holds the paste: its lock set", lock_get(K, ST, P_LEVEL, &v) && v == 40 && !lock_get(K, ST, P_PAN, &v) &&
                                                                  !lock_get(K, ST, P_DIST, &v));
        check_("the outgoing slot keeps its cell", proj_slot[0].t[K].step[ST].nt == 1);
        check_("the outgoing slot keeps its locks", lk_find(&lk_slot[0], lk_key(K, ST, P_PAN), 1) >= 0 &&
                                                     lk_find(&lk_slot[0], lk_key(K, ST, P_LEVEL), 1) < 0);
    }
}
/* the paste's bank is the one the old clear + puts made, byte for byte: the same bank, the same refusals */
static void bank_case(const char *what, const uint8_t *id, const int8_t *v, uint32_t n, uint32_t fill, int mo_level)
{
    static lk_bank_t ref;
    step_t x = trk[K].step[ST];
    uint32_t i;
    song.sel = (uint8_t)K;
    lock_clear_step(K, ST, 0);
    lk_clear_track(&mo.b, K, LK_LOCK | LK_MOTION);
    for (i = 0; mo.b.count < fill && i < 48u * 64u; i++)    /* others fill the bank (track 0 .. 2, any step) */
        (void)lk_put(&mo.b, lk_key(i % 3u, i / 48u % 64u, i % 48u), 1, 1);
    lk_put(&mo.b, lk_key(K, ST, P_PAN), 5, 1);             /* the step's own lock ... */
    lk_put(&mo.b, lk_key(K, ST, P_DIST), 6, 1);            /* ... two */
    if (mo_level)
        lk_put(&mo.b, lk_key(K, ST, P_LEVEL), 9, 0);       /* a motion event of a pasted knob stays */
    ref = mo.b;
    (void)lk_clear_step(&ref, K, ST, 0);
    for (i = 0; i < n; i++)
        (void)lk_put(&ref, lk_key(K, ST, id[i]), v[i], 1);
    tl.full = 0;
    tl_put_step(K, ST, &x, id, v, n, 0);
    cur_name = what;
    check_("the bank is the one the clear and the puts made", ref.count == mo.b.count && !memcmp(ref.key, mo.b.key, sizeof ref.key) &&
                                                               !memcmp(ref.val, mo.b.val, sizeof ref.val) &&
                                                               !memcmp(ref.lock, mo.b.lock, sizeof ref.lock));
}
static uint32_t cms;
static void clock_beats(uint32_t step_ms)                                 /* 25 external clock pulses: one measured beat */
{
    uint32_t i;
    for (i = 0; i < 25u; i++) {
        cms += step_ms;
        midi_clock_pulse(cms);
    }
}
static void clock_140(void) { clock_beats(18u); }
static void clock_100(void) { clock_beats(25u); }
static void ed_csrc_up(void) { ed_set(0, knob_of(K), ED_SC_GLOBAL, G_CSRC, song.g[G_CSRC] + 1); }
static void ed_dmode_up(void) { ed_set(0, knob_of(K), ED_SC_GLOBAL, G_DMODE, song.g[G_DMODE] ? 0 : 1); }

/* ---- locks, motion, KEEP */
static void lock_new(void) { lock_set(K, ST, P_LEVEL, 40); }
static void lock_other(void) { lock_set(K, ST, P_LEVEL, 41); }
static void lock_clear_step_has(void) { lock_clear_step(K, ST, 0); }
static void lock_clear_trk(void) { lock_clear_track(K); }
static void motion_event(void)
{
    fm1_irq_off();
    motion_add(K, ST, P_PAN, 12);
    fm1_irq_on();
}
static void motion_event_other(void)
{
    fm1_irq_off();
    motion_add(K, ST, P_PAN, 13);
    fm1_irq_on();
}
static void motion_play_on(void) { motion_set_play(K, 1); }
static void motion_play_off(void) { motion_set_play(K, 0); }
static void motion_clr(void) { motion_clear(K); }
static void keep_on(void) { fm1_irq_off(); gm_keep_set(K, ST, 1); fm1_irq_on(); }
static void keep_off(void) { fm1_irq_off(); gm_keep_set(K, ST, 0); fm1_irq_on(); }
static void keep_all(void) { fm1_irq_off(); gm_keep_track(K, 1); fm1_irq_on(); }
static void keep_free(void) { fm1_irq_off(); gm_keep_free(); fm1_irq_on(); }
static void layer_lock_on(void) { be_lock_set(K, BE_RHY, 1); }
static void layer_lock_off(void) { be_lock_set(K, BE_RHY, 0); }

/* ---- recipes and SOUND MORPH */
static void recipe_curve(void) { be_recipe_set(K, BE_SET_CURVE, (uint8_t)((be_act[K].curve + 1u) % BE_CURVE_N)); }
static void move_other(void) { be_move_set(be_move == 60u ? 140u : 60u); }
static void move_same(void) { be_move_set(be_move); }
static void recipe_curve_same(void) { be_recipe_set(K, BE_SET_CURVE, be_act[K].curve); }
static void recipe_mode(void) { be_recipe_set(K, BE_SET_MODE, BE_GROWL); }
static void recipe_mode_same(void) { be_recipe_set(K, BE_SET_MODE, BE_GROWL); }
static void recipe_brut(void) { be_recipe_set(K, BE_SET_BRUTAL, 40); }
static void recipe_brut_same(void) { be_recipe_set(K, BE_SET_BRUTAL, 40); }
static void cap_a(void) { be_morph_capture(K, 0); }
static void cap_b_other(void) { ed_level_same(); trk[K].p[P_E2] = (int16_t)(trk[K].p[P_E2] + 10); be_morph_capture(K, 1); }
static void cap_b_again(void) { be_morph_capture(K, 1); }
static void morph_on(void) { be_morph_set_on(K, 1); }
static void morph_off(void) { be_morph_set_on(K, 0); }
static void morph_pos(void) { be_morph_set_pos(K, 40); }
static void morph_pos_other(void) { be_morph_set_pos(K, 41); }
static void morph_clr(void) { fm1_irq_off(); be_morph_clear(K); fm1_irq_on(); }
static void nothing(void) { }
static void be_commit(void)                                /* a RHYTHM mutation requested and committed (stopped: at once) */
{
    uint32_t i;
    gm_result r = be_submit_cfg(2, BE_RHY, &gmrt.ctl.active_config);
    for (i = 0; i < 4u; i++)
        gm_runtime_poll();
    (void)r;
}
static void style_commit(void)                             /* the same STYLE request again: same seed, same cells and recipes */
{
    uint32_t i;
    (void)gm_runtime_submit(&gmrt.ctl.active_config, GM_BOUNDARY_PATTERN, GM_REQUEST_STYLE);
    for (i = 0; i < 4u; i++)
        gm_runtime_poll();
}
static void undo_it(void) { gm_runtime_undo(); }
static void publish_factory(void)
{
    gm_pattern p;
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
}

/* ---- context */
static void ctx_isr(void) { fm1_irq_off(); gm_context_isr(); fm1_irq_on(); }
static void ctx_init_all(void) { init_all(); }
static void ctx_load(void) { project_save(0); trk[K].p[P_LEVEL] = (int16_t)(trk[K].p[P_LEVEL] + 9); proj_load(0, 1); }
static void ctx_runtime_reset(void) { gm_runtime_reset(); }

static void playing(void)
{
    transport_req = 1;
    frames(40);
}

static void resting_tests(void)
{
    fresh("resting");
    run("ed_set LEVEL to a new value", 1, ed_level_up);
    run("ed_set LEVEL to the same value", 0, ed_level_same);
    run("ed_set E0 (a model knob)", 1, ed_e0_up);
    run("ed_set BPM to a new value", 1, ed_bpm_up);
    run("ed_set COMP SOURCE (a global past bit 31 of the exclusion mask)", 1, ed_csrc_up);
    run("ed_set DLY MODE (the last stored global)", 1, ed_dmode_up);
    run("ed_set BPM to the same value", 0, ed_bpm_same);
    run("ed_set LEN to a new value", 1, ed_len_down);
    run("ed_set LEN to the same value", 0, ed_len_same);
    run("ed_set MODEL to another model", 1, ed_model_other);
    run("ed_set MODEL to the same model", 0, ed_model_same);
    run("MIDI CC to a new value", 1, ml_level_up);
    run("MIDI CC to the same value", 0, ml_level_same);
    run("a mute toggled", 1, mute_toggle);
    run("a mute toggled back", 1, mute_toggle);
    run("a duck toggled", 1, duck_toggle);
    run("the model stepped", 1, model_next);

    fresh("resting under motion");
    play_base();
    run("ed_set LEVEL moves motion's base", 1, ed_level_up);
    run("an LFO / motion transient on the live knob", 0, lfo_wiggle);
    run("ed_set to the base value while the knob is modulated", 0, ed_level_base);

    fresh("ui");
    page_open(SC_TRACK);
    run("a track page knob turned", 1, page_turn_up);
    run("the same knob turned back", 1, page_turn_down);
    run("HOME's macro turned", 1, home_turn_up);
    trk[K].p[P_E0] = track_desc(&trk[K], P_E0)->max;      /* (a model knob at its upper limit: the turn stores the same value) */
    run("a turn at a limit", 0, home_turn_up);
    fresh("ui mixer");
    ui.home = 0;
    run("TRACKS: LEVEL turned up", 1, mixer_level_up);
    trk[K].p[P_LEVEL] = TP[P_LEVEL].max;
    run("TRACKS: LEVEL at its limit", 0, mixer_level_up);
    fresh("preset");
    run("another preset loaded", 1, preset_other);
    run("the same preset loaded again", 0, preset_again);
    run("a preset auditioned", 1, audition_next);
    run("the audition ended (the sound written back)", 1, audition_restore);
    run("an audition ended again", 0, audition_restore);
}

static void stop_motion(void) { fm1_irq_off(); motion_end(); fm1_irq_on(); }
static void live_knob_minus1(void) { trk[K].p[P_E0] = -1; }     /* what motion's playback wrote to the live knob */
static void motion_tests(void)
{
    fresh("playing: non-motion writers");
    play_base();                                          /* base_ok: motion_rest() answers from a snapshot taken at PLAY */
    run("a mute toggled while motion plays", 1, mute_toggle);
    run("a duck toggled while motion plays", 1, duck_toggle);
    run("LEN changed while motion plays", 1, ed_len_down);
    run("playback stops: nothing more changes", 0, stop_motion);
    fresh("playing: metadata only");
    trk[K].p[P_E0] = 0;
    trk[K].pre_ed = 0;
    play_base();
    live_knob_minus1();                                   /* motion modulates the knob: its rest is the base, 0 */
    ui.home = 1;
    run("HOME's turn returns the knob to its base and marks the preset edited", 1, home_turn_up);
    check_("(the preset's edited mark is what changed)", trk[K].pre_ed == 1);
}

static void step_tests(void)
{
    fresh("steps");
    run("a step tapped on", 1, tap_step);
    run("a held ON step", 0, hold_step);
    run("an on step accented", 1, accent_step);
    run("RATCH turned up", 1, edit_rat_up);
    {
        uint32_t i;
        for (i = 0; i < 4u; i++)
            edit_rat_up();
    }
    run("RATCH turned past its limit", 0, edit_rat_up);
    run("RATCH turned down", 1, edit_rat_down);
    run("a step tapped off (all cells cleared)", 1, tap_step);
    run("step record: a rest on a rest", 0, srec_rest_on_step);
    run("step record: a note", 1, srec_note_on_step);
    run("step record: a rest on a note", 1, srec_rest_on_step);
    run("TOOLS paste of the step it holds", 0, tl_paste_same);
    run("TOOLS paste of another step", 1, tl_paste_other);
    run("the editor writes a dormant cell (past LEN)", 1, editor_steps_dormant);
    run("the editor writes the step it holds", 0, editor_steps_same);
    run("the editor writes another note", 1, editor_steps_other);
    run("PATTERN CLEAR", 1, clear_track);
    run("PATTERN CLEAR of an empty pattern", 0, clear_track);
    run("ALL PATTERNS CLEAR of empty patterns", 0, clear_all);
    run("a recorded hit", 1, rec_hit_step);
    run("the same hit recorded onto the same step", 0, rec_hit_step);
    run("a played note recorded (MIDI)", 1, midi_note_rec);
    run("the same note played and recorded again (MIDI)", 0, midi_note_rec);
    clear_track();
    run("a key's note recorded", 1, keys_note_rec);
    run("the same key recorded again", 0, keys_note_rec);
    run("TOOLS lock paste", 1, lock_paste);
    run("TOOLS lock paste of the same lock", 0, lock_paste);
    run("TOOLS lock paste of another value", 1, lock_paste_other);
    clip_prep();
    run("PASTE STEP of a step with locks onto itself", 0, paste_step_self);
    run("PASTE STEP with another lock value", 1, paste_step_other_lock);
    clip_prep();
    run("a clipboard step with locks pasted onto itself (TOOLS)", 0, paste_clip_self);
    {
        static const uint8_t i3[3] = {P_DIST, P_LEVEL, P_PAN};
        static const int8_t v3[3] = {1, 2, 3};
        static const uint8_t i2[2] = {P_DIST, P_LEVEL};
        static const int8_t v2[2] = {33, 40};
        static const uint8_t id1[1] = {P_PAN};
        static const int8_t v1[1] = {5};
        static const uint8_t idd[3] = {P_LEVEL, P_DIST, P_LEVEL};
        static const int8_t vd[3] = {10, 11, 12};
        static const uint8_t idk[2] = {P_PAN, P_DIST};
        static const int8_t vk[2] = {5, 6};
        bank_case("bank: a set in any order", i3, v3, 3, 0, 0);
        bank_case("bank: with a motion event of a pasted knob on the step", i3, v3, 3, 0, 1);
        bank_case("bank: nothing pasted clears the step", i3, v3, 0, 0, 1);
        bank_case("bank: one lock", id1, v1, 1, 0, 0);
        bank_case("bank: a knob twice (the last value)", idd, vd, 3, 0, 0);
        bank_case("bank: the set the step already has", idk, vk, 2, 0, 1);
        bank_case("bank: full, two fit after the clear", i2, v2, 2, 1024 - 2 - 2, 0);
        bank_case("bank: full, one fits (the first in order)", i2, v2, 2, 1024 - 2 - 1, 0);
        bank_case("bank: full, none fits", i2, v2, 2, 1024 - 2, 0);
        bank_case("bank: full, the same set it holds", idk, vk, 2, 1024 - 2, 0);
    }
    cur_name = "steps";
    run("an external clock moves the tempo", 1, clock_140);
    run("the same external beat again", 0, clock_140);
    run("another external tempo", 1, clock_100);
    run("DUPLICATE doubles LEN", 1, dup_all);
    {
        uint32_t k;
        for (k = 0; k < NTRK; k++)
            trk[k].p[P_SLEN] = 64;
    }
    run("DUPLICATE at LEN 64 (nothing to double)", 0, dup_all);
    (void)tie_blank;
}

static void lock_tests(void)
{
    fresh("locks");
    run("a lock put", 1, lock_new);
    run("the same lock put again", 0, lock_new);
    run("a lock of another value", 1, lock_other);
    run("a lock cleared", 1, lock_clear_step_has);
    run("a lock cleared where there is none", 0, lock_clear_step_has);
    lock_set(K, ST, P_LEVEL, 40);
    run("the track's locks cleared", 1, lock_clear_trk);
    run("the track's locks cleared again", 0, lock_clear_trk);
    run("a motion event", 1, motion_event);
    run("the same motion event", 0, motion_event);
    run("a motion event of another value", 1, motion_event_other);
    run("motion's PLAY off (the play mask)", 1, motion_play_off);
    run("motion's PLAY off again", 0, motion_play_off);
    run("motion's PLAY on", 1, motion_play_on);
    run("motion cleared", 1, motion_clr);
    run("motion cleared where there is none", 0, motion_clr);
    fresh("keep");
    run("KEEP set", 1, keep_on);
    run("KEEP set again", 0, keep_on);
    run("KEEP cleared", 1, keep_off);
    run("KEEP cleared again", 0, keep_off);
    run("KEEP on the whole track", 1, keep_all);
    run("KEEP on the whole track again", 0, keep_all);
    run("KEEP freed", 1, keep_free);
    run("KEEP freed again", 0, keep_free);
    run("a layer lock set", 1, layer_lock_on);
    run("a layer lock set again", 0, layer_lock_on);
    run("a layer lock cleared", 1, layer_lock_off);
}

static void sound_tests(void)
{
    fresh("recipe");
    run("TIMBRE CURVE changed", 1, recipe_curve);
    run("TIMBRE CURVE to the same value", 0, recipe_curve_same);
    run("MOVE to another value", 1, move_other);
    run("MOVE to the same value", 0, move_same);
    run("BRUTAL MODE changed", 1, recipe_mode);
    run("BRUTAL MODE to the same value", 0, recipe_mode_same);
    run("BRUT changed", 1, recipe_brut);
    run("BRUT to the same value", 0, recipe_brut_same);
    fresh("morph");
    run("CAP A", 1, cap_a);
    run("CAP A again", 0, cap_a);
    run("CAP B with another sound", 1, cap_b_other);
    run("CAP B again", 0, cap_b_again);
    run("MORPH ON", 1, morph_on);
    run("MORPH ON again", 0, morph_on);
    run("POS", 1, morph_pos);
    run("POS again", 0, morph_pos);
    run("POS another", 1, morph_pos_other);
    run("MORPH OFF", 1, morph_off);
    run("MORPH OFF again", 0, morph_off);
    run("a model change drops the morph with its ON", 1, ed_model_other);
    check_("(the morph is gone)", !be_mon[K] && !(be_ep[K][0].flags & BE_EP_VALID));
    (void)morph_clr;
}

static void engine_tests(void)
{
    fresh("engine");
    publish_factory();
    gm_runtime_reset();
    run("a mutation is committed", 1, be_commit);
    run("UNDO brings the other pattern and recipe back", 1, undo_it);
    run("REDO", 1, undo_it);
    {
        uint32_t nat = gmrt.ctl.native_revision;
        fresh("engine undo");
        publish_factory();
        gm_runtime_reset();
        run("UNDO with nothing to undo", 0, undo_it);
        (void)nat;
    }
    fresh("publish");
    run("a factory pattern published", 1, publish_factory);
    run("the same pattern published again", 0, publish_factory);
    fresh("engine identical");
    publish_factory();
    gm_runtime_reset();
    style_commit();
    {
        uint32_t c0 = gmrt.ctl.commits;
        run("the same STYLE committed again (same cells, timing, recipes)", 0, style_commit);
        check_("(a commit did take place)", gmrt.ctl.commits == c0 + 1u);
    }
    run("UNDO between two identical patterns", 0, undo_it);
}

static void context_tests(void)
{
    fresh("context");
    run("a context reset (a cue's pattern, a project)", 2, ctx_isr);
    run("INIT ALL", 2, ctx_init_all);
    {   /* BE06: INIT ALL (the real init_all(), not be_reset) returns MOVE to 100 and ends the old session token */
        uint32_t e0, r0, e1, r1;
        be_move_set(150);
        check_("(MOVE is 150 before INIT ALL)", be_move == 150u);
        be_sx_token(&e0, &r0);
        init_all();
        be_sx_token(&e1, &r1);
        check_("INIT ALL: MOVE back to 100", be_move == 100u);
        check_("INIT ALL: a new session epoch", e1 != e0);
    }
    run("a project loaded", 2, ctx_load);
    run("the runtime reset", 2, ctx_runtime_reset);
}

static void playback_tests(void)
{
    fresh("playback");
    arm_rec();
    song.playing = 0;
    song.rec = 0;
    run("transport plays and the playhead moves", 0, playing);
    run("nothing", 0, nothing);
}

static void token_tests(void)
{
    uint32_t e, r, e2, r2;
    fresh("token");
    be_sx_token(&e, &r);
    check_("a fresh token is current", be_sx_current(e, r));
    ed_level_same();
    check_("a no-op leaves the token current", be_sx_current(e, r));
    ed_level_up();
    check_("an edit makes it stale", !be_sx_current(e, r));
    be_sx_token(&e2, &r2);
    check_("the new token is current", be_sx_current(e2, r2) && r2 == r + 1u);
    ctx_isr();
    check_("a context change makes it stale", !be_sx_current(e2, r2));

    be_sx_token(&e, &r);
    be_sx_rev = 0xFFFFFFFFu;                              /* the last revision of this epoch */
    be_sx_token(&e, &r);
    ed_level_up();
    be_sx_token(&e2, &r2);
    check_("a wrap moves the epoch (and restarts the revision)", e2 == e + 1u && r2 == 0u);
    check_("the token from before the wrap is stale", !be_sx_current(e, r) && !be_sx_current(e, 0u));
    check_("(the revision alone would have matched the wrapped one)", r2 == 0u && r != r2);

    /* the native dependency revision is separate: a live POS / CAP / LEVEL edit leaves a staged mutation alone, a native edit does not */
    fresh("separate");
    {
        uint32_t nat = gmrt.ctl.native_revision, undo = gmrt.undo_id, ok = 1;
        ed_level_up();
        be_morph_set_pos(K, 33);
        be_morph_capture(K, 0);
        ok &= gmrt.ctl.native_revision == nat && gmrt.undo_id == undo;
        check_("session edits (LEVEL, POS, CAP) leave the native revision and the undo identity alone", ok);
        ed_level_same();
        gm_touch();                                       /* a native edit that stores nothing: the native side is conservative */
        be_sx_token(&e, &r);
        gm_touch();
        check_("gm_touch alone moves the native revision, not the session's", gmrt.ctl.native_revision != nat && be_sx_current(e, r));
    }
}

static void dup_guard_case(void)                           /* DUPLICATE's epoch check must not turn the IRQ back on inside the transaction */
{
    uint32_t k;
    song.playing = 0;
    transport_req = 0;
    for (k = 0; k < NTRK; k++)
        trk[k].p[P_SLEN] = 16;
    memset(trk[0].step, 0, sizeof trk[0].step);
    trk[0].step[0].on = 1;
    trk[0].step[0].nt = 3;
    irq_dup_arm = 1;
    irq_dup_seen = 0;
    tl_duplicate();
    host_irq_hook = 0;
    cur_name = "DUPLICATE";
    check_("the transaction's guard stays closed over the epoch check (the first IRQ-on comes after the writes)", irq_dup_seen == 2);
    check_("(and the step was copied)", trk[0].step[16].nt == 3);
}
static void one_bump_case(void)                            /* a step whose cell and locks both change moves the revision once */
{
    uint32_t e0, r0, e1, r1;
    step_t x = trk[K].step[ST];
    uint8_t id = P_LEVEL;
    int8_t v = 77;
    song.sel = (uint8_t)K;
    lock_clear_step(K, ST, 0);
    x.nt = (int8_t)(x.nt + 5);
    be_sx_token(&e0, &r0);
    tl_put_step(K, ST, &x, &id, &v, 1, 0);
    be_sx_token(&e1, &r1);
    cur_name = "paste";
    check_("a step with its cell and its locks changed: the revision moves once", e1 == e0 && r1 == r0 + 1u);
}
static void snap_flip(const char *what, void *p, uint32_t n)   /* every byte of a region the snapshot must cover: one flipped bit is seen, put back it is not */
{
    be_sx_snap_t s;
    uint8_t *b = (uint8_t *)p;
    uint32_t i, miss = 0, spur = 0;
    be_sx_snap_take(&s, K);
    for (i = 0; i < n; i++) {
        b[i] ^= 1u;
        miss += !be_sx_snap_differs(&s, K);
        b[i] ^= 1u;
        spur += be_sx_snap_differs(&s, K);
    }
    cur_name = what;
    check_("the snapshot sees a flipped bit in every byte", miss == 0);
    check_("(and none once it is put back)", spur == 0);
}
static void snap_tests(void)                               /* the change check is an exact copy: nothing the export reads is left out */
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        trk[K].p[i] = (int16_t)(trk[K].p[i] & 0x3FFF);     /* (a bit flip stays inside the value) */
    snap_flip("snapshot: the resting knobs", trk[K].p, sizeof trk[K].p);
    snap_flip("snapshot: the recipe", &be_act[K], sizeof be_act[K]);
    snap_flip("snapshot: the morph endpoints", be_ep[K], sizeof be_ep[K]);
    snap_flip("snapshot: POS", &be_mpos[K], 1);
    snap_flip("snapshot: ON", &be_mon[K], 1);
    snap_flip("snapshot: the preset reference", &trk[K].pre, sizeof trk[K].pre);
    snap_flip("snapshot: the preset's edited mark", &trk[K].pre_ed, 1);
}
/* ---- BE06 T16: the session bundle round trip with MOVE, through the editor's own BE_GET / BE_SET handlers (ed_handle) */
#define K2 5u                                              /* a second FM track: endpoints and POS with SOUND MORPH OFF */
/* Python zlib.crc32 over the scenario's first export (SB_XFER: the 576 bytes as sent; SB_REC: bytes 12..15 read as zero), and over
 * that record with byte 10 = 201 / = 80 and its CRC field resealed (_EMB: the embedded CRC, _XFER: the transfer CRC); not this code's */
#define SB_XFER 0xD32E2FEAu
#define SB_201_EMB 0x90EC8E05u
#define SB_201_XFER 0x32275E88u
#define SB_80_EMB 0x0094763Eu
#define SB_80_XFER 0x1C627E72u
static uint8_t sb_rq[700], sb_f[700];
static uint32_t sb_n, sb_fn, sb_seq;
static void sb_req(uint32_t cmd, uint32_t op)
{
    sb_rq[0] = ED_H0;
    sb_rq[1] = ED_H1;
    sb_rq[2] = ED_H2;
    sb_rq[3] = (uint8_t)cmd;
    sb_rq[4] = (uint8_t)(sb_seq++ % 127u);
    sb_rq[5] = (uint8_t)op;
    sb_n = 6;
}
static void sb_b(uint32_t v) { sb_rq[sb_n++] = (uint8_t)(v & 0x7Fu); }
static void sb_u14(uint32_t v) { sb_b(v); sb_b(v >> 7); }
static void sb_u35(uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 5u; i++)
        sb_b(v >> (7u * i));
}
static void sb_tok(uint32_t e, uint32_t r) { sb_u35(e); sb_u35(r); }
static int sb_ask(void)                                    /* the request through ed_handle: 0 ok, else rc << 8 | detail (-1 no reply) */
{
    usb_host_take();
    nwire = 0;
    ed_handle(sb_rq, sb_n, fm1_ms);
    usb_host_take();
    sb_fn = nwire;
    memcpy(sb_f, wire, nwire);
    nwire = 0;
    if (sb_fn < 8u || sb_f[0] != 0xF0 || sb_f[sb_fn - 1u] != 0xF7)
        return -1;
    return sb_f[6] ? (int)(sb_f[6] << 8 | sb_f[7]) : 0;
}
#define SB_RC(rc, d) ((int)((rc) << 8 | (d)))
static void sb_status(uint32_t *e, uint32_t *r, uint32_t *crc)
{
    sb_req(ED_BE_GET, ED_BE_STATUS);
    *e = *r = *crc = 0xFFFFFFFFu;
    if (sb_ask() == 0 && sb_f[7] == ED_BE_STATUS) {
        *e = ed_get_u35(sb_f + 8);
        *r = ed_get_u35(sb_f + 13);
        *crc = ed_get_u35(sb_f + 24);
    }
}
static int sb_piece(uint32_t e, uint32_t r, uint32_t off, uint8_t *rec)   /* one META slice of the token into rec + off */
{
    uint32_t cnt = BE_SESSION_LEN - off > ED_PIECE ? ED_PIECE : BE_SESSION_LEN - off;
    int rc;
    sb_req(ED_BE_GET, ED_BE_READ_META);
    sb_tok(e, r);
    sb_u14(off);
    sb_u14(cnt);
    if ((rc = sb_ask()) != 0)
        return rc;
    return ed_get_u35(sb_f + 8) == e && ed_get_u35(sb_f + 13) == r && ed_get_u14(sb_f + 20) == cnt &&
                   ed_unpack7(sb_f + 22, sb_fn - 23u, rec + off, cnt) == cnt
               ? 0
               : -1;
}
static int sb_export(uint8_t rec[BE_SESSION_LEN], uint32_t *e, uint32_t *r)   /* STATUS, every META slice under its token, END */
{
    uint32_t off, crc;
    int rc;
    sb_status(e, r, &crc);
    for (off = 0; off < BE_SESSION_LEN; off += ED_PIECE)
        if ((rc = sb_piece(*e, *r, off, rec)) != 0)
            return rc;
    sb_req(ED_BE_GET, ED_BE_END);
    sb_tok(*e, *r);
    if ((rc = sb_ask()) != 0)
        return rc;
    return crc == be_crc32(0, rec, BE_SESSION_LEN) ? 0 : -1;   /* (STATUS's CRC is of the bytes read) */
}
static int sb_import(const uint8_t rec[BE_SESSION_LEN], uint32_t xfer, int *changed)   /* BEGIN, DATA in order, COMMIT on the current token */
{
    uint32_t e, r, crc, off, cnt, i, j, k;
    int rc;
    sb_status(&e, &r, &crc);
    sb_req(ED_BE_SET, ED_BE_SET_BEGIN);
    sb_tok(e, r);
    sb_u14(BE_SESSION_LEN);
    sb_u35(xfer);
    if ((rc = sb_ask()) != 0)
        return rc;
    for (off = 0; off < BE_SESSION_LEN; off += cnt) {
        cnt = BE_SESSION_LEN - off > ED_PIECE ? ED_PIECE : BE_SESSION_LEN - off;
        sb_req(ED_BE_SET, ED_BE_SET_DATA);
        sb_tok(e, r);
        sb_u14(off);
        sb_u14(cnt);
        for (i = 0; i < cnt; i += k) {                     /* pack7: a byte of bit 7s, then up to 7 bytes */
            uint32_t hi = 0;
            k = cnt - i < 7u ? cnt - i : 7u;
            for (j = 0; j < k; j++)
                hi |= (uint32_t)(rec[off + i + j] >> 7) << j;
            sb_b(hi);
            for (j = 0; j < k; j++)
                sb_b(rec[off + i + j]);
        }
        if ((rc = sb_ask()) != 0)
            return rc;
    }
    sb_req(ED_BE_SET, ED_BE_SET_COMMIT);
    sb_tok(e, r);
    if ((rc = sb_ask()) != 0)
        return rc;
    *changed = sb_f[18];
    return 0;
}
typedef struct {
    be_recipe a[NTRK], u[NTRK];
    be_endpoint ep[NTRK][2];
    uint8_t pos[NTRK], on[NTRK], mlat[sizeof be_mlat], lock[sizeof gmrt.lock], move, scratch;
    uint32_t h, e, r;
} sb_snap_t;
static void sb_snap(sb_snap_t *s)                          /* every byte an import can write, the whole export (oracle) and the token */
{
    memset(s, 0, sizeof *s);
    memcpy(s->a, be_act, sizeof s->a);
    memcpy(s->u, be_undo, sizeof s->u);
    memcpy(s->ep, be_ep, sizeof s->ep);
    memcpy(s->pos, be_mpos, sizeof s->pos);
    memcpy(s->on, be_mon, sizeof s->on);
    memcpy(s->mlat, be_mlat, sizeof s->mlat);
    memcpy(s->lock, gmrt.lock, sizeof s->lock);
    s->move = be_move;
    s->scratch = gmrt.scratch;
    s->h = oracle();
    be_sx_token(&s->e, &s->r);
}
static void sb_seal(uint8_t *rec, uint32_t emb)            /* a hand-sealed CRC field (little-endian) */
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        rec[12u + i] = (uint8_t)(emb >> (8u * i));
}
static void sb_move_40(void) { be_move_set(40); }
static void sb_pos_50(void) { be_morph_set_pos(K, 50); }
static void sb_on_off(void) { be_morph_set_on(K, 0); }
static void sb_move_60(void) { be_move_set(60); }
static void bundle_tests(void)
{
    uint8_t rec[BE_SESSION_LEN], back[BE_SESSION_LEN], bad[BE_SESSION_LEN];
    be_recipe act[NTRK];
    be_endpoint ep[NTRK][2];
    uint8_t keep[sizeof gmrt.lock];
    uint32_t e, r, e1, r1, i, po = BE_SESSION_HEAD + 8u * 20u + 8u * 40u;   /* (POS / ON of track k: po + 2k, po + 2k + 1) */
    int ch = -1, rc;
    sb_snap_t s0, s1;

    fresh("bundle setup");
    usb.config = 1;                                        /* (a host: replies longer than the SysEx ring wait for it, not dropped) */
    be_commit();                                           /* a committed RHYTHM mutation: the live pattern is the generator's base */
    be_recipe_set(K, BE_SET_BRUTAL, 40);                   /* a recipe off its defaults */
    be_recipe_set(K, BE_SET_MODE, BE_GROWL);
    keep_on();                                             /* KEEP on step ST of track K */
    be_morph_capture(K, 0);                                /* track K: A and B apart (E2 + 10), ON at POS 37 */
    trk[K].p[P_E2] = (int16_t)(trk[K].p[P_E2] + 10);
    be_morph_capture(K, 1);
    be_morph_set_on(K, 1);
    be_morph_set_pos(K, 37);
    drum_set_model(&trk[K2], DM_FM);                       /* track K2: A and B apart, POS 37, OFF */
    be_morph_capture(K2, 0);
    trk[K2].p[P_E2] = (int16_t)(trk[K2].p[P_E2] + 20);
    be_morph_capture(K2, 1);
    be_morph_set_pos(K2, 37);
    be_move_set(150);
    check_("the scenario: MOVE 150, K ON at POS 37 with A != B, K2 OFF at POS 37 with A != B, KEEP set",
           be_move == 150u && be_mon[K] == 1u && be_mpos[K] == 37u && be_mon[K2] == 0u && be_mpos[K2] == 37u &&
               (be_ep[K][0].flags & be_ep[K][1].flags & be_ep[K2][0].flags & be_ep[K2][1].flags & BE_EP_VALID) &&
               memcmp(&be_ep[K][0], &be_ep[K][1], sizeof be_ep[K][0]) && memcmp(&be_ep[K2][0], &be_ep[K2][1], sizeof be_ep[K2][0]) &&
               gmrt.lock[(K * 64u + ST) / 8u]);

    /* (a) the export under one token */
    rc = sb_export(rec, &e, &r);
    check_("(a) BE_GET STATUS, three META slices and END under one token", rc == 0);
    memcpy(act, be_act, sizeof act);
    memcpy(ep, be_ep, sizeof ep);
    memcpy(keep, gmrt.lock, sizeof keep);
    check_("(a) the record: MOVE byte 10 is 150 (0x96), K POS 37 / ON 1, K2 POS 37 / ON 0", rec[10] == 0x96u && rec[po + 2u * K] == 37u &&
               rec[po + 2u * K + 1u] == 1u && rec[po + 2u * K2] == 37u && rec[po + 2u * K2 + 1u] == 0u);
    check_("(a) the record's transfer CRC is the zlib one", be_crc32(0, rec, BE_SESSION_LEN) == SB_XFER);
    {
        FILE *d = getenv("SB_DUMP") ? fopen(getenv("SB_DUMP"), "wb") : 0;   /* (how the zlib constants above were taken) */
        if (d) {
            fwrite(rec, 1, sizeof rec, d);
            fclose(d);
        }
    }

    /* (b) the live state moves away from it: each write changes its bytes and the token */
    cur_name = "bundle (b)";
    run("MOVE 150 -> 40", 1, sb_move_40);
    run("POS 37 -> 50", 1, sb_pos_50);
    run("ON -> OFF", 1, sb_on_off);
    run("a step, by the editor", 1, editor_steps_other);
    run("a recipe field (TIMBRE CURVE)", 1, recipe_curve);
    check_("(b) MOVE 40, POS 50, OFF now", be_move == 40u && be_mpos[K] == 50u && be_mon[K] == 0u);
    be_sx_token(&e1, &r1);
    check_("(b) the revision advanced past the export's", e1 == e && r1 > r);

    cur_name = "bundle (e)";
    /* (e) an invalid import is refused whole: the live state and the revision as they were */
    memcpy(bad, rec, sizeof bad);
    bad[300] ^= 0x04u;                                     /* one payload bit, the transfer CRC of the original */
    sb_snap(&s0);
    rc = sb_import(bad, SB_XFER, &ch);
    sb_snap(&s1);
    check_("(e) a flipped payload bit: COMMIT refused (BAD CRC)", rc == SB_RC(ED_E_REFUSED, ED_D_CRC));
    check_("(e) ... nothing applied: live state, export bytes and token as before", !memcmp(&s0, &s1, sizeof s0));
    memcpy(bad, rec, sizeof bad);
    bad[10] = 201;
    sb_seal(bad, SB_201_EMB);
    sb_snap(&s0);
    rc = sb_import(bad, SB_201_XFER, &ch);
    sb_snap(&s1);
    check_("(e) MOVE 201 with valid CRCs: COMMIT refused (INVALID SESSION)", rc == SB_RC(ED_E_REFUSED, ED_D_INVALID));
    check_("(e) ... nothing applied: live state, export bytes and token as before", !memcmp(&s0, &s1, sizeof s0));

    cur_name = "bundle (c)";
    /* (c) the first export imported back: a new export is byte for byte the first */
    be_sx_token(&e, &r);
    rc = sb_import(rec, SB_XFER, &ch);
    be_sx_token(&e1, &r1);
    check_("(c) BE_SET BEGIN / DATA / COMMIT of the first export: ok, changed, the revision once", rc == 0 && ch == 1 && e1 == e && r1 == r + 1u);
    rc = sb_export(back, &e, &r);
    check_("(c) a new BE_GET is byte-identical to the first export", rc == 0 && !memcmp(back, rec, sizeof rec));
    check_("(c) live: MOVE 150, K POS 37 ON, K2 POS 37 OFF, endpoints, recipes, KEEP as exported",
           be_move == 150u && be_mpos[K] == 37u && be_mon[K] == 1u && be_mpos[K2] == 37u && be_mon[K2] == 0u &&
               !memcmp(be_ep, ep, sizeof ep) && !memcmp(be_act, act, sizeof act) && !memcmp(gmrt.lock, keep, sizeof keep));

    cur_name = "bundle (f)";
    /* (f) the identical record again is a no-op; a MOVE-only difference applies once */
    be_sx_token(&e, &r);
    rc = sb_import(rec, SB_XFER, &ch);
    be_sx_token(&e1, &r1);
    check_("(f) re-importing the identical record: ok, unchanged, the revision as it was", rc == 0 && ch == 0 && e1 == e && r1 == r);
    memcpy(bad, rec, sizeof bad);
    bad[10] = 80;
    sb_seal(bad, SB_80_EMB);
    rc = sb_import(bad, SB_80_XFER, &ch);
    be_sx_token(&e1, &r1);
    check_("(f) a MOVE-only difference (80): ok, changed, the revision once, MOVE 80", rc == 0 && ch == 1 && e1 == e && r1 == r + 1u && be_move == 80u);
    rc = sb_export(back, &e, &r);
    check_("(f) ... the export is that record", rc == 0 && !memcmp(back, bad, sizeof bad));

    cur_name = "bundle (d)";
    /* (d) a live MOVE edit between export pieces: the continuing read is STALE, never a mix */
    sb_status(&e, &r, &i);
    rc = sb_piece(e, r, 0, back);
    check_("(d) the first META slice under the token", rc == 0);
    run("a live MOVE edit between the pieces", 1, sb_move_60);
    check_("(d) the next META slice is STALE (rc 5, CHANGED)", sb_piece(e, r, ED_PIECE, back) == SB_RC(ED_E_STALE, ED_D_CHANGED));
    sb_req(ED_BE_GET, ED_BE_END);
    sb_tok(e, r);
    check_("(d) END on the old token is STALE", sb_ask() == SB_RC(ED_E_STALE, ED_D_CHANGED));
    usb.config = 0;
    cur_name = "switch";
}
static void switch_tests(void)                             /* (last: the loaded project is another one afterwards) */
{
    staged_switch_case("paste step, real slot switch after the last lock", 0, 3);
    staged_switch_case("clipboard step, real slot switch after the last lock", 1, 3);
    staged_switch_case("paste step, real slot switch just before it", 0, 1);
    staged_switch_case("clipboard step, real slot switch just before it", 1, 1);
}
int main(void)
{
    resting_tests();
    motion_tests();
    step_tests();
    lock_tests();
    sound_tests();
    engine_tests();
    context_tests();
    playback_tests();
    token_tests();
    snap_tests();
    one_bump_case();
    bundle_tests();
    switch_tests();
    dup_guard_case();
    printf("test_be_revision: %d/%d ok\n", total - fails, total);
    return fails ? 1 : 0;
}
