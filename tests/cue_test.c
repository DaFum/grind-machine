/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* Live cue, variations, FILL, slot copy (spec docs/superpowers/specs/2026-10-26-cue-variations-fill-copy-design.md):
 * the variations' persistence (their flash objects, the record's link, flash as the truth after a reset), the RAM
 * model (write-back, unsaved marks, park), the cue engine and the slot copy, with the firmware's real code on a host
 * flash (tests/flash_host.h), built with ASan + UBSan. */
#define FELUCCA_FLASH 1
#include <stdint.h>
static uint8_t hflash[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)hflash + 0xA0000u + (k) * 0x14000u)
#define VAR_XIP(off) ((const void *)(hflash + (off)))
#include "ui_host.h"

static int fails;
static int fail_line;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        fails++;
        if (fail_line)
            printf("     (first failed at line %d)\n", fail_line);
    }
    fail_line = 0;
    return ok;
}

#define OK(e) do { uint32_t ok_ = (e) ? 1u : 0u; if (!ok_ && !fail_line) fail_line = __LINE__; ok &= ok_; } while (0)
static uint32_t rs = 1;
static uint32_t rnd(void) { return rs = rs * 1664525u + 1013904223u; }
static void rfill(void *p, uint32_t n)
{
    uint8_t *b = p;
    while (n--)
        *b++ = (uint8_t)(rnd() >> 24);
}

/* ---- helpers */
static step_t VS[NTRK][NSTEP], VR[NTRK][NSTEP];
static int16_t VTM[NTRK][4], VTR[NTRK][4];
static const step_t *VSP[NTRK];
static step_t *VRP[NTRK];
static void vptrs(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        VSP[k] = VS[k];
        VRP[k] = VR[k];
    }
}
static void var_make(uint32_t seed, uint32_t per_mille)   /* VS / VTM: a variation's content */
{
    uint32_t k, i;
    rs = seed;
    memset(VS, 0, sizeof VS);
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < NSTEP; i++)
            if ((rnd() >> 8) % 1000u < per_mille) {
                VS[k][i].on = 1;
                VS[k][i].acc = (rnd() >> 9) & 1u;
                VS[k][i].rat = (rnd() >> 9) & 3u;
                VS[k][i].nt = (int8_t)((rnd() >> 8) % 24u);
            }
        VTM[k][0] = (int16_t)(1u + (seed + k) % 64u);
        VTM[k][1] = (int16_t)((seed + k) % 10u);
        VTM[k][2] = (int16_t)((seed * 3u + k) % 101u);
        VTM[k][3] = 0;
    }
}
static int var_is(const var_bank_t *b, uint32_t v)   /* variation v of b decodes to VS / VTM */
{
    uint32_t k, i;
    if (var_get(b, v, VRP, VTR) != 1 || memcmp(VTM, VTR, sizeof VTM))
        return 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NSTEP; i++)
            if (memcmp(&VS[k][i], &VR[k][i], sizeof(step_t)))
                return 0;
    return 1;
}
static void wipe_ram(void)                            /* a power cycle's RAM: .noinit slots gone, .bss zero */
{
    memset(&mo, 0, sizeof mo);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(lk_slot, 0, sizeof lk_slot);
    memset(var_buf, 0, sizeof var_buf);
    memset(var_who, 0, sizeof var_who);
    var_play = 0;
    var_dirty = 0;
    var_lost = 0;
    lk_lost = 0;
    persist_note = 0;
}
static void fresh(void)                               /* nothing in flash, booted */
{
    memset(hflash, 0xFF, sizeof hflash);
    host_init();
    memset(&ui, 0, sizeof ui);
    wipe_ram();
    host_nflog = 0;
    persist_boot();
}
static uint32_t power_on(void)                        /* main.c's boot after a power cycle (.noinit random) */
{
    uint32_t irq;
    rfill(&settings, sizeof settings);
    rfill(proj_slot, sizeof proj_slot);
    memset(&song, 0, sizeof song);
    memset(trk, 0, sizeof trk);
    memset(&ui, 0, sizeof ui);
    memset(&mo, 0, sizeof mo);
    memset(&chain, 0, sizeof chain);
    memset(var_buf, 0, sizeof var_buf);
    memset(var_who, 0, sizeof var_who);
    var_play = 0;
    var_dirty = 0;
    var_lost = 0;
    transport_req = 0;
    persist_boot();
    settings_init();
    panel_init();
    fm1_in.buttons = 0;
    irq = host_irq_on;
    drum_boot_init();
    return host_irq_on - irq;
}
static int all_writes_in_map(void)
{
    uint32_t i, ok = host_nflog <= HOST_NFLOG;
    for (i = 0; ok && i < host_nflog; i++)
        ok &= host_fl_in_map(host_flog[i].off, host_flog[i].n);
    return (int)ok;
}
static var_bank_t *live_bank(void) { return &var_buf[var_play]; }
static const var_bank_t *flash_bank(uint32_t slot)   /* the current copy of slot's variation object (or 0) */
{
    st_hdr_t h;
    int c = st_current(OBJ_VAR0 + slot, &h);
    return c < 0 ? 0 : (const var_bank_t *)(hflash + st_sector(OBJ_VAR0 + slot, (uint32_t)c) + ST_PAYLOAD_OFF);
}

/* ---- Task 3: persistence */
static void var_save_load_round_trip(void)
{
    uint32_t ok;
    const var_bank_t *f;
    fresh();
    project_save(0);                                  /* A exists (its variations empty) */
    ok = var_who[var_play] == 1u;
    var_make(31, 300);
    ok &= var_put(live_bank(), 3, VSP, VTM) == 0;
    project_save(0);
    f = flash_bank(0);
    ok &= f && proj_slot[0].var_link == var_link_of(f) && proj_slot[0].var_len == 8u + f->used;
    wipe_ram();
    persist_boot();
    project_load(0);
    ok &= str_eq(ui.msg, "LOADED") && var_who[var_play] == 1u && var_is(live_bank(), 3) &&
          var_mask(live_bank()) == 1u << 3;
    check("variations: saved with SAVE (their object, then the lock bank, then the record linking both); loaded with "
          "LOAD after a power cycle", (int)ok);
}
/* Review Focus 1: a SAVE torn at any erase / program: the record, the lock bank and the variations of one save */
#if GRIND_NATIVE
static void var_two_torn_saves_keep_triple(void)
{
    const uint32_t slot = 1u, key = lk_key(0, 4, P_E1);
    uint32_t attempt;
    int ok = 1;
    fresh();
    project_save(slot);
    trk[0].step[3].on = 1;
    lk_put(&mo.b, key, 100, 1);
    var_make(41, 200);
    var_put(live_bank(), 2, VSP, VTM);
    project_save(slot);

    for (attempt = 0; attempt < 3u; attempt++) {
        uint32_t first_record_op;
        int i;
        trk[0].step[3].on = 0;
        lk_put(&mo.b, key, 50 - (int)attempt, 1);
        var_make(42u + attempt, 300);
        var_put(live_bank(), 2, VSP, VTM);
        first_record_op = 4u + (8u + live_bank()->used + 255u) / 256u + (sizeof(lk_bank_t) + 255u) / 256u;
        host_nflog = 0;
        if (attempt < 2u)                            /* both banks commit, then the project erase fails */
            host_fail_at = (int)first_record_op;
        project_save(slot);
        OK(str_eq(ui.msg, attempt < 2u ? "SAVE ERROR" : "SAVED"));
        if (attempt < 2u) {
            uint32_t project_a = st_sector(OBJ_PROJECT0 + slot, 0);
            OK(host_nflog == first_record_op + 1u && host_flog[first_record_op].erase &&
               (host_flog[first_record_op].off - project_a) < 2u * ST_SECTOR);
        }
        host_fail_at = -1;
        wipe_ram();
        host_init();
        persist_boot();
        project_load(slot);
        i = lk_find(&mo.b, key, 1);
        OK(!lk_lost && !var_lost && i >= 0);
        OK(trk[0].step[3].on == (attempt < 2u));
        OK(i >= 0 && mo.b.val[i] == (attempt < 2u ? 100 : 48));
        var_make(attempt < 2u ? 41u : 44u, attempt < 2u ? 200u : 300u);
        OK(var_is(live_bank(), 2));
    }
    check("SAVE: two power losses after both banks commit preserve the linked project, then retry succeeds", ok);
}
#endif

static void var_torn_keeps_triple(void)
{
    uint32_t n, i, ok = 1, olds = 0, news = 0;   /* (both seen: the tear points cover the whole save) */
    fresh();
    trk[0].p[P_E1] = 11;
    lk_put(&mo.b, lk_key(0, 4, P_E1), 100, 1);
    project_save(1);                                  /* the old triple */
    var_make(41, 200);
    var_put(live_bank(), 2, VSP, VTM);
    project_save(1);
    host_nflog = 0;                                   /* count one save's ops: the new triple */
    trk[0].p[P_E1] = 22;
    lk_put(&mo.b, lk_key(0, 4, P_E1), 50, 1);
    var_make(42, 300);
    var_put(live_bank(), 2, VSP, VTM);
    {
        static uint8_t keep[0x100000];
        static var_bank_t lb;
        static lk_bank_t mb;
        static project_t ps[4];
        int16_t e1 = trk[0].p[P_E1];
        memcpy(keep, hflash, sizeof keep);
        lb = *live_bank();
        mb = mo.b;
        memcpy(ps, proj_slot, sizeof ps);
        project_save(1);
        n = host_nflog;
        for (i = 0; i <= n; i++) {                   /* (n: no failure, the new triple) */
            int r;
            memcpy(hflash, keep, sizeof keep);       /* back to the old triple, the same live state */
            memcpy(proj_slot, ps, sizeof ps);
            *live_bank() = lb;
            var_who[var_play] = 2;
            mo.b = mb;
            trk[0].p[P_E1] = e1;
            host_fail_at = (int)i;
            project_save(1);
            host_fail_at = -1;
            wipe_ram();
            host_init();
            persist_boot();
            project_load(1);
            r = lk_find(&mo.b, lk_key(0, 4, P_E1), 1);
            if (trk[0].p[P_E1] == 11 && r >= 0 && mo.b.val[r] == 100) {
                var_make(41, 200);
                ok &= var_is(live_bank(), 2) && !var_lost && str_eq(ui.msg, "LOADED");
                olds++;
            } else if (trk[0].p[P_E1] == 22 && r >= 0 && mo.b.val[r] == 50) {
                var_make(42, 300);
                ok &= var_is(live_bank(), 2) && !var_lost && str_eq(ui.msg, "LOADED");
                news++;
            } else {
                ok = 0;
            }
            if (!ok) {
                printf("     torn at op %u of %u: E1 %d, msg %s\n", i, n, trk[0].p[P_E1], ui.msg);
                break;
            }
        }
    }
    if (!(n > 20u && olds && news))
        printf("     torn: ops %u old %u new %u\n", n, olds, news);
    check("variations: a SAVE torn at any of its erases / programs loads the old or the new record, lock bank and "
          "variations together, never mixed", ok && n > 20u && olds && news && host_fl_stray == 0);
}
static void var_old_record_empty(void)
{
    uint32_t ok;
    project_t p;
    fresh();
    project_save(2);
    p = proj_slot[2];                                 /* as 0.24.0 saved it: the reserved bytes 0, no variations */
    p.var_link = 0;
    p.var_len = 0;
    p.sum = proj_sum(&p);
    st_save(OBJ_PROJECT0 + 2u, &p, sizeof p);
    wipe_ram();
    persist_boot();
    project_load(2);
    ok = str_eq(ui.msg, "LOADED") && var_mask(live_bank()) == 0u && !var_lost && !(persist_note & PN_VARS) &&
         var_who[var_play] == 3u;
    check("variations: a 0.24.0 record (no variation link) loads, variations 2..8 empty, nothing lost", (int)ok);
}
static void usr_image(uint32_t at, uint32_t data_len) /* an upstream-style user sample slot longer than 48 KiB */
{
    smp_user_hdr_t h;
    uint32_t i;
    memset(&h, 0, sizeof h);
    h.magic = SMP_USER_MAGIC;
    h.version = 1;
    h.nz = 3;
    memcpy(h.name, "BIGLOOP", 7);
    h.data_len = data_len;
    for (i = 0; i < 3u; i++) {
        smp_zone_t *z = &h.zone[i];
        z->off = i == 0 ? 0x100u : i == 1 ? 0xB000u : 0xC000u;
        z->n = i == 0 ? 0x2000u : i == 1 ? 0x4000u : 0x1000u;
        z->le = z->n - 1u;
        z->rate = 1u << 16;
        z->hi = 127;
    }
    rfill(hflash + at + 512u, 0x14000u - 512u);
    memcpy(hflash + at, &h, sizeof h);
}
static void var_upload_over_vars(void)
{
    uint32_t s, f, ok = 1, n2 = 0, nlost = 0, order = 1;
    char last[32] = "";
    fresh();
    for (s = 0; s < 4u; s++) {
        memset(&mo.b, 0, sizeof mo.b);
        lk_put(&mo.b, lk_key(s, 4, P_E1), (int32_t)(10u + s), 1);
        project_save(s);
        var_make(50 + s, 100);
        var_put(live_bank(), 1, VSP, VTM);
        project_save(s);
    }
    rs = 81;
    usr_image(0xB4000u, 0x13E00u);                    /* over 0xB4000..0xC7FFF: the variations too */
    host_nflog = 0;
    power_on();                                       /* (the last project, D, loads) */
    ok &= usr_nz[1] == 2 && (persist_note & PN_VARS) && var_lost == 0x0Fu && var_mask(live_bank()) == 0u &&
          mo.b.count == 1u && all_writes_in_map();
    for (f = 0; f < 200u; f++) {
        ui_frame();
        if (ui.msg_t && !str_eq(ui.msg, last)) {
            snprintf(last, sizeof last, "%s", ui.msg);
            if (str_eq(ui.msg, "USR2 SHORTENED TO 48K"))
                n2++;
            if (str_eq(ui.msg, "VARIATIONS LOST")) {
                nlost++;
                order &= n2 == 1u;
            }
        }
    }
    ok &= n2 == 1u && nlost == 1u && order;
    project_load(1);
    ok &= str_eq(ui.msg, "LOADED") && mo.b.count == 1u && var_mask(live_bank()) == 0u;
    if (!ok)
        printf("     usr2 over variations: nz %u note %u lost %x mask %x count %u n2 %u nlost %u msg %s\n", usr_nz[1],
               persist_note, var_lost, var_mask(live_bank()), mo.b.count, n2, nlost, ui.msg);
    check("variations: an 80 KiB USR2 over them: shortened, the projects and their locks load, variations empty, "
          "VARIATIONS LOST once after the USR2 note", (int)ok);
}
static void flash_is_truth_after_reset(void)
{
    static project_t want;
    uint32_t ok;
    fresh();
    trk[2].step[5].on = 1;
    project_save(1);
    want = proj_slot[1];
    proj_slot[1].t[2].step[5].on = 0;                 /* RAM changed (as a write-back will), its sum redone */
    proj_slot[1].t[2].step[9].on = 1;
    proj_slot[1].sum = proj_sum(&proj_slot[1]);
    host_init();
    persist_boot();                                   /* a reset: .noinit kept */
    ok = !memcmp(&proj_slot[1], &want, sizeof want);
    check("flash is the truth: after a reset every slot is its flash record again (RAM edits gone)", (int)ok);
}
static void var_writes_in_map(void)
{
    uint32_t s, c, i, ok = 1;
    fresh();
    for (s = 0; s < 4u; s++) {
        project_save(s);
        for (i = 1; i <= 2u; i++) {
            var_make(60 + s * 4u + i, 1000);      /* dense: 1634 B each */
            var_put(live_bank(), i, VSP, VTM);
        }
        project_save(s);
        project_save(s);
    }
    project_rename(2, "MAPPED");
    ok &= all_writes_in_map() && host_fl_stray == 0 && host_nflog > 40u;
    for (i = 0; i < host_nflog && i < HOST_NFLOG; i++)
        if (host_flog[i].off >= 0xB5000u && host_flog[i].off < 0xD4000u)
            ok &= host_flog[i].off >= 0xC0000u && host_flog[i].off + host_flog[i].n <= 0xC8000u;
    for (s = 0; s < 4u; s++)
        for (c = 0; c < 2u; c++)
            for (i = 0xF00u; i < 0x1000u; i++)
                ok &= hflash[st_sector(OBJ_VAR0 + s, c) + i] == 0xFFu;
    check("variations: boot, saves with dense variations and a rename write only inside the map (the variations "
          "inside 0xC0000..0xC7FFF); every variation sector's +0xF00.. erased", (int)ok);
}
static void var_blocked_refuses(void)
{
    uint32_t ok, i, f;
    memset(hflash, 0xFF, sizeof hflash);
    rs = 82;
    usr_image(0xB4000u, 0x13E00u);
    host_fail_at = 0;                                 /* the USR2 clamp's erase fails */
    power_on();
    host_fail_at = -1;
    ok = var_blocked == 1u;
    for (f = 0; f < 60u; f++)
        ui_frame();
    host_nflog = 0;
    project_save(0);
    ok &= str_eq(ui.msg, "USR2 ERROR: NO SAVE") && host_nflog == 0u;
    project_rename(0, "NOPE");
    for (i = 0; i < host_nflog && i < HOST_NFLOG; i++)
        ok &= !(host_flog[i].off >= 0xC0000u && host_flog[i].off < 0xC8000u);
    check("variations: a failed USR2 clamp: SAVE says USR2 ERROR: NO SAVE and writes nothing that boot", (int)ok);
}

/* ---- Task 4: the RAM model (write-back, unsaved marks, park, LOAD / SAVE-as / RENAME) */
static void four_slots(void)                          /* A..D saved, each its own LEVEL and a step; A loaded */
{
    uint32_t s;
    fresh();
    for (s = 0; s < 4u; s++) {
        trk[0].p[P_LEVEL] = (int16_t)(10 + 10 * (int32_t)s);
        memset(trk[1].step, 0, sizeof trk[1].step);
        trk[1].step[s].on = 1;
        chain.name[0] = (char)('A' + s);
        chain.name[1] = 0;
        project_save(s);
    }
    project_load(0);
    host_nflog = 0;
}
static int image_is_flash(uint32_t s)                 /* RAM image = the flash record, byte for byte */
{
    static project_t f;
    return st_load(OBJ_PROJECT0 + s, &f, sizeof f) == (int)sizeof f && !memcmp(&f, &proj_slot[s], sizeof f);
}
static void writeback_keeps_edits(void)
{
    uint32_t ok;
    four_slots();
    trk[3].step[7].on = 1;
    trk[2].p[P_LEVEL] = 77;
    ok = slot_dirty(0) && !(proj_dirty & 1u);
    ok &= proj_writeback() == 0;
    ok &= proj_slot[0].t[3].step[7].on == 1u && proj_slot[0].t[2].p[P_LEVEL] == 77 && proj_ok(&proj_slot[0]);
    ok &= (proj_dirty & 1u) && slot_dirty(0) && host_nflog == 0u && !image_is_flash(0);
    check("RAM model: a write-back puts the live edits (a step, a knob) into the loaded slot's image, marks it, no "
          "flash op", (int)ok);
}
static void writeback_rest_values(void)
{
    static track_t tk[NTRK];
    int16_t e0, e1;
    uint32_t ok, i;
    four_slots();
    trk[0].step[0].on = 1;
    trk[0].p[P_E0] = 40;
    trk[0].p[P_E1] = 41;
    motion_add(0, 0, P_E0, 100);                      /* motion moves E0 at step 0 */
    motion_set_play(0, 1);
    lock_set(0, 0, P_E1, 50);                         /* a lock on step 0 */
    transport_req = 1;
    for (i = 0; i < 4u; i++)
        render_mix(0, 0, CTL);
    ok = song.playing && trk[0].p[P_E0] != 40 && trk[0].p[P_E1] == 50;   /* both held now */
    memcpy(tk, trk, sizeof tk);
    {                                                 /* what STOP leaves, on a copy */
        static typeof(mo) mk;
        mk = mo;
        motion_end();
        e0 = trk[0].p[P_E0];
        e1 = trk[0].p[P_E1];
        mo = mk;
        memcpy(trk, tk, sizeof tk);
    }
    ok &= proj_writeback() == 0 && proj_slot[0].t[0].p[P_E0] == e0 && proj_slot[0].t[0].p[P_E1] == e1 && e0 == 40 &&
          e1 == 41 && trk[0].p[P_E0] != 40;
    if (!ok)
        printf("     rest: playing %u E0 %d E1 %d stop-left %d %d image %d %d\n", song.playing, trk[0].p[P_E0],
               trk[0].p[P_E1], e0, e1, proj_slot[0].t[0].p[P_E0], proj_slot[0].t[0].p[P_E1]);
    transport_req = 2;
    render_mix(0, 0, CTL);
    check("RAM model: a write-back while playing stores the knobs at rest (motion's base, a held lock's value under "
          "it), not what they play now", (int)ok);
}
static void writeback_var_not_record(void)
{
    static step_t want1[NTRK][NSTEP];
    uint32_t ok, k;
    four_slots();
    for (k = 0; k < NTRK; k++)
        memcpy(want1[k], proj_slot[0].t[k].step, sizeof want1[k]);
    var_cur = 2;                                      /* playing variation 3: the live steps are its own */
    memset(trk[4].step, 0, sizeof trk[4].step);
    trk[4].step[9].on = 1;
    trk[4].p[P_SLEN] = 12;
    ok = proj_writeback() == 0;
    for (k = 0; k < NTRK; k++)
        ok &= !memcmp(want1[k], proj_slot[0].t[k].step, sizeof want1[k]);
    ok &= proj_slot[0].t[4].p[P_SLEN] == 16 && var_get(live_bank(), 2, VRP, VTR) == 1 && VR[4][9].on == 1u &&
          VTR[4][0] == 12 && (var_dirty & 1u);
    var_cur = 0;
    check("RAM model: playing variation 3, a write-back packs the live steps and LEN into variation 3, the record "
          "keeps variation 1's", (int)ok);
}
static void load_dirty_asks(void)
{
    static project_t want;
    uint32_t ok;
    four_slots();
    project_load(1);
    trk[5].step[3].on = 1;                            /* B edited */
    project_load(0);                                  /* (B written back: dirty) */
    ok = slot_dirty(1) && !ui.confirm && trk[0].p[P_LEVEL] == 10;
    ui.msg[0] = 0;
    project_load(1);
    ok &= ui.confirm == CONFIRM_DISCARD && ui.confirm_trk == 1u && trk[0].p[P_LEVEL] == 10 && !str_eq(ui.msg, "LOADED");
    release_all();
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    ok &= !ui.confirm && trk[0].p[P_LEVEL] == 10 && slot_dirty(1);
    project_load(1);
    ok &= ui.confirm == CONFIRM_DISCARD;
    press(B_OCTUP);
    ui_frame();
    release_all();
    st_load(OBJ_PROJECT0 + 1u, &want, sizeof want);
    ok &= !ui.confirm && !memcmp(&want, &proj_slot[1], sizeof want) && trk[0].p[P_LEVEL] == 20 &&
          !trk[5].step[3].on && str_eq(ui.msg, "LOADED") && !slot_dirty(1);
    if (!ok)
        printf("     discard: confirm %u level %d step %u msg %s dirty %d same %d\n", ui.confirm, trk[0].p[P_LEVEL],
               trk[5].step[3].on, ui.msg, slot_dirty(1), !memcmp(&want, &proj_slot[1], sizeof want));
    check("RAM model: LOAD of an edited slot asks DISCARD EDITS? (NO: nothing; YES: its flash version loads)", (int)ok);
}
static void load_other_writes_back(void)
{
    uint32_t ok;
    four_slots();
    trk[6].step[11].on = 1;
    project_load(1);
    ok = !ui.confirm && str_eq(ui.msg, "LOADED") && trk[0].p[P_LEVEL] == 20 && proj_slot[0].t[6].step[11].on &&
         slot_dirty(0) && !slot_dirty(1) && host_nflog == 0u;
    project_load(0);
    ok &= ui.confirm == CONFIRM_DISCARD;
    ui.confirm = 0;
    check("RAM model: LOAD of another slot writes the loaded one's edits back first (no question); LOAD of it then asks",
          (int)ok);
}
static void load_park_full_refused(void)
{
    uint32_t ok;
    four_slots();
    project_load(2);                                  /* C: an edit in variation 2 */
    var_cur = 1;
    trk[2].step[2].on = 1;
    project_load(0);                                  /* (C's variations parked, unsaved) */
    ok = str_eq(ui.msg, "LOADED") && var_cur == 0u && (var_dirty & 4u) && var_who[var_play ^ 1u] == 3u;
    var_cur = 1;                                      /* A: an edit in variation 2 */
    trk[3].step[3].on = 1;
    project_load(1);
    ok &= str_eq(ui.msg, "SAVE C FIRST") && trk[0].p[P_LEVEL] == 10 && var_cur == 1u && trk[3].step[3].on &&
          var_who[var_play] == 1u && var_who[var_play ^ 1u] == 3u;
    var_cur = 0;
    check("RAM model: leaving a slot with unsaved variations while the park holds another's: SAVE C FIRST, nothing "
          "loads", (int)ok);
}
static void save_as_moves_edits(void)
{
    static project_t f;
    const var_bank_t *fb;
    uint32_t ok;
    four_slots();
    trk[2].p[P_LEVEL] = 99;                           /* A: a knob, and variation 2 */
    var_cur = 1;
    memset(trk[7].step, 0, sizeof trk[7].step);
    trk[7].step[15].on = 1;
    project_save(1);                                  /* SAVE to B: "save as" */
    st_load(OBJ_PROJECT0 + 1u, &f, sizeof f);
    fb = flash_bank(1);
    ok = str_eq(ui.msg, "SAVED") && f.t[2].p[P_LEVEL] == 99 && f.t[0].p[P_LEVEL] == 10 && f.t[1].step[0].on &&
         !f.t[7].step[15].on && fb && var_get(fb, 1, VRP, VTR) == 1 && VR[7][15].on == 1u && f.var_len;
    ok &= image_is_flash(0) && !slot_dirty(0) && !slot_dirty(1) && chain.from == 2u && var_who[var_play] == 2u;
    var_cur = 0;
    check("RAM model: SAVE to another slot stores the live state and variations there; the old slot is its flash "
          "version again", (int)ok);
}
static void rename_dirty_ram_only(void)
{
    char b[NAME_LEN + 1u];
    uint32_t ok;
    four_slots();
    project_load(1);
    trk[5].step[5].on = 1;
    project_load(0);                                  /* B dirty (written back) */
    host_nflog = 0;
    project_rename(1, "NEWB");
    ok = host_nflog == 0u && str_eq(ui.msg, "RENAMED (SAVE TO KEEP)") && project_name(1, b) && str_eq(b, "NEWB");
    project_rename(2, "NEWC");
    ok &= host_nflog > 0u && str_eq(ui.msg, "RENAMED") && image_is_flash(2);
    check("RAM model: RENAME of an edited slot renames it in RAM only (RENAMED (SAVE TO KEEP)); a clean one is written",
          (int)ok);
}
static void slot_dirty_marks(void)
{
    uint32_t ok;
    four_slots();
    ok = !slot_dirty(0) && !slot_dirty(1);
    trk[0].p[P_PAN] = 33;
    ok &= slot_dirty(0);                              /* a live edit */
    project_load(1);
    ok &= slot_dirty(0) && !slot_dirty(1);            /* written back */
    var_cur = 1;
    trk[1].step[40].on = 1;
    project_load(3);
    ok &= slot_dirty(1) && var_who[var_play ^ 1u] == 2u;   /* parked */
    project_load(1);                                  /* (asks) */
    ui.confirm = 0;
    project_discard(1);
    ok &= !slot_dirty(1) && image_is_flash(1) && var_who[var_play ^ 1u] != 2u;
    trk[2].p[P_PAN] = 5;
    ok &= slot_dirty(3);
    project_save(3);
    ok &= !slot_dirty(3) && slot_dirty(0);
    project_discard(0);
    ok &= !slot_dirty(0) && image_is_flash(0);
    var_cur = 0;
    check("RAM model: the unsaved mark: a live edit, a written-back slot, a parked one; gone after SAVE and DISCARD",
          (int)ok);
}

/* ---- Task 5: the cue engine (queue, boundary, switch, declick) */
static uint32_t now_s;                                /* samples rendered since play() */
static int32_t OL[CTL], OR_[CTL];
static void run_blk(void)
{
    render_mix(OL, OR_, CTL);
    now_s += CTL;
}
static void play(void)
{
    transport_req = 1;
    now_s = 0;
    run_blk();
}
static void stop(void)
{
    transport_req = 2;
    run_blk();
}
static void pattern_slot(uint32_t len, uint32_t div)  /* A: track 0 LEN len, step 0 on; track 1 one step shorter, step 0
                                                       * on; the rest off; saved; variation 2: track 0 step 1, track 1
                                                       * step 0; A loaded */
{
    uint32_t k;
    four_slots();
    for (k = 0; k < NTRK; k++) {
        memset(trk[k].step, 0, sizeof trk[k].step);
        trk[k].p[P_SLEN] = (int16_t)len;
        trk[k].p[P_SDIV] = (int16_t)div;
        trk[k].p[P_SSWING] = 0;
        trk[k].p[P_SRC] = 0;
    }
    trk[1].p[P_SLEN] = (int16_t)(len > 1u ? len - 1u : 1u);
    trk[0].step[0].on = 1;
    trk[1].step[0].on = 1;
    project_save(0);
    memset(VS, 0, sizeof VS);
    for (k = 0; k < NTRK; k++) {
        VTM[k][0] = trk[k].p[P_SLEN];
        VTM[k][1] = (int16_t)div;
        VTM[k][2] = 0;
        VTM[k][3] = 0;
    }
    VS[0][1].on = 1;
    VS[1][0].on = 1;
    var_put(live_bank(), 1, VSP, VTM);
    project_save(0);
    host_nflog = 0;
}
typedef struct { uint32_t pos, idx, cnt, rem, par; } seqst_t;
static seqst_t seqst(uint32_t k)
{
    seqst_t q;
    q.pos = trk[k].seq_pos;
    q.idx = trk[k].seq_idx;
    q.cnt = trk[k].seq_cnt % (uint32_t)trk[k].p[P_SLEN];
    q.rem = trk[k].seq_rem;
    q.par = (trk[k].seq_cnt ^ trk[k].seq_par) & 1u;
    return q;
}
static int seq_same(seqst_t a, seqst_t b) { return a.pos == b.pos && a.idx == b.idx && a.cnt == b.cnt && a.rem == b.rem && a.par == b.par; }
static int cue_boundary_case(uint32_t len, uint32_t div)
{
    uint32_t wrap_at = 0, sw_at = 0, t_end, a0, hits0 = 0, hit_bound = 0, hit_next = 0, ok = 1;
    seqst_t r0, r1;
    pattern_slot(len, div);
    play();                                           /* the plain loop: where its second pattern starts */
    while (!wrap_at && now_s < 40u * FS) {
        run_blk();
        if (trk[0].seq_cnt == len)
            wrap_at = now_s;                          /* (the block ending at now_s holds the boundary) */
    }
    t_end = wrap_at + 3u * div_samples(div) + 777u;
    while (now_s < t_end)
        run_blk();
    r0 = seqst(0);
    r1 = seqst(1);
    stop();
    play();
    a0 = hit_age(&trk[0]);
    while (now_s < wrap_at / 2u)
        run_blk();
    OK(cue_var(1) == 0 && cue.q_var == 2u && var_cur == 0u);   /* mid pattern */
    while (now_s < t_end) {
        uint32_t was = var_cur;
        run_blk();
        cue_poll();
        if (hit_age(&trk[0]) != a0) {
            a0 = hit_age(&trk[0]);
            if (!was && var_cur)
                hit_bound++;                          /* a hit in the switch block */
            else if (var_cur)
                hit_next++;
            else
                hits0++;
        }
        if (!was && var_cur)
            sw_at = now_s;
    }
    OK(sw_at == wrap_at && var_cur == 1u && seq_same(seqst(0), r0) && trk[1].seq_cnt == trk[0].seq_cnt &&
          trk[1].seq_rem == trk[0].seq_rem);           /* (every track from its step 0 at the boundary, together) */
    OK(hits0 == 0u && hit_bound == 0u && hit_next == 1u);   /* (variation 1's step 0 was PLAY's block) none on the
                                                       * boundary (variation 2's step 0 is off), its step 1 after */
    (void)r1;
    stop();
    if (!ok)
        printf("     LEN %u DIV %u: switch at %u (boundary block %u), var %u, hits %u / %u / %u, same %d %d\n", len, div,
               sw_at, wrap_at, var_cur, hits0, hit_bound, hit_next, seq_same(seqst(0), r0), seq_same(seqst(1), r1));
    return (int)ok;
}
static void cue_boundary_lens(void)
{
    uint32_t ok = 1;
    OK((uint32_t)cue_boundary_case(16, 2));
    OK((uint32_t)cue_boundary_case(12, 2));
    OK((uint32_t)cue_boundary_case(7, 4));
    OK((uint32_t)cue_boundary_case(64, 3));
    OK((uint32_t)cue_boundary_case(3, 0));
    check("cue: a queued variation switches exactly at the end of the longest track's pattern (LEN / DIV 16 1/16, 12 "
          "1/16, 7 8T, 64 1/32, 3 1/4; a shorter second track), on the plain loop's grid", (int)ok);
}
static void cue_grid_kept(void)
{
    uint32_t ok = 1, t_end, k;
    seqst_t r[NTRK];
    pattern_slot(16, 2);
    trk[0].p[P_SSWING] = 60;
    trk[1].p[P_SLEN] = 16;
    song.g[G_SWING] = 20;
    project_save(0);
    VTM[0][2] = 60;                                   /* variation 2: the same timing */
    VTM[1][0] = 16;
    t_end = 5u * 4u * 22050u + 999u;                 /* 4 bars after the first boundary (120 BPM) */
    play();
    while (now_s < t_end)
        run_blk();
    for (k = 0; k < 2u; k++)
        r[k] = seqst(k);
    stop();
    var_put(live_bank(), 1, VSP, VTM);                /* (variation 2: the same timing, SWG 0 on track 0) */
    play();
    while (now_s < 4u * 22050u)
        run_blk();
    cue_var(1);
    while (now_s < t_end) {
        run_blk();
        cue_poll();
    }
    for (k = 0; k < 2u; k++)
        OK(seq_same(seqst(k), r[k]));
    OK(var_cur == 1u);
    stop();
    song.g[G_SWING] = 0;
    check("cue: 4 bars after a switch (SWING 60 / 20, 1/16) every step sits where a never-switched loop's does", (int)ok);
}
static void cue_again_now(void)
{
    uint32_t ok = 1, step = div_samples(2), at, sw_at = 0, nb;
    pattern_slot(16, 2);
    play();
    while (now_s < 5u * step + step / 2u)            /* mid step 6 */
        run_blk();
    OK(cue_slot(1) == 0 && cue.q_slot == 2u);
    OK(cue_slot(1) == 0 && cue.now);                /* B again: at the next step */
    nb = 6u * step;                                   /* the next step of any track (all 1/16) */
    at = now_s;
    while (now_s < at + 2u * step) {
        uint32_t was = cue.q_slot;
        run_blk();
        cue_poll();
        if (was && !cue.q_slot && !sw_at)
            sw_at = now_s;
    }
    OK(sw_at && sw_at - CTL < nb + CTL && sw_at >= nb && trk[0].p[P_LEVEL] == 20 && proj_loaded() == 1);
    OK(trk[0].seq_cnt < 3u);                        /* a new pattern from its step 0 */
    stop();
    if (!ok)
        printf("     now: switch block end %u, next step %u, level %d, loaded %d\n", sw_at, nb, trk[0].p[P_LEVEL],
               proj_loaded());
    check("cue: the same slot key again while queued switches at the next step", (int)ok);
}
static void cue_after_tempo_step(void)
{
    uint32_t k, ok;
    pattern_slot(16, 2);
    song.g[G_BPM] = 120;
    song.g[G_SWING] = 0;
    for (k = 0; k < NTRK; k++) {
        trk[k].p[P_SDIV] = 2;
        trk[k].p[P_SSWING] = 0;
    }
    play();
    while (now_s < 4000u)
        run_blk();
    ok = cue_slot(1) == 0 && cue_slot(1) == 0 && cue.now && cue.q_slot;
    song.g[G_BPM] = 180;
    ok &= trk[0].seq_pos > div_samples(2);
    run_blk();
    cue_poll();
    check("cue: a pending next-step switch commits when tempo makes the step overdue", ok && !cue.q_slot && proj_loaded() == 1);
    stop();
    song.g[G_BPM] = 120;
}
static void cue_stopped_immediate(void)
{
    uint32_t ok;
    four_slots();
    cue.last[1] = 0;
    ok = cue_slot(1) == 0 && proj_loaded() == 1 && trk[0].p[P_LEVEL] == 20 && !cue.q_slot && var_cur == 0u;
    OK(cue_slot(0) == 0 && proj_loaded() == 0 && trk[0].p[P_LEVEL] == 10);
    check("cue: stopped, a cue switches at once (the slot's last variation)", (int)ok);
}
static void cue_globals_kept(void)
{
    static int16_t g[G_COUNT];
    uint32_t ok = 1, k, f;
    int16_t mute[NTRK];
    four_slots();
    song.g[G_BPM] = 133;
    song.g[G_SWING] = 7;
    song.g[G_DTIME] = 5;
    song.g[G_RSIZE] = 99;
    song.g[G_GX] = 17;
    trk[3].p[P_MUTE] = 1;
    song.sel = 5;
    play();
    for (f = 0; f < 50u; f++)
        run_blk();
    memcpy(g, song.g, sizeof g);
    for (k = 0; k < NTRK; k++)
        mute[k] = trk[k].p[P_MUTE];
    cue_slot(2);
    for (f = 0; f < 4u * 22050u / CTL; f++) {
        run_blk();
        cue_poll();
    }
    OK(proj_loaded() == 2 && trk[0].p[P_LEVEL] == 30 && !memcmp(g, song.g, sizeof g) && song.sel == 5u);
    for (k = 0; k < NTRK; k++)
        OK(trk[k].p[P_MUTE] == mute[k]);
    stop();
    check("cue: a slot switch keeps the globals (BPM, SWING, delay, reverb, Grids), the mutes and the selected track",
          (int)ok);
}
static void cue_round_trip_edits(void)
{
    uint32_t ok = 1;
    pattern_slot(16, 2);
    OK(cue_var(2) == 0 && var_cur == 2u);           /* stopped: at once; variation 3 (never used: a copy of 1) */
    trk[6].step[13].on = 1;                           /* an edit of variation 3 */
    trk[2].p[P_PAN] = 21;
    OK(cue_slot(1) == 0 && proj_loaded() == 1 && !trk[6].step[13].on);
    OK(cue_slot(0) == 0 && proj_loaded() == 0 && var_cur == 2u && trk[6].step[13].on && trk[2].p[P_PAN] == 21);
    OK(slot_dirty(0) && !slot_dirty(1));
    check("cue: A on variation 3 with an edit, cue B, cue A: back on variation 3 with the edit (and the knob)", (int)ok);
}
/* SRR and the INSERT (steps' spare bytes): a slot switch brings the cued slot's (stopped: at once; playing: staged,
 * at its step), back again the other's; a variation switch leaves them (they are the slot's sound, not its steps);
 * PASTE copies them */
static void cue_inserts_follow(void)
{
    uint32_t ok = 1, n = 0;
    four_slots();                                     /* (A loaded: SRR 0, INSERT OFF) */
    project_load(1);
    trk[0].p[P_SRR] = 33;
    trk[0].p[P_ITYPE] = IT_CRUSH;
    trk[0].p[P_IMIX] = 50;
    trk[3].p[P_IC] = 7;
    project_save(1);
    project_load(0);
    OK(trk[0].p[P_SRR] == 0 && trk[0].p[P_ITYPE] == IT_OFF && trk[0].p[P_IMIX] == 127);
    OK(cue_slot(1) == 0 && proj_loaded() == 1 && trk[0].p[P_SRR] == 33 && trk[0].p[P_ITYPE] == IT_CRUSH &&
       trk[0].p[P_IMIX] == 50 && trk[3].p[P_IC] == 7);
    OK(cue_var(2) == 0 && trk[0].p[P_SRR] == 33 && trk[0].p[P_IMIX] == 50);
    OK(cue_slot(0) == 0 && proj_loaded() == 0 && trk[0].p[P_SRR] == 0 && trk[0].p[P_ITYPE] == IT_OFF &&
       trk[3].p[P_IC] == 96);
    play();
    OK(cue_slot(1) == 0);
    while (proj_loaded() != 1 && n++ < 4000u)
        run_blk();
    OK(proj_loaded() == 1 && trk[0].p[P_SRR] == 33 && trk[0].p[P_ITYPE] == IT_CRUSH && trk[3].p[P_IC] == 7);
    stop();
    project_copy(1);
    project_paste(2);
    project_load(2);
    OK(trk[0].p[P_SRR] == 33 && trk[0].p[P_ITYPE] == IT_CRUSH && trk[0].p[P_IMIX] == 50 && trk[3].p[P_IC] == 7);
    check("cue: a slot switch (stopped, playing) brings the slot's SRR and INSERT, a variation keeps them; PASTE copies "
          "them", (int)ok);
}
static void cue_empty_copies(void)                    /* owner 2026-10-26: a never-used variation starts as a copy */
{
    uint32_t ok = 1, k;
    pattern_slot(16, 2);
    OK(!(var_mask(live_bank()) & (1u << 4)));
    trk[5].step[9].on = 1;                            /* variation 1, edited */
    trk[5].p[P_SLEN] = 9;
    OK(cue_var(4) == 0 && var_cur == 4u && trk[5].step[9].on && trk[5].p[P_SLEN] == 9 && trk[0].step[0].on);
    OK((var_mask(live_bank()) >> 4) & 1u);          /* used now */
    OK(cue_var(1) == 0 && var_cur == 1u && !trk[0].step[0].on && trk[0].step[1].on);   /* variation 2 as stored */
    OK(cue_var(4) == 0 && trk[5].step[9].on && trk[0].step[0].on);   /* variation 5: the copy kept */
    for (k = 2; k <= 3u; k++) {                       /* fill the bank: dense variations 3, 4 */
        var_make(70 + k, 1000);
        var_put(live_bank(), k, VSP, VTM);
    }
    {                                                 /* variation 7 (never used) does not fit: VARIATIONS FULL */
        static step_t keep[NTRK][NSTEP];
        uint32_t used = live_bank()->used;
        for (k = 0; k < NTRK; k++)
            memcpy(keep[k], trk[k].step, sizeof keep[k]);
        var_make(80, 1000);                           /* (the live variation 5 made dense: its copy is 1634 B) */
        for (k = 0; k < NTRK; k++)
            memcpy(trk[k].step, VS[k], sizeof VS[k]);
        OK(live_bank()->used + 1634u - (used - 0u) > 0u);
        OK(cue_var(6) == CUE_E_FULL && var_cur == 4u && !((var_mask(live_bank()) >> 6) & 1u));
        for (k = 0; k < NTRK; k++)
            OK(!memcmp(trk[k].step, VS[k], sizeof VS[k]));
    }
    check("cue: a never-used variation starts as a copy of the playing one (steps, timing), then counts as used; a "
          "copy that does not fit: VARIATIONS FULL, the playing one plays on", (int)ok);
}
static void cue_var_edits_while_queued(void)      /* Review Focus 5 */
{
    uint32_t ok = 1, f;
    pattern_slot(16, 2);
    cue_var(1);                                       /* stopped: variation 2 plays */
    play();
    for (f = 0; f < 100u; f++)
        run_blk();
    OK(cue_var(2) == 0 && cue.q_var == 3u);
    trk[7].step[3].on = 1;                            /* an edit of variation 2 before the boundary */
    for (f = 0; f < 4u * 44100u / CTL && cue.q_var; f++) {
        run_blk();
        cue_poll();
    }
    OK(var_cur == 2u && trk[7].step[3].on && var_get(live_bank(), 1, VRP, VTR) == 1 && VR[7][3].on == 1u &&
       ((var_mask(live_bank()) >> 2) & 1u));         /* (variation 3, never used: a copy of 2 with the edit) */
    trk[7].step[3].on = 0;                            /* variation 3 edited apart */
    cue_var(1);
    for (f = 0; f < 4u * 44100u / CTL && cue.q_var; f++) {
        run_blk();
        cue_poll();
    }
    OK(var_cur == 1u && trk[7].step[3].on);
    stop();
    check("cue: variation 2 edited while variation 3 is queued: the edit packed at the switch (3, never used, starts "
          "as its copy), there when 2 comes back", (int)ok);
}
static void cue_var_full(void)
{
    uint32_t ok = 1, f, k;
    pattern_slot(16, 2);
    cue_var(1);                                       /* variation 2 plays */
    for (k = 2; k <= 3u; k++) {                       /* variations 3, 4 dense: the bank nearly full */
        var_make(90 + k, 1000);
        var_put(live_bank(), k, VSP, VTM);
    }
    play();
    for (f = 0; f < 50u; f++)
        run_blk();
    OK(cue_var(2) == 0);                            /* variation 3 queued */
    var_make(99, 1000);                               /* live variation 2 made dense: it no longer fits */
    for (k = 0; k < NTRK; k++)
        memcpy(trk[k].step, VS[k], sizeof VS[k]);
    ui.msg[0] = 0;
    for (f = 0; f < 4u * 44100u / CTL; f++) {
        run_blk();
        cue_poll();
    }
    OK(var_cur == 1u && !cue.q_var && str_eq(ui.msg, "VARIATIONS FULL"));
    for (k = 0; k < NTRK; k++)
        OK(!memcmp(trk[k].step, VS[k], sizeof VS[k]));
    stop();
    check("cue: the playing variation's edits do not fit: at the boundary no switch, it plays on with its edits, "
          "VARIATIONS FULL", (int)ok);
}
static void cue_park_refused(void)                    /* Review Focus 5 */
{
    uint32_t ok = 1, f;
    pattern_slot(16, 2);
    OK(cue_slot(2) == 0 && proj_loaded() == 2);     /* (stopped) C, its variation 2 edited */
    cue_var(1);
    trk[4].step[4].on = 1;
    OK(cue_slot(0) == 0 && proj_loaded() == 0 && var_who[var_play ^ 1u] == 3u && (var_dirty & 4u));   /* C parked */
    cue_var(1);                                       /* A's variation 2 edited too */
    trk[4].step[6].on = 1;
    OK(cue_slot(1) == CUE_E_PARK + 2 && proj_loaded() == 0 && !cue.q_slot && str_eq(ui.msg, "SAVE C FIRST"));
    cue_var(0);                                       /* back to variation 1: A's variations still unsaved */
    project_discard(0);
    proj_load_from(0);                                /* A clean: B still refused (its variations would need the park) */
    OK(!slot_dirty(0));
    play();
    for (f = 0; f < 50u; f++)
        run_blk();
    ui.msg[0] = 0;
    OK(cue_slot(1) == CUE_E_PARK + 2 && !cue.q_slot && str_eq(ui.msg, "SAVE C FIRST"));
    OK(cue_slot(2) == 0 && cue.q_slot == 3u);       /* C itself: accepted (its parked variations come back) */
    for (f = 0; f < 4u * 22050u / CTL && cue.q_slot; f++) {
        run_blk();
        cue_poll();
    }
    OK(proj_loaded() == 2 && var_who[var_play] == 3u && (var_dirty & 4u) && var_cur == 1u && trk[4].step[4].on);
    stop();
    check("cue: the park holds C's unsaved variations: a cue of another slot is refused when queued (SAVE C FIRST), "
          "whether the playing slot's are unsaved or not; a cue of C brings them back", (int)ok);
}
static void cue_song_refused(void)
{
    uint32_t ok;
    four_slots();
    chain.running = 1;
    ok = cue_slot(1) == CUE_E_SONG && cue_var(1) == CUE_E_SONG && !cue.q_slot && !cue.q_var &&
         str_eq(ui.msg, "STOP SONG TO CUE");
    chain.running = 0;
    OK(cue_slot(1) == 0);
    check("cue: SONG playing: STOP SONG TO CUE, nothing queued", (int)ok);
}
static void cue_never_writes_flash(void)           /* Review Focus 1 */
{
    uint32_t ok = 1, i, f;
    pattern_slot(16, 2);
    host_nflog = 0;
    for (i = 0; i < 20u; i++) {
        if (i == 10u)
            play();
        if (i & 1u)
            cue_slot(i % 4u);
        else
            cue_var(i % 8u);
        if (i % 5u == 4u)
            cue_var(i % 8u);                         /* again = now */
        for (f = 0; f < (song.playing ? 3000u : 1u); f++) {
            run_blk();
            cue_poll();
        }
    }
    stop();
    ok = host_nflog == 0u;
    check("cue: 20 cues (slots and variations, playing and stopped, again = now) write no flash", (int)ok);
}
static int32_t peak(const int32_t *b, uint32_t n)
{
    int32_t p = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        p = b[i] > p ? b[i] : -b[i] > p ? -b[i] : p;
    return p;
}
static int32_t REC[8u * 22050u + CTL];
static void cue_fade(void)
{
    uint32_t ok = 1, wrap = 4u * 22050u, i, n, b0;
    int32_t pk20, pkend;
    four_slots();
    proj_load_from(1);                                /* B: a conga on step 0 (no noise: a noise source runs on, a
                                                       * fresh PLAY's starts again), no sends */
    for (i = 0; i < NTRK; i++) {
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_REV] = trk[i].p[P_DLY] = trk[i].p[P_CHOR] = 0;
    }
    old_set_model(&trk[0], DM_CONGA);
    trk[0].step[0].on = 1;
    trk[0].p[P_LEVEL] = 110;
    project_save(1);
    proj_load_from(0);
    for (i = 0; i < NTRK; i++)
        memset(trk[i].step, 0, sizeof trk[i].step);
    trk[0].step[15].on = 1;                           /* A: an ACID note held through its step, into the boundary */
    old_set_model(&trk[0], DM_ACID);
    trk[0].p[P_E0 + 7] = 127;                         /* (GATE 100 %) */
    trk[0].p[P_LEVEL] = 100;
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_REV] = trk[i].p[P_DLY] = trk[i].p[P_CHOR] = 0;
    project_save(0);
    play();
    n = 0;
    while (now_s < 3u * 22050u) {
        run_blk();
        memcpy(REC + n, OL, sizeof OL);
        n += CTL;
    }
    cue_slot(1);
    b0 = 0;
    while (now_s < wrap + 4096u) {
        run_blk();
        if (!b0 && cue.done)
            b0 = n;                                   /* the switch block (the steps' blocks: a block after PLAY's) */
        cue_poll();
        memcpy(REC + n, OL, sizeof OL);
        n += CTL;
    }
    OK(b0 >= wrap - CTL && b0 <= wrap + CTL);         /* (steps fire at a block's start: the switch block's) */
    pk20 = peak(REC + b0 - 882u - 64u, 64u);         /* 20 ms before the boundary */
    pkend = peak(REC + b0 - 64u, 64u);                /* the last 64 samples before its block */
    OK(proj_loaded() == 1 && pk20 > 0 && pkend * 8 < pk20 && mix_fade == 32767);
    stop();
    if (!ok)
        printf("     fade: peak 20 ms before %d, last 64 %d, loaded %d\n", pk20, pkend, proj_loaded());
    {                                                 /* B's step-0 hit as a fresh PLAY of B plays it, within 1 % */
        static int32_t fresh_b[4096u + CTL];
        double e = 0.0, d = 0.0;
        host_reset_fx();
        (void)proj_load(1, 1);
        play();
        memcpy(fresh_b, OL, sizeof OL);
        for (n = CTL; n < 4096u; n += CTL) {
            run_blk();
            memcpy(fresh_b + n, OL, sizeof OL);
        }
        stop();
        for (i = 0; i < 2048u; i++) {
            double a = REC[b0 + i], b = fresh_b[i];
            e += b * b;
            d += (a - b) * (a - b);
        }
        OK(e > 0.0 && d <= e * 1e-4);                 /* (1 % of the RMS) */
        if (d > e * 1e-4) {
            printf("     B's first hit vs a fresh PLAY: rms diff %.4f of its rms\n", e > 0.0 ? sqrt(d / e) : -1.0);
            for (i = 0; i < 96u; i += 12u)
                printf("       %4u: switch %6d fresh %6d\n", i, REC[b0 + i], fresh_b[i]);
        }
    }
    {                                                 /* a variation switch: up to the boundary the same as no switch */
        static int32_t a[4u * 22050u + CTL];
        pattern_slot(16, 2);
        for (i = 0; i < NTRK; i++)
            trk[i].p[P_REV] = trk[i].p[P_DLY] = 0;
        play();
        for (n = 0; n < 4u * 22050u; n += CTL) {
            run_blk();
            memcpy(a + n, OL, sizeof OL);
        }
        stop();
        pattern_slot(16, 2);                          /* the same start */
        for (i = 0; i < NTRK; i++)
            trk[i].p[P_REV] = trk[i].p[P_DLY] = 0;
        play();
        cue_var(1);
        for (n = 0, i = 1; n < 4u * 22050u - CTL; n += CTL) {
            run_blk();
            i &= !memcmp(a + n, OL, sizeof OL);
        }
        OK(i);
        stop();
    }
    check("cue: a slot switch fades the old voices out over 5 ms before the boundary (the last 64 samples under 1/8 of "
          "20 ms before), B's step-0 hit then sounds as a fresh PLAY of B (within 1 %); a variation switch changes "
          "nothing up to the boundary", (int)ok);
}
static void song_plays_var1(void)
{
    uint32_t ok = 1, f, a;
    pattern_slot(16, 2);
    cue_var(1);                                       /* A on variation 2 (track 0 step 1) */
    proj_writeback();
    chain.cfg.count = 1;
    chain.cfg.loop = 1;
    chain.cfg.row[0].slot = 0;
    chain.cfg.row[0].repeat = 1;
    OK(chain_prepare() == 0);
    now_s = 0;
    run_blk();
    a = hit_age(&trk[0]);
    OK(chain.running && chain.src[0].step[0][0].on && !chain.src[0].step[0][1].on && a != 0u);   /* variation 1 */
    for (f = 0; f < 10u; f++)
        run_blk();
    stop();
    OK(!chain.running && var_cur == 1u && trk[0].step[1].on && !trk[0].step[0].on);
    check("cue: a SONG row plays its slot's variation 1; STOP returns to the live variation", (int)ok);
}

/* Review Focus 2: cueing while following an external clock (CLK USB / TRS): the switch comes from the clock's real
 * advance, in the block whose pulse ends the pattern (where a plain loop's next step 0 is), never late, never missed;
 * a slot switch's fade starts on the boundary's last pulse. (Here, not in midi_clock_test.c: the cue needs project.c) */
static uint64_t ck_now;
static double ck_next, ck_arr = -1.0;
static uint32_t ck_pulses, ck_rng = 7;
static void ck_send(uint32_t status, uint32_t src, double at)
{
    fm1_ms = (uint32_t)(at * 1000.0 / FS);
    if (src == 2u)
        um_byte(status);
    else
        midi_enqueue(0x0Fu | status << 8, src);
}
static double ck_late(void)
{
    ck_rng = ck_rng * 1664525u + 1013904223u;
    return (double)((ck_rng >> 29) % 5u) * FS / 1000.0;
}
static void ck_block(double bpm, uint32_t src)       /* one block, the pulses that arrive in it first */
{
    for (;;) {
        if (ck_arr < 0.0)
            ck_arr = ck_next + ck_late();
        if (ck_arr >= (double)(ck_now + CTL))
            break;
        ck_send(0xF8u, src, ck_arr);
        ck_pulses++;
        ck_next += FS * 60.0 / bpm / 24.0;
        ck_arr = -1.0;
    }
    fm1_ms = (uint32_t)((ck_now + CTL) * 1000u / FS);
    render_mix(OL, OR_, CTL);
    ck_now += CTL;
}
static void ck_setup(uint32_t src)
{
    pattern_slot(16, 2);
    song.g[G_CLOCK] = (int16_t)src;
    render_mix(OL, OR_, CTL);                        /* (the mode change settles) */
    ck_now = 0;
    ck_pulses = 0;
    ck_rng = 7;
    ck_next = 100.0;
    ck_arr = -1.0;
    mi_r = mi_w;
}
static int cue_follow(double bpm, uint32_t src, int slot)
{
    uint32_t b, wrap_blk = 0, sw_blk = 0, fade_blk = 0, fade_pulse = 0, ok = 1, end;
    seqst_t r0;
    ck_setup(src);
    ck_send(0xFAu, src, (double)ck_now);
    for (b = 0; b < 200000u && !wrap_blk; b++) {      /* the plain loop: the block its second pattern starts in */
        ck_block(bpm, src);
        if (song.playing && trk[0].seq_cnt == 16u)
            wrap_blk = b;
    }
    end = wrap_blk + 400u;
    for (; b <= end; b++)
        ck_block(bpm, src);
    r0 = seqst(0);
    ck_send(0xFCu, src, (double)ck_now);
    ck_block(bpm, src);
    ck_setup(src);
    ck_send(0xFAu, src, (double)ck_now);
    for (b = 0; b <= end; b++) {
        uint32_t was = slot ? cue.q_slot : cue.q_var;
        if (b == wrap_blk / 2u)
            OK((slot ? cue_slot(1) : cue_var(1)) == 0);
        ck_block(bpm, src);
        cue_poll();
        if (slot && !fade_blk && cue.fade == 1u) {
            fade_blk = b;
            fade_pulse = ck_pulses;
        }
        if (was && !(slot ? cue.q_slot : cue.q_var))
            sw_blk = b;
    }
    OK(sw_blk == wrap_blk && (slot ? proj_loaded() == 1 : var_cur == 1u));
    if (!slot) {                                      /* (the step remainder from the grid's time: a measured
                                                       * tempo's fraction may put it one sample off the plain loop's,
                                                       * as a SONG row's; the next pulse re-anchors it) */
        seqst_t q = seqst(0);
        OK(q.idx == r0.idx && q.cnt == r0.cnt && q.par == r0.par && q.pos + 1u >= r0.pos && q.pos <= r0.pos + 1u);
    }
    else                                              /* the fade from the boundary's last pulse (96 = 16 x 6) */
        OK(fade_blk && fade_blk < sw_blk && fade_pulse >= 95u && fade_pulse <= 96u);
    ck_send(0xFCu, src, (double)ck_now);
    ck_block(bpm, src);
    song.g[G_CLOCK] = 0;
    render_mix(OL, OR_, CTL);
    if (!ok)
        printf("     follow %.1f BPM src %u %s: switch block %u, plain wrap %u, fade at block %u pulse %u\n", bpm, src,
               slot ? "slot" : "variation", sw_blk, wrap_blk, fade_blk, fade_pulse);
    return (int)ok;
}
static void cue_follow_all(void)
{
    static const double BPMS[3] = {90.0, 120.0, 174.6};
    uint32_t b, s, ok = 1;
    for (s = 1; s <= 2u; s++)
        for (b = 0; b < 3u; b++) {
            ok &= (uint32_t)cue_follow(BPMS[b], s, 0);
            ok &= (uint32_t)cue_follow(BPMS[b], s, 1);
        }
    check("cue following CLK USB / TRS at 90, 120, 174.6 BPM: a variation's or a slot's switch in the block whose pulse "
          "ends the pattern (a plain loop's next step 0), on its grid; a slot's fade from the boundary's last pulse",
          (int)ok);
}

/* ---- Task 6: the cue map (SAVE held) */
static void two_slots(void)                           /* A and B saved, A loaded (variation 4 of A used) */
{
    fresh();
    trk[0].p[P_LEVEL] = 10;
    project_save(0);
    trk[0].p[P_LEVEL] = 20;
    project_save(1);
    project_load(0);
    var_make(5, 100);
    var_put(live_bank(), 2, VSP, VTM);                /* variation 3 of A */
    project_save(0);
}
static void cue_map_leds(void)
{
    uint32_t ok = 1, n;
    two_slots();
    play();
    OK(cue_slot(1) == 0);                             /* B queued */
    cue_map_refresh();
    OK(cue_led(1) == CM_WINK && cue_led(2) == CM_BLINK && cue_led(3) == CM_OFF && cue_led(4) == CM_OFF);
    OK(cue_led(5) == CM_ON);                          /* variation 1 of B (the queued slot's): not empty */
    stop();
    cue.q_slot = 0;
    play();
    cue_map_refresh();
    OK(cue_led(5) == CM_WINK && cue_led(7) == CM_ON && cue_led(6) == CM_OFF);
    for (n = 8; n <= 12u; n++)
        OK(cue_led(n) == CM_OFF);
    trk[3].step[3].on ^= 1;                           /* an edit of A */
    cue_map_refresh();
    OK(cue_led(1) == CM_BREATHE);
    trk[3].step[3].on ^= 1;
    stop();
    check("cue map LEDs: slots lit used / wink playing / blink queued / breathe edited; variations of the playing (or "
          "queued) slot lit used, wink playing", (int)ok);
}
static void cue_top_line(void)
{
    uint32_t ok = 1;
    char b[24];
    two_slots();
    play();
    ui.cue_map = 1;
    head_mode(b);
    OK(str_eq(b, "CUE A1"));
    cue_slot(1);
    cue_var(2);
    head_mode(b);
    OK(str_eq(b, "CUE>B3"));
    cue_slot(0);                                      /* the playing slot's key: cancel */
    head_mode(b);
    OK(str_eq(b, "CUE A1"));
    cue_var(2);
    head_mode(b);
    OK(str_eq(b, "CUE>A3"));
    cue_var(0);
    cue_slot(1);
    head_mode(b);
    OK(str_eq(b, "CUE>B"));
    cue_slot(0);
    trk[2].step[9].on ^= 1;
    head_mode(b);
    OK(str_eq(b, "CUE A1*"));
    trk[2].step[9].on ^= 1;
    ui.cue_map = 0;
    head_mode(b);
    OK(!str_eq(b, "CUE A1"));
    stop();
    check("cue map's top line: CUE A1 (A1* edited), queued CUE>B3 / CUE>A3 / CUE>B", (int)ok);
}
static void cue_keys_queue(void)
{
    uint32_t ok = 1, pg, home;
    two_slots();
    play();
    release_all();
    pg = ui.page;
    home = ui.home;
    press(B_SAVE);
    keys(1u << STEP_KEY[1]);                          /* SAVE + key 2: slot B */
    ui_frame();
    fm1_in.buttons |= 1u << panel.btn[B_SAVE];
    ui_frame();
    keys((1u << STEP_KEY[1]) | (1u << 5));            /* + black key 3 (A#3): variation 3 */
    ui_frame();
    ui_frame();
    OK(ui.cue_map && cue.q_slot == 2u && cue.q_var == 3u && !cue.now);
    keys(0);
    ui_frame();
    keys(1u << STEP_KEY[1]);                          /* key 2 again: at the next step */
    ui_frame();
    ui_frame();
    OK(cue.now == 1u || (!cue.q_slot && proj_loaded() == 1));
    keys(0);
    release_all();
    ui_frame();
    OK(!ui.cue_map && ui.home == home && ui.page == pg);   /* (no projects page: the map was used) */
    stop();
    check("SAVE + key 2 then black key 3: B and its variation 3 queued; key 2 again: at the next step", (int)ok);
}

/* ---- the black keys cue variations (2026-10-27): the first 8 black keys from F#3 (key index from F3: F#3 G#3 A#3
 * C#4 D#4 F#4 G#4 A#4) are variations 1..8 of the playing slot on HOME (both modes), TRACKS and the SEQ pages; SAVE
 * held: white keys 1..4 the slots, the black keys the variations (white keys 5..12 no longer) */
static const uint8_t BK[8] = {1, 3, 5, 8, 10, 13, 15, 17};
static int key_led(uint32_t k)                        /* key k's LED lit (ui_leds' last frame) */
{
    uint32_t q = led_pos[14u + k];
    return q != 0xFF && (((led_dim_on ? led_lay[q >> 3] : fm1_led[q >> 3]) >> (q & 7u)) & 1u);
}
static uint32_t page_named(const char *n)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, n))
            return i;
    return 0;
}
enum { PG_HOME, PG_TRACKS, PG_STEP, PG_PATTERN, PG_MOTION, PG_SONG, PG_OK_N,   /* the black keys' pages */
       PG_SOUND = PG_OK_N, PG_FX, PG_LFO, PG_COMP, PG_GLOBAL, PG_PROJECT, PG_GRIDS, PG_N };
static const char *const PG_NAME[PG_N] = {"HOME", "TRACKS", "STEP", "PATTERN", "MOTION", "SONG",
                                          "SOUND", "FX", "LFO", "COMP", "GLOBAL", "PROJECT", "GRIDS"};
static void go_page(uint32_t p)
{
    if (p == PG_HOME) {
        home_screen();
    } else if (p == PG_TRACKS) {
        home_tracks();
    } else {
        ui.page = (uint8_t)page_named(PG_NAME[p]);
        ui.home = 0;
        page_entered();
    }
    ui_frame();
}
static void black(uint32_t v)                         /* black key v (variation v + 1) tapped */
{
    keys(1u << BK[v]);
    ui_frame();
    keys(0);
    ui_frame();
}
static void cue_black_keys_queue(void)
{
    uint32_t ok = 1, p, env;
    for (env = 0; env < 2u; env++)
        for (p = 0; p < PG_OK_N; p++) {
            two_slots();
            play();
            release_all();
            ui.env = (uint8_t)env;                    /* STEPS mode too */
            go_page(p);
            black(2);                                 /* A#3: variation 3 queued */
            if (!(cue.q_var == 3u && !cue.q_slot && !cue.now && var_cur == 0u && proj_loaded() == 0)) {
                printf("     %s%s: q_var %u q_slot %u now %u var %u\n", PG_NAME[p], env ? " (STEPS)" : "", cue.q_var,
                       cue.q_slot, cue.now, var_cur);
                OK(0);
            }
            black(2);                                 /* again: at the next step */
            OK(cue.now == 1u || (!cue.q_var && var_cur == 2u));
            black(0);                                 /* variation 1, the playing one: cancels */
            OK(!cue.q_var && (var_cur == 0u || var_cur == 2u));
            stop();
        }
    two_slots();                                      /* stopped: at once */
    release_all();
    go_page(PG_HOME);
    black(2);
    OK(var_cur == 2u && !cue.q_var);
    black(0);
    OK(var_cur == 0u && !cue.q_var);
    play();                                           /* SONG plays: refused as before */
    chain.running = 1;                                /* (the input alone: no song's rows to draw) */
    keys(1u << BK[2]);
    ui_input();
    keys(0);
    ui_input();
    OK(!cue.q_var && str_eq(ui.msg, "STOP SONG TO CUE"));
    chain.running = 0;
    stop();
    check("black keys: F#3 .. A#4 queue variations 1..8 on HOME, TRACKS, STEP, PATTERN, MOTION, SONG (STEPS on or "
          "off); again: at the next step; stopped: at once; SONG: STOP SONG TO CUE", (int)ok);
}
static void cue_black_keys_elsewhere(void)
{
    uint32_t ok = 1, p, i;
    for (p = PG_OK_N; p < PG_N; p++) {               /* the other pages: the black keys keep their jobs (none) */
        two_slots();
        play();
        release_all();
        go_page(p);
        black(2);
        if (cue.q_var || var_cur) {
            printf("     %s: q_var %u var %u\n", PG_NAME[p], cue.q_var, var_cur);
            OK(0);
        }
        stop();
    }
    two_slots();                                      /* KEYS: the black keys play the track */
    play();
    release_all();
    go_page(PG_HOME);
    keys_toggle();
    ui_frame();
    keys(1u << BK[2]);
    ui_frame();
    OK(!cue.q_var && kz.key == BK[2] + 1u);
    keys(0);
    ui_frame();
    keys_toggle();
    go_page(PG_STEP);                                 /* KEYS on a SEQ page too */
    keys_toggle();
    ui_frame();
    black(2);
    OK(!cue.q_var);
    keys_toggle();
    ui_frame();
    for (i = 0; i < 2u; i++) {                        /* GLO held (the MUTE screen), FX held (PERFORM) */
        uint32_t b = i ? B_FX : B_GLO;
        go_page(i ? PG_STEP : PG_HOME);
        press(b);
        ui_frame();
        fm1_in.buttons |= 1u << panel.btn[b];
        keys(1u << BK[2]);
        ui_frame();
        fm1_in.buttons |= 1u << panel.btn[b];
        ui_frame();
        keys(0);
        fm1_in.buttons |= 1u << panel.btn[b];
        ui_frame();
        OK(!cue.q_var && var_cur == 0u);
        release_all();
        ui_frame();
        ui_frame();
    }
    ui.menu = 1;                                      /* the menu */
    ui_frame();
    black(2);
    OK(!cue.q_var);
    ui.menu = 0;
    stop();
    check("black keys: no cue on SOUND, FX, LFO, COMP, GLOBAL, PROJECT, GRIDS, under KEYS, the MUTE screen, PERFORM "
          "or the menu", (int)ok);
}
static void cue_black_leds(void)
{
    uint32_t ok = 1, v, i, on = 0, off = 0;
    two_slots();
    play();
    release_all();
    go_page(PG_HOME);
    OK(key_led(BK[0]) && key_led(KEY_TRK_KEY[0]));   /* variation 1 playing lit; the selected track's key still */
    for (v = 1; v < 8u; v++)
        OK(!key_led(BK[v]));                          /* (variation 3 used: dark too, no dim level) */
    black(2);
    for (i = 0; i < 12u; i++) {                       /* the queued one blinks, the playing one stays lit */
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_leds();
        on += (uint32_t)key_led(BK[2]);
        off += (uint32_t)!key_led(BK[2]);
        OK(key_led(BK[0]));
    }
    OK(on && off);
    go_page(PG_STEP);                                 /* STEP: the steps on the white keys, the variations on the black */
    trk[0].step[0].on = 1;
    trk[0].step[1].on = 0;
    ui_frame();
    OK(key_led(BK[0]) && !key_led(BK[1]) && key_led(STEP_KEY[1]) == (song.playing && view_idx(&trk[0]) == 1u));
    go_page(PG_SOUND);                                /* elsewhere: the black keys as before (dark) */
    OK(!key_led(BK[0]));
    go_page(PG_HOME);
    keys_toggle();                                    /* KEYS: the keyboard's (the keys held lit) */
    ui_frame();
    OK(!key_led(BK[0]));
    keys_toggle();
    stop();
    check("black keys' LEDs: the playing variation lit, a queued one blinking, the rest dark; the step keys and the "
          "selected track's key as before; not elsewhere or under KEYS", (int)ok);
}
static void cue_save_black(void)
{
    uint32_t ok = 1, v;
    uint32_t save = 1u << panel.btn[B_SAVE];
    two_slots();
    play();
    release_all();
    go_page(PG_SOUND);                                /* (SAVE held works on any page, as before) */
    press(B_SAVE);
    ui_frame();
    fm1_in.buttons |= save;
    keys(1u << STEP_KEY[6]);                          /* SAVE + white key 7: no longer a variation */
    ui_frame();
    fm1_in.buttons |= save;
    ui_frame();
    OK(ui.cue_map && !cue.q_var && !cue.q_slot);
    keys(0);
    fm1_in.buttons |= save;
    ui_frame();
    for (v = 4; v < 12u; v++)                         /* the cue map: white keys 5..12 dark */
        OK(!key_led(STEP_KEY[v]));
    OK(key_led(BK[2]));                               /* .. the black keys the variations (3 used: lit) */
    keys(1u << STEP_KEY[1]);                          /* + white key 2: slot B */
    fm1_in.buttons |= save;
    ui_frame();
    keys(0);
    fm1_in.buttons |= save;
    ui_frame();
    keys(1u << BK[2]);                                /* + black key 3: B3 */
    fm1_in.buttons |= save;
    ui_frame();
    keys(0);
    fm1_in.buttons |= save;
    ui_frame();
    OK(cue.q_slot == 2u && cue.q_var == 3u && !cue.now);
    {
        char b[24];
        head_mode(b);
        OK(str_eq(b, "CUE>B3"));
    }
    release_all();
    ui_frame();
    stop();
    check("SAVE held: white key 2 then black key 3 queues B3 (CUE>B3); white keys 5..12 no longer cue", (int)ok);
}

/* ---- Task 7: FILL / !FILL steps through a project save and load (and a variation) */
static void fill_steps_saved(void)
{
    uint32_t ok = 1;
    fresh();
    trk[2].step[5].on = 1;
    trk[2].step[5].cond = COND_FILL;
    trk[2].step[6].on = 1;
    trk[2].step[6].cond = COND_NFILL;
    project_save(0);
    memset(VS, 0, sizeof VS);
    VS[3][1].on = 1;
    VS[3][1].cond = COND_NFILL;
    var_put(live_bank(), 1, VSP, VTM);
    project_save(0);
    wipe_ram();
    persist_boot();
    project_load(0);
    OK(trk[2].step[5].cond == COND_FILL && trk[2].step[6].cond == COND_NFILL);
    OK(var_get(live_bank(), 1, VRP, VTR) == 1 && VR[3][1].cond == COND_NFILL);
    check("FILL / !FILL steps survive a SAVE and a LOAD (record and variation)", (int)ok);
}

/* ---- Task 8: COPY / PASTE / undo of a slot */
static void beat_slot_a(void)                         /* A: a kit, steps, a lock, variation 2, a song, name BEAT; B, C,
                                                       * D saved plain; A loaded */
{
    four_slots();
    trk[4].p[P_E1] = 33;
    trk[4].step[8].on = 1;
    lk_put(&mo.b, lk_key(4, 8, P_E1), 90, 1);
    chain.cfg.count = 1;
    chain.cfg.row[0].slot = 0;
    chain.cfg.row[0].repeat = 2;
    name_set(chain.name, "BEAT");
    var_make(111, 150);
    var_put(live_bank(), 1, VSP, VTM);
    project_save(0);
    host_nflog = 0;
}
static int image_like(uint32_t t, uint32_t s)         /* t's record = s's but the name and the sum */
{
    static project_t a, b;
    a = proj_slot[t];
    b = proj_slot[s];
    memset(a.name, 0, sizeof a.name);
    memset(b.name, 0, sizeof b.name);
    a.sum = b.sum = 0;
    a.lk_link = b.lk_link = 0;                        /* (the bank's link: its slot byte differs) */
    a.var_link = b.var_link = 0;
    return !memcmp(&a, &b, sizeof a);
}
static const var_bank_t *bank_of(uint32_t s)         /* slot s's variations in RAM (play or park), 0 none */
{
    return var_who[var_play] == s + 1u ? &var_buf[var_play] : var_who[var_play ^ 1u] == s + 1u ? &var_buf[var_play ^ 1u] : 0;
}
static void paste_copies_all(void)
{
    uint32_t ok = 1;
    char b[NAME_LEN + 1u];
    const var_bank_t *vb;
    beat_slot_a();
    project_copy(0);
    OK(str_eq(ui.msg, "COPIED A") && copy_src == 1u);
    project_paste(1);
    OK(str_eq(ui.msg, "PASTED A TO B") && image_like(1, 0) && project_name(1, b) && str_eq(b, "BEAT COPY"));
    OK(lk_slot[1].count == lk_slot[0].count && lk_slot[1].slot == 1u && !memcmp(lk_slot[1].key, lk_slot[0].key, sizeof lk_slot[0].key));
    vb = bank_of(1);
    OK(vb && vb->slot == 1u && var_is(vb, 1));
    OK(host_nflog == 0u && slot_dirty(1) && proj_loaded() == 0 && paste_undo == 2u);
    check("PASTE: B becomes A (kit, steps, locks, variations, song; name BEAT COPY), in RAM only, B marked", (int)ok);
}
static void paste_refused_playing(void)
{
    uint32_t ok = 1;
    static project_t keep;
    beat_slot_a();
    project_copy(0);
    keep = proj_slot[2];
    play();
    project_paste(2);
    OK(str_eq(ui.msg, "STOP TO PASTE") && !memcmp(&keep, &proj_slot[2], sizeof keep) && !paste_undo);
    stop();
    project_paste(2);
    OK(str_eq(ui.msg, "PASTED A TO C"));
    project_copy(3);
    project_paste(3);
    OK(str_eq(ui.msg, "SAME SLOT"));
    copy_src = 0;
    project_paste(1);
    OK(str_eq(ui.msg, "COPY A SLOT FIRST"));
    check("PASTE: refused while playing (STOP TO PASTE), onto its source (SAME SLOT), with nothing copied", (int)ok);
}
static void paste_undo_test(void)
{
    uint32_t ok = 1;
    beat_slot_a();
    project_copy(0);
    project_paste(1);
    project_paste(1);                                 /* again on the same target: undone */
    OK(str_eq(ui.msg, "PASTE UNDONE") && image_is_flash(1) && !slot_dirty(1) && !bank_of(1) && !paste_undo);
    project_paste(1);
    project_load(1);                                  /* (asks) */
    OK(ui.confirm == CONFIRM_DISCARD);
    ui.confirm = 0;
    project_copy(3);
    project_paste(0);                                 /* a paste elsewhere (D onto the loaded A): B's undo gone */
    OK(paste_undo == 1u && str_eq(ui.msg, "PASTED D TO A"));
    project_copy(0);
    project_paste(1);
    OK(str_eq(ui.msg, "PASTED A TO B"));
    project_load(1);
    ui.confirm = 0;
    project_discard(1);
    proj_load_from(1);
    project_save(1);                                  /* SAVE B: a paste on B pastes again */
    project_copy(0);
    project_paste(1);
    OK(str_eq(ui.msg, "PASTED A TO B"));
    check("PASTE again on the same target: undone (its flash version back, not marked); after a paste elsewhere or a "
          "SAVE it pastes again", (int)ok);
}
static void paste_onto_loaded(void)
{
    uint32_t ok = 1;
    static int16_t g[G_COUNT];
    beat_slot_a();
    proj_load_from(2);                                /* C loaded */
    song.g[G_BPM] = 141;
    memcpy(g, song.g, sizeof g);
    project_copy(0);
    project_paste(2);
    OK(proj_loaded() == 2 && trk[4].p[P_E1] == 33 && trk[4].step[8].on && trk[0].p[P_LEVEL] == 10);
    OK(!memcmp(g, song.g, sizeof g) && var_is(live_bank(), 1) && live_bank()->slot == 2u && var_cur == 0u);
    OK(mo.b.count == lk_slot[0].count);
    check("PASTE onto the loaded slot: the live tracks become the source's, the globals stay, its variations in "
          "play", (int)ok);
}
static void paste_park_full(void)
{
    uint32_t ok = 1;
    beat_slot_a();
    cue_slot(2);                                      /* C, its variation 2 edited, left unsaved (parked) */
    cue_var(1);
    trk[4].step[4].on ^= 1;
    cue_slot(0);
    OK(var_who[var_play ^ 1u] == 3u && (var_dirty & 4u));
    project_copy(0);
    project_paste(3);                                 /* D not loaded: its variations need the park */
    OK(str_eq(ui.msg, "SAVE C FIRST") && !paste_undo && !slot_dirty(3));
    check("PASTE onto a slot not loaded while the park holds C's unsaved variations: SAVE C FIRST", (int)ok);
}
static void paste_from_live(void)
{
    uint32_t ok = 1;
    beat_slot_a();
    trk[6].step[22].on = 1;                           /* A's live edit, unsaved */
    project_copy(0);
    project_paste(3);
    OK(proj_slot[3].t[6].step[22].on && proj_slot[0].t[6].step[22].on);
    check("PASTE from the loaded slot: its unsaved live edits go with it", (int)ok);
}
static void paste_then_load(void)                     /* Review Focus 4 */
{
    uint32_t ok = 1;
    static project_t pasted, flash;
    beat_slot_a();
    project_copy(0);
    project_paste(1);
    pasted = proj_slot[1];
    project_load(1);
    OK(ui.confirm == CONFIRM_DISCARD);
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    OK(!ui.confirm && !memcmp(&pasted, &proj_slot[1], sizeof pasted) && paste_undo == 2u && proj_loaded() == 0);
    project_load(1);
    press(B_OCTUP);
    ui_frame();
    release_all();
    st_load(OBJ_PROJECT0 + 1u, &flash, sizeof flash);
    OK(proj_loaded() == 1 && !memcmp(&flash, &proj_slot[1], sizeof flash) && !paste_undo && trk[0].p[P_LEVEL] == 20);
    proj_load_from(0);
    project_copy(0);
    project_paste(1);
    cue_slot(1);                                      /* stopped: at once */
    OK(proj_loaded() == 1 && trk[4].p[P_E1] == 33 && trk[4].step[8].on);
    check("PASTE B, LOAD B: DISCARD EDITS? NO keeps the paste, YES loads B as saved (no undo left); a cue of the "
          "pasted B plays the paste", (int)ok);
}

/* ---- final review fixes */
/* fix 1: a LOAD while a cue is queued, the ISR's switch landing at any point where the LOAD lets the IRQ back on */
static void race_isr(void)
{
    uint32_t i;
    for (i = 0; i < 4000u && (cue.q_slot || cue.q_var); i++)
        run_blk();
}
static void cue_load_race(void)
{
    uint32_t ok = 1, b, kept = 0;
    four_slots();
    var_make(5, 100);
    var_put(live_bank(), 2, VSP, VTM);                /* A: unsaved variation 3 (RAM only) */
    var_dirty |= 1u;
    play();
    for (b = 0; b < 50u; b++)
        run_blk();
    OK(cue_slot(1) == 0 && cue.q_slot == 2u);
    cue.now = 1;                                      /* (B due at the next step) */
    host_irq_hook = race_isr;                         /* the ISR runs whenever the LOAD lets the IRQ back on */
    project_load(2);
    host_irq_hook = 0;
    cue_poll();
    for (b = 0; b < 2u; b++)
        if (var_who[b] == 1u && var_is(&var_buf[b], 2))
            kept = 1;
    OK(kept && proj_loaded() == 2 && chain.from == 3u && trk[0].p[P_LEVEL] == 30 && !cue.q_slot && slot_dirty(0));
    if (!ok)
        printf("     LOAD race: kept %u loaded %d from %u level %d who %u %u\n", kept, proj_loaded(), chain.from,
               trk[0].p[P_LEVEL], var_who[0], var_who[1]);
    stop();
    check("cue: LOAD C while B is queued (the switch due at once): the cue is dropped first, A's unsaved variations "
          "kept, C loaded with its own song and name", (int)ok);
}
#define CUE_SLOT_TENTHS 1u                            /* a slot switch's ceiling: tenths of a normal block */
/* fix 2: the switch block's cost, worst case: a heavy kit (every step on, 1000 locks, dense variations) */
static void dense_slot(uint32_t s, uint32_t seed)
{
    uint32_t k, i, v;
    memset(&mo.b, 0, sizeof mo.b);
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < NSTEP; i++) {
            trk[k].step[i].on = 1;
            trk[k].step[i].nt = (int8_t)(i % 12u);
        }
        trk[k].p[P_SLEN] = 64;
        trk[k].p[P_SDIV] = 2;
    }
    for (i = 0; i < 1000u; i++)
        lk_put(&mo.b, lk_key(i % 8u, (i / 8u) % 64u, P_E0 + (i % 3u)), (int32_t)(i % 100u), 1);
    project_save(s);
    for (v = 1; v <= 2u; v++) {
        var_make(seed + v, 1000);
        for (k = 0; k < NTRK; k++) {
            VTM[k][0] = 16;
            VTM[k][1] = 2;
        }
        var_put(live_bank(), v, VSP, VTM);
    }
    project_save(s);
}
static uint64_t blk_cost(void)
{
    uint64_t a = instr_now();
    run_blk();
    return instr_elapsed(a);
}
static uint64_t switch_cost(int slotcue, uint32_t target, uint64_t *norm, uint64_t *abs_)
{
    uint64_t mx = 0, sw = 0, c;
    uint32_t n;
    play();
    for (n = 0; n < 6000u; n++) {                    /* (over a bar: every step's block, the pattern's end's) */
        c = blk_cost();
        mx = c > mx ? c : mx;
        cue_poll();
    }
    trk[3].step[5].on ^= 1;                           /* the live variation edited */
    if (slotcue)
        cue_slot(target);
    else
        cue_var(target);
    for (n = 0; n < 40000u && !cue.done && !cue.err; n++) {
        c = blk_cost();
        if (cue.done)
            sw = c;
    }
    cue_poll();
    stop();
    *norm = mx;
    *abs_ = sw;
    return sw > mx ? sw - mx : 0u;
}
static void cue_switch_cost(void)
{
    uint64_t nv, ns, xv, xs, xb, av, as, ab;
    uint32_t ok = 1;
    if (!instr_available("cue switch cost"))
        return;
    fresh();
    dense_slot(1, 100);
    dense_slot(0, 200);
    project_load(0);
    cue_var(1);                                       /* stopped: variation 2 */
    xv = switch_cost(0, 2, &nv, &av);                 /* variation 2 -> 3 (dense, both used) */
    xs = switch_cost(1, 1, &ns, &as);                 /* A -> B (B's variations from flash) */
    xb = switch_cost(1, 0, &ns, &ab);                 /* B -> A (A's variations parked, unsaved) */
    printf("     switch block (host instructions): variation %llu, slot %llu / %llu; the heaviest normal block of the "
           "bar %llu (over it: +%llu, +%llu / +%llu)\n", (unsigned long long)av, (unsigned long long)as,
           (unsigned long long)ab, (unsigned long long)nv, (unsigned long long)xv, (unsigned long long)xs,
           (unsigned long long)xb);
    OK(xv * 10u <= nv && xs * 10u <= nv * CUE_SLOT_TENTHS && xb * 10u <= nv * CUE_SLOT_TENTHS);
    check("cue: the switch block's extra cost, worst case (every step on, 1000 locks, dense variations): a variation "
          "switch within 10 % of a normal block, a slot switch within its ceiling", (int)ok);
}
/* fix 3: SAVE onto a slot that is not loaded but has unsaved edits asks first */
static void save_overwrite_asks(void)
{
    uint32_t ok = 1;
    static project_t keep;
    four_slots();
    proj_load_from(1);
    trk[5].step[3].on = 1;                            /* B edited, then left: its edits kept in RAM (B*) */
    proj_load_from(0);
    OK(slot_dirty(1));
    keep = proj_slot[1];
    host_nflog = 0;
    project_save(1);
    OK(ui.confirm == CONFIRM_OVERWRITE && ui.confirm_trk == 1u && host_nflog == 0u && !memcmp(&keep, &proj_slot[1], sizeof keep));
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    OK(!ui.confirm && host_nflog == 0u && !memcmp(&keep, &proj_slot[1], sizeof keep) && proj_loaded() == 0);
    project_save(1);
    OK(ui.confirm == CONFIRM_OVERWRITE);
    press(B_OCTUP);
    ui_frame();
    release_all();
    OK(!ui.confirm && str_eq(ui.msg, "SAVED") && image_is_flash(1) && proj_loaded() == 1 && !slot_dirty(1) &&
       proj_slot[1].t[0].p[P_LEVEL] == 10);           /* (A's state saved over B) */
    project_save(2);                                  /* a clean target: no question */
    OK(!ui.confirm && str_eq(ui.msg, "SAVED"));
    check("SAVE onto a slot with unsaved edits that is not loaded asks OVERWRITE B*? (NO: nothing; YES: saved); a "
          "clean one does not ask", (int)ok);
}
/* fix 4: the cue map's LEDs cost little a frame (a queued slot's variations read from flash once a frame) */
static void cue_led_cost(void)
{
    uint32_t ok = 1, n, k;
    uint64_t a = 0, c;
    int measure = instr_available("cue map LED cost");
    fresh();
    trk[0].p[P_LEVEL] = 10;
    project_save(0);
    for (k = 1; k <= 6u; k++) {
        var_make(70 + k, 400);
        var_put(live_bank(), k, VSP, VTM);
    }
    trk[0].p[P_LEVEL] = 20;
    project_save(1);
    project_load(0);
    play();
    for (k = 0; k < 20u; k++)
        run_blk();
    cue_slot(1);
    ui.cue_map = 1;
    if (measure)
        a = instr_now();
    cue_map_refresh();
    for (n = 1; n <= 12u; n++)
        (void)cue_led(n);
    if (measure) {
        c = instr_elapsed(a);
        printf("     cue map LEDs, a frame (B queued): %llu host instructions\n", (unsigned long long)c);
        check("cue map cost: the 12 keys' states computed once a frame, under 80000 host instructions", c < 80000u);
    }
    OK(cue_led(6) == CM_ON && cue_led(2) == CM_BLINK);
    ui.cue_map = 0;
    stop();
    check("cue map: the current variation lights and the queued slot blinks", (int)ok);
}
/* fix 4: a tempo-only edit is not dropped silently */
static void load_global_edit_asks(void)
{
    uint32_t ok = 1;
    four_slots();
    song.g[G_BPM] = 141;                              /* A's tempo changed, nothing else */
    project_load(0);
    OK(ui.confirm == CONFIRM_DISCARD);
    ui.confirm = 0;
    proj_load_from(1);                                /* LOAD B: A's tempo kept in its RAM image (A*) */
    OK(proj_loaded() == 1 && proj_slot[0].g[G_BPM] == 141 && slot_dirty(0));
    check("LOAD: a tempo-only edit of the loaded slot asks DISCARD EDITS?; loading another slot keeps it in RAM", (int)ok);
}

#if GRIND_NATIVE
static void cue_requeue_irq(void)
{
    cue_switch(0, 0);
}

static void cue_requeue_preserves_outgoing(void)
{
    uint32_t interrupt, action;
    int ok = 1;
    for (interrupt = 0; interrupt < 2u; interrupt++)
        for (action = 0; action < 3u; action++) {
            const uint32_t key = lk_key(1, 4, P_E1);
            int lock;
            four_slots();
            play();
            trk[1].step[31].on = 1;
            trk[1].p[P_SLEN] = 32;
            lk_put(&mo.b, key, 91, 1);
            OK(cue_slot(1) == 0);
            if (interrupt)
                host_irq_off_hook = cue_requeue_irq;
            else
                OK(cue_switch(0, 0) == 0);
            if (action == 0)
                OK(cue_slot(2) == 0 && cue.q_slot == 3);
            else if (action == 1)
                OK(cue_var(1) == 0 && !cue.q_slot && cue.q_var == 2 && cue.stg_slot == 1);
            else
                OK(cue_slot(0) == 0 && cue.q_slot == 1);
            cue_poll();
            OK(proj_loaded() == 1 && proj_slot[0].t[1].step[31].on && proj_slot[0].t[1].p[P_SLEN] == 32);
            lock = lk_find(&lk_slot[0], key, 1);
            OK(lock >= 0 && lk_slot[0].val[lock] == 91);
            stop();
        }
    check("cue: a new slot or variation request files outgoing steps, timing and locks before staging", ok);
}

/* IER-002: one owner of the cue queue. A GRIND request staged for a boundary (cue.q_gm) and a native slot / variation cue
 * asked for afterwards: the native cue is the valid newer request and wins visibly (the GRIND one goes stale, nothing
 * commits); it is not lost behind the GRIND commit. A native key that queues nothing leaves the GRIND boundary alone. */
static gm_result grind_submit(uint8_t style, gm_boundary at)
{
    gm_config c;
    gm_factory_config(style, &c);
    return gm_runtime_submit(&c, at, GM_REQUEST_STYLE);
}
static void grind_staged(gm_boundary at)              /* four slots saved, A playing, a GRIND request for the boundary staged */
{
    four_slots();
    play();
    host_irq_off_hook = 0;
    grind_submit(2, at);
    run_blk();
    gm_runtime_poll();                                /* (the main loop between two blocks admits it) */
}
static void cue_grind_vs_native(void)
{
    uint32_t mode;
    int ok = 1;
    for (mode = 0; mode < 2u; mode++) {               /* 0: a native slot cue, 1: a native variation cue */
        grind_staged(GM_BOUNDARY_STEP);
        OK(cue.q_gm == 1 && cue.now == 1 && gm_runtime_commits() == 0u && proj_loaded() == 0);
        if (mode == 0u)
            OK(cue_slot(1) == 0 && cue.q_slot == 2u);
        else
            OK(cue_var(1) == 0 && cue.q_var == 2u);
        OK(cue.q_gm == 0);                            /* one owner: the native cue */
        OK(gm_runtime_status() == GM_STALE);          /* the GRIND request is visibly not applied */
        OK(gm_runtime_commits() == 0u);
        OK(cue.now == 0);                             /* GRIND's STEP boundary is gone: the native cue waits for the pattern end */
        OK(cue_switch(0, 0) == 0);                    /* the boundary: the native cue is what switches */
        OK(gm_runtime_commits() == 0u && !cue.q_slot && !cue.q_var && !cue.q_gm);
        if (mode == 0u)
            OK(proj_loaded() == 1);
        else
            OK(var_cur == 1u);
        stop();
    }
    check("cue IER-002: a native slot or variation cue asked after a staged GRIND request wins; it is not lost behind the GRIND commit", (int)ok);
}
static void cue_native_noop_keeps_grind_boundary(void)
{
    int ok = 1;
    grind_staged(GM_BOUNDARY_STEP);
    OK(cue.q_gm == 1 && cue.now == 1);
    OK(cue_slot(0) == 0);                             /* the playing slot's key with no native cue queued: nothing to cancel */
    OK(cue.q_gm == 1 && cue.now == 1);                /* the GRIND request keeps its own STEP boundary */
    OK(cue_var(0) == 0);                              /* the playing variation: likewise */
    OK(cue.q_gm == 1 && cue.now == 1 && gm_runtime_status() != GM_STALE);
    cue_cancel();                                     /* dropping a native cue (editor operations) is not dropping the GRIND one */
    OK(cue.q_gm == 1 && cue.now == 1 && gm_runtime_status() != GM_STALE);
    stop();
    check("cue IER-002: a native key that queues nothing leaves a staged GRIND request and its STEP boundary alone", (int)ok);
}

static void cue_full_native_keeps_grind(void)     /* a native cue refused INSIDE cue_queue (VARIATIONS FULL, as cue_empty_copies) */
{
    uint32_t ok = 1, k;
    pattern_slot(16, 2);
    trk[5].step[9].on = 1;
    trk[5].p[P_SLEN] = 9;
    OK(cue_var(4) == 0 && var_cur == 4u);
    OK(cue_var(1) == 0 && var_cur == 1u);
    OK(cue_var(4) == 0 && var_cur == 4u);
    for (k = 2; k <= 3u; k++) {                       /* the bank is full of dense variations 3, 4 */
        var_make(70 + k, 1000);
        var_put(live_bank(), k, VSP, VTM);
    }
    var_make(80, 1000);                               /* the live variation made dense: its copy does not fit */
    for (k = 0; k < NTRK; k++)
        memcpy(trk[k].step, VS[k], sizeof VS[k]);
    play();
    host_irq_off_hook = 0;
    grind_submit(2, GM_BOUNDARY_STEP);
    run_blk();
    gm_runtime_poll();
    OK(cue.q_gm == 1 && cue.now == 1);
    OK(cue_var(6) == CUE_E_FULL);                     /* refused after the queue was reset, before anything was queued */
    OK(!cue.q_slot && !cue.q_var);
    OK(cue.q_gm == 1 && cue.now == 1 && gm_runtime_status() != GM_STALE);   /* the GRIND request and its STEP boundary stand */
    stop();
    check("cue IER-002: a native cue refused inside cue_queue (VARIATIONS FULL) leaves the staged GRIND request and its boundary alone", (int)ok);
}
static void cue_refused_native_keeps_grind(void)
{
    int ok = 1;
    grind_staged(GM_BOUNDARY_STEP);
    memset(&proj_slot[3], 0, sizeof proj_slot[3]);     /* slot D is empty: the key is refused, nothing is queued */
    OK(cue_slot(3) != 0);
    OK(cue.q_gm == 1 && cue.now == 1 && !cue.q_slot && gm_runtime_status() != GM_STALE);
    stop();
    check("cue IER-002: a refused native cue leaves the staged GRIND request alone", (int)ok);
}

/* EH02 / IER-R02: a LOAD with a GRIND request staged. The audio ISR may publish the request at any moment the LOAD lets the IRQ
 * back on. Published before the outgoing slot is written back, its pattern is filed into that slot; published after it, the
 * LOAD would overwrite it unfiled: lost, never saved, never visible. The LOAD must end the request (or let it be filed), at
 * every one of those moments. */
static uint32_t irq_k, irq_n;
static step_t irq_snap[NTRK][NSTEP];
static int irq_committed;
static uint32_t irq_c0;                               /* (commits so far: the counter runs on across tests) */
static void grind_commit_at_kth_irq(void)
{
    uint32_t i, k;
    if (!cue.q_gm || ++irq_n != irq_k)
        return;
    for (i = 0; i < 4000u && cue.q_gm; i++)
        run_blk();
    if (!cue.q_gm && gm_runtime_commits() == irq_c0 + 1u) {
        irq_committed = 1;
        for (k = 0; k < NTRK; k++)
            memcpy(irq_snap[k], trk[k].step, sizeof irq_snap[k]);
    }
}
static void cue_load_vs_grind(void)
{
    uint32_t ok = 1, k, t;
    for (k = 1; k <= 14u; k++) {
        grind_staged(GM_BOUNDARY_STEP);
        OK(cue.q_gm == 1);
        irq_k = k;
        irq_n = 0;
        irq_c0 = gm_runtime_commits();
        irq_committed = 0;
        host_irq_hook = grind_commit_at_kth_irq;
        project_load(2);
        host_irq_hook = 0;
        cue_poll();
        OK(proj_loaded() == 2);
        if (irq_committed) {                          /* the request was published: its pattern must be in the slot it left */
            for (t = 0; t < NTRK; t++)
                OK(!memcmp(proj_slot[0].t[t].step, irq_snap[t], sizeof irq_snap[t]));
        } else {                                      /* or it never was: visibly not applied, nothing left staged */
            OK(!cue.q_gm && gm_runtime_commits() == irq_c0 && gm_runtime_status() == GM_STALE);   /* (NOT APPLIED, visibly) */
        }
        stop();
    }
    check("cue EH02-02: a LOAD never loses a staged GRIND request's publication (filed into the slot it leaves, or not applied)", (int)ok);
}

/* ---- EH02: the arbitration contract of a GRIND publication and a native cue, through the real sequencer.
 * A request has three moments: INITIATION (the key or the submit: nothing of the queue changes), ADMISSION (it owns the queue
 * and its boundary: a native cue after cue_stage accepted it, in the IRQ-off block of cue_queue; a GRIND request when the
 * main loop's poll admits it) and PUBLICATION (the switch at the boundary, in the audio ISR). Admission order decides: a native
 * cue admitted after a staged GRIND request cancels it (visibly); a GRIND request admitted while a native cue is queued waits.
 * A publication that comes before the other side's admission is a done fact: its result is the live state the native cue's
 * outgoing filing and its capacity check must see. */
static step_t pub_st[NTRK][NSTEP];
static int16_t pub_tm[NTRK][4];
static uint32_t pub_n, pub_ok, pub_blocks;
static gm_boundary pub_at;
static void pub_snap(void)
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        memcpy(pub_st[k], trk[k].step, sizeof pub_st[k]);
        for (j = 0; j < 4u; j++)
            pub_tm[k][j] = trk[k].p[CHAIN_TIMING[j]];
    }
}
static int pub_same_live(void)
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        if (memcmp(pub_st[k], trk[k].step, sizeof pub_st[k]))
            return 0;
        for (j = 0; j < 4u; j++)
            if (pub_tm[k][j] != trk[k].p[CHAIN_TIMING[j]])
                return 0;
    }
    return 1;
}
/* the audio blocks until the staged GRIND request publishes (the real sequencer): at its boundary or the check fails. STEP: the
 * soonest next step of any track; END (PATTERN): only in the block that holds the longest pattern's last step's end */
static void grind_publish_now(void)
{
    uint32_t i, c0 = gm_runtime_commits();
    for (i = 0; i < 4000u && cue.q_gm; i++) {
        track_t *l = &trk[cue_longest()];
        uint32_t last = l->seq_idx + 1u == (uint32_t)clamp(l->p[P_SLEN], 1, NSTEP);
        run_blk();
        if (!cue.q_gm) {
            if (pub_at == GM_BOUNDARY_PATTERN)
                pub_ok &= last;
            else
                pub_ok &= i * CTL <= div_samples(2) + 2u * CTL;
            pub_blocks = i;
        }
    }
    if (gm_runtime_commits() == c0 + 1u) {
        pub_n++;
        pub_snap();
    }
}
static void hook_pub_before_stage(void) { host_irq_hook = 0; grind_publish_now(); }
static void hook_pub_arm(void) { host_irq_hook = 0; host_irq_off_hook = grind_publish_now; }   /* the next IRQ-off is the publication block's */
static void grind_stage_now(gm_boundary at)           /* a request staged on the running transport (no new fixture) */
{
    play();
    host_irq_off_hook = 0;
    pub_at = at;
    pub_ok = 1;
    pub_n = 0;
    pub_blocks = 0;
    grind_submit(2, at);
    run_blk();
    gm_runtime_poll();
}
typedef struct { step_t st[NTRK][NSTEP]; int16_t tm[NTRK][4]; uint32_t has; } vdump_t;
static vdump_t vd_before[VAR_N], vd_after[VAR_N];
static void bank_dump(vdump_t *d, uint32_t skip)      /* every used variation of the live bank but skip, decoded */
{
    uint32_t v, k;
    for (v = 0; v < VAR_N; v++) {
        d[v].has = v != skip && var_get(live_bank(), v, VRP, VTR) == 1;
        if (d[v].has) {
            for (k = 0; k < NTRK; k++)
                memcpy(d[v].st[k], VR[k], sizeof d[v].st[k]);
            memcpy(d[v].tm, VTR, sizeof d[v].tm);
        }
    }
}
static int bank_dump_same(void)
{
    uint32_t v;
    for (v = 0; v < VAR_N; v++)
        if (vd_before[v].has && (!vd_after[v].has || memcmp(&vd_before[v], &vd_after[v], sizeof vd_before[v])))
            return 0;
    return 1;
}
/* the outgoing state (the published pattern) is somewhere: live, in the slot record (variation 1), or in the variation entry */
static int pub_filed(uint32_t slot, uint32_t var)
{
    uint32_t k, j;
    if (var) {
        if (var_get(live_bank(), var, VRP, VTR) != 1)
            return 0;
        for (k = 0; k < NTRK; k++)
            if (memcmp(VR[k], pub_st[k], sizeof VR[k]))
                return 0;
        return !memcmp(VTR, pub_tm, sizeof VTR);
    }
    for (k = 0; k < NTRK; k++) {
        if (memcmp(proj_slot[slot].t[k].step, pub_st[k], sizeof pub_st[k]))
            return 0;
        for (j = 0; j < 4u; j++)
            if (proj_slot[slot].t[k].p[CHAIN_TIMING[j]] != pub_tm[k][j])
                return 0;
    }
    return 1;
}
/* the real sequencer to the native cue's switch; 1 when it switched in the block that holds the longest pattern's end */
static int native_switch_at_end(void)
{
    uint32_t i;
    for (i = 0; i < 4000u && (cue.q_slot || cue.q_var); i++) {
        track_t *l = &trk[cue_longest()];
        uint32_t last = l->seq_idx + 1u == (uint32_t)clamp(l->p[P_SLEN], 1, NSTEP);
        run_blk();
        cue_poll();
        if (!cue.q_slot && !cue.q_var)
            return (int)last;
    }
    return 0;
}
enum { K_SLOT, K_VAR_EXIST, K_VAR_COPY, K_NKIND };
static int eh02_fire(uint32_t kind)                   /* the native key; the refusal code or 0 */
{
    if (kind == K_SLOT)
        return cue_slot(1);
    if (kind == K_VAR_EXIST)
        return cue_var(1);
    return cue_var(4);
}
static int eh02_queued(uint32_t kind) { return kind == K_SLOT ? cue.q_slot == 2u : cue.q_var != 0u; }
/* near capacity: fillers into variations 3.. (never the live one, never the target) until the live variation's file-out fits as
 * it is and no longer as the published pattern would make it. cue_out_fits is the firmware's own question. */
static int fits_with(const step_t (*st)[NSTEP], uint32_t copy)
{
    static step_t keep[NTRK][NSTEP];
    uint32_t k, r;
    for (k = 0; k < NTRK; k++) {
        memcpy(keep[k], trk[k].step, sizeof keep[k]);
        memcpy(trk[k].step, st[k], sizeof keep[k]);
    }
    r = (uint32_t)cue_out_fits(live_bank(), copy);
    for (k = 0; k < NTRK; k++)
        memcpy(trk[k].step, keep[k], sizeof keep[k]);
    return (int)r;
}
static step_t cap_before[NTRK][NSTEP];
static int near_capacity(uint32_t copy, uint32_t target)   /* pub_st is the pattern the GRIND request will publish */
{
    uint32_t v;
    int32_t pm;
    for (v = 2; v < VAR_N; v++) {
        if (v == var_cur || v == target)
            continue;
        for (pm = 1000; pm >= 0; pm -= 10) {
            var_make(100u + v, (uint32_t)pm);
            if (var_put(live_bank(), v, VSP, VTM) == 0 && fits_with(cap_before, copy))
                break;                                /* (the last one that still lets the live variation file out as it is) */
        }
        if (!fits_with(pub_st, copy))
            return fits_with(cap_before, copy);
    }
    return 0;
}
static int pub_filed_in(const var_bank_t *b, uint32_t slot, uint32_t var)
{
    uint32_t k;
    if (var) {
        if (var_get(b, var, VRP, VTR) != 1)
            return 0;
        for (k = 0; k < NTRK; k++)
            if (memcmp(VR[k], pub_st[k], sizeof VR[k]))
                return 0;
        return !memcmp(VTR, pub_tm, sizeof VTR);
    }
    return pub_filed(slot, 0);
}
static void eh02_fixture(uint32_t nearcap)
{
    pattern_slot(16, 2);
    if (nearcap)
        cue_var(2);                                   /* the live variation is a used one: its file-out is what must fit */
}
/* One cell of the matrix: a native cue (slot, existing variation, unused variation = copy) fired while a GRIND request for
 * boundary `at` is staged; the request publishes through the real sequencer either before cue_stage runs (where 0) or between the
 * capacity check and the publication of the native cue (where 1). */
static int eh02_cell(uint32_t kind, uint32_t where, gm_boundary at, uint32_t nearcap)
{
    uint32_t ok = 1, old_var, target = kind == K_VAR_COPY ? 4u : 1u;
    int r;
    eh02_fixture(nearcap);                            /* (the probe: what this request publishes) */
    grind_stage_now(at);
    grind_publish_now();
    stop();
    OK(pub_n == 1u);
    eh02_fixture(nearcap);
    {
        uint32_t k;
        for (k = 0; k < NTRK; k++)
            memcpy(cap_before[k], trk[k].step, sizeof cap_before[k]);
    }
    if (nearcap)
        OK(near_capacity(kind == K_VAR_COPY ? 4u : 0u, target));   /* it fits as it is, and not as the request will leave it */
    old_var = var_cur;
    grind_stage_now(at);
    OK(cue.q_gm == 1);
    bank_dump(vd_before, old_var);
    host_irq_hook = where ? hook_pub_arm : hook_pub_before_stage;
    r = eh02_fire(kind);
    host_irq_hook = 0;
    host_irq_off_hook = 0;
    OK(pub_n == 1u && pub_ok);                        /* published once, at its own boundary */
    OK(!cue.q_gm);
    if (r == 0) {
        OK(eh02_queued(kind));                        /* admitted: queued for its own boundary */
        OK(native_switch_at_end());                   /* the pattern end, through the real sequencer */
        OK(var_cur != old_var || kind == K_SLOT);
        if (kind == K_SLOT)
            OK(pub_filed_in(&var_buf[var_play ^ 1u], 0, old_var));
        else
            OK(pub_filed_in(live_bank(), 0, old_var));
        OK(!str_eq(ui.msg, "VARIATIONS FULL"));       /* nothing was dropped at the file-out */
    } else {
        OK(nearcap && r == CUE_E_FULL);               /* refused: only a full bank may refuse */
        OK(!cue.q_slot && !cue.q_var && pub_same_live() && var_cur == old_var);   /* the published pattern plays on, filed by nothing yet */
    }
    if (r != 0 || kind != K_SLOT) {
        bank_dump(vd_after, r == 0 ? old_var : old_var);
        OK(bank_dump_same());                         /* no other variation changed */
    }
    stop();
    if (!ok)
        printf("      EH02 cell kind=%u where=%u at=%u near=%u r=%d line=%d\n", kind, where, (unsigned)at, nearcap, r, fail_line);
    return (int)ok;
}
static void cue_eh02_window(void)
{
    uint32_t ok = 1, kind, where, nearcap, a;
    for (nearcap = 0; nearcap < 2u; nearcap++)
        for (kind = 0; kind < K_NKIND; kind++)
            for (where = 0; where < 2u; where++)
                for (a = 0; a < 2u; a++) {
                    fail_line = 0;
                    ok &= (uint32_t)eh02_cell(kind, where, a ? GM_BOUNDARY_PATTERN : GM_BOUNDARY_STEP, nearcap);
                }
    check("cue EH02-01: a GRIND request publishing around a native cue's staging and capacity check (slot, existing variation, unused copy; normal and near-capacity bank; STEP and END): published once at its boundary, the native cue is queued and switches at the pattern end with the published pattern filed, or is refused FULL with nothing lost", (int)ok);
}
/* A native cue the cue engine refuses leaves an unrelated staged GRIND request, and its boundary, to the real sequencer. */
enum { R_EMPTY, R_FULL, R_PARK, R_NKIND };
static int eh02_reject_cell(uint32_t kind, gm_boundary at)
{
    uint32_t ok = 1, k, c0;
    int r = 0;
    if (kind == R_PARK) {                             /* as cue_park_refused: C parked unsaved, A's variation 2 edited */
        pattern_slot(16, 2);
        cue_slot(2);
        cue_var(1);
        trk[4].step[4].on = 1;
        cue_slot(0);
        cue_var(1);
        trk[4].step[6].on = 1;
    } else if (kind == R_FULL) {                      /* as cue_full_native_keeps_grind */
        pattern_slot(16, 2);
        trk[5].step[9].on = 1;
        trk[5].p[P_SLEN] = 9;
        cue_var(4);
        cue_var(1);
        cue_var(4);
        for (k = 2; k <= 3u; k++) {
            var_make(70 + k, 1000);
            var_put(live_bank(), k, VSP, VTM);
        }
        var_make(80, 1000);
        for (k = 0; k < NTRK; k++)
            memcpy(trk[k].step, VS[k], sizeof VS[k]);
    } else {
        pattern_slot(16, 2);
        memset(&proj_slot[3], 0, sizeof proj_slot[3]);
    }
    grind_stage_now(at);
    c0 = gm_runtime_commits();
    OK(cue.q_gm == 1 && cue.now == (at == GM_BOUNDARY_STEP ? 1u : 0u));
    r = kind == R_EMPTY ? cue_slot(3) : kind == R_FULL ? cue_var(6) : cue_slot(1);
    OK(r == (kind == R_EMPTY ? r : kind == R_FULL ? CUE_E_FULL : CUE_E_PARK + 2) && r != 0);
    OK(!cue.q_slot && !cue.q_var && cue.q_gm == 1 && gm_runtime_status() != GM_STALE);
    OK(cue.now == (at == GM_BOUNDARY_STEP ? 1u : 0u));
    OK(gm_runtime_commits() == c0);
    grind_publish_now();                              /* its own boundary, through the real sequencer */
    OK(pub_n == 1u && pub_ok && gm_runtime_commits() == c0 + 1u && !cue.q_gm);
    stop();
    if (!ok)
        printf("      EH02 reject kind=%u at=%u r=%d line=%d\n", kind, (unsigned)at, r, fail_line);
    return (int)ok;
}
static void cue_eh02_rejected(void)
{
    uint32_t ok = 1, kind, a;
    for (kind = 0; kind < R_NKIND; kind++)
        for (a = 0; a < 2u; a++) {
            fail_line = 0;
            ok &= (uint32_t)eh02_reject_cell(kind, a ? GM_BOUNDARY_PATTERN : GM_BOUNDARY_STEP);
        }
    check("cue EH02-03: a native cue refused (empty slot, VARIATIONS FULL, SAVE C FIRST) leaves an unrelated staged GRIND request and its STEP / END boundary alone: it then publishes once at that boundary through the real sequencer", (int)ok);
}
/* LOAD refused. What a refused LOAD does to a staged GRIND request is decided by where it is refused: before cue_cancel_context
 * (STOP TO LOAD, locked UI) nothing happens and the request stands; after it (SAVE x FIRST, VARIATIONS FULL, EMPTY SLOT) the
 * request is gone, as a queued native cue is, because the cancellation has to come before the writeback and a refusal is only
 * known after it. */
static void cue_eh02_load_refused(void)
{
    uint32_t ok = 1, c0;
    pattern_slot(16, 2);                              /* STOP TO LOAD: a song reads the slots */
    grind_stage_now(GM_BOUNDARY_STEP);
    c0 = gm_runtime_commits();
    chain.running = 1;                                /* (no frame runs while it is faked) */
    proj_load_from(1);
    chain.running = 0;
    OK(str_eq(ui.msg, "STOP TO LOAD") && proj_loaded() == 0);
    OK(cue.q_gm == 1 && cue.now == 1 && gm_runtime_status() != GM_STALE && gm_runtime_commits() == c0);
    stop();
    pattern_slot(16, 2);                              /* SAVE C FIRST: the park holds C's unsaved variations */
    cue_slot(2);
    cue_var(1);
    trk[4].step[4].on = 1;
    cue_slot(0);
    cue_var(1);
    trk[4].step[6].on = 1;
    grind_stage_now(GM_BOUNDARY_STEP);
    OK(cue.q_gm == 1 && cue.now == 1);
    c0 = gm_runtime_commits();
    proj_load_from(1);
    OK(str_eq(ui.msg, "SAVE C FIRST") && proj_loaded() == 0);
    OK(!cue.q_gm && cue.now == 0 && gm_runtime_commits() == c0 && trk[4].step[6].on && gm_runtime_status() == GM_STALE);   /* refused, the request dropped, the live edits stand */
    stop();
    fresh();                                          /* EMPTY SLOT: only slot A was ever saved */
    project_save(0);
    project_load(0);
    grind_stage_now(GM_BOUNDARY_STEP);
    OK(cue.q_gm == 1 && cue.now == 1);
    c0 = gm_runtime_commits();
    proj_load_from(3);
    OK(str_eq(ui.msg, "EMPTY SLOT") && proj_loaded() == 0);
    OK(!cue.q_gm && cue.now == 0 && gm_runtime_commits() == c0 && gm_runtime_status() == GM_STALE);
    stop();
    check("cue EH02-04: a refused LOAD keeps a staged GRIND request when it is refused before the cancellation (STOP TO LOAD) and drops it when it is refused after it (SAVE C FIRST, EMPTY SLOT)", (int)ok);
}

/* ---- EH03 / IER-003: the capacity guarantee at the boundary itself.
 * cue_out_fits judges the live pattern when a cue is admitted and once a frame (cue_poll). An edit between the last frame's
 * check and the boundary (a bulk write from the editor: one command, 64 steps with microtiming = 256 B) is judged by nobody: the
 * ISR switched, and the outgoing pattern no longer fit its entry: VARIATIONS FULL at the file-out, the edit gone. */
enum { CAP_END, CAP_STEP };
static uint32_t cap_after(uint32_t copy)              /* the bank's bytes once the live pattern is filed (and copied into entry copy) */
{
    const step_t *p[NTRK];
    uint32_t k, used = live_bank()->used, need;
    for (k = 0; k < NTRK; k++)
        p[k] = trk[k].step;
    need = var_need(p);
    if (var_cur)                                      /* (variation 1 lives in the record: no bank space) */
        used = used - var_entry(live_bank(), var_cur) + need;
    if (copy)
        used = used - var_entry(live_bank(), copy) + need;
    return used;
}
/* fillers into variations 2.. (not the live one, not the target) and one tuned entry: afterwards cap_after(copy) leaves exactly
 * `room` bytes of the bank (negative: that many too many) */
static int cap_build(uint32_t target, uint32_t copy, int32_t room)
{
    static const uint32_t FILL[] = {2, 3, 4};
    uint32_t i, v, f0, S, m, a = 0, b = 0, c;
    const uint32_t tuner = 5;
    for (i = 0; i < 3u; i++) {
        v = FILL[i];
        if (v == target || v == var_cur)
            continue;
        var_make(300u + v, 450u + 80u * i);
        if (var_put(live_bank(), v, VSP, VTM) < 0)
            return 0;
    }
    f0 = cap_after(copy);
    if ((int32_t)VAR_CAP - room < (int32_t)f0)
        return 0;
    S = 2u + (VAR_CAP - (uint32_t)room - f0);         /* the tuner's entry size: it is 2 B now */
    if (S < 98u || S > 2146u)
        return 0;
    m = S - 98u;
    for (b = 0; b < 3u && (m - 4u * b) % 3u; b++)
        ;
    if (m < 4u * b || (m - 4u * b) % 3u)
        return 0;
    a = (m - 4u * b) / 3u;
    memset(VS, 0, sizeof VS);
    memset(VTM, 0, sizeof VTM);
    for (c = 0; c < a + b && c < 512u; c++) {
        step_t *st = &VS[c / NSTEP][c % NSTEP];
        st->on = 1;
        if (c >= a)
            st->micro = 7;
    }
    if (a + b > 512u || var_put(live_bank(), tuner, VSP, VTM) < 0)
        return 0;
    return cap_after(copy) == VAR_CAP - (uint32_t)room;
}
static uint32_t cap_rev, cap_epoch;
static project_t cap_slots[4];
static lk_bank_t cap_lk[4];
static step_t cap_grown[NTRK][NSTEP];
static int16_t cap_grown_tm[NTRK][4];
static void cap_grow(void)                            /* the editor's bulk write (ED_STEPS_SET with NUDGE): 64 steps, 4 B each */
{
    uint32_t i, k, j;
    fm1_irq_off();
    for (i = 0; i < NSTEP; i++) {
        trk[7].step[i].on = 1;
        trk[7].step[i].micro = 10;
    }
    fm1_irq_on();
    for (k = 0; k < NTRK; k++) {
        memcpy(cap_grown[k], trk[k].step, sizeof cap_grown[k]);
        for (j = 0; j < 4u; j++)
            cap_grown_tm[k][j] = trk[k].p[CHAIN_TIMING[j]];
    }
}
static int cap_entry_is_grown(const var_bank_t *b, uint32_t v)
{
    uint32_t k;
    if (var_get(b, v, VRP, VTR) != 1)
        return 0;
    for (k = 0; k < NTRK; k++)
        if (memcmp(VR[k], cap_grown[k], sizeof VR[k]))
            return 0;
    return !memcmp(VTR, cap_grown_tm, sizeof VTR);
}
static int cap_live_is_grown(void)
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        if (memcmp(trk[k].step, cap_grown[k], sizeof cap_grown[k]))
            return 0;
        for (j = 0; j < 4u; j++)
            if (trk[k].p[CHAIN_TIMING[j]] != cap_grown_tm[k][j])
                return 0;
    }
    return 1;
}
/* one cell: kind (K_SLOT, K_VAR_EXIST, K_VAR_COPY), boundary, delta = the bytes the bank has left once the live pattern is filed
 * after the edit (0 exactly full, -1 one byte too many, +1 one to spare) */
static int cap_cell(uint32_t kind, uint32_t at, int32_t delta)
{
    static var_bank_t before;
    uint32_t ok = 1, old = 1, target = kind == K_VAR_EXIST ? 2u : kind == K_VAR_COPY ? 6u : 0u, copy = kind == K_VAR_COPY ? target : 0u, i;
    int32_t room = 256 * (copy ? 2 : 1) + delta;      /* before the edit */
    int r;
    pattern_slot(16, 2);
    OK(cue_var(old) == 0 && var_cur == old);
    if (kind == K_VAR_EXIST) {                        /* the target is used already */
        var_make(41, 200);
        OK(var_put(live_bank(), target, VSP, VTM) >= 0);
    }
    OK(cap_build(target, copy, room));
    play();
    for (i = 0; i < 60u; i++) {
        run_blk();
        cue_poll();
    }
    r = kind == K_SLOT ? cue_slot(1) : cue_var(target);
    OK(r == 0 && (kind == K_SLOT ? cue.q_slot == 2u : cue.q_var == target + 1u));   /* admitted: it fits, with the margin to spare */
    if (at == CAP_STEP)
        OK((kind == K_SLOT ? cue_slot(1) : cue_var(target)) == 0 && cue.now);
    before = *live_bank();
    gm_keep_set(3, 9, 1);                             /* KEEP and UNDO belong to the pattern that plays: a refused switch leaves them */
    gmrt.undo_ok = 1;
    cap_rev = be_sx_rev;
    cap_epoch = be_sx_epoch;
    memcpy(cap_slots, proj_slot, sizeof cap_slots);
    memcpy(cap_lk, lk_slot, sizeof cap_lk);
    if (at == CAP_END) {                              /* the pattern's last step: the polls that remain are skipped below */
        for (i = 0; i < 4000u; i++) {
            track_t *l = &trk[cue_longest()];
            if (l->seq_idx + 1u == (uint32_t)clamp(l->p[P_SLEN], 1, NSTEP))
                break;
            run_blk();
            cue_poll();
        }
        OK(cue.q_slot || cue.q_var);
    }
    cap_grow();                                       /* after the last check, before the boundary */
    ui.msg[0] = 0;
    for (i = 0; i < 4000u && (cue.q_slot || cue.q_var); i++)
        run_blk();                                    /* (no frame in between: no cue_poll) */
    OK(!cue.q_slot && !cue.q_var);
    cue_poll();
    if (delta < 0) {                                  /* it cannot fit: refused at the boundary, nothing lost */
        OK(var_cur == old && proj_loaded() == 0);
        OK(cap_live_is_grown());                      /* every edited cell and the timing still live */
        OK(!memcmp(live_bank(), &before, sizeof before));
        OK(str_eq(ui.msg, "VARIATIONS FULL"));
        OK(gm_keep_get(3, 9) == 1 && gmrt.undo_ok == 1 && be_sx_rev == cap_rev && be_sx_epoch == cap_epoch);   /* TX-04: KEEP, UNDO, the session token (epoch and revision) */
        OK(!memcmp(cap_slots, proj_slot, sizeof cap_slots) && !memcmp(cap_lk, lk_slot, sizeof cap_lk));   /* TX-09: nothing else touched */
        for (i = 0; i < 400u; i++)                    /* a slot's fade recovers: no stuck fade, no silence */
            run_blk();
        OK(!cue.fade && mix_fade == 32767);
    } else {                                          /* it fits: switched, the outgoing pattern filed whole */
        OK(kind == K_SLOT ? proj_loaded() == 1 : var_cur == target);
        OK(cap_entry_is_grown(kind == K_SLOT ? &var_buf[var_play ^ 1u] : live_bank(), old));
        if (copy)
            OK(cap_entry_is_grown(live_bank(), copy));    /* the new variation starts as that copy */
        OK(!str_eq(ui.msg, "VARIATIONS FULL"));
        OK(gm_keep_get(3, 9) == 0 && gmrt.undo_ok == 0);   /* TX-05: the context changed: KEEP and UNDO went with the old pattern */
        OK(be_sx_epoch != cap_epoch);                      /* ... and a session token from before is stale (the epoch moved) */
    }
    stop();
    return (int)ok;
}
static void cue_eh03_cap(void)
{
    static const int32_t DELTA[] = {-1, 0, 1};
    static const char *const KN[] = {"slot", "existing variation", "unused variation (a copy)"};
    uint32_t kind, at, d;
    for (kind = 0; kind < K_NKIND; kind++) {
        for (at = 0; at < 2u; at++) {
            uint32_t ok = 1;
            for (d = 0; d < 3u; d++) {
                int good = cap_cell(kind, at, DELTA[d]);
                if (!good)
                    printf("     (cap cell: %s, %s, delta %d)\n", KN[kind], at ? "STEP" : "END", (int)DELTA[d]);
                OK(good);
            }
            {
                char what[200];
                snprintf(what, sizeof what, "cue EH03-CAP: %s, %s boundary: an edit after the last check that the bank cannot hold is refused at the boundary with every edit kept, one that fits (exactly full, one spare) is filed whole", KN[kind], at ? "STEP" : "END");
                check(what, (int)ok);
            }
        }
    }
}

/* ---- EH03 / IER-004: the outgoing pattern of a copy switch is the boundary's, not whatever the live tracks hold when the main loop
 * gets to file it. A copy changes nothing at the boundary (the live steps ARE the new variation's), so the ISR never saved the
 * outgoing state: cue_file_out read it from the live tracks, after the new variation's first edit. */
static step_t sn_st[NTRK][NSTEP], sn_post[NTRK][NSTEP];
static int16_t sn_tm[NTRK][4], sn_post_tm[NTRK][4];
static void sn_take(step_t (*st)[NSTEP], int16_t (*tm)[4])
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        memcpy(st[k], trk[k].step, sizeof st[k]);
        for (j = 0; j < 4u; j++)
            tm[k][j] = trk[k].p[CHAIN_TIMING[j]];
    }
}
static int sn_entry_is(const var_bank_t *b, uint32_t v, step_t (*st)[NSTEP], int16_t (*tm)[4])
{
    uint32_t k;
    if (var_get(b, v, VRP, VTR) != 1)
        return 0;
    for (k = 0; k < NTRK; k++)
        if (memcmp(VR[k], st[k], sizeof VR[k]))
            return 0;
    return !memcmp(VTR, tm, sizeof VTR);
}
static int sn_record_is(uint32_t slot, step_t (*st)[NSTEP], int16_t (*tm)[4])
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        if (memcmp(proj_slot[slot].t[k].step, st[k], sizeof st[k]))
            return 0;
        for (j = 0; j < 4u; j++)
            if (proj_slot[slot].t[k].p[CHAIN_TIMING[j]] != tm[k][j])
                return 0;
    }
    return 1;
}
static int sn_live_is(step_t (*st)[NSTEP], int16_t (*tm)[4])
{
    uint32_t k, j;
    for (k = 0; k < NTRK; k++) {
        if (memcmp(trk[k].step, st[k], sizeof st[k]))
            return 0;
        for (j = 0; j < 4u; j++)
            if (trk[k].p[CHAIN_TIMING[j]] != tm[k][j])
                return 0;
    }
    return 1;
}
static uint32_t sn_diff_cells(step_t (*a)[NSTEP], step_t (*b)[NSTEP])
{
    uint32_t k, i, n = 0;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NSTEP; i++)
            n += memcmp(&a[k][i], &b[k][i], sizeof(step_t)) != 0;
    return n;
}
enum { SN_REC, SN_MIXED, SN_LOCK };
/* the real sequencer to the copy's switch, no frame in between (cue_poll has not filed it yet) */
static int sn_switch_unfiled(uint32_t target)
{
    uint32_t i;
    for (i = 0; i < 4000u && cue.q_var; i++)
        run_blk();
    return !cue.q_var && var_cur == target && cue.done;
}
static void sn_edit(uint32_t edit)                    /* B's first edits, after the boundary */
{
    track_t *t = &trk[7];
    if (edit == SN_REC) {                             /* a recorded hit: the real input path */
        song.rec |= 1u << 7;
        input_hit(t, 127u);
        song.rec &= (uint8_t)~(1u << 7);
    } else {                                          /* note, accent, tie, condition, microtiming, timing */
        t->step[3].on = 1;
        t->step[3].nt = 5;
        t->step[3].acc = 1;
        t->step[4].tie = 1;
        t->step[4].on = 1;
        t->step[5].cond = 3;
        t->step[5].on = 1;
        t->step[6].micro = -20;
        t->step[6].on = 1;
        t->p[P_SSWING] = 12;
        t->p[P_SLEN] = 12;
    }
}
/* base: A is variation 1 (the record); else variation 2 */
static int snap_cell(uint32_t base, uint32_t edit, uint32_t relock)
{
    uint32_t ok = 1, i, old = base ? 0u : 1u, target = 6u;
    pattern_slot(16, 2);
    if (!base)
        OK(cue_var(old) == 0 && var_cur == old);
    play();
    for (i = 0; i < 60u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(target) == 0 && cue.q_var == target + 1u);
    sn_take(sn_st, sn_tm);                            /* A, as it is when the boundary comes */
    OK(sn_switch_unfiled(target));
    sn_edit(edit);
    sn_take(sn_post, sn_post_tm);
    OK(sn_diff_cells(sn_st, sn_post) >= 1u);          /* the edit changed B's live steps */
    if (relock) {                                     /* another cue before the first one is filed: it files first */
        OK(cue_var(old) == 0 && cue.q_var == old + 1u);
    } else {
        cue_poll();
    }
    OK(old ? sn_entry_is(live_bank(), old, sn_st, sn_tm) : sn_record_is(0, sn_st, sn_tm));   /* A is exactly its boundary state */
    OK(sn_live_is(sn_post, sn_post_tm));              /* B's live edits are still there */
    if (!relock)
        OK(sn_entry_is(live_bank(), target, sn_post, sn_post_tm));   /* B: the copy and its edits */
    stop();
    if (!relock) {                                    /* back to A: exactly what it was */
        OK(cue_var(old) == 0 && var_cur == old);
        OK(sn_live_is(sn_st, sn_tm));
    }
    return (int)ok;
}
/* SNAP-06: B grows after the publication, past what the bank has left. A and B's first state (the snapshot) are stored, B's
 * live edits stay live and the slot stays unsaved: a failed write-back is no clean baseline. */
static int snap_growth_cell(uint32_t base)
{
    uint32_t ok = 1, i, old = base ? 0u : 1u, target = 6u, k, j;
    pattern_slot(16, 2);
    if (!base)
        OK(cue_var(old) == 0 && var_cur == old);
    OK(cap_build(target, target, 200));               /* admitted with 200 B to spare after A and B's copy */
    play();
    for (i = 0; i < 60u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(target) == 0 && cue.q_var == target + 1u);
    sn_take(sn_st, sn_tm);
    OK(sn_switch_unfiled(target));
    cap_grow();                                       /* B, +256 B: the bank has 200 */
    sn_take(sn_post, sn_post_tm);
    ui.msg[0] = 0;
    cue_poll();
    OK(old ? sn_entry_is(live_bank(), old, sn_st, sn_tm) : sn_record_is(0, sn_st, sn_tm));   /* A intact */
    OK(sn_entry_is(live_bank(), target, sn_st, sn_tm));   /* B's stored first state: the copy, not its later edit */
    OK(sn_live_is(sn_post, sn_post_tm));              /* B's edits live */
    OK(str_eq(ui.msg, "VARIATIONS FULL"));
    OK(slot_dirty(0));                                /* not clean: the live state is not what is stored */
    stop();
    OK(cue_var(old) == CUE_E_FULL && var_cur == target);   /* leaving B would lose its edits: refused */
    OK(sn_live_is(sn_post, sn_post_tm));
    for (k = 0; k < NTRK; k++)
        for (j = 0; j < 4u; j++)
            OK(trk[k].p[CHAIN_TIMING[j]] == sn_post_tm[k][j]);
    return (int)ok;
}
static void cue_eh03_snap(void)
{
    static const char *const BN[] = {"outgoing variation 2", "outgoing variation 1 (the record)"};
    static const char *const EN[] = {"a recorded hit", "note, accent, tie, condition, microtiming and timing edits"};
    uint32_t base, edit, relock;
    for (base = 0; base < 2u; base++)
        for (edit = 0; edit < 2u; edit++)
            for (relock = 0; relock < 2u; relock++) {
                char what[220];
                int ok = snap_cell(base, edit, relock);
                snprintf(what, sizeof what, "cue EH03-SNAP: %s, %s after the copy's boundary%s: the outgoing variation is exactly its boundary state, the new one keeps its edits", BN[base], EN[edit], relock ? ", another cue first" : "");
                check(what, ok);
            }
    for (base = 0; base < 2u; base++) {
        int ok = snap_growth_cell(base);
        check(base ? "cue EH03-SNAP-06: the record's copy that grows after the boundary past what the bank holds: the outgoing state and the copy's first state are stored, the live edits stay, the slot stays unsaved, leaving is refused"
                   : "cue EH03-SNAP-06: a variation's copy that grows after the boundary past what the bank holds: the outgoing state and the copy's first state are stored, the live edits stay, the slot stays unsaved, leaving is refused", ok);
    }
}

/* CAP-06: recording grows the live variation while a variation cue waits. Every frame's check and the boundary's own proof see it:
 * either the cue is dropped on a frame (VARIATIONS FULL, the hits all live) or it switches and the outgoing pattern is filed
 * exactly as it was in the last block before the boundary. All eight tracks record, a hit each block. */
static int cap_record_cell(uint32_t room)
{
    static step_t last[NTRK][NSTEP];
    static int16_t last_tm[NTRK][4];
    static var_bank_t before;
    uint32_t ok = 1, i, k, old = 1, target = 2, hits = 0, switched = 0;
    pattern_slot(16, 2);
    OK(cue_var(old) == 0);
    var_make(41, 200);
    OK(var_put(live_bank(), target, VSP, VTM) >= 0);
    OK(cap_build(target, 0, (int32_t)room));
    play();
    for (i = 0; i < 40u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(target) == 0 && cue.q_var == target + 1u);
    before = *live_bank();
    song.rec = 0xFF;
    ui.msg[0] = 0;
    for (i = 0; i < 4000u && cue.q_var; i++) {
        sn_take(last, last_tm);
        if (i % 3u == 0u)
            for (k = 0; k < NTRK; k++) {
                input_hit(&trk[k], 100u);
                hits++;
            }
        sn_take(last, last_tm);                       /* (the recorded state is what the boundary's block starts from) */
        run_blk();
        if (!cue.q_var && var_cur == target)
            switched = 1;
        if (!switched)
            cue_poll();
    }
    song.rec = 0;
    OK(hits > 0);
    if (switched) {
        cue_poll();
        OK(var_cur == target && sn_entry_is(live_bank(), old, last, last_tm));   /* filed as it was, whole */
        OK(!str_eq(ui.msg, "VARIATIONS FULL"));
    } else {
        OK(var_cur == old && !cue.q_var && str_eq(ui.msg, "VARIATIONS FULL"));    /* a frame dropped it */
        OK(sn_live_is(last, last_tm));                                          /* every recorded hit is live */
        OK(!memcmp(live_bank(), &before, sizeof before));
    }
    stop();
    return (int)ok;
}
/* TX-01: STOP before the boundary: the request ends, no outgoing snapshot is left owned, the next one works */
static int tx_stop_cell(void)
{
    static var_bank_t before;
    uint32_t ok = 1, i;
    pattern_slot(16, 2);
    OK(cue_var(1) == 0);
    play();
    for (i = 0; i < 30u; i++) {
        run_blk();
        cue_poll();
    }
    before = *live_bank();
    OK(cue_var(6) == 0 && cue.q_var == 7u);
    stop();
    OK(!cue.q_var && !cue.q_slot && !cue.done && cue.out == STG_NONE && var_cur == 1u);
    OK(!memcmp(live_bank(), &before, sizeof before));
    play();
    for (i = 0; i < 30u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(6) == 0);
    sn_take(sn_st, sn_tm);
    OK(sn_switch_unfiled(6u));
    sn_edit(SN_REC);
    cue_poll();
    OK(sn_entry_is(live_bank(), 1u, sn_st, sn_tm));   /* the second request's outgoing state is its own boundary's */
    stop();
    return (int)ok;
}
/* TX-02: a LOAD while a copy cue waits (the request is dropped with the IRQ off, EH02): the old project keeps its live edits and the
 * new one is exactly its record */
static int tx_load_cell(void)
{
    static project_t slots[4];
    uint32_t ok = 1, i;
    pattern_slot(16, 2);
    play();
    for (i = 0; i < 30u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(6) == 0 && cue.q_var == 7u);
    trk[7].step[2].on = 1;                            /* an edit of the old project */
    memcpy(slots, proj_slot, sizeof slots);
    proj_load_from(1);
    OK(proj_loaded() == 1 && !cue.q_var && cue.stg == STG_NONE && cue.out == STG_NONE);
    OK(proj_slot[0].t[7].step[2].on == 1);            /* A's live edit was filed into A */
    OK(!memcmp(proj_slot[1].t[0].step, slots[1].t[0].step, sizeof slots[1].t[0].step));
    for (i = 0; i < NSTEP; i++)
        OK(trk[7].step[i].on == (proj_slot[1].t[7].step[i].on ? 1u : 0u));   /* the live tracks are B's */
    stop();
    return (int)ok;
}
/* TX-08: A -> B (a copy) -> A -> B -> A, each with an edit: every variation holds exactly its own edits */
static int tx_repeat_cell(void)
{
    static step_t a1[NTRK][NSTEP], b2[NTRK][NSTEP], b3[NTRK][NSTEP];
    static int16_t t1[NTRK][4], t2[NTRK][4], t3[NTRK][4];
    uint32_t ok = 1;
    pattern_slot(16, 2);
    OK(cue_var(1) == 0);
    trk[7].step[1].on = 1;
    sn_take(a1, t1);                                  /* A: variation 2 + an edit */
    OK(cue_var(6) == 0 && var_cur == 6u);             /* B: its copy */
    trk[7].step[2].on = 1;
    sn_take(b2, t2);
    OK(cue_var(1) == 0 && var_cur == 1u);
    OK(sn_live_is(a1, t1));                           /* A: only its own edit */
    OK(cue_var(6) == 0 && sn_live_is(b2, t2));        /* B: the copy with its edit */
    trk[7].step[3].on = 1;
    sn_take(b3, t3);
    OK(cue_var(1) == 0 && sn_live_is(a1, t1));
    OK(sn_entry_is(live_bank(), 1u, a1, t1) && sn_entry_is(live_bank(), 6u, b3, t3));
    OK(cue_var(6) == 0 && sn_live_is(b3, t3));
    return (int)ok;
}
static void cue_eh03_tx(void)
{
    uint32_t ok = 1;
    OK(cap_record_cell(192u));
    OK(cap_record_cell(260u));
    OK(cap_record_cell(600u));
    check("cue EH03-CAP-06: recording (all eight tracks, a hit every third block) while a variation cue waits: a frame drops it with every hit live, or it switches and the outgoing pattern is filed exactly as the boundary found it", (int)ok);
    check("cue EH03-TX-01: STOP before the boundary ends the request and leaves no outgoing snapshot owned; the next request's outgoing state is its own", tx_stop_cell());
    check("cue EH03-TX-02: a LOAD while a copy cue waits files the old project's live edit into the old project only and leaves the new one its record", tx_load_cell());
    check("cue EH03-TX-08: A, B (a copy), A, B, A with an edit each: every variation keeps exactly its own edits", tx_repeat_cell());
}

/* ---- EH03 follow-up (independent review, EH03-R01 .. R04) */
/* R01: the clean baseline of a cue's write-back is the state the write-back stored. An edit that lands between the write-back and
 * the fingerprint (a recorded hit: the audio ISR, in the window where cue_poll runs with the IRQ on) must leave the slot unsaved. */
static void hook_rec_once(void)
{
    host_irq_hook = 0;
    song.rec |= 1u << 7;
    input_hit(&trk[7], 127u);
    song.rec &= (uint8_t)~(1u << 7);
}
/* The ISR's learned CC for a knob that is not a motion parameter (LEN): ml_set writes mo.base while the live byte already holds the
 * value, so the session revision does not move (the export reads the live byte) but live_sum hashes the base (motion_rest). */
static void hook_base_moved_once(void)
{
    host_irq_hook = 0;
    mo.base[7][P_SLEN] = (int16_t)(mo.base[7][P_SLEN] ^ 0x20);
}
static int clean_fp_cell(int record_in_window)
{
    static step_t before[NTRK][NSTEP];
    uint32_t ok = 1, k, i, n = 0;
    pattern_slot(16, 2);
    var_make(41, 200);
    OK(var_put(live_bank(), 2, VSP, VTM) >= 0);
    project_save(0);
    OK(cue_var(1) == 0 && var_cur == 1u);
    project_save(0);                                  /* the slot is saved and clean, variation 2 playing */
    OK(!slot_dirty(0));
    play();
    for (i = 0; i < 30u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_var(2) == 0);
    OK(sn_switch_unfiled(2u));
    for (k = 0; k < NTRK; k++)
        memcpy(before[k], trk[k].step, sizeof before[k]);
    if (record_in_window == 2) {                      /* motion plays track 7: its resting values are the base's */
        for (i = 0; i < P_COUNT; i++)
            mo.base[7][i] = *motion_slot(&trk[7], i);
        mo.base_ok |= 1u << 7;
    }
    if (record_in_window)
        host_irq_hook = record_in_window == 2 ? hook_base_moved_once : hook_rec_once;   /* the first IRQ release in cue_poll is the write-back's */
    cue_poll();
    host_irq_hook = 0;
    if (record_in_window == 2) {
        OK(slot_dirty(0));                            /* the stored record has the old base: not clean */
        mo.base_ok &= (uint8_t)~(1u << 7);
    } else if (record_in_window) {
        n = 0;
        for (k = 0; k < NTRK; k++)
            for (i = 0; i < NSTEP; i++)
                n += memcmp(&before[k][i], &trk[k].step[i], sizeof(step_t)) != 0;
        OK(n == 1u);                                  /* the hit landed */
        OK(slot_dirty(0));                            /* ... and is not in what was stored */
    } else {
        OK(!slot_dirty(0));                           /* control: nothing recorded, the slot is as saved */
    }
    stop();
    return (int)ok;
}
/* R02: a slot switch to a variation of the destination that was never used starts as a copy; the copy's first state is stored
 * from what the stage built, before the live edits that follow, so a write-back that fails keeps it. w3: a copy of the
 * destination's last-played variation 3, else of its record. */
static int slot_copy_cell(uint32_t w3)
{
    static step_t exp_st[NTRK][NSTEP];
    static int16_t exp_tm[NTRK][4];
    uint32_t ok = 1, i, k, j, need, f0, S, m, b;
    const uint32_t target = 5;
    const int32_t room = 200;
    pattern_slot(16, 2);
    proj_load_from(1);
    OK(proj_loaded() == 1);
    if (w3) {
        var_make(61, 250);
        memset(VS[7], 0, sizeof VS[7]);               /* (track 7 empty: the edit below really adds 256 B) */
        OK(var_put(live_bank(), 3, VSP, VTM) >= 0);
        memcpy(exp_st, VS, sizeof exp_st);
        memcpy(exp_tm, VTM, sizeof exp_tm);
        cue.last[1] = 3;
    } else {
        for (k = 0; k < NTRK; k++) {
            memcpy(exp_st[k], proj_slot[1].t[k].step, sizeof exp_st[k]);
            for (j = 0; j < 4u; j++)
                exp_tm[k][j] = proj_slot[1].t[k].p[CHAIN_TIMING[j]];
        }
        cue.last[1] = 0;
    }
    var_make(62, 300);
    OK(var_put(live_bank(), 1, VSP, VTM) >= 0);
    var_make(63, 400);
    OK(var_put(live_bank(), 2, VSP, VTM) >= 0);
    {
        const step_t *p[NTRK];
        for (k = 0; k < NTRK; k++)
            p[k] = proj_slot[1].t[k].step;
        need = w3 ? var_entry(live_bank(), 3) : var_need(p);
    }
    f0 = live_bank()->used - 2u + need;
    S = 2u + (VAR_CAP - (uint32_t)room - f0);
    OK(S >= 98u && S <= 2146u);
    m = S - 98u;
    for (b = 0; b <= m / 4u && ((m - 4u * b) % 3u || (m - 4u * b) / 3u + b > 512u); b++)
        ;
    OK(b <= m / 4u);
    memset(VS, 0, sizeof VS);
    memset(VTM, 0, sizeof VTM);
    for (i = 0; i < (m - 4u * b) / 3u + b && i < 512u; i++) {
        VS[i / NSTEP][i % NSTEP].on = 1;
        if (i >= (m - 4u * b) / 3u)
            VS[i / NSTEP][i % NSTEP].micro = 7;
    }
    OK(var_put(live_bank(), 6, VSP, VTM) >= 0);
    OK(live_bank()->used - 2u + need == VAR_CAP - (uint32_t)room);
    var_dirty |= 2u;                                  /* B's variations are unsaved edits: leaving B parks them */
    proj_load_from(0);
    OK(proj_loaded() == 0);
    play();
    for (i = 0; i < 40u; i++) {
        run_blk();
        cue_poll();
    }
    OK(cue_slot(1) == 0 && cue.q_slot == 2u);
    OK(cue_var(target) == 0 && cue.q_slot == 2u && cue.q_var == target + 1u);
    for (i = 0; i < 4000u && (cue.q_slot || cue.q_var); i++)
        run_blk();
    OK(!cue.q_slot && !cue.q_var && cue.done && proj_loaded() == 1 && var_cur == target);
    cap_grow();                                       /* after the boundary: +256 B, the bank has 200 */
    sn_take(sn_post, sn_post_tm);
    ui.msg[0] = 0;
    cue_poll();
    OK(sn_live_is(sn_post, sn_post_tm));              /* the live edits stay */
    OK(str_eq(ui.msg, "VARIATIONS FULL") && slot_dirty(1));
    OK(sn_entry_is(live_bank(), target, exp_st, exp_tm));   /* the copy's first state is stored all the same */
    stop();
    return (int)ok;
}
static void cue_eh03_followup(void)
{
    check("cue EH03-R01: a hit recorded between the cue's write-back and its fingerprint leaves the slot unsaved", clean_fp_cell(1));
    check("cue EH03-R01: a learned CC that moves a non-motion knob's motion base between the cue's write-back and its fingerprint leaves the slot unsaved", clean_fp_cell(2));
    check("cue EH03-R01: control, nothing recorded: the slot stays clean after a cue between saved variations", clean_fp_cell(0));
    check("cue EH03-R02: a slot switch to an unused variation of the destination stores the copy of its last-played variation before the live edits", slot_copy_cell(1));
    check("cue EH03-R02: a slot switch to an unused variation of the destination stores the copy of its record before the live edits", slot_copy_cell(0));
}

/* ---- EH03-R05: the outgoing snapshot is owned until cue_file_out. A switch publishes its outgoing state in the staging area
 * (storage.c's st_buf on the target), STOP leaves it there for cue_poll, and every storage caller overwrites st_buf: the main
 * loop's deferred saves (settings, MIDI LEARN, user presets) run once stopped. They must file the snapshot first. */
enum { R5_SET, R5_LEARN, R5_UPR, R5_REN, R5_N, R5_NONE = R5_N };
static int r05_dirty_rename;                          /* the control: the rename target is the unsaved loaded slot (RAM only) */
enum { R5_PLAIN, R5_FAIL, R5_IRQ };                   /* the storage fails / the ISR publishes between cue_poll and the save */
static void r05_arm(uint32_t consumer)                /* a save left for the STOP, its content different from what is stored */
{
    flash_ok = 1;
    if (consumer == R5_NONE) {
        return;                                       /* (the control: nothing deferred) */
    } else if (consumer == R5_SET) {
        settings.palette ^= 1u;
        memset(&persist_saved, 0, sizeof persist_saved);
        ui.persist_pending = 1;
    } else if (consumer == R5_LEARN) {
        memset(&ml_saved, 0, sizeof ml_saved);
        ui.ml.save = 1;
    } else if (consumer == R5_UPR) {
        upr_pending = UPR_WAIT_STOP;
    }                                                 /* (R5_REN: the rename is the call itself) */
}
static int r05_saved(uint32_t consumer)               /* the deferred save was written to flash */
{
    static const ml_rec_t none;
    if (consumer == R5_SET)
        return persist_saved.magic == PERSIST_MAGIC;
    if (consumer == R5_LEARN)
        return memcmp(&ml_saved, &none, sizeof none) != 0;
    if (consumer == R5_REN) {                         /* the flash record of the clean target slot (3) carries the name */
        static project_t fl;
        return st_load(OBJ_PROJECT0 + 3u, &fl, sizeof fl) == (int)sizeof fl && !memcmp(fl.name, "RENAMED", 7);
    }
    return upr_pending == 0;
}
static void r05_isr_publish(void)                     /* the ISR's block that publishes the cue, and the STOP behind it */
{
    uint32_t i;
    host_irq_hook = 0;
    for (i = 0; i < 4000u && (cue.q_var || cue.q_slot); i++)
        run_blk();
    stop();
}
static int r05_cell(uint32_t kind, uint32_t consumer, uint32_t mode)
{
    int rename_failed = 0, before_ok;
    static project_t rec_before, rec_after;
    uint32_t ok = 1, i, target = kind == STG_VAR ? 1u : 6u;
    static step_t keep_st[NTRK][NSTEP];
    static int16_t keep_tm[NTRK][4];
    pattern_slot(16, 2);
    flash_ok = 1;
    before_ok = st_load(OBJ_PROJECT0 + 3u, &rec_before, sizeof rec_before) == (int)sizeof rec_before;   /* slot 3's flash record, before anything */
    OK(before_ok);
    play();
    for (i = 0; i < 60u; i++) {
        run_blk();
        cue_poll();
    }
    if (kind == STG_SLOT)
        OK(cue_slot(1) == 0 && cue.q_slot);
    else
        OK(cue_var(target) == 0 && cue.q_var == target + 1u);
    sn_take(keep_st, keep_tm);                        /* the outgoing pattern, as the boundary finds it */
    r05_arm(consumer);
    if (mode == R5_IRQ) {
        cue_poll();                                   /* (nothing to file yet) */
        host_irq_hook = r05_isr_publish;
        fm1_irq_off();
        fm1_irq_on();                                 /* the IRQ comes: the switch, then STOP, before the save */
        host_irq_hook = 0;
        OK(!song.playing);
    } else {
        for (i = 0; i < 4000u && (cue.q_var || cue.q_slot); i++)
            run_blk();
    }
    OK(!cue.q_var && !cue.q_slot && cue.done);        /* published, not filed */
    if (kind == STG_COPY)
        sn_edit(SN_REC);                              /* the copy's first edit: the live steps move on */
    if (mode != R5_IRQ)
        stop();
    if (mode == R5_FAIL)
        host_fail_at = 0;                             /* the storage fails on its first erase / program */
    if (consumer == R5_REN) {
        ui.msg[0] = 0;
        project_rename(r05_dirty_rename ? 0u : 3u, "RENAMED");   /* (a user's rename: stopped, no cancel of its own) */
        rename_failed = str_eq(ui.msg, "SAVE ERROR") && host_fail_at == -1;   /* the injected fault was consumed by this save */
        if (r05_dirty_rename)
            OK(str_eq(ui.msg, "RENAMED (SAVE TO KEEP)"));   /* unsaved edits: the name stays in RAM, flash untouched */
    } else
        settings_poll();                              /* the deferred save: stopped, before the next cue_poll */
    host_fail_at = -1;
    cue_poll();
    OK(sn_record_is(0, keep_st, keep_tm));            /* the outgoing pattern is filed whole */
    if (consumer != R5_NONE && !r05_dirty_rename) {
        if (mode == R5_FAIL && consumer == R5_REN) {
            OK(rename_failed);                        /* "SAVE ERROR", and the injected fault was this save's */
            OK(st_load(OBJ_PROJECT0 + 3u, &rec_after, sizeof rec_after) == (int)sizeof rec_after &&
               !memcmp(&rec_before, &rec_after, sizeof rec_after));   /* the prior flash record, read back, byte for byte */
        }
        if (mode == R5_FAIL)
            OK(!r05_saved(consumer));                 /* a failed save is not reported as written; a rename leaves the prior flash record */
        else
            OK(r05_saved(consumer));                  /* the save itself happened: it is deferred, not dropped */
    }
    return (int)ok;
}
static void cue_eh03_r05(void)
{
    static const char *const KN[] = {"", "a stored variation", "a copy", "a slot"};
    static const char *const CN[] = {"the settings save", "MIDI LEARN's map", "the user presets", "a slot rename"};
    static const char *const MN[] = {"STOP after the publication", "STOP after the publication, the storage failing", "an IRQ between cue_poll and the save publishing it, STOP"};
    uint32_t kind, c, m;
    const int keep_flash_ok = flash_ok;               /* the cells arm storage state; later tests get theirs back */
    const __typeof__(settings) keep_settings = settings;
    const persist_t keep_persist_saved = persist_saved;
    const ml_rec_t keep_ml_saved = ml_saved;
    const uint8_t keep_pending = ui.persist_pending, keep_mlsave = ui.ml.save, keep_upr = upr_pending;
    for (m = R5_PLAIN; m <= R5_IRQ; m++)
        for (kind = STG_VAR; kind <= STG_SLOT; kind++)
            for (c = 0; c < R5_N; c++) {
                char what[260];
                snprintf(what, sizeof what, "cue EH03-R05: %s switch, %s, then %s: the outgoing pattern is filed whole, %s", KN[kind], MN[m], CN[c], m == R5_FAIL ? "the failed save is not reported as written" : "the save itself is written");
                check(what, r05_cell(kind, c, m));
            }
    r05_dirty_rename = 1;                             /* the dirty rename: RAM only, the outgoing pattern still whole */
    check("cue EH03-R05: control, a copy switch and STOP, then a rename of the unsaved slot (RAM only): the outgoing pattern is filed whole", r05_cell(STG_COPY, R5_REN, R5_PLAIN));
    r05_dirty_rename = 0;
    for (kind = STG_VAR; kind <= STG_SLOT; kind++) {
        char what[200];
        snprintf(what, sizeof what, "cue EH03-R05: control, %s switch and STOP with no save waiting: the outgoing pattern is filed whole", KN[kind]);
        check(what, r05_cell(kind, R5_NONE, R5_PLAIN));
    }
    flash_ok = keep_flash_ok;
    settings = keep_settings;
    persist_saved = keep_persist_saved;
    ml_saved = keep_ml_saved;
    ui.persist_pending = keep_pending;
    ui.ml.save = keep_mlsave;
    upr_pending = keep_upr;
}

/* ---- EH03-R03: the boundary's added work, measured as the existing cue cost checks measure the switch (host instructions over a normal
 * block, the same 10 % ceiling of a variation switch). Three worst cases: a copy switch (the capacity scan always runs; the
 * outgoing steps and timing are copied into the staging area), a variation switch near a full bank, and the boundary refusal (the
 * scan, then CUE_E_FULL). The scenario is run first without the counter, so it is checked where the counter is unavailable. */
static uint64_t ncost_run(int measure, uint32_t target, int grow, uint64_t *norm, uint64_t *sw_out, uint32_t *err)
{
    uint64_t mx = 0, sw = 0, c = 0;
    uint32_t n;
    play();
    for (n = 0; n < 6000u; n++) {
        if (measure)
            c = blk_cost();
        else
            run_blk();
        mx = c > mx ? c : mx;
        cue_poll();
    }
    trk[3].step[5].on ^= 1;
    (void)cue_var(target);
    if (grow)
        cap_grow();                                   /* after the last frame's check: only the boundary can see it */
    for (n = 0; n < 40000u && !cue.done && !cue.err; n++) {
        if (measure)
            c = blk_cost();
        else
            run_blk();
        if (cue.done || cue.err)
            sw = c;
    }
    *err = cue.err;
    cue_poll();
    stop();
    *norm = mx;
    *sw_out = sw;
    return sw > mx ? sw - mx : 0u;
}
static int ncost_case(int measure, int refuse, uint32_t *flag_ok, uint64_t *x, uint64_t *abs_, uint64_t *norm)
{
    uint32_t ok = 1, k, err = 0, target = 5;
    fresh();
    if (refuse) {                                     /* the bank holds the live variation and its copy with 1 B too few once the edit is in */
        pattern_slot(16, 2);
        OK(cue_var(1) == 0);
        target = 6;
        OK(cap_build(target, target, 511));
    } else {                                          /* dense kit, thin variations: the copy of the dense live pattern fits */
        dense_slot(1, 100);
        dense_slot(0, 200);
        project_load(0);
        for (k = 1; k <= 2u; k++) {
            var_make(300u + k, 300);
            OK(var_put(live_bank(), k, VSP, VTM) >= 0);
        }
    }
    *x = ncost_run(measure, target, refuse, norm, abs_, &err);
    OK(refuse ? (err == CUE_E_FULL && var_cur == 1u) : (err == 0 && var_cur == target));
    *flag_ok &= ok;
    return (int)ok;
}
static void cue_native_cost(void)
{
    uint64_t x, a, n;
    uint32_t ok = 1;
    OK(ncost_case(0, 0, &ok, &x, &a, &n));
    OK(ncost_case(0, 1, &ok, &x, &a, &n));
    check("cue cost scenario (no counter needed): a copy switch over a dense pattern switches, the boundary refusal refuses with VARIATIONS FULL", (int)ok);
    if (!instr_available("cue boundary cost (capacity scan, copy snapshot, refusal)"))
        return;
    {
        uint64_t xc, ac, nc, xr, ar, nr;
        ok = 1;
        OK(ncost_case(1, 0, &ok, &xc, &ac, &nc));
        OK(ncost_case(1, 1, &ok, &xr, &ar, &nr));
        printf("     boundary block (host instructions): copy switch %llu, refusal %llu; the heaviest normal block %llu / %llu (over it: +%llu, +%llu)\n",
               (unsigned long long)ac, (unsigned long long)ar, (unsigned long long)nc, (unsigned long long)nr,
               (unsigned long long)xc, (unsigned long long)xr);
        OK(xc * 10u <= nc && xr * 10u <= nr);
        check("cue: the boundary's capacity scan, the copy snapshot and the refusal, worst case: within 10 % of a normal block", (int)ok);
    }
}
#endif

int main(void)
{
    vptrs();
#ifdef CUE_COST                                       /* the cost checks: their own -O2 build (ASan skews the counts) */
    cue_switch_cost();
#if GRIND_NATIVE
    cue_native_cost();
#endif
    cue_led_cost();
    printf(fails ? "cue_test (cost): %d FAILED\n" : "cue_test (cost): all passed\n", fails);
    return fails ? 1 : 0;
#endif
    var_save_load_round_trip();
    var_torn_keeps_triple();
#if GRIND_NATIVE
    var_two_torn_saves_keep_triple();
    cue_requeue_preserves_outgoing();
    cue_grind_vs_native();
    cue_native_noop_keeps_grind_boundary();
    cue_refused_native_keeps_grind();
    cue_full_native_keeps_grind();
    cue_eh02_window();
    cue_eh02_rejected();
    cue_eh02_load_refused();
    cue_load_vs_grind();
    cue_eh03_cap();
    cue_eh03_snap();
    cue_eh03_tx();
    cue_eh03_followup();
    cue_eh03_r05();
#endif
    var_old_record_empty();
    var_upload_over_vars();
    flash_is_truth_after_reset();
    var_writes_in_map();
    var_blocked_refuses();
    writeback_keeps_edits();
    writeback_rest_values();
    writeback_var_not_record();
    load_dirty_asks();
    load_other_writes_back();
    load_park_full_refused();
    save_as_moves_edits();
    rename_dirty_ram_only();
    slot_dirty_marks();
    cue_boundary_lens();
    cue_grid_kept();
    cue_again_now();
    cue_after_tempo_step();
    cue_stopped_immediate();
    cue_globals_kept();
    cue_round_trip_edits();
    cue_inserts_follow();
    cue_empty_copies();
    cue_var_edits_while_queued();
    cue_var_full();
    cue_park_refused();
    cue_song_refused();
    cue_never_writes_flash();
    cue_fade();
    song_plays_var1();
    cue_follow_all();
    cue_map_leds();
    cue_top_line();
    cue_keys_queue();
    cue_black_keys_queue();
    cue_black_keys_elsewhere();
    cue_black_leds();
    cue_save_black();
    fill_steps_saved();
    paste_copies_all();
    paste_refused_playing();
    paste_undo_test();
    paste_onto_loaded();
    paste_park_full();
    paste_from_live();
    paste_then_load();
    cue_load_race();
    save_overwrite_asks();
    load_global_edit_asks();
    check("flash: no erase or program in any test outside the map", host_fl_stray == 0);
    check("flash: nothing in the core writes the Bluetooth store's sectors (0x9F000 / 0xFE000)", host_fl_bt == 0);
    printf(fails ? "cue_test: %d FAILED\n" : "cue_test: all passed\n", fails);
    return fails ? 1 : 0;
}
