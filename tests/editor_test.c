/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* The web editor's core (firmware/src/editor.c, Hortator editor protocol 1: web/EDITOR_PROTOCOL.md) on the host, with
 * the firmware's real USB SysEx path (usb_app8.c sysex_byte -> sx_frame, ota_wire_send -> the SysEx out ring), project
 * code and a host flash (tests/flash_host.h), built with ASan + UBSan: every core command's reply and refusals, the
 * duplicate rule, the pushes, the update-silence rule (an update frame arriving while an editor frame waits is not
 * lost on its retry; then the editor is silent 10 s), MIDI clock out not paused by editor frames. */
#define FELUCCA_FLASH 1
#define FELUCCA_OTA 1                                 /* (usb_app8.c's SysEx frame and out ring; ui_host.h sets 0 after) */
#include <stddef.h>
#include <stdint.h>
static uint8_t hflash[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)hflash + 0xA0000u + (k) * 0x14000u)
#define VAR_XIP(off) ((const void *)(hflash + (off)))
#if GRIND_NATIVE
#define GM_BOOT_UI_DEFER_INCLUDE                      /* boot_ui.c after the real editor.c: ed.hush is the OTA branch */
#endif
#include "ui_host.h"
#undef FELUCCA_OTA
#define FELUCCA_OTA 1

/* the USB host: takes what the SysEx out ring holds (ota_wire_send waits in ota_idle when it is full) */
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
#include "../firmware/src/editor_proto.h"
#if GRIND_NATIVE
#include "../firmware/src/editor_be.c"
#endif
#include "../firmware/src/editor.c"
#if GRIND_NATIVE
#include "../firmware/src/grind/boot_ui.c"
#endif

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

/* ---- frames */
typedef struct { uint8_t b[512]; uint32_t n; } frame_t;
static frame_t out[64];                                /* the frames of the last pass(es), in order */
static uint32_t nout;
static FILE *dump;                                     /* editor_test FILE: every frame out, hex, a line each
                                                        * (tests/editor_wire.mjs decodes them with the page's codec) */
static void frames_take(void)                          /* the wire bytes -> whole frames */
{
    uint32_t i, s = 0;
    usb_host_take();
    nout = 0;
    for (i = 0; i < nwire; i++) {
        if (wire[i] == 0xF0)
            s = i;
        if (wire[i] == 0xF7 && nout < 64u) {
            out[nout].n = i - s + 1u;
            memcpy(out[nout].b, wire + s, out[nout].n);
            if (dump) {
                uint32_t j;
                for (j = 0; j < out[nout].n; j++)
                    fprintf(dump, "%02x", out[nout].b[j]);
                fputc('\n', dump);
            }
            nout++;
        }
    }
    nwire = 0;
}
static void sx_in(const uint8_t *f, uint32_t n)        /* a frame from the host, through the driver's SysEx path */
{
    uint32_t i;
    for (i = 0; i < n; i++)
        sysex_byte(f[i]);
}
static uint8_t rq[700];
static uint32_t nrq;
static void rq_begin(uint32_t cmd, uint32_t seq)
{
    rq[0] = 0xF0;
    rq[1] = 0x7D;
    rq[2] = 0x48;
    rq[3] = 0x54;
    rq[4] = (uint8_t)cmd;
    rq[5] = (uint8_t)seq;
    nrq = 6;
}
static void rq_b(uint32_t v) { rq[nrq++] = (uint8_t)(v & 0x7Fu); }
static void rq_u14(uint32_t v)
{
    rq_b(v);
    rq_b(v >> 7);
}
static void rq_v14(int32_t v) { rq_u14((uint32_t)(v + 8192)); }
static void rq_end(void) { rq[nrq++] = 0xF7; }
static void pass(void)                                 /* one main-loop pass: the editor, then what the host got */
{
    ed_service();
    frames_take();
}
static const frame_t *reply(void)                      /* the pass' reply (seq != 7F), 0 none */
{
    uint32_t i;
    for (i = 0; i < nout; i++)
        if (out[i].n > 6u && out[i].b[5] != 0x7Fu)
            return &out[i];
    return 0;
}
static uint32_t pushes(uint32_t cmd)                   /* pushes of cmd (0: any) in the pass */
{
    uint32_t i, n = 0;
    for (i = 0; i < nout; i++)
        n += out[i].n > 6u && out[i].b[5] == 0x7Fu && (!cmd || out[i].b[4] == cmd);
    return n;
}
static void idle(uint32_t ms)                          /* the main loop running, ms long (a pass every 5 ms) */
{
    uint32_t t;
    for (t = 0; t < ms; t += 5u) {
        fm1_ms += 5u;
        pass();
    }
}
static uint8_t seqn;
static const frame_t *ask(void)                        /* rq as built: sent, one pass, its reply */
{
    rq_end();
    sx_in(rq, nrq);
    pass();
    return reply();
}
static const frame_t *req0(uint32_t cmd)
{
    rq_begin(cmd, seqn++ % 127u);
    return ask();
}
static const frame_t *req1(uint32_t cmd, uint32_t a)
{
    rq_begin(cmd, seqn++ % 127u);
    rq_b(a);
    return ask();
}
static const frame_t *req_knob(uint32_t cmd, uint32_t scope, uint32_t track, uint32_t id, int32_t last)
{
    rq_begin(cmd, seqn++ % 127u);
    rq_b(scope);
    rq_b(track);
    rq_u14(id);
    if (cmd == ED_SET || cmd == ED_TEXT)
        rq_v14(last);
    else
        rq_b((uint32_t)last);
    return ask();
}
/* reading a reply */
typedef struct { const uint8_t *b; uint32_t i, n, bad; } rd_t;
static rd_t rd_of(const frame_t *f, uint32_t at) { rd_t r = {f ? f->b : 0, at, f ? f->n - 1u : 0, !f}; return r; }
static uint32_t rd_b(rd_t *r) { return r->i < r->n ? r->b[r->i++] : (r->bad = 1, 0u); }
static uint32_t rd_u14(rd_t *r) { uint32_t lo = rd_b(r); return lo | rd_b(r) << 7; }
static int32_t rd_v14(rd_t *r) { return (int32_t)rd_u14(r) - 8192; }
static void rd_str(rd_t *r, char *s, uint32_t max)
{
    uint32_t k = 0, c;
    while ((c = rd_b(r)) != 0 && !r->bad)
        if (k + 1u < max)
            s[k++] = (char)c;
    s[k] = 0;
}
static int rc_is(const frame_t *f, uint32_t rc, uint32_t detail)
{
    return f && f->n >= 8u && f->b[6] == rc && (rc == 0u || (f->n >= 9u && f->b[7] == detail));
}
static int ends_ok(const frame_t *f, rd_t *r) { return f && !r->bad && r->i == f->n - 1u && f->b[f->n - 1u] == 0xF7; }
static int all_short(void)                             /* every frame out <= ED_REPLY_MAX */
{
    uint32_t i;
    for (i = 0; i < nout; i++)
        if (out[i].n > ED_REPLY_MAX)
            return 0;
    return 1;
}

/* ---- the device */
static void ed_reset(void)                            /* power-on: booted, the editor idle, USB configured */
{
    memset(hflash, 0xFF, sizeof hflash);
    host_init();
    memset(&ui, 0, sizeof ui);
    memset(&mo, 0, sizeof mo);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(lk_slot, 0, sizeof lk_slot);
    memset(var_buf, 0, sizeof var_buf);
    memset(var_who, 0, sizeof var_who);
    var_play = 0;
    var_dirty = 0;
    persist_boot();
    settings_init();
    memset(&ed, 0, sizeof ed);
    memset(&mout, 0, sizeof mout);
    usb.config = 1;
    usb.ota_req = 0;
    usb.sx_on = 0;
    sx_ready = sx_collect = 0;
    so_r = so_w = 0;
    nwire = nout = 0;
    fm1_ms = 100000u;
}

/* ---- commands */
static void t_info(void)
{
    const frame_t *f;
    rd_t r;
    char magic[16], fw[16];
    uint32_t v[16], i;
    ed_reset();
    f = req0(ED_INFO);
    r = rd_of(f, 7);
    rd_str(&r, magic, sizeof magic);
    rd_str(&r, fw, sizeof fw);
    const uint32_t caps = ED_CAP_LIVE | ED_CAP_UPR2
#if GRIND_NATIVE
                          | ED_CAP_GRIND | ED_CAP_BE | ED_CAP_BE_MOVE
#endif
    ;
    v[0] = rd_b(&r);                                   /* major, minor, caps */
    v[1] = rd_b(&r);
    v[2] = rd_u14(&r);
    v[3] = rd_b(&r);                                   /* ntrk nstep pcount gcount nmodels */
    v[4] = rd_b(&r);
    v[5] = rd_b(&r);
    v[6] = rd_b(&r);
    v[7] = rd_b(&r);
    v[8] = rd_u14(&r);                                 /* nfact nuser */
    v[9] = rd_u14(&r);
    v[10] = rd_b(&r);                                  /* nbanks nslot nvar maxreq ble */
    v[11] = rd_b(&r);
    v[12] = rd_b(&r);
    v[13] = rd_u14(&r);
    v[14] = rd_b(&r);
    for (i = 0; i < ED_STATE_N; i++)
        rd_b(&r);
    check("INFO: HORTATOR, the firmware version without DRUM-, protocol 1.4 (1.7 native) and the build capabilities, the "
          "sizes, the state block",
          rc_is(f, 0, 0) && ends_ok(f, &r) && !strcmp(magic, "HORTATOR") && !strcmp(fw, "DEV") && v[0] == 1u &&
              v[1] == ED_PROTO_MINOR && ED_PROTO_MINOR == (GRIND_NATIVE ? 7u : 4u) && v[2] == caps && v[3] == 8u && v[4] == 64u && v[5] == P_COUNT && v[6] == G_COUNT &&
              v[7] == NMODELS && v[8] == 151u && v[9] == 96u && v[10] == 3u && v[11] == 4u && v[12] == 8u &&
              v[13] == 640u && v[14] == 0u && f->b[f->n - 1u - ED_STATE_N + 1u] == ED_NONE &&
              f->b[f->n - 1u - ED_STATE_N + 5u] == song.sel);
    rq_begin(ED_INFO, 3);
    rq_b(0);
    f = ask();
    check("INFO with an argument: rc 1 detail 44, the same seq", rc_is(f, 1, ED_D_LENGTH) && f->b[5] == 3u);
}
static void t_pages(void)
{
    const frame_t *f;
    rd_t r;
    uint32_t total, first, n, i, c, seen = 0, ok = 1, dest = 0, sound = 0, grids_len = 0, banned = 0;
    ed_reset();
    song.g[G_GMODE] = 1;                               /* EUCLID: GRIDS shows LEN K / S / H */
    for (first = 0;;) {
        f = req1(ED_PAGES, first);
        r = rd_of(f, 7);
        total = rd_b(&r);
        ok &= rd_b(&r) == first && all_short();
        n = rd_b(&r);
        for (i = 0; i < n; i++) {
            char title[16];
            uint32_t scope, graph, ids[4];
            rd_str(&r, title, sizeof title);
            scope = rd_b(&r);
            graph = rd_b(&r);
            for (c = 0; c < 4u; c++)
                ids[c] = rd_u14(&r);
            if (!strncmp(title, "DEST ", 5)) {
                uint32_t s = (uint32_t)(title[5] - '1');
                dest++;
                ok &= s < 4u && ids[0] == LS_ID[s][0] && ids[1] == LS_ID[s][1] && ids[2] == LS_ID[s][2] &&
                      ids[3] == ED_U14_NONE && graph == GR_LDEST && scope == 0u;
            }
            if (!strcmp(title, "SOUND") && !sound++)
                ok &= ids[0] == P_MODEL && ids[1] == P_E0 && ids[2] == P_E1 && ids[3] == P_E2 && graph == GR_MODEL;
            if (graph == GR_GRIDS && ids[1] == G_GLEN1 && ids[2] == G_GLEN2 && ids[3] == G_GLEN3)
                grids_len = 1;
            banned |= !strcmp(title, "PROJECT") || !strcmp(title, "TOOLS") || !strcmp(title, "MOTION") ||
                      !strcmp(title, "SONG") || !strcmp(title, "STEP") || !strcmp(title, "TRACKS") ||
                      !strcmp(title, "COPY") || graph == GR_SLOTS;
        }
        ok &= ends_ok(f, &r) && rc_is(f, 0, 0);
        seen += n;
        if (!n || first + n >= total)
            break;
        first += n;
    }
    check("PAGES: the device's pages for the selected track, cut to fit 400 B and read on from `first`; SOUND = MODEL "
          "E0.., DEST 1..4 = the LFO slots, GRIDS in EUCLID = LEN K / S / H; no PROJECT / TOOLS / MOTION / SONG / STEP",
          ok && seen == total && total > 20u && dest == 4u && sound >= 2u && grids_len && !banned && first > 0u);
}
static void t_desc(void)
{
    const frame_t *f;
    rd_t r;
    char label[16], unit[16], nm[16];
    uint32_t fmt, flags, nn, cnt, i, ok;
    int32_t mn, mx, df;
    ed_reset();
    f = req_knob(ED_DESC, ED_SC_TRACK, 0x7F, P_MODEL, 0);
    r = rd_of(f, 7);
    ok = rd_b(&r) == 0 && rd_b(&r) == 0x7Fu && rd_u14(&r) == P_MODEL;
    fmt = rd_b(&r);
    flags = rd_b(&r);
    mn = rd_v14(&r);
    mx = rd_v14(&r);
    df = rd_v14(&r);
    rd_str(&r, label, sizeof label);
    rd_str(&r, unit, sizeof unit);
    nn = rd_b(&r);
    ok &= rd_b(&r) == 0u;
    cnt = rd_b(&r);
    for (i = 0; i < cnt; i++) {
        rd_str(&r, nm, sizeof nm);
        ok &= !strcmp(nm, N_MODEL[i]);
    }
    check("DESC MODEL: ENUM, ORDER, min 0 max 44, label MODEL, all 45 names in the model ids' order",
          ok && ends_ok(f, &r) && fmt == F_ENUM && (flags & ED_DF_ORDER) && mn == 0 && mx == NMODELS - 1 && df == 0 &&
              !strcmp(label, "MODEL") && nn == NMODELS && cnt == NMODELS);
    f = req_knob(ED_DESC, ED_SC_TRACK, 0x7F, P_MODEL, ED_DESC_ORDER);
    r = rd_of(f, 7 + 4 + 2 + 6);
    rd_str(&r, label, sizeof label);
    rd_str(&r, unit, sizeof unit);
    rd_b(&r);
    ok = rd_b(&r) == ED_DESC_ORDER;
    cnt = rd_b(&r);
    for (i = 0; i < cnt; i++)
        ok &= rd_b(&r) == MODEL_LIST[i];
    check("DESC MODEL, first 7F: the MODEL knob's shown order (ui.c MODEL_LIST)", ok && cnt == NMODELS && ends_ok(f, &r));
    f = req_knob(ED_DESC, ED_SC_GLOBAL, 0, G_MIDI, 0);
    check("DESC G_MIDI: RO", rc_is(f, 0, 0) && (f->b[12] & ED_DF_RO));
    f = req_knob(ED_DESC, ED_SC_GLOBAL, 0, G_DTIME, 0);
    check("DESC the delay's TIME: ORDER", rc_is(f, 0, 0) && (f->b[12] & ED_DF_ORDER));
    f = req_knob(ED_DESC, ED_SC_TRACK, 2, P_LFO1 + LF_DEST, 0);
    r = rd_of(f, 7 + 4);
    fmt = rd_b(&r);
    flags = rd_b(&r);
    rd_v14(&r), rd_v14(&r), rd_v14(&r);
    rd_str(&r, label, sizeof label);
    rd_str(&r, unit, sizeof unit);
    nn = rd_b(&r);
    rd_b(&r);
    cnt = rd_b(&r);
    rd_str(&r, nm, sizeof nm);
    check("DESC an LFO DEST: LDEST, CONTEXT, 28 names from OFF", fmt == F_LDEST && (flags & ED_DF_CONTEXT) && nn == 28u &&
                                                                  cnt == 28u && !strcmp(nm, "OFF"));
    f = req_knob(ED_DESC, ED_SC_TRACK, 0, P_E0, 0);
    check("DESC a SOUND knob: CONTEXT and LOCK", rc_is(f, 0, 0) && (f->b[12] & ED_DF_CONTEXT) && (f->b[12] & ED_DF_LOCK));
    f = req_knob(ED_DESC, ED_SC_MODEL, DM_ACID, 0, 0);
    r = rd_of(f, 7 + 4 + 2 + 6);
    rd_str(&r, label, sizeof label);
    check("DESC scope MODEL: a model's SOUND knob, independent of the tracks",
          rc_is(f, 0, 0) && !strcmp(label, DMODELS[DM_ACID].edit[0].label));
    f = req_knob(ED_DESC, ED_SC_TRACK, 8, P_LEVEL, 0);
    ok = rc_is(f, 1, ED_D_RANGE);
    f = req_knob(ED_DESC, ED_SC_TRACK, 0, P_COUNT, 0);
    ok &= rc_is(f, 1, ED_D_RANGE);
    f = req_knob(ED_DESC, ED_SC_GLOBAL, 0, G_COUNT, 0);
    ok &= rc_is(f, 1, ED_D_RANGE);
    f = req_knob(ED_DESC, ED_SC_MODEL, NMODELS, 0, 0);
    ok &= rc_is(f, 1, ED_D_RANGE);
    f = req_knob(ED_DESC, 3, 0, 0, 0);
    ok &= rc_is(f, 1, ED_D_RANGE);
    rq_begin(ED_DESC, 9);
    rq_b(0);
    f = ask();
    ok &= rc_is(f, 1, ED_D_LENGTH);
    check("DESC refusals: track 8, id past P_COUNT / G_COUNT, model 45, scope 3 (rc 1 detail 45); short (detail 44)", ok);
}
static void t_get_set(void)
{
    const frame_t *f;
    rd_t r;
    char txt[16], unit[16];
    uint32_t cnt, ok, i;
    int32_t v;
    ed_reset();
    f = req_knob(ED_GET, ED_SC_GLOBAL, 0, G_BPM, 1);
    r = rd_of(f, 7 + 4);
    cnt = rd_b(&r);
    v = rd_v14(&r);
    rd_str(&r, txt, sizeof txt);
    rd_str(&r, unit, sizeof unit);
    check("GET BPM: its value, the device's text and unit", cnt == 1u && v == song.g[G_BPM] && ends_ok(f, &r) &&
                                                             atoi(txt) == song.g[G_BPM] && !strcmp(unit, "BPM"));
    f = req_knob(ED_GET, ED_SC_TRACK, 3, 0, 127);
    r = rd_of(f, 7 + 4);
    cnt = rd_b(&r);
    ok = cnt > 10u && cnt < P_COUNT && f->n <= ED_REPLY_MAX;
    for (i = 0; i < cnt; i++) {
        ok &= rd_v14(&r) == trk[3].p[i];
        rd_str(&r, txt, sizeof txt);
        rd_str(&r, unit, sizeof unit);
    }
    check("GET 127 values from P_MODEL of track 4: cut where the reply is full, each the track's own", ok && ends_ok(f, &r));
    f = req_knob(ED_GET, ED_SC_TRACK, 0, P_COUNT - 2u, 9);
    check("GET stops at P_COUNT", rc_is(f, 0, 0) && f->b[11] == 2u);
    ok = rc_is(req_knob(ED_GET, ED_SC_TRACK, 0, P_LEVEL, 0), 1, ED_D_RANGE);
    ok &= rc_is(req_knob(ED_GET, ED_SC_MODEL, 0, 0, 1), 1, ED_D_RANGE);
    check("GET refusals: count 0, scope MODEL", ok);
    /* another track's LFO RATE: its own RATE MODE's text, not the selected track's */
    trk[5].p[P_LFO1 + LF_MODE] = LM_HZ;
    TSEL->p[P_LFO1 + LF_MODE] = LM_SYNC;
    f = req_knob(ED_GET, ED_SC_TRACK, 5, P_LFO1 + LF_RATE, 1);
    r = rd_of(f, 7 + 5);
    rd_v14(&r);
    rd_str(&r, txt, sizeof txt);
    rd_str(&r, unit, sizeof unit);
    check("GET an LFO RATE of another track: that track's RATE MODE (Hz)", !strcmp(unit, "Hz"));

    f = req_knob(ED_SET, ED_SC_TRACK, 2, P_LEVEL, 50);
    r = rd_of(f, 7 + 4);
    v = rd_v14(&r);
    rd_str(&r, txt, sizeof txt);
    rd_str(&r, unit, sizeof unit);
    check("SET LEVEL of track 3: set, the reply the value kept and its text", rc_is(f, 0, 0) && trk[2].p[P_LEVEL] == 50 &&
                                                                               v == 50 && ends_ok(f, &r) && unit[0]);
    f = req_knob(ED_SET, ED_SC_TRACK, 2, P_PAN, 500);
    r = rd_of(f, 7 + 4);
    check("SET clamps to the knob's range", rd_v14(&r) == TP[P_PAN].max && trk[2].p[P_PAN] == TP[P_PAN].max);
    trk[3].p[P_LSET] = 0;                             /* SET: SLOT kept inside the new set's samples (dm_sample.c) */
    trk[3].p[P_LKEY] = (int16_t)SMP_SLOT_V(12);
    req_knob(ED_SET, ED_SC_TRACK, 3, P_LSET, SMP_NSETS);
    check("SET the LAYER's SET to an empty user slot: its SLOT back to 1", trk[3].p[P_LKEY] == SMP_SLOT_V(0));
    trk[1].pre_ed = 0;
    req_knob(ED_SET, ED_SC_TRACK, 1, P_E1, trk[1].p[P_E1] == 10 ? 11 : 10);
    check("SET a SOUND knob: the track's preset marked edited", trk[1].pre_ed == 1u);
    {                                                 /* the FX a user preset holds (presets.c preset_marks) */
        static int16_t kv[P_COUNT];
        memcpy(kv, trk[1].p, sizeof kv);
        upr_set(5, (uint32_t)trk[1].p[P_MODEL], kv);
        trk[1].pre = (uint16_t)(PRE_NFACT + 5u);
        trk[1].pre_ed = 0;
        req_knob(ED_SET, ED_SC_TRACK, 1, P_FCUT, trk[1].p[P_FCUT] == 40 ? 41 : 40);
        check("SET FILTER CUT on a track loaded from a user preset with FX: edited", trk[1].pre_ed == 1u);
        trk[1].pre_ed = 0;
        req_knob(ED_SET, ED_SC_TRACK, 1, P_SLCR, trk[1].p[P_SLCR] ? 0 : 1);
        req_knob(ED_SET, ED_SC_TRACK, 1, P_LEVEL, trk[1].p[P_LEVEL] == 90 ? 91 : 90);
        check(".. the SLICER, LEVEL: not edited", trk[1].pre_ed == 0u);
        upr.s[5].used = UPR_USED | UPR_VOICE;           /* a voice-only (migrated) preset */
        req_knob(ED_SET, ED_SC_TRACK, 1, P_DLY, trk[1].p[P_DLY] == 30 ? 31 : 30);
        check(".. a voice-only user preset: DLY not edited", trk[1].pre_ed == 0u);
        trk[1].pre = 0;                                 /* a factory preset */
        req_knob(ED_SET, ED_SC_TRACK, 1, P_FCUT, trk[1].p[P_FCUT] == 50 ? 51 : 50);
        check(".. a factory preset: FILTER CUT not edited", trk[1].pre_ed == 0u);
        memset(&upr.s[5], 0, sizeof upr.s[5]);
        trk[1].pre = PRE_NONE;
    }
    {
        int16_t m = TSEL->p[P_MODEL];
        f = req_knob(ED_SET, ED_SC_TRACK, 0x7F, P_MODEL, m == DM_K909 ? DM_K808 : DM_K909);
        check("SET MODEL: the model with its default sound (drum_set_model)",
              rc_is(f, 0, 0) && TSEL->p[P_MODEL] == (m == DM_K909 ? DM_K808 : DM_K909) && TSEL->model == TSEL->p[P_MODEL]);
    }
    trk[0].p[P_MODEL] = DM_ACID;
    trk[1].p[P_MODEL] = DM_ACID;
    trk[2].p[P_MODEL] = DM_K808;
    f = req_knob(ED_SET, ED_SC_TRACK, 2, P_MODEL, DM_ACID);
    check("SET MODEL ACID onto a third track: rc 2 detail 18, unchanged", rc_is(f, 2, ED_D_ACID_CAP) &&
                                                                            trk[2].p[P_MODEL] == DM_K808);
    trk[0].p[P_MODEL] = trk[1].p[P_MODEL] = DM_K808;
    v = song.g[G_MIDI];
    f = req_knob(ED_SET, ED_SC_GLOBAL, 0, G_MIDI, v + 1);
    check("SET a read-only global: rc 1 detail 45", rc_is(f, 1, ED_D_RANGE) && song.g[G_MIDI] == v);
    f = req_knob(ED_SET, ED_SC_GLOBAL, 0, G_SWING, 33);
    check("SET a global", rc_is(f, 0, 0) && song.g[G_SWING] == 33);
    song.g[G_CLOCK] = 1;
    v = song.g[G_BPM];
    f = req_knob(ED_SET, ED_SC_GLOBAL, 0, G_BPM, v + 7);
    r = rd_of(f, 7 + 4);
    check("SET BPM while following a clock: kept as it is (the knob says CLK)", rc_is(f, 0, 0) && song.g[G_BPM] == v &&
                                                                                 rd_v14(&r) == v);
    song.g[G_CLOCK] = 0;
    ok = rc_is(req_knob(ED_SET, ED_SC_MODEL, 0, 0, 1), 1, ED_D_RANGE);
    ok &= rc_is(req_knob(ED_SET, ED_SC_TRACK, 9, P_LEVEL, 1), 1, ED_D_RANGE);
    rq_begin(ED_SET, 1);
    rq_b(0);
    rq_b(0);
    rq_u14(P_LEVEL);
    ok &= rc_is(ask(), 1, ED_D_LENGTH);
    check("SET refusals: scope MODEL, track 9 (detail 45), no value (detail 44)", ok);
    /* motion plays the knob: SET moves its base, GET reads the base (never the modulation) */
    mo.base_ok = 1u << 4;
    memcpy(mo.base[4], trk[4].p, sizeof mo.base[4]);
    motion_mark(4, P_FCUT);
    trk[4].p[P_FCUT] = 99;                             /* motion's value of the moment */
    mo.base[4][P_FCUT] = 40;
    f = req_knob(ED_GET, ED_SC_TRACK, 4, P_FCUT, 1);
    r = rd_of(f, 7 + 5);
    ok = rd_v14(&r) == 40;
    req_knob(ED_SET, ED_SC_TRACK, 4, P_FCUT, 60);
    ok &= mo.base[4][P_FCUT] == 60;
    check("motion playing a knob: GET is the knob as set (its base), SET moves the base", ok);
    mo.base_ok = 0;
    v = trk[6].p[P_DIST];
    f = req_knob(ED_TEXT, ED_SC_TRACK, 6, P_DIST, 127);
    r = rd_of(f, 7 + 4);
    check("TEXT: a value's text, nothing set", rc_is(f, 0, 0) && rd_v14(&r) == 127 && trk[6].p[P_DIST] == v);
}
static void t_dump_select(void)
{
    const frame_t *f;
    rd_t r;
    uint32_t ok, i, n;
    ed_reset();
    trk[3].p[P_LEVEL] = 77;
    trk[3].pre = 5;
    trk[3].pre_ed = 1;
    f = req1(ED_SELECT, 3);
    ok = rc_is(f, 0, 0) && f->b[7] == 3u && song.sel == 3u;
    f = req1(ED_SELECT, 0x7F);
    ok &= rc_is(f, 0, 0) && f->b[7] == 3u && song.sel == 3u;
    check("SELECT: as the track keys (one selection); 7F asks", ok);
    check("SELECT 8: rc 1 detail 45", rc_is(req1(ED_SELECT, 8), 1, ED_D_RANGE) && song.sel == 3u);
    f = req1(ED_DUMP, 0x7F);
    r = rd_of(f, 7);
    ok = rd_b(&r) == 3u && rd_b(&r) == (uint32_t)trk[3].p[P_MODEL] && rd_u14(&r) == 5u && rd_b(&r) == 1u;
    n = rd_b(&r);
    ok &= n == P_COUNT;
    for (i = 0; i < n; i++)
        ok &= rd_v14(&r) == trk[3].p[i];
    n = rd_b(&r);
    ok &= n == G_COUNT;
    for (i = 0; i < n; i++)
        ok &= rd_v14(&r) == song.g[i];
    check("DUMP 7F: the selected track's model, preset, edited, its pcount values, then the gcount globals",
          ok && ends_ok(f, &r));
    trk[2].pre = PRE_NONE;
    f = req1(ED_DUMP, 2);
    r = rd_of(f, 9);
    check("DUMP of a track with no preset: 3FFF", rc_is(f, 0, 0) && rd_u14(&r) == ED_U14_NONE);
    check("DUMP 8: rc 1 detail 45", rc_is(req1(ED_DUMP, 8), 1, ED_D_RANGE));
}
static void t_framing(void)
{
    const frame_t *f;
    uint32_t ok;
    static const uint8_t SHORT[] = {0xF0, 0x7D, 0x48, 0x54, 0x01, 0xF7};
    ed_reset();
    f = req0(0x33);
    ok = rc_is(f, 1, ED_D_UNKNOWN);
    f = req0(0);
    ok &= rc_is(f, 1, ED_D_UNKNOWN);
    check("an unknown command: rc 1 detail 43", ok);
    ok = 1;
    for (uint32_t c = ED_NAMES; c <= ED_SMP_RENAME; c++)
        ok &= c == ED_TEXT || rc_is(req0(c), 1, ED_D_NO_CAP);
    check("NAMES .. RESTORE, SMP_INFO .. SMP_RENAME without editor_pattern.c / editor_backup.c / editor_sample.c: rc 1 "
          "detail 46", ok);
    rq_begin(ED_INFO, 0x7F);
    check("a request with the push seq 7F: unanswered", !ask() && !sx_ready);
    sx_in(SHORT, sizeof SHORT);
    pass();
    check("a frame shorter than header + cmd + seq: unanswered, freed", !nout && !sx_ready);
    {
        static const uint8_t UP[] = {0xF0, 0x7D, 0x46, 0x4C, 0x01, 0xF7};   /* upstream Felucca's editor header */
        sx_in(UP, sizeof UP);
        pass();
        check("another 7D frame (upstream Felucca's): not ours, left for ota_take; the editor not silenced",
              !nout && sx_ready && !ed.hush);
        sx_ready = 0;
    }
    /* a long request (over the 64-byte copy) is read in place and freed */
    rq_begin(ED_INFO, 4);
    for (uint32_t i = 0; i < 100u; i++)
        rq_b(0);
    f = ask();
    check("a long request: answered (rc 1 detail 44 here), read in place and freed", rc_is(f, 1, ED_D_LENGTH) && !sx_ready);
    ok = 1;
    rq_begin(ED_GET, 5);
    rq_b(0);
    rq_b(0);
    rq_u14(0);
    rq_b(1);
    rq_end();
    sx_in(rq, nrq);
    ed_service();
    ok &= !sx_ready;                                  /* freed in the same pass */
    frames_take();
    ok &= reply() && reply()->b[5] == 5u;
    check("a request is freed in the pass that answers it; the reply carries its seq", ok);
}
static void t_dup(void)
{
    const frame_t *f;
    frame_t first;
    uint32_t ok;
    ed_reset();
    rq_begin(ED_SET, 20);
    rq_b(0);
    rq_b(1);
    rq_u14(P_LEVEL);
    rq_v14(50);
    f = ask();
    first = *f;
    trk[1].p[P_LEVEL] = 70;                            /* the device moves it meanwhile */
    nrq--;                                            /* the same frame again (a retry: same seq) */
    f = ask();
    ok = f && f->n == first.n && !memcmp(f->b, first.b, f->n) && trk[1].p[P_LEVEL] == 70;
    check("duplicate rule: a write retried with its seq is answered again, not done twice", ok);
    rq_begin(ED_SET, 21);
    rq_b(0);
    rq_b(1);
    rq_u14(P_LEVEL);
    rq_v14(50);
    ask();
    check("a write with the next seq is done", trk[1].p[P_LEVEL] == 50);
    trk[1].p[P_LEVEL] = 70;
    f = req_knob(ED_GET, ED_SC_TRACK, 1, P_LEVEL, 1);
    rq_begin(ED_SET, 21);
    rq_b(0);
    rq_b(1);
    rq_u14(P_LEVEL);
    rq_v14(50);
    ask();
    check("the memory is the last request: after a read, the same write seq is done again", trk[1].p[P_LEVEL] == 50);
    trk[1].p[P_LEVEL] = 70;
    rq_begin(ED_SET, 22);
    rq_b(0);
    rq_b(1);
    rq_u14(P_LEVEL);
    rq_v14(50);
    ask();
    trk[1].p[P_LEVEL] = 70;
    fm1_ms += ED_DUP_MS + 10u;
    pass();
    nrq--;
    ask();
    check("the memory is forgotten after 3 s without requests", trk[1].p[P_LEVEL] == 50);
    {   /* EF01/R04: the retry arrives with no service pass between the clock passing the window and the frame: the reply cache must
         * be judged against the time of this request, not wait for an empty pass to forget it */
        uint32_t d, runs;
        for (d = 0; d < 3u; d++) {
            static const uint32_t gap[3] = {ED_DUP_MS - 1u, ED_DUP_MS, ED_DUP_MS + 1u};
            ed_reset();
            trk[1].p[P_LEVEL] = 10;
            rq_begin(ED_SET, 60u + d);
            rq_b(0);
            rq_b(1);
            rq_u14(P_LEVEL);
            rq_v14(50);
            ask();
            trk[1].p[P_LEVEL] = 70;                        /* observes an execution: 50 again */
            fm1_ms += gap[d];                              /* (no pass() here) */
            nrq--;
            ask();
            runs = trk[1].p[P_LEVEL] == 50u;
            {
                char what[160];
                snprintf(what, sizeof what, "R04: the same write %u ms after the first, no pass in between: %s", (unsigned)gap[d],
                         d < 2u ? "replayed, not done twice" : "done again (expired)");
#if GRIND_NATIVE
                check(what, d < 2u ? !runs : runs);
#else
                if (d < 2u)
                    check(what, !runs);                    /* (Native0 keeps the old order for the expired case) */
#endif
            }
        }
    }
    /* a read retried with its seq: answered anew */
    rq_begin(ED_GET, 30);
    rq_b(1);
    rq_b(0);
    rq_u14(G_SWING);
    rq_b(1);
    song.g[G_SWING] = 10;
    f = ask();
    ok = rc_is(f, 0, 0) && f->b[12] == 10u + 0u;
    song.g[G_SWING] = 20;
    nrq--;
    f = ask();
    {
        rd_t r = rd_of(f, 12);
        ok &= rd_v14(&r) == 20;
    }
    check("a read retried with its seq: answered anew", ok);
    /* a failed write's retry: the same refusal */
    rq_begin(ED_SET, 40);
    rq_b(1);
    rq_b(0);
    rq_u14(G_MIDI);
    rq_v14(1);
    f = ask();
    first = *f;
    nrq--;
    f = ask();
    check("a refused write retried: the same refusal", rc_is(f, 1, ED_D_RANGE) && f->n == first.n &&
                                                       !memcmp(f->b, first.b, f->n));
}
static void t_watch(void)
{
    const frame_t *f;
    uint32_t ok, i, n;
    ed_reset();
    song.sel = 2;
    f = req1(ED_WATCH, 1);
    ok = rc_is(f, 0, 0) && f->b[7] == 1u && !pushes(0);
    fm1_ms += 20u;
    pass();
    check("WATCH 1: on; nothing pushed while nothing changes", ok && !nout);
    trk[2].p[P_PAN] = 17;                              /* a knob turned on the device */
    fm1_ms += 20u;
    pass();
    {
        rd_t r = rd_of(&out[0], 6);
        ok = pushes(ED_P_CHANGED) == 1u && nout == 1u && rd_b(&r) == 0u && rd_b(&r) == 2u && rd_u14(&r) == P_PAN &&
             rd_v14(&r) == 17;
    }
    check("CHANGED: the selected track's knob turned on the device (scope, track, id, value, text)", ok);
    req_knob(ED_SET, ED_SC_TRACK, 2, P_PAN, -5);
    fm1_ms += 20u;
    pass();
    check("no CHANGED echoes the editor's own SET", !pushes(ED_P_CHANGED) && trk[2].p[P_PAN] == -5);
    trk[5].p[P_PAN] = 33;                              /* another track: not followed */
    fm1_ms += 20u;
    pass();
    check("a knob of another track: no push", !nout);
    song.g[G_DMIX] = 3;
    fm1_ms += 20u;
    pass();
    check("CHANGED: a global (scope 1)", pushes(ED_P_CHANGED) == 1u && out[0].b[6] == 1u && out[0].b[8] == G_DMIX);
    for (i = 0; i < 10u; i++)
        trk[2].p[P_DIST + i] = (int16_t)(trk[2].p[P_DIST + i] ^ 1);
    for (i = n = 0, ok = 1; i < 8u; i++) {             /* (the host drains the ring between passes only) */
        fm1_ms += 20u;
        pass();
        ok &= nout <= ED_PUSH_MAX;
        n += nout;
    }
    check("at most 4 pushes a pass; the rest follow", ok && n == 10u && all_short());
    song.playing = 1;
    fm1_ms += 20u;
    pass();
    ok = pushes(ED_P_STATE) == 1u && out[0].n == 6u + ED_STATE_N + 1u && out[0].b[6] == 1u;
    song.playing = 0;
    fm1_ms += 20u;
    pass();
    ok &= pushes(ED_P_STATE) == 1u && out[0].b[6] == 0u;
    check("STATE: pushed when PLAY / STOP changes it", ok);
    f = req1(ED_SELECT, 6);
    fm1_ms += 20u;
    pass();
    ok = pushes(ED_P_STATE) == 1u && out[0].b[6 + 5] == 6u && !pushes(ED_P_CHANGED);
    check("SELECT: a STATE push follows (the editor's writes included), no CHANGED for the new track's knobs", ok);
    track_select(1);                                   /* the track keys */
    fm1_ms += 20u;
    pass();
    check("a selection on the device: STATE push", pushes(ED_P_STATE) == 1u && out[0].b[6 + 5] == 1u);
    /* the half-empty ring rule: a push waits while the out ring is more than half full */
    so_w = so_r + SXQ / 2u;
    trk[1].p[P_REV] = (int16_t)(trk[1].p[P_REV] ^ 2);
    fm1_ms += 20u;
    ed_service();
    ok = so_w == so_r + SXQ / 2u;
    so_r = so_w;
    fm1_ms += 20u;
    pass();
    ok &= pushes(ED_P_CHANGED) == 1u;
    check("pushes only into a half-empty SysEx out ring (they go out once it drains)", ok);
    fm1_ms += ED_WATCH_MS + 10u;
    trk[1].p[P_REV] = (int16_t)(trk[1].p[P_REV] ^ 2);
    pass();
    fm1_ms += 20u;
    pass();
    check("WATCH ends 3 s after the last request", !ed.on && !nout);
    req1(ED_WATCH, 1);
    for (i = 0; i < 5u; i++) {                         /* the page's keep-alive, once a second */
        fm1_ms += 1000u;
        req1(ED_WATCH, 1);
    }
    trk[1].p[P_REV] = (int16_t)(trk[1].p[P_REV] ^ 2);
    fm1_ms += 20u;
    pass();
    ok = ed.on && pushes(ED_P_CHANGED) == 1u;
    f = req1(ED_WATCH, 0);
    trk[1].p[P_REV] = (int16_t)(trk[1].p[P_REV] ^ 2);
    fm1_ms += 20u;
    pass();
    check("WATCH kept on by requests; WATCH 0 ends the pushes", ok && rc_is(f, 0, 0) && f->b[7] == 0u && !nout);
}
/* an update handshake as the installer sends it (web/fm1ota.js HS_QUERY): pack7(00 59 11 00 00 00 FF) */
static const uint8_t UPD[] = {0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7};
static void t_silence(void)
{
    uint32_t ok, c;
    const frame_t *f;
    ed_reset();
    {   /* other SysEx is not update traffic: a DAW's identity request, another maker's frame, a near miss */
        static const uint8_t OTHER[][10] = {
            {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7},                         /* universal identity request */
            {0xF0, 0x7F, 0x7F, 0x04, 0x01, 0x00, 0x40, 0xF7},             /* universal realtime (master volume) */
            {0xF0, 0x00, 0x20, 0x29, 0x02, 0x0C, 0x0E, 0x01, 0xF7},       /* another maker's (00 20 29) */
            {0xF0, 0x00, 0x32, 0x44, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7}, /* 00 32, byte 2's low bits 00: decodes to 00 19 */
            {0xF0, 0x00, 0x32, 0xF7},                                     /* too short to be one */
            {0xF0, 0x01, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7}, /* byte 0 decodes to 01 */
        };
        static const uint8_t NOT_OURS[] = {6, 8, 9, 10, 4, 10};
        ok = 1;
        req1(ED_WATCH, 1);
        for (c = 0; c < sizeof NOT_OURS; c++) {
            sx_in(OTHER[c], NOT_OURS[c]);
            pass();
            ok &= !nout && sx_ready && !ed.hush && ed.on;   /* left for ota_take (it frees them), no silence */
            ota_frame_done();
        }
        f = req0(ED_INFO);
        check("other SysEx (F0 7E identity request, F0 7F, another maker's 00 20 29, near misses of the update's header): "
              "not update traffic, left for ota_take, the editor not silenced, WATCH kept, the next request answered",
              ok && rc_is(f, 0, 0));
        ok = 1;
        for (c = 0; c < 32u; c++) {                     /* any update command: 00 32 (01 | cmd << 2) */
            uint8_t u[sizeof UPD];
            memcpy(u, UPD, sizeof u);
            u[3] = (uint8_t)(1u | c << 2);
            ed.hush = 0;
            sx_in(u, sizeof u);
            pass();
            ok &= ed.hush && !nout && sx_ready;
            ota_frame_done();
        }
        ed.hush = 0;
        for (c = 0; c < 1u << 21; c++) {                /* every 3-byte start: ota.c ota_unpack7's first two bytes */
            const uint8_t w[3] = {(uint8_t)(c & 127u), (uint8_t)(c >> 7 & 127u), (uint8_t)(c >> 14)};
            uint32_t acc = w[0] | (uint32_t)w[1] << 7 | (uint32_t)w[2] << 14;
            ok &= ((acc & 0xFFu) == 0x00u && (acc >> 8 & 0xFFu) == 0x59u) == ed_ota_frame(w, 3);
        }
        check("every frame ota_take could accept (wire 00 32 xx, xx & 3 = 1: decoded 00 59 cmd) silences the editor; "
              "of all 2^21 three-byte starts, exactly those that decode to 00 59", ok);
        ed_reset();
    }
    req1(ED_WATCH, 1);
    rq_begin(ED_INFO, 50);                             /* an editor frame waits in the slot (not serviced yet) */
    rq_end();
    sx_in(rq, nrq);
    sx_in(UPD, sizeof UPD);                            /* the update's frame arrives: the slot is full, dropped */
    ok = sx_ready && sx_frame[0] == 0x7Du;
    pass();
    ok &= reply() && reply()->b[5] == 50u && !sx_ready;   /* the editor's answered and freed */
    sx_in(UPD, sizeof UPD);                            /* the update host's retry */
    ok &= sx_ready && sx_frame[0] == 0x00u && sx_frame_len == sizeof UPD - 2u;
    pass();
    ok &= sx_ready && sx_frame[0] == 0x00u && !nout && ed.hush && !ed.on;   /* left for ota_take */
    check("an update frame arriving while an editor frame waits: dropped by the driver, taken on its retry and left "
          "for ota_take; the editor goes silent, WATCH off", ok);
    ota_frame_done();                                  /* (ota_take) */
    trk[song.sel].p[P_PAN] = 9;
    idle(5000u);
    f = req0(ED_INFO);
    ok = !f && !nout && !sx_ready;
    check("silent: an editor frame within 10 s is freed unanswered, no pushes", ok);
    idle(5100u);
    f = req0(ED_INFO);
    check("10 s after the last update frame: answered again", rc_is(f, 0, 0));
    usb.ota_req = 1;                                   /* the upgrade command */
    pass();
    usb.ota_req = 0;
    f = req0(ED_INFO);
    check("the upgrade command (usb.ota_req): silent too", !f && ed.hush);
    fm1_ms += 3000u;                                   /* main.c ran ota_session: no ed_service for 3 s */
    pass();
    idle(9000u);
    f = req0(ED_INFO);
    ok = !f;
    idle(1100u);
    f = req0(ED_INFO);
    check("the main loop held (an update session): silent 10 s from its end", ok && rc_is(f, 0, 0));
}
/* MIDI clock out (midi_out.c mout_paused): editor frames do not pause it, update traffic does */
static void t_clock_pause(void)
{
    uint32_t ok;
    ed_reset();
    rq_begin(ED_INFO, 1);
    rq_end();
    sx_in(rq, 4);                                      /* an editor frame arriving */
    ok = !mout_paused();
    sx_in(rq + 4, nrq - 4u);                           /* .. waiting */
    ok &= !mout_paused();
    ed_service();                                      /* its reply in the out ring */
    ok &= so_w != so_r && !mout_paused();
    frames_take();
    check("editor frames (arriving, waiting, its reply going out) do not pause MIDI clock out", ok);
    sx_in(UPD, 3);
    ok = mout_paused();
    sx_in(UPD + 3, sizeof UPD - 3u);
    ok &= mout_paused();
    sx_ready = 0;
    fm1_ms += 2000u;
    ok &= mout_paused();
    fm1_ms += 1100u;
    ok &= !mout_paused();
    usb.ota_req = 1;
    ok &= mout_paused();
    usb.ota_req = 0;
    {
        static const uint8_t ID[3] = {0xF0, 0x00, 0xF7};
        ok &= ota_wire_send(ID, 3) == 0 && mout_paused();   /* an update's reply (ota.c) going out */
        frames_take();
    }
    check("update traffic (its frame, the upgrade command, an ota reply) still pauses it, 3 s after", ok);
}

#if GRIND_NATIVE
static const frame_t *grind_set(uint32_t track, uint32_t op, uint32_t index, uint32_t value, uint32_t seq)
{
    rq_begin(ED_GRIND_SET, seq);
    rq_b(track);
    rq_b(op);
    rq_b(index);
    rq_b(value);
    return ask();
}
static void t_morph_edit(void)
{
    ed_reset();
    gm_runtime_reset();
    drum_set_model(&trk[1], DM_FM);
    trk[1].p[P_E2] = 20;
    be_morph_capture(1, 0);
    trk[1].p[P_E2] = 100;
    be_morph_capture(1, 1);
    check("SOUND MORPH: ON accepted for a compatible pair", be_morph_set_on(1, 1) == 0);
    req_knob(ED_SET, ED_SC_TRACK, 1, P_PAN, 10);
    check("SOUND MORPH: an editor SET of an unrelated parameter keeps ON", be_mon[1] == 1);
    req_knob(ED_SET, ED_SC_TRACK, 1, P_E2, 90);
    check("SOUND MORPH: an editor SET of a morphed knob (INDEX) ends ON and keeps the endpoints",
          be_mon[1] == 0 && be_ep[1][0].flags && be_ep[1][1].flags && trk[1].p[P_E2] == 90);
    be_morph_set_on(1, 1);
    req_knob(ED_SET, ED_SC_TRACK, 1, P_E2, 90);
    check("SOUND MORPH: an editor SET equal to the resting value (a no-op) keeps ON", be_mon[1] == 1);
    mo.base_ok |= 1u << 1;                                       /* MOTION shows INDEX 55 over a resting base of 20 */
    mo.base[1][P_E2] = 20;
    trk[1].p[P_E2] = 55;
    req_knob(ED_SET, ED_SC_TRACK, 1, P_E2, 55);
    check("SOUND MORPH: an editor SET that changes only MOTION's resting base ends ON (the knob already shows that value)",
          be_mon[1] == 0 && mo.base[1][P_E2] == 55);
    mo.base_ok &= ~(1u << 1);
}
static void t_grind(void)
{
    const frame_t *f;
    ed_reset();
    gm_runtime_reset();
    check("GRIND_GET rejects invalid track", rc_is(req1(ED_GRIND_GET, NTRK), ED_E_BAD, ED_D_RANGE));
    check("GRIND_SET rejects invalid style", rc_is(grind_set(0, ED_GRIND_KNOB, GU_STYLE, 23, 70), ED_E_BAD, ED_D_RANGE));
    check("GRIND_SET accepts the 23rd style (MATH)", rc_is(grind_set(0, ED_GRIND_KNOB, GU_STYLE, 22, 72), 0, 0));
    check("GRIND_SET queues D-Beat on the firmware", rc_is(grind_set(0, ED_GRIND_KNOB, GU_STYLE, 5, 71), ED_OK, 0));
    gm_ui_frame(0);
    f = req1(ED_GRIND_GET, 0);
    check("GRIND_GET sees D-Beat committed with 16 steps", rc_is(f, ED_OK, 0) && f->b[7] == 5 &&
          f->b[14] == 16 && gm_runtime_commits() == 1);
    check("GRIND KEEP step is accepted", rc_is(grind_set(0, ED_GRIND_KEEP_STEP, 2, 1, 72), ED_OK, 0));
    f = req1(ED_GRIND_GET, 0);
    check("GRIND KEEP step round-trips", rc_is(f, ED_OK, 0) && f->b[17] == 1 && gm_keep_get(0, 2));
    check("GRIND UNDO applies once", rc_is(grind_set(0, ED_GRIND_UNDO, 0, 0, 73), ED_OK, 0) && gmrt.undo_was_undo);
    check("GRIND UNDO retry does not redo", rc_is(grind_set(0, ED_GRIND_UNDO, 0, 0, 73), ED_OK, 0) &&
          gmrt.undo_was_undo);
    song.playing = 1;
    check("GRIND role kit blocked during playback", rc_is(grind_set(0, ED_GRIND_KIT, 0, 0, 74), ED_E_STOP, ED_D_STOP));
    song.playing = 0;
    check("GRIND role kit sets a kick on track 1", rc_is(grind_set(0, ED_GRIND_KIT, 0, 0, 75), ED_OK, 0) &&
          trk[0].p[P_MODEL] == DM_KTRX);
    check("GRIND sets a 32-step base pattern", rc_is(grind_set(0, ED_GRIND_KNOB, GU_STYLE, 10, 76), ED_OK, 0));
    gm_ui_frame(0);
    song.playing = 1;
    check("GRIND queues a shorter pattern while playing", rc_is(grind_set(0, ED_GRIND_KNOB, GU_STYLE, 5, 77), ED_OK, 0));
    gm_ui_frame(0);
    check("GRIND stages the shorter pattern", cue.q_gm && trk[0].p[P_SLEN] == 32);
    check("GRIND KEEP invalidates the staged pattern", rc_is(grind_set(0, ED_GRIND_KEEP_STEP, 20, 1, 78), ED_OK, 0) &&
          !cue.q_gm && gm_keep_get(0, 20) && gm_runtime_status() == GM_STALE);
    check("GRIND boundary cannot publish the stale pattern", gm_runtime_commit() == CUE_E_SAME && trk[0].p[P_SLEN] == 32);
    song.playing = 0;
    ed_reset();
    gm_runtime_reset();
    grind_set(0, ED_GRIND_KNOB, GU_STYLE, 3, 90);
    gm_ui_frame(0);
    grind_set(0, ED_GRIND_KNOB, GU_STYLE, 6, 91);
    gm_ui_frame(0);                                               /* two styles committed: the undo has style 3's pattern */
    song.playing = 1;
    grind_set(0, ED_GRIND_KNOB, GU_STYLE, 5, 92);                 /* a third turn that waits for the END and never plays */
    gm_save_t = 0;
    check("USB GRIND UNDO puts the panel back on the style of the pattern that is live again",
          gm_v[GU_STYLE] == 5 && rc_is(grind_set(0, ED_GRIND_UNDO, 0, 0, 93), ED_OK, 0) && gm_v[GU_STYLE] == 3 && gm_save_t != 0);
    song.playing = 0;

}
#else
static void t_grind(void)
{
    ed_reset();
    check("GRIND commands require a GRIND build", rc_is(req1(ED_GRIND_GET, 0), ED_E_BAD, ED_D_NO_CAP));
}
static void t_morph_edit(void) {}                       /* (SOUND MORPH is a native feature) */
#endif

#if GRIND_NATIVE
/* BLAST IGNITION yields to update traffic (ed.hush, usb.ota_req): terminal, never restarted once the silence ends */
static void ig_arm(void)
{
    ed.hush = 0;
    gm_boot_ui_reset();
    fm1_ms += 1000u;
    draw_boot_title();
    lcd_fill(0, 0, 240, 240, C_BG);
}
static void t_boot_update_priority(void)
{
    uint32_t ok, t;
    ig_arm();                                          /* PENDING, the upgrade command arrives */
    ok = gm_boot_ui.clock.state == GM_BOOT_PENDING;
    usb.ota_req = 1;
    pass();
    usb.ota_req = 0;                                   /* main.c clears the request; the silence (ed.hush) stays */
    ui_frame();
    ok &= ed.hush && gm_boot_ui.clock.state == GM_BOOT_DONE;
    ed.hush = 0;
    fm1_ms += 50u;
    ui_frame();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    ig_arm();                                          /* ACTIVE, then recognized update traffic */
    fm1_ms += 10u;
    ui_frame();
    ok &= gm_boot_ui.clock.state == GM_BOOT_ACTIVE;
    usb.ota_req = 1;
    pass();
    usb.ota_req = 0;
    fm1_ms += 10u;
    ui_frame();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;
    t = fm1_ms;
    ed.hush = 0;
    fm1_ms = t + 20u;
    ui_frame();
    ok &= gm_boot_ui.clock.state == GM_BOOT_DONE;      /* clearing hush does not restart it */
    check("ignition: update traffic (ota_req / ed.hush) cancels PENDING and ACTIVE, and it never restarts", (int)ok);
}
#endif

#if GRIND_NATIVE
/* ---- BE_GET (cmd 32): the revision-bound session read */
static void be_req(uint32_t op, uint32_t e, uint32_t r)
{
    uint32_t i;
    rq_begin(ED_BE_GET, seqn++ % 127u);
    rq_b(op);
    if (op != ED_BE_STATUS) {
        for (i = 0; i < 5u; i++)
            rq_b(e >> (7u * i));
        for (i = 0; i < 5u; i++)
            rq_b(r >> (7u * i));
    }
}
static uint32_t rd_u35(rd_t *r)
{
    uint32_t v = 0, i;
    for (i = 0; i < 5u; i++)
        v |= rd_b(r) << (7u * i);
    return v;
}
typedef struct { uint32_t e, r, schema, len, slot, var, busy, crc; int ok; } be_st_t;
static be_st_t be_status(void)
{
    be_st_t s;
    const frame_t *f;
    rd_t r;
    memset(&s, 0, sizeof s);
    rq_begin(ED_BE_GET, seqn++ % 127u);
    rq_b(ED_BE_STATUS);
    f = ask();
    r = rd_of(f, 8);                                   /* (the op is echoed first) */
    s.e = rd_u35(&r);
    s.r = rd_u35(&r);
    s.schema = rd_b(&r);
    s.len = rd_u14(&r);
    s.slot = rd_b(&r);
    s.var = rd_b(&r);
    s.busy = rd_b(&r);
    s.crc = rd_u35(&r);
    s.ok = rc_is(f, 0, 0) && ends_ok(f, &r);
    return s;
}
/* a slice reply: 1 ok (bytes in out), 0 other; the token it carries in *e, *r */
static int be_slice(const frame_t *f, uint32_t skip, uint32_t cnt, uint8_t *out, uint32_t *e, uint32_t *r)
{
    rd_t rd = rd_of(f, 8);
    uint32_t i;
    if (!rc_is(f, 0, 0))
        return 0;
    *e = rd_u35(&rd);
    *r = rd_u35(&rd);
    for (i = 0; i < skip; i++)
        rd_b(&rd);
    if (rd_u14(&rd) != cnt)                            /* (the echoed count is the one asked) */
        return 0;
    return !rd.bad && ed_unpack7(f->b + rd.i, f->n - 1u - rd.i, out, cnt) == cnt;
}
static int be_meta_all(uint32_t e, uint32_t r, uint8_t rec[BE_SESSION_LEN])
{
    uint32_t off, cnt, e2, r2;
    for (off = 0; off < BE_SESSION_LEN; off += cnt) {
        const frame_t *f;
        cnt = BE_SESSION_LEN - off > 256u ? 256u : BE_SESSION_LEN - off;
        be_req(ED_BE_READ_META, e, r);
        rq_u14(off);
        rq_u14(cnt);
        f = ask();
        if (!all_short() || !be_slice(f, 2, cnt, rec + off, &e2, &r2) || e2 != e || r2 != r)
            return 0;
    }
    return 1;
}
static const frame_t *be_base(uint32_t e, uint32_t r, uint32_t sec, uint32_t tk, uint32_t off, uint32_t cnt)
{
    be_req(ED_BE_READ_BASE, e, r);
    rq_b(sec);
    rq_b(tk);
    rq_u14(off);
    rq_u14(cnt);
    return ask();
}
static int be_base_bytes(uint32_t e, uint32_t r, uint32_t sec, uint32_t tk, uint32_t off, uint32_t cnt, uint8_t *out)
{
    uint32_t e2, r2;
    const frame_t *f = be_base(e, r, sec, tk, off, cnt);
    return all_short() && be_slice(f, 4, cnt, out, &e2, &r2) && e2 == e && r2 == r;
}
static void t_be_get(void)
{
    be_st_t a, b;
    uint8_t rec[BE_SESSION_LEN], sec[300];
    const frame_t *f;
    be_session s;
    uint32_t e, r, i;
    ed_reset();
    gm_runtime_reset();
    check("BE: CRC-32/ISO-HDLC check vector", be_crc32(0, (const uint8_t *)"123456789", 9) == 0xCBF43926u);

    a = be_status();
    check("BE_GET STATUS: ok, schema 1, length 576, ready, no project loaded", a.ok && a.schema == 1u && a.len == 576u &&
          a.busy == ED_BE_READY && a.slot == ED_NONE && a.var == ED_NONE);
    b = be_status();
    check("BE_GET STATUS: twice with no writer, the same token and CRC", b.ok && b.e == a.e && b.r == a.r && b.crc == a.crc);

    {
        int got = be_meta_all(a.e, a.r, rec), crcok = got && be_crc32(0, rec, BE_SESSION_LEN) == a.crc;
        int dec = crcok && be_session_decode(rec, BE_SESSION_LEN, &s) == BE_SES_OK;
        check("BE_GET META: three slices of the token reassemble the record, whose CRC is STATUS's, and it decodes", got && crcok && dec);
        check("BE_GET META: a record of a fresh runtime has the magic, version and neutral MOVE", got && rec[0] == 'B' && rec[1] == 'E' && rec[2] == 'V' &&
              rec[3] == '1' && dec && s.move == BE_MOVE_NEUTRAL);
    }

    /* a writer between reads: the old token is STALE, the new one reads the new bytes, and GET itself changed nothing */
    {
        uint32_t crc0 = a.crc;
        be_sx_rest_decl(v0, 2, P_DIST);
        trk[2].p[P_DIST] = (int16_t)(v0 == 33 ? 44 : 33);
        be_sx_rest_chk(v0, 2, P_DIST);
        b = be_status();
        check("BE_GET: a real resting-knob change moves the token; the BEV1 record (recipes, endpoints, KEEP) is untouched, its CRC the same",
              b.ok && b.e == a.e && b.r != a.r && b.crc == crc0);
        be_req(ED_BE_READ_META, a.e, a.r);
        rq_u14(0);
        rq_u14(16);
        f = ask();
        check("BE_GET META: the old token is STALE (rc 5, CHANGED), no bytes", rc_is(f, ED_E_STALE, ED_D_CHANGED));
        be_req(ED_BE_END, a.e, a.r);
        f = ask();
        check("BE_GET END: the old token is STALE", rc_is(f, ED_E_STALE, ED_D_CHANGED));
        be_req(ED_BE_END, b.e, b.r);
        f = ask();
        check("BE_GET END: the current token is ok and echoes it", rc_is(f, 0, 0));
        check("BE_GET: reading changed no session state", (be_status(), be_sx_rev == b.r && be_sx_epoch == b.e));
    }
    e = b.e;
    r = b.r;

    /* the base sections, golden: independent of the firmware's encoder */
    trk[1].step[5] = (step_t){0};
    trk[1].step[5].on = 1;
    trk[1].step[5].acc = 1;
    trk[1].step[5].rat = 2;
    trk[1].step[5].cond = 3;
    trk[1].step[5].nt = -7;
    trk[1].step[5].micro = -2;
    b = be_status();
    e = b.e;
    r = b.r;
    check("BE_GET BASE STEPS: header and the step 5 cell are the golden bytes",
          be_base_bytes(e, r, ED_BE_SEC_STEPS, 1, 0, 4u + 4u * 6u, sec) && sec[0] == 1 && sec[1] == 1 && sec[2] == 64 && sec[3] == 0 &&
              sec[4 + 20] == (ED_STEP_ON | ED_STEP_ACC | (2u << ED_STEP_RAT_SHIFT)) && sec[4 + 21] == 3 && sec[4 + 22] == (uint8_t)-7 &&
              sec[4 + 23] == (uint8_t)-2);
    check("BE_GET BASE STEPS: the whole section is 4 + 256 bytes, one slice past the end is OUT OF RANGE",
          be_base_bytes(e, r, ED_BE_SEC_STEPS, 1, 4, 256, sec) && rc_is(be_base(e, r, ED_BE_SEC_STEPS, 1, 4, 257), ED_E_BAD, ED_D_RANGE) &&
              rc_is(be_base(e, r, ED_BE_SEC_STEPS, 1, 260, 1), ED_E_BAD, ED_D_RANGE) && rc_is(be_base(e, r, ED_BE_SEC_STEPS, 8, 0, 4), ED_E_BAD, ED_D_RANGE));
    check("BE_GET BASE: an unknown section, a zero count and a global's track are OUT OF RANGE",
          rc_is(be_base(e, r, 9, 0, 0, 4), ED_E_BAD, ED_D_RANGE) && rc_is(be_base(e, r, ED_BE_SEC_GLOBAL, ED_NONE, 0, 0), ED_E_BAD, ED_D_RANGE) &&
              rc_is(be_base(e, r, ED_BE_SEC_GLOBAL, 0, 0, 4), ED_E_BAD, ED_D_RANGE));
    check("BE_GET BASE PARAMS: the DIST byte is the resting value, little-endian",
          be_base_bytes(e, r, ED_BE_SEC_PARAMS, 2, 0, 4u + 2u * P_COUNT, sec) && sec[1] == 2 && sec[2] == P_COUNT && sec[3] == 0 &&
              (int16_t)(sec[4 + 2 * P_DIST] | sec[5 + 2 * P_DIST] << 8) == be_sx_rest(2, P_DIST));
    check("BE_GET BASE GLOBAL: header, and a non-exported global reads zero",
          be_base_bytes(e, r, ED_BE_SEC_GLOBAL, ED_NONE, 0, 3u + 2u * G_COUNT, sec) && sec[0] == 1 && sec[1] == G_COUNT && sec[2] == 0);
    check("BE_GET BASE AUTOMATION: schema, mask, count 0 on an empty bank",
          be_base_bytes(e, r, ED_BE_SEC_AUTOMATION, ED_NONE, 0, 4, sec) && sec[0] == 1 && sec[1] == 0 && sec[2] == 0 && sec[3] == 0);
    check("BE_GET BASE REFS: not in this firmware (refused, no invented bytes)", rc_is(be_base(e, r, ED_BE_SEC_REFS, ED_NONE, 0, 4), ED_E_REFUSED, ED_D_NOT_PRESENT));
    check("BE_GET: wrong lengths are BAD LENGTH", (be_req(ED_BE_READ_META, e, r), rc_is(ask(), ED_E_BAD, ED_D_LENGTH)) &&
          (rq_begin(ED_BE_GET, seqn++ % 127u), rq_b(ED_BE_STATUS), rq_b(0), rc_is(ask(), ED_E_BAD, ED_D_LENGTH)) &&
          (rq_begin(ED_BE_GET, seqn++ % 127u), rq_b(9), rc_is(ask(), ED_E_BAD, ED_D_RANGE)));

    /* the worst case frame (256 B packed) stays under ED_REPLY_MAX */
    f = be_base(e, r, ED_BE_SEC_STEPS, 1, 0, 256);
    check("BE_GET: a 256-byte slice (worst pack7 case) fits one reply frame", f && f->n <= ED_REPLY_MAX && all_short() && rc_is(f, 0, 0));


    /* refusals: STATUS always answers and names the reason; the reads are rc 6 with ED_D_BE_BUSY + the reason */
    {
        be_st_t st;
        const frame_t *g;
        be_session ss;
        (void)ss;
        chain.running = 1;
        st = be_status();
        check("BE_GET STATUS: a running song chain is named (CHAIN), CRC 0", st.ok && st.busy == ED_BE_CHAIN && st.crc == 0u);
        g = be_base(st.e, st.r, ED_BE_SEC_STEPS, 1, 0, 4);
        check("BE_GET BASE: refused while a chain runs (rc 6, BE_BUSY + CHAIN)", rc_is(g, ED_E_BUSY, ED_D_BE_BUSY + ED_BE_CHAIN));
        be_req(ED_BE_READ_META, st.e, st.r);
        rq_u14(0);
        rq_u14(4);
        check("BE_GET META: refused while a chain runs", rc_is(ask(), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_CHAIN));
        be_req(ED_BE_END, st.e, st.r);
        check("BE_GET END: refused while a chain runs", rc_is(ask(), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_CHAIN));
        chain.running = 0;
        song.g[G_CLOCK] = 1;
        st = be_status();
        check("BE_GET STATUS: an external clock is named (EXTCLK)", st.ok && st.busy == ED_BE_EXTCLK);
        check("BE_GET BASE: refused under an external clock (CLK INT REQUIRED)", rc_is(be_base(st.e, st.r, ED_BE_SEC_GLOBAL, ED_NONE, 0, 4), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_EXTCLK));
        song.g[G_CLOCK] = 0;
        st = be_status();
        check("BE_GET: ready again once the clock is internal", st.ok && st.busy == ED_BE_READY && st.crc != 0u);
        usb.ota_req = 1;                                   /* (the editor is silent then: the rule is edbe_busy's) */
        check("BE_GET: an update under way is named (OTA)", edbe_busy() == ED_BE_OTA);
        usb.ota_req = 0;
    }

    /* the token is bound to the context: a switch changes the epoch */
    fm1_irq_off();
    be_sx_context_isr();
    fm1_irq_on();
    check("BE_GET: after a context switch every earlier token is STALE", rc_is(be_base(e, r, ED_BE_SEC_STEPS, 1, 0, 4), ED_E_STALE, ED_D_CHANGED));
    (void)i;
}

/* ---- BE_SET (cmd 33): the scratch import and its atomic take-over */
static const frame_t *bs_begin(uint32_t e, uint32_t r, uint32_t total, uint32_t crc)
{
    uint32_t i;
    rq_begin(ED_BE_SET, seqn++ % 127u);
    rq_b(ED_BE_SET_BEGIN);
    for (i = 0; i < 5u; i++)
        rq_b(e >> (7u * i));
    for (i = 0; i < 5u; i++)
        rq_b(r >> (7u * i));
    rq_u14(total);
    for (i = 0; i < 5u; i++)
        rq_b(crc >> (7u * i));
    return ask();
}
static const frame_t *bs_op(uint32_t op, uint32_t e, uint32_t r)
{
    uint32_t i;
    rq_begin(ED_BE_SET, seqn++ % 127u);
    rq_b(op);
    if (op != ED_BE_SET_ABORT) {
        for (i = 0; i < 5u; i++)
            rq_b(e >> (7u * i));
        for (i = 0; i < 5u; i++)
            rq_b(r >> (7u * i));
    }
    return op == ED_BE_SET_COMMIT || op == ED_BE_SET_ABORT ? ask() : 0;
}
static void bs_data_build(uint32_t e, uint32_t r, uint32_t off, const uint8_t *d, uint32_t cnt)
{
    uint32_t i, j, k;
    bs_op(ED_BE_SET_DATA, e, r);
    rq_u14(off);
    rq_u14(cnt);
    for (i = 0; i < cnt; i += k) {
        uint32_t hi = 0;
        k = cnt - i < 7u ? cnt - i : 7u;
        for (j = 0; j < k; j++)
            hi |= (uint32_t)(d[i + j] >> 7) << j;
        rq_b(hi);
        for (j = 0; j < k; j++)
            rq_b(d[i + j]);
    }
}
static const frame_t *bs_data(uint32_t e, uint32_t r, uint32_t off, const uint8_t *d, uint32_t cnt)
{
    bs_data_build(e, r, off, d, cnt);
    return ask();
}
static int bs_send_all(uint32_t e, uint32_t r, const uint8_t *rec)
{
    uint32_t off, cnt;
    for (off = 0; off < BE_SESSION_LEN; off += cnt) {
        cnt = BE_SESSION_LEN - off > 256u ? 256u : BE_SESSION_LEN - off;
        if (!rc_is(bs_data(e, r, off, rec + off, cnt), 0, 0))
            return 0;
    }
    return 1;
}
typedef struct { be_recipe a[NTRK]; be_endpoint ep[NTRK][2]; uint8_t pos[NTRK], on[NTRK], lock[GM_LOCK_BYTES]; uint32_t e, r; } bs_snap_t;
static void bs_snap(bs_snap_t *s)
{
    memcpy(s->a, be_act, sizeof s->a);
    memcpy(s->ep, be_ep, sizeof s->ep);
    memcpy(s->pos, be_mpos, sizeof s->pos);
    memcpy(s->on, be_mon, sizeof s->on);
    memcpy(s->lock, gmrt.lock, sizeof s->lock);
    be_sx_token(&s->e, &s->r);
}
static int bs_same(const bs_snap_t *a)
{
    bs_snap_t b;
    bs_snap(&b);
    return !memcmp(a, &b, sizeof b);
}
static int bs_same_bytes(const bs_snap_t *a)             /* the musical bytes only: a connection transition moves the epoch, not them */
{
    bs_snap_t b;
    bs_snap(&b);
    return !memcmp(a, &b, offsetof(bs_snap_t, e));
}
static void bs_record(uint8_t rec[BE_SESSION_LEN])
{
    be_session s;
    uint32_t i;
    memset(&s, 0, sizeof s);
    for (i = 0; i < NTRK; i++)
        be_recipe_init(&s.rec[i], 0x1234u + i, (uint8_t)i);
    s.rec[1].curve = BE_PULSE;
    s.rec[1].amount = 40;
    s.rec[1].flags = BE_FLAG_TIMBRE;
    s.rec[1].locks = BE_TIME;
    s.ep[0][0].model = s.ep[0][1].model = DM_FM;
    s.ep[0][0].flags = s.ep[0][1].flags = BE_EP_VALID;
    s.ep[0][0].p[2] = 20;                              /* INDEX: A 20, B 100 */
    s.ep[0][1].p[2] = 100;
    s.ep[0][0].p[3] = s.ep[0][1].p[3] = 2;             /* RATIO (the same) */
    s.pos[0] = 50;
    s.on[0] = 1;
    s.keep[3] = 0x05;
    s.keep[63] = 0x80;
    s.move = BE_MOVE_NEUTRAL;
    be_session_encode(&s, rec);
}
static int bs_race, bs_skip;
static int rc5(const frame_t *f) { return rc_is(f, ED_E_STALE, ED_D_CHANGED) || rc_is(f, ED_E_STALE, ED_D_ORDER); }   /* the import is over: changed under it, or already released */
static void bs_race_hook(void)                          /* the ISR / a button writing right after the gate looked (the idle tick's own check is the first guard: skipped) */
{
    if (bs_skip > 0) {
        bs_skip--;
        return;
    }
    if (bs_race == 1)
        be_sx_bump_isr();                               /* an exported byte changes */
    else if (bs_race == 2)
        song.playing = 1;                               /* PLAY */
    else if (bs_race == 3) {                            /* a learned CC moves a morphed knob the moment the take-over is done */
        if (be_mpos[0] != 80)
            return;                                     /* (not applied yet: wait for the guard's end) */
        be_sx_bump_isr();
    } else if (bs_race == 4)
        gm_runtime_stop();                              /* STOP / CUT in the ISR */
    bs_race = 0;
}
static void t_be_set(void)
{
    uint8_t rec[BE_SESSION_LEN], back[BE_SESSION_LEN], bad[BE_SESSION_LEN];
    uint32_t crc, e, r, e1, r1, i;
    be_st_t a;
    bs_snap_t before;
    const frame_t *f, *g;
    ed_reset();
    gm_runtime_reset();
    trk[0].p[P_MODEL] = DM_FM;                         /* (the record turns SOUND MORPH ON for track 1: it needs the FM voice) */
    bs_record(rec);
    crc = be_crc32(0, rec, BE_SESSION_LEN);
    a = be_status();
    e = a.e;
    r = a.r;
    bs_snap(&before);

    check("BE_SET BEGIN: a stale token is refused (rc 5), nothing is owned", rc_is(bs_begin(e, r + 1u, BE_SESSION_LEN, crc), ED_E_STALE, ED_D_CHANGED) && !gmrt.scratch);
    check("BE_SET BEGIN: a total other than 576 is OUT OF RANGE", rc_is(bs_begin(e, r, 575, crc), ED_E_BAD, ED_D_RANGE) && !gmrt.scratch);
    song.playing = 1;
    check("BE_SET BEGIN: refused while the transport plays (rc 6, PLAYING)", rc_is(bs_begin(e, r, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PLAYING));
    song.playing = 0;
    gmrt.ctl.has_pending = 1;
    check("BE_SET BEGIN: refused while a mutation is pending (rc 6, GEN)", rc_is(bs_begin(e, r, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_GEN));
    gmrt.ctl.has_pending = 0;
    chain.running = 1;
    check("BE_SET BEGIN: refused while a chain runs (the export's own refusals apply)", rc_is(bs_begin(e, r, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_CHAIN));
    chain.running = 0;
    song.g[G_CLOCK] = 1;
    check("BE_SET BEGIN: refused under an external clock", rc_is(bs_begin(e, r, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_EXTCLK));
    song.g[G_CLOCK] = 0;
    check("BE_SET: none of the refusals owned the scratch or wrote", !gmrt.scratch && bs_same(&before));

    /* a clean import: A 20 / B 100, ON at 50, KEEP, a recipe, in three pieces */
    gmrt.undo_ok = 1;
    check("BE_SET BEGIN: ok on the current token", rc_is(bs_begin(e, r, BE_SESSION_LEN, crc), 0, 0) && gmrt.scratch);
    check("BE_SET: a runtime make is refused while the scratch is owned (no preview over it)", gm_runtime_make(&gmrt.ctl.active_config) == GM_STALE);
    check("BE_SET DATA: the first piece at 0, then out of order (offset 512 before 256) is ORDER and changes nothing",
          rc_is(bs_data(e, r, 0, rec, 256), 0, 0) && rc_is(bs_data(e, r, 512, rec + 512, 64), ED_E_STALE, ED_D_ORDER) && bs_same(&before));
    f = bs_data(e, r, 0, rec, 256);
    check("BE_SET DATA: the exact duplicate of a taken piece (a retry) is ok and takes nothing twice", rc_is(f, 0, 0) && f->b[8] == 0 && f->b[9] == 2);
    {
        uint8_t other[256];
        memcpy(other, rec, 256);
        other[9] ^= 1;
        check("BE_SET DATA: a piece that overlaps taken bytes with other content is ORDER", rc_is(bs_data(e, r, 0, other, 256), ED_E_STALE, ED_D_ORDER));
    }
    check("BE_SET COMMIT: refused before every byte is in (ORDER), the owner kept", rc_is(bs_op(ED_BE_SET_COMMIT, e, r), ED_E_STALE, ED_D_ORDER) && gmrt.scratch);
    check("BE_SET DATA: the rest 256..576", rc_is(bs_data(e, r, 256, rec + 256, 256), 0, 0) && rc_is(bs_data(e, r, 512, rec + 512, 64), 0, 0));
    check("BE_SET: nothing is live before COMMIT", bs_same(&before));
    f = bs_op(ED_BE_SET_COMMIT, e, r);
    be_sx_token(&e1, &r1);
    {                                                  /* a retried COMMIT (same seq) is answered from the duplicate memory, not done twice: replayed before any other request replaces it */
        frame_t first = *f;
        sx_in(rq, nrq);
        pass();
        g = reply();
        check("BE_SET COMMIT: the same frame again is answered with the same bytes and the revision does not move",
              g && g->n == first.n && !memcmp(g->b, first.b, first.n) && be_sx_rev == r1);
        f = &first;
        {
        rd_t rd = rd_of(f, 8);
        uint32_t ne = rd_u35(&rd), nr = rd_u35(&rd), chg = rd_b(&rd);
        check("BE_SET COMMIT: ok, the new token is the live one, one revision more, changed", rc_is(f, 0, 0) && ends_ok(f, &rd) && ne == e1 && nr == r1 && e1 == e && r1 == r + 1u && chg == 1u);
        }
    }
    check("BE_SET COMMIT: the scratch is released", !gmrt.scratch && gm_runtime_make(&gmrt.ctl.active_config) != GM_STALE);
    check("BE_SET COMMIT: INDEX A 20 / B 100, ON at 50, KEEP, the recipe are live", be_ep[0][0].p[2] == 20 && be_ep[0][1].p[2] == 100 && be_mon[0] == 1 && be_mpos[0] == 50 &&
          gmrt.lock[3] == 0x05 && gmrt.lock[63] == 0x80 && be_act[1].curve == BE_PULSE && be_act[1].locks == BE_TIME && be_act[1].amount == 40);
    check("BE_SET COMMIT: the undo is gone (no old pattern or recipe comes back)", gmrt.undo_ok == 0 && !memcmp(be_undo, be_act, sizeof be_act));
    check("BE_SET: round trip, GET META returns exactly the imported record and STATUS carries its CRC", be_status().crc == crc && be_meta_all(e1, r1, back) && !memcmp(back, rec, BE_SESSION_LEN));

    check("BE_SET COMMIT: a new COMMIT with no import is ORDER", rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_STALE, ED_D_ORDER));

    /* the same record again: no change, the revision does not move */
    bs_snap(&before);
    check("BE_SET: importing the identical record changes nothing, the revision stays, changed 0",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, rec) && (f = bs_op(ED_BE_SET_COMMIT, e1, r1), rc_is(f, 0, 0) && f->b[8 + 10] == 0) &&
              bs_same(&before));

    /* nothing partial: CRC, MOVE and field faults, and writers, all leave the state as it was */
    check("BE_SET COMMIT: a CRC other than the record's is refused (rc 2 CRC), nothing written, owner released",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc ^ 1u), 0, 0) && bs_send_all(e1, r1, rec) && rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_REFUSED, ED_D_CRC) &&
              bs_same(&before) && !gmrt.scratch);
    memcpy(bad, rec, sizeof bad);
    for (i = 0; i < 1; i++) {
        be_session s;
        be_session_decode(rec, BE_SESSION_LEN, &s);
        s.rec[2].curve = 99;                           /* a recipe outside its domain, sealed with a good CRC */
        be_session_encode(&s, bad);
    }
    check("BE_SET COMMIT: a sealed record with an invalid field is refused (rc 2 INVALID), nothing written",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, be_crc32(0, bad, BE_SESSION_LEN)), 0, 0) && bs_send_all(e1, r1, bad) &&
              rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_REFUSED, ED_D_INVALID) && bs_same(&before));
    {
        be_session s;
        be_session_decode(rec, BE_SESSION_LEN, &s);
        be_session_encode(&s, bad);
        bad[10] = 201;                                 /* MOVE above 200, sealed with a good CRC */
        bad[12] = bad[13] = bad[14] = bad[15] = 0;
        crc = be_crc32(0, bad, BE_SESSION_LEN);
        bad[12] = (uint8_t)crc; bad[13] = (uint8_t)(crc >> 8); bad[14] = (uint8_t)(crc >> 16); bad[15] = (uint8_t)(crc >> 24);
        crc = be_crc32(0, rec, BE_SESSION_LEN);
    }
    check("BE_SET COMMIT: a sealed record with MOVE 201 is refused (rc 2 INVALID), nothing written",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, be_crc32(0, bad, BE_SESSION_LEN)), 0, 0) && bs_send_all(e1, r1, bad) &&
              rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_REFUSED, ED_D_INVALID) && bs_same(&before));

    /* a writer between BEGIN and COMMIT: STALE, nothing applied, the owner released */
    {
        be_session s;
        uint8_t alt[BE_SESSION_LEN];
        be_session_decode(rec, BE_SESSION_LEN, &s);
        s.pos[0] = 70;
        be_session_encode(&s, alt);
        check("BE_SET: BEGIN and all data in", rc_is(bs_begin(e1, r1, BE_SESSION_LEN, be_crc32(0, alt, BE_SESSION_LEN)), 0, 0) && bs_send_all(e1, r1, alt));
        be_sx_rest_decl(v0, 3, P_DIST);
        trk[3].p[P_DIST] = (int16_t)(v0 == 55 ? 56 : 55);
        be_sx_rest_chk(v0, 3, P_DIST);
        bs_snap(&before);
        check("BE_SET COMMIT: a real change since BEGIN is STALE (rc 5), POS stays 50, the owner is released",
              rc5(bs_op(ED_BE_SET_COMMIT, e1, r1)) && be_mpos[0] == 50 && !gmrt.scratch && bs_same(&before));
        be_sx_token(&e1, &r1);
    }

    /* the transport starting, a context change, the idle timeout and ABORT each drop the import */
    check("BE_SET: BEGIN again", rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && rc_is(bs_data(e1, r1, 0, rec, 256), 0, 0));
    song.playing = 1;
    check("BE_SET DATA: PLAY pressed during the import: the import is over (released at once), BEGIN says PLAYING", rc5(bs_data(e1, r1, 256, rec + 256, 256)) && !gmrt.scratch && rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PLAYING));
    song.playing = 0;
    check("BE_SET: BEGIN, then a pending mutation is submitted (the request counter moves): DATA is refused, the owner released",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (gmrt.next_rev++, 1) && rc5(bs_data(e1, r1, 0, rec, 256)) && !gmrt.scratch);
    check("BE_SET: BEGIN, a context switch (epoch), then COMMIT of all data is STALE",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, rec) && (fm1_irq_off(), be_sx_context_isr(), fm1_irq_on(), 1) &&
              rc5(bs_op(ED_BE_SET_COMMIT, e1, r1)) && !gmrt.scratch);
    be_sx_token(&e1, &r1);
    check("BE_SET: BEGIN, then 6 s of silence: the import is dropped by itself (the scratch free), a late DATA is ORDER",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && gmrt.scratch && (idle(ED_BE_SET_IDLE_MS + 1000u), !gmrt.scratch) &&
              rc_is(bs_data(e1, r1, 0, rec, 256), ED_E_STALE, ED_D_ORDER));
    check("BE_SET: DATA keeps an import alive (activity re-arms the timeout)",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (idle(4000), 1) && rc_is(bs_data(e1, r1, 0, rec, 256), 0, 0) && (idle(4000), gmrt.scratch));
    check("BE_SET ABORT: releases the import, ok; ABORT with none is ok too", rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0) && !gmrt.scratch && rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0));
    check("BE_SET: wrong lengths are BAD LENGTH, an unknown op is OUT OF RANGE",
          (rq_begin(ED_BE_SET, seqn++ % 127u), rq_b(ED_BE_SET_BEGIN), rc_is(ask(), ED_E_BAD, ED_D_LENGTH)) &&
              (rq_begin(ED_BE_SET, seqn++ % 127u), rq_b(9), rc_is(ask(), ED_E_BAD, ED_D_RANGE)) &&
              (rq_begin(ED_BE_SET, seqn++ % 127u), rc_is(ask(), ED_E_BAD, ED_D_LENGTH)));

    /* the import ends with its connection and with what it needs, before the generator or a preview meets it */
    be_sx_token(&e1, &r1);
    {
        bs_snap_t same;
        uint32_t e2, r2, ea, eb;
        bs_snap(&same);
        check("BE_SET: BEGIN + a piece, then a fresh INFO: the import is over (DATA ORDER), scratch free, the old token is refused by GET/END/BEGIN, live bytes untouched",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && rc_is(bs_data(e1, r1, 0, rec, 256), 0, 0) && gmrt.scratch && req0(ED_INFO) && !gmrt.scratch &&
                  rc5(bs_data(e1, r1, 256, rec + 256, 256)) && (be_req(ED_BE_END, e1, r1), rc_is(ask(), ED_E_STALE, ED_D_CHANGED)) &&
                  rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), ED_E_STALE, ED_D_CHANGED) && !gmrt.scratch && bs_same_bytes(&same));
        be_sx_token(&e2, &r2);
        check("BE_SET: after the INFO a fresh STATUS token starts a new transfer", (e2 != e1) && rc_is(bs_begin(e2, r2, BE_SESSION_LEN, crc), 0, 0) && gmrt.scratch &&
                                                                                  rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0));
        e1 = e2;
        r1 = r2;
        req1(ED_WATCH, 1);
        check("BE_SET: WATCH 0 ends an import and stales its token (a WATCH 1 does not)",
              (be_sx_token(&e2, &r2), rc_is(bs_begin(e2, r2, BE_SESSION_LEN, crc), 0, 0)) && (req1(ED_WATCH, 1), gmrt.scratch) && req1(ED_WATCH, 0) && !gmrt.scratch &&
                  rc_is(bs_begin(e2, r2, BE_SESSION_LEN, crc), ED_E_STALE, ED_D_CHANGED) && bs_same_bytes(&same));
        be_sx_token(&e1, &r1);
        ed.on = 0;
    be_sx_token(&e1, &r1);
    check("BE_SET: WATCH 0 with pushes already off still ends the import and stales the token",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && !ed.on && req1(ED_WATCH, 0) && !gmrt.scratch &&
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), ED_E_STALE, ED_D_CHANGED));
    be_sx_token(&e1, &r1);
    check("BE_SET: BEGIN, USB gone: released, the token stale; many disconnected passes move the epoch once; reconnect moves it once more",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (usb.config = 0, pass(), !gmrt.scratch) && (be_sx_token(&ea, &r2), ea != e1) &&
                  (pass(), pass(), pass(), be_sx_token(&eb, &r2), eb == ea) && (usb.config = 1, pass(), be_sx_token(&eb, &r2), eb == ea + 1u) &&
                  rc5(bs_data(e1, r1, 0, rec, 256)) && bs_same_bytes(&same));
        be_sx_token(&e1, &r1);
    }
    check("BE_SET: BEGIN, a context change, one pass: released with no host request (a GRIND request is not eaten)",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (fm1_irq_off(), be_sx_context_isr(), fm1_irq_on(), 1) && (pass(), !gmrt.scratch));
    be_sx_token(&e1, &r1);
    check("BE_SET: the generator releases an import whose session is gone before it would meet it (no NOT APPLIED)",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (fm1_irq_off(), be_sx_context_isr(), fm1_irq_on(), 1) && gmrt.scratch &&
              gm_runtime_make(&gmrt.ctl.active_config) != GM_STALE && !gmrt.scratch);
    be_sx_token(&e1, &r1);
    check("BE_SET: a request submitted meanwhile (the counter moves) is not eaten either",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (gmrt.next_rev++, 1) && gm_runtime_make(&gmrt.ctl.active_config) != GM_STALE && !gmrt.scratch);
    be_sx_token(&e1, &r1);
    /* STOP / CUT (gm_runtime_stop) ends the import in an unchanged context: no continuation, scratch reusable, live bytes intact */
    {
        bs_snap_t keep;
        bs_snap(&keep);
        check("BE_SET: STOP/CUT between DATA and DATA: refused (ORDER), nothing changed, scratch free, a fresh BEGIN works",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && rc_is(bs_data(e1, r1, 0, rec, 256), 0, 0) && gmrt.scratch &&
                  (fm1_irq_off(), gm_runtime_stop(), fm1_irq_on(), !gmrt.scratch) && rc5(bs_data(e1, r1, 256, rec + 256, 256)) && bs_same(&keep) &&
                  rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && gmrt.scratch && rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0));
        check("BE_SET: STOP/CUT between all DATA and COMMIT: COMMIT refused, live bytes intact",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, rec) && (fm1_irq_off(), gm_runtime_stop(), fm1_irq_on(), 1) &&
                  rc5(bs_op(ED_BE_SET_COMMIT, e1, r1)) && bs_same(&keep) && !gmrt.scratch);
    }
    /* a physical STYLE / layer request admitted while the import is current: the player's hand wins, the import is over, the request lives */
    {
        gm_config c = gmrt.ctl.active_config;
        be_sx_token(&e1, &r1);
        check("BE_SET: a STYLE request admitted between BEGIN and DATA wins: the request is pending, the import ends (ORDER), scratch free",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && rc_is(bs_data(e1, r1, 0, rec, 256), 0, 0) && gmrt.scratch &&
                  gm_runtime_submit(&c, GM_BOUNDARY_STEP, GM_REQUEST_STYLE) == GM_OK && gmrt.ctl.has_pending && !gmrt.scratch &&
                  rc5(bs_data(e1, r1, 256, rec + 256, 256)));
        gm_runtime_stop();
        be_sx_token(&e1, &r1);
        check("BE_SET: a layer request admitted while the import is current wins the same way",
              rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && gmrt.scratch && be_submit_cfg(1, BE_ALL, &c) == GM_OK && gmrt.ctl.has_pending &&
                  !gmrt.scratch && rc5(bs_op(ED_BE_SET_COMMIT, e1, r1)));
        gm_runtime_stop();
        be_sx_token(&e1, &r1);
    }
    memset(&gm_pv, 0, sizeof gm_pv);
    check("BE_SET: a style preview waits while the import is valid (PV_BUSY, not a cached failure) and is made after it ends",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (gm_pv_update(), gm_pv.state == PV_BUSY) && rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0) &&
              (gm_pv_update(), gm_pv.state == PV_READY));

    /* a browser grid cached before the import must not pass for the live preview while the import owns the scratch */
    memset(&gm_pv, 0, sizeof gm_pv);
    gm_pv.state = PV_READY;
    gm_pv.live = 0;
    be_sx_token(&e1, &r1);
    check("BE_SET: a cached BROWSER preview is PV_BUSY (not shown as the live one) while the import owns the scratch; the live preview is made after",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (gm_pv_live(), gm_pv.state == PV_BUSY && !gm_pv.live) && rc_is(bs_op(ED_BE_SET_ABORT, 0, 0), 0, 0) &&
              (gm_pv_live(), gm_pv.state == PV_READY && gm_pv.live));

    /* a preset audition holds temporary values: no export (and no import) while it runs */
    {
        be_st_t st;
        ui.pr.pv = 1;
        ui.pr.pv_trk = 0;
        st = be_status();
        be_req(ED_BE_READ_META, st.e, st.r);
        rq_u14(0);
        rq_u14(16);
        check("BE_GET: a preset audition is named (PREVIEW), reads and END are refused", st.ok && st.busy == ED_BE_PREVIEW && st.crc == 0u &&
              rc_is(ask(), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PREVIEW) && (be_req(ED_BE_END, st.e, st.r), rc_is(ask(), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PREVIEW)) &&
              rc_is(bs_begin(st.e, st.r, BE_SESSION_LEN, crc), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PREVIEW));
        ui.pr.pv = 0;
        st = be_status();
        check("BE_GET: after the audition a fresh coherent export is offered again", st.ok && st.busy == ED_BE_READY && be_meta_all(st.e, st.r, back) && be_crc32(0, back, BE_SESSION_LEN) == st.crc);
    }

    /* the destination decides: an enabled morph needs the FM voice on that track; nothing is written when it is not */
    {
        be_session s2;
        uint8_t off[BE_SESSION_LEN];
        be_st_t st;
        be_session_decode(rec, BE_SESSION_LEN, &s2);
        s2.on[0] = 0;
        be_session_encode(&s2, off);
        trk[0].p[P_MODEL] = (int16_t)(DM_FM == 0 ? 1 : 0);
        st = be_status();
        bs_snap(&before);
        check("BE_SET COMMIT: a morph ON for a track that is not the FM voice is refused (rc 2 INVALID), nothing written, the owner released",
              rc_is(bs_begin(st.e, st.r, BE_SESSION_LEN, be_crc32(0, rec, BE_SESSION_LEN)), 0, 0) && bs_send_all(st.e, st.r, rec) &&
                  rc_is(bs_op(ED_BE_SET_COMMIT, st.e, st.r), ED_E_REFUSED, ED_D_INVALID) && bs_same(&before) && !gmrt.scratch);
        check("BE_SET COMMIT: the same record with ON off is welcome on that track (the endpoints are kept)",
              rc_is(bs_begin(st.e, st.r, BE_SESSION_LEN, be_crc32(0, off, BE_SESSION_LEN)), 0, 0) && bs_send_all(st.e, st.r, off) &&
                  rc_is(bs_op(ED_BE_SET_COMMIT, st.e, st.r), 0, 0) && be_mon[0] == 0 && be_ep[0][0].p[2] == 20 && be_mpos[0] == 50);
        trk[0].p[P_MODEL] = DM_FM;
        be_sx_token(&e1, &r1);
        check("BE_SET COMMIT: once the track is the FM voice the ON record is accepted", rc_is(bs_begin(e1, r1, BE_SESSION_LEN, be_crc32(0, rec, BE_SESSION_LEN)), 0, 0) &&
              bs_send_all(e1, r1, rec) && rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), 0, 0) && be_mon[0] == 1);
        {                                                  /* what an FM hit plays: INDEX between A 20 and B 100 at POS 50, A at POS 0, the base with ON off */
            int16_t pb[8];
            const int16_t *pp;
            pp = be_fm_params(&trk[0], pb);
            check("BE_SET: after importing ON at POS 50 an FM hit resolves INDEX 60 (A 20, B 100)", be_morph_ready(0) && pp[2] == 60);
            be_mpos[0] = 0;
            pp = be_fm_params(&trk[0], pb);
            check("BE_SET: at POS 0 the hit is A (INDEX 20)", pp[2] == 20);
            be_mon[0] = 0;
            pp = be_fm_params(&trk[0], pb);
            check("BE_SET: with ON off the hit is the track's own knobs", pp[2] == trk[0].p[P_E2]);
        }
    }

    /* the COMMIT reply names the state COMMIT installed: a writer in the ISR right after it must not be mistaken for it */
    {
        be_session s2;
        uint8_t alt[BE_SESSION_LEN];
        be_st_t st;
        be_session_decode(rec, BE_SESSION_LEN, &s2);
        s2.pos[0] = 80;
        be_session_encode(&s2, alt);
        be_mon[0] = 1;
        be_mpos[0] = 50;
        st = be_status();
        check("BE_SET: BEGIN and the data of a changed record", rc_is(bs_begin(st.e, st.r, BE_SESSION_LEN, be_crc32(0, alt, BE_SESSION_LEN)), 0, 0) && bs_send_all(st.e, st.r, alt));
        bs_race = 3;
        bs_skip = 0;
        host_irq_hook = bs_race_hook;
        f = bs_op(ED_BE_SET_COMMIT, st.e, st.r);
        host_irq_hook = 0;
        {
            rd_t rd = rd_of(f, 8);
            uint32_t ne = rd_u35(&rd), nr = rd_u35(&rd);
            check("BE_SET COMMIT: the reply token is the one of the installed state (one revision on), though an ISR writer moved the session at once after",
                  rc_is(f, 0, 0) && ne == st.e && nr == st.r + 1u && be_sx_rev == st.r + 2u && be_mpos[0] == 80);
        }
    }
    be_sx_token(&e1, &r1);
    check("BE_SET: a DATA frame whose pack7 length does not match its count is BAD LENGTH",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && (bs_data_build(e1, r1, 0, rec, 256), nrq--, rc_is(ask(), ED_E_BAD, ED_D_LENGTH)) && gmrt.scratch);
    bs_op(ED_BE_SET_ABORT, 0, 0);

    /* the guarded take-over re-checks what the gate looked at a moment before */
    {
        be_session s2;
        be_session_decode(rec, BE_SESSION_LEN, &s2);
        s2.pos[0] = 70;                                 /* a record that differs from the live one: a wrongly taken-over POS shows */
        be_session_encode(&s2, bad);
        crc = be_crc32(0, bad, BE_SESSION_LEN);
    }
    be_sx_token(&e1, &r1);
    bs_snap(&before);
    check("BE_SET: a write that lands between the gate and the take-over is STALE, nothing applied (the guarded recheck)",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, bad) && (bs_race = 1, bs_skip = 1, host_irq_hook = bs_race_hook, 1) &&
              rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_STALE, ED_D_CHANGED) && (host_irq_hook = 0, be_mpos[0] == before.pos[0] && before.pos[0] != 70) && !gmrt.scratch);
    be_sx_token(&e1, &r1);
    bs_snap(&before);
    check("BE_SET: PLAY pressed between the gate and the take-over is rc 6 PLAYING, nothing applied",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, bad) && (bs_race = 2, bs_skip = 1, host_irq_hook = bs_race_hook, 1) &&
              rc_is(bs_op(ED_BE_SET_COMMIT, e1, r1), ED_E_BUSY, ED_D_BE_BUSY + ED_BE_PLAYING) && (host_irq_hook = 0, song.playing = 0, 1) &&
              bs_same(&before) && !gmrt.scratch);
    be_sx_token(&e1, &r1);
    bs_snap(&before);
    check("BE_SET: STOP/CUT between the gate and the take-over: COMMIT refused, nothing applied",
          rc_is(bs_begin(e1, r1, BE_SESSION_LEN, crc), 0, 0) && bs_send_all(e1, r1, bad) && (bs_race = 4, bs_skip = 1, host_irq_hook = bs_race_hook, 1) &&
              rc5(bs_op(ED_BE_SET_COMMIT, e1, r1)) && (host_irq_hook = 0, 1) && bs_same(&before) && !gmrt.scratch);   /* (the hook lands inside the gate: the guarded `gmrt.scratch` recheck has no earlier window in the host harness) */
}
/* BE06 T16: MOVE travels with the session: an export shows the live MOVE, a MOVE-only difference applies once (one revision),
 * an identical record is a no-op, and a MOVE change between export and END makes the export STALE */
static void t_be_move(void)
{
    uint8_t rec[BE_SESSION_LEN], back[BE_SESSION_LEN];
    uint32_t e, r, e1, r1;
    be_st_t a;
    const frame_t *f;
    be_session s;
    ed_reset();
    gm_runtime_reset();
    be_move_set(20);
    a = be_status();
    check("BE MOVE: the export carries the live MOVE (20) in byte 10", be_meta_all(a.e, a.r, rec) && rec[10] == 20u);
    be_move_set(80);
    check("BE MOVE: MOVE 20 -> 80 after the read: the old token is STALE", !be_meta_all(a.e, a.r, back));
    a = be_status();
    check("BE MOVE: read again, MOVE 80", be_meta_all(a.e, a.r, rec) && rec[10] == 80u && be_session_decode(rec, BE_SESSION_LEN, &s) == BE_SES_OK && s.move == 80u);
    e = a.e; r = a.r;
    check("BE MOVE: the same record back (MOVE 80) is a no-op: unchanged, no revision", rc_is(bs_begin(e, r, BE_SESSION_LEN, be_crc32(0, rec, BE_SESSION_LEN)), 0, 0) &&
          bs_send_all(e, r, rec) && (f = bs_op(ED_BE_SET_COMMIT, e, r), rc_is(f, 0, 0)) && (be_sx_token(&e1, &r1), r1 == r) && be_move == 80u);
    s.move = 150;
    be_session_encode(&s, rec);
    check("BE MOVE: a MOVE-only difference (150) applies, once", rc_is(bs_begin(e1, r1, BE_SESSION_LEN, be_crc32(0, rec, BE_SESSION_LEN)), 0, 0) &&
          bs_send_all(e1, r1, rec) && (f = bs_op(ED_BE_SET_COMMIT, e1, r1), rc_is(f, 0, 0)) && be_move == 150u && (be_sx_token(&e, &r), r == r1 + 1u));
    check("BE MOVE: the read-back is the record sent, MOVE 150", be_meta_all(e, r, back) && !memcmp(back, rec, BE_SESSION_LEN) && back[10] == 150u);
    be_move_set(100);
}
#else
static void t_be_get(void) {}
static void t_be_set(void) {}
static void t_be_move(void) {}
#endif

int main(int argc, char **argv)
{
    if (argc > 1 && !(dump = fopen(argv[1], "w")))
        return 1;
    t_info();
    t_pages();
    t_desc();
    t_get_set();
    t_dump_select();
    t_framing();
    t_dup();
    t_watch();
    t_silence();
#if GRIND_NATIVE
    t_boot_update_priority();
#endif
    t_clock_pause();
    t_grind();
    t_morph_edit();
    t_be_get();
    t_be_set();
    t_be_move();
    if (dump)
        fclose(dump);
    printf(fails ? "editor_test: %d FAILED\n" : "editor_test: all passed\n", fails);
    return fails ? 1 : 0;
}
