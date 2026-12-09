/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* BE05 T14: the revision-bound session transfer of the web editor (BE_GET 32, BE_SET 33; capability ED_CAP_BE 0x400,
 * protocol minor 6; BE06: ED_CAP_BE_MOVE 0x800, minor 7, MOVE applied; GRIND_NATIVE builds only). Included by felucca.c before editor.c, which calls ed_be_cmd. Main loop only.
 *
 * Coherence: every request names the session token {context epoch, revision} the host read first. A piece of state is
 * copied with the IRQ off in the same short guard that compares the token (be_sx_is_isr), at most ED_PIECE bytes, and
 * encoded and sent outside it: the reply is the bytes of that token or STALE, never a mix of two. The host ends with END,
 * which says whether the token is still current. Nothing here writes.
 *
 * Refusal: the transfer is not offered (rc 6, ED_D_BE_BUSY + the reason) while a song chain runs (its rows swap the
 * steps), a restore or a sample upload owns the editor, an update is under way, or an external clock leads (the tempo it
 * measures is a global of the export and moves with every beat: a token could never hold). STATUS itself always answers
 * and says which. */
#include "editor_proto.h"
#define ED_HAS_BE 1

#ifndef ED_HAS_BACKUP
static int ed_restoring(void) { return 0; }
#endif

static uint32_t edbe_busy(void)                     /* ED_BE_READY, or why the export / import is not offered */
{
    uint32_t k;
    if (chain.running)
        return ED_BE_CHAIN;
    if (ed_restoring())
        return ED_BE_RESTORE;
#ifdef ED_HAS_SAMPLES
    if (eds.on)
        return ED_BE_UPLOAD;
#endif
    if (usb.ota_req)
        return ED_BE_OTA;
    if (song.g[G_CLOCK])
        return ED_BE_EXTCLK;
    for (k = 0; k < NTRK; k++)                       /* a preset audition holds temporary model / knob / FX values: the export would describe it */
        if (be_morph_auditioning(k))
            return ED_BE_PREVIEW;
    return ED_BE_READY;
}

/* n bytes of src into dst when the token is still current: one guard, one comparison, one copy */
static int edbe_grab(uint32_t e, uint32_t r, const void *src, void *dst, uint32_t n)
{
    int ok;
    fm1_irq_off();
    ok = be_sx_is_isr(e, r);
    if (ok)
        memcpy(dst, src, n);
    fm1_irq_on();
    return ok;
}

/* the live session as be_session, in pieces of at most ED_PIECE bytes each under the token; 0: the token went stale */
static int edbe_gather(be_session *s, uint32_t e, uint32_t r)
{
    uint32_t k;
    memset(s, 0, sizeof *s);
    if (!edbe_grab(e, r, be_act, s->rec, sizeof s->rec))
        return 0;
    for (k = 0; k < NTRK; k += NTRK / 2u)
        if (!edbe_grab(e, r, be_ep[k], s->ep[k], sizeof s->ep[0] * (NTRK / 2u)))
            return 0;
    if (!edbe_grab(e, r, be_mpos, s->pos, sizeof s->pos) || !edbe_grab(e, r, be_mon, s->on, sizeof s->on))
        return 0;
    _Static_assert(sizeof gmrt.lock == BE_KEEP_BYTES, "KEEP: 8 tracks x 64 steps = 64 bytes");
    if (!edbe_grab(e, r, gmrt.lock, s->keep, sizeof s->keep))
        return 0;
    return edbe_grab(e, r, &be_move, &s->move, sizeof s->move);   /* BE06: MOVE, under the same token */
}

/* the loaded slot and the variation playing, under the same guard as the token comparison (a queued variation switches in the ISR,
 * which moves the epoch): 1 and the pair, or 0 when the token has gone */
static int edbe_ctx(uint32_t e, uint32_t r, uint32_t *slot, uint32_t *var)
{
    int ok;
    int32_t ld;
    fm1_irq_off();
    ok = be_sx_is_isr(e, r);
    ld = proj_loaded();
    *slot = ld >= 0 ? (uint32_t)ld : ED_NONE;
    *var = ld >= 0 ? var_cur : ED_NONE;
    fm1_irq_on();
    return ok;
}
static void edbe_stale(uint32_t cmd) { ed_fail(cmd, ED_E_STALE, ED_D_CHANGED, "SESSION CHANGED"); }
static void edbe_token(uint32_t e, uint32_t r)
{
    ed_u35(e);
    ed_u35(r);
}
static void edbe_ok(uint32_t cmd, uint32_t op)         /* an ok reply starts with the op it answers (the page decodes by it, as RESTORE's) */
{
    ed_reply(cmd, ED_OK);
    ed_b(op);
}

static void edbe_status(uint32_t cmd)
{
    be_session s;
    uint8_t rec[BE_SESSION_LEN];
    uint32_t e, r, busy = edbe_busy(), crc = 0, slot, var;
    be_sx_token(&e, &r);
    if (!busy) {
        if (!edbe_gather(&s, e, r) || !edbe_ctx(e, r, &slot, &var)) {   /* (the CRC below is of the bytes gathered under this token) */
            edbe_stale(cmd);
            return;
        }
        be_session_encode(&s, rec);
        crc = be_crc32(0, rec, BE_SESSION_LEN);
    } else if (!edbe_ctx(e, r, &slot, &var)) {
        edbe_stale(cmd);
        return;
    }
    edbe_ok(cmd, ED_BE_STATUS);
    edbe_token(e, r);
    ed_b(ED_BE_SCHEMA);
    ed_u14(BE_SESSION_LEN);
    ed_b(slot);
    ed_b(var);
    ed_b(busy);
    ed_u35(crc);
    ed_send();
}

/* the canonical base sections (all little-endian): a section is a pure function of the state the token names, so a slice
 * is just bytes [off, off + n) of it. Under the guard only: the length of section 3 follows the bank's count. */
static uint32_t edbe_sec_len(uint32_t sec)
{
    switch (sec) {
    case ED_BE_SEC_GLOBAL:
        return 3u + 2u * G_COUNT;
    case ED_BE_SEC_PARAMS:
        return 4u + 2u * P_COUNT;
    case ED_BE_SEC_STEPS:
        return 4u + 4u * NSTEP;
    default:
        return 4u + 4u * mo.b.count;                 /* AUTOMATION */
    }
}
static uint32_t edbe_i16(uint32_t i, int32_t v) { return (i & 1u) ? ((uint32_t)(uint16_t)v >> 8) : ((uint32_t)(uint16_t)v & 0xFFu); }
static uint8_t edbe_sec_byte(uint32_t sec, uint32_t t, uint32_t i)
{
    switch (sec) {
    case ED_BE_SEC_GLOBAL:
        if (i == 0)
            return ED_BE_SCHEMA;
        if (i < 3u)
            return (uint8_t)edbe_i16(i - 1u, G_COUNT);
        i -= 3u;
        return (uint8_t)edbe_i16(i, be_sx_global(i >> 1) ? song.g[i >> 1] : 0);   /* (a readout or a picker is no part of the export: zero) */
    case ED_BE_SEC_PARAMS:
        if (i == 0)
            return ED_BE_SCHEMA;
        if (i == 1)
            return (uint8_t)t;
        if (i < 4u)
            return (uint8_t)edbe_i16(i - 2u, P_COUNT);
        i -= 4u;
        return (uint8_t)edbe_i16(i, be_sx_rest(t, i >> 1));
    case ED_BE_SEC_STEPS: {
        const step_t *st;
        if (i == 0)
            return ED_BE_SCHEMA;
        if (i == 1)
            return (uint8_t)t;
        if (i < 4u)
            return (uint8_t)edbe_i16(i - 2u, NSTEP);
        i -= 4u;
        st = &trk[t].step[i >> 2];
        switch (i & 3u) {
        case 0:
            return (uint8_t)((st->on ? ED_STEP_ON : 0u) | (st->acc ? ED_STEP_ACC : 0u) | (st->slide ? ED_STEP_SLIDE : 0u) |
                             (st->tie ? ED_STEP_TIE : 0u) | ((uint32_t)st->rat << ED_STEP_RAT_SHIFT));
        case 1:
            return st->cond;
        case 2:
            return (uint8_t)st->nt;
        default:
            return (uint8_t)st->micro;
        }
    }
    default:                                         /* AUTOMATION: schema, the PLAY mask, the count, then [key u16, kind, value] */
        if (i == 0)
            return ED_BE_SCHEMA;
        if (i == 1)
            return mo.b.on;
        if (i < 4u)
            return (uint8_t)edbe_i16(i - 2u, mo.b.count);
        i -= 4u;
        switch (i & 3u) {
        case 0:
            return (uint8_t)(mo.b.key[i >> 2] & 0xFFu);
        case 1:
            return (uint8_t)(mo.b.key[i >> 2] >> 8);
        case 2:
            return lk_is_lock(&mo.b, i >> 2) ? 1u : 0u;
        default:
            return (uint8_t)mo.b.val[i >> 2];
        }
    }
}

/* 1 a slice of the section sent, 0 the token stale (told), -1 the request out of range (told) */
static void edbe_read_base(uint32_t cmd, const uint8_t *a)
{
    uint8_t buf[ED_PIECE];
    uint32_t e = ed_get_u35(a + 1), r = ed_get_u35(a + 6), sec = a[11], tk = a[12], off = ed_get_u14(a + 13), cnt = ed_get_u14(a + 15), len, i;
    int ok;
    if (sec >= ED_BE_SEC_N || cnt < 1u || cnt > ED_PIECE || ((sec == ED_BE_SEC_PARAMS || sec == ED_BE_SEC_STEPS) ? tk >= NTRK : tk != ED_NONE)) {
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
    if (sec == ED_BE_SEC_REFS) {
        ed_fail(cmd, ED_E_REFUSED, ED_D_NOT_PRESENT, "NOT IN THIS FIRMWARE");   /* (v1: the host's own inventory; no fabricated bytes) */
        return;
    }
    fm1_irq_off();
    ok = be_sx_is_isr(e, r);
    len = ok ? edbe_sec_len(sec) : 0u;
    if (ok && off < len && cnt <= len - off)
        for (i = 0; i < cnt; i++)
            buf[i] = edbe_sec_byte(sec, tk, off + i);
    else
        ok = ok ? -1 : 0;
    fm1_irq_on();
    if (!ok) {
        edbe_stale(cmd);
        return;
    }
    if (ok < 0) {
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
    edbe_ok(cmd, ED_BE_READ_BASE);
    edbe_token(e, r);
    ed_b(sec);
    ed_b(tk);
    ed_u14(off);
    ed_u14(cnt);
    ed_pack(buf, cnt);
    ed_send();
}

static void edbe_read_meta(uint32_t cmd, const uint8_t *a)
{
    be_session s;
    uint8_t rec[BE_SESSION_LEN];
    uint32_t e = ed_get_u35(a + 1), r = ed_get_u35(a + 6), off = ed_get_u14(a + 11), cnt = ed_get_u14(a + 13);
    if (cnt < 1u || cnt > ED_PIECE || off >= BE_SESSION_LEN || cnt > BE_SESSION_LEN - off) {
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
    if (!edbe_gather(&s, e, r)) {
        edbe_stale(cmd);
        return;
    }
    be_session_encode(&s, rec);
    edbe_ok(cmd, ED_BE_READ_META);
    edbe_token(e, r);
    ed_u14(off);
    ed_u14(cnt);
    ed_pack(rec + off, cnt);
    ed_send();
}

static void edbe_get(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint32_t busy;
    if (n < ED_LEN_BE_GET_MIN) {
        ed_fail(cmd, ED_E_BAD, ED_D_LENGTH, "BAD LENGTH");
        return;
    }
    switch (a[0]) {
    case ED_BE_STATUS:
        if (ed_len(cmd, n, ED_LEN_BE_STATUS))
            edbe_status(cmd);
        return;
    case ED_BE_READ_META:
    case ED_BE_READ_BASE:
    case ED_BE_END:
        if (!ed_len(cmd, n, a[0] == ED_BE_READ_META ? ED_LEN_BE_READ_META : a[0] == ED_BE_READ_BASE ? ED_LEN_BE_READ_BASE : ED_LEN_BE_END))
            return;
        busy = edbe_busy();
        if (busy) {
            ed_fail(cmd, ED_E_BUSY, ED_D_BE_BUSY + busy, busy == ED_BE_EXTCLK ? "CLK INT REQUIRED" : "NOT NOW");
            return;
        }
        if (a[0] == ED_BE_READ_META)
            edbe_read_meta(cmd, a);
        else if (a[0] == ED_BE_READ_BASE)
            edbe_read_base(cmd, a);
        else if (!be_sx_current(ed_get_u35(a + 1), ed_get_u35(a + 6)))
            edbe_stale(cmd);
        else {
            edbe_ok(cmd, ED_BE_END);
            edbe_token(ed_get_u35(a + 1), ed_get_u35(a + 6));
            ed_send();
        }
        return;
    default:
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
}

/* ------------------------------------------------------------------------------------------------ BE_SET --- */
/* The import: BEGIN (token, total 576, CRC), DATA pieces in order, COMMIT. The pieces land in the first 576 bytes of gmrt.out
 * (gmrt.scratch keeps every generator, request and preview off it while the import is owned), are validated whole outside the
 * IRQ guard (CRC, be_session_decode: size, fields, a MOVE above 200 refused) and then taken over in one short guard that
 * re-checks the token, the stopped transport and the idle generator: all of the record or none. One owner; it ends on COMMIT,
 * ABORT, any refusal, a stale token, a busy state and ED_BE_SET_IDLE_MS of silence. Nothing here writes flash. */
static struct { uint16_t got; uint32_t crc, ms; } edbs;   /* (the owner and its token: gmrt.scratch, sc_e, sc_r, sc_nrev) */
_Static_assert(sizeof(gm_pattern) >= BE_SESSION_LEN, "the import's scratch is the first 576 bytes of gmrt.out");

static void edbs_release(void)
{
    gmrt.scratch = 0;
}
static uint32_t edbe_set_busy(void)                 /* 0, or why an import may not start / go on (reads only: also fine under the guard) */
{
    uint32_t b = edbe_busy(), k;
    if (b)
        return b;
    if (song.playing || transport_req == 1u)
        return ED_BE_PLAYING;
    if (gmrt.ctl.stage_state != GM_STAGE_FREE || gmrt.ctl.has_pending || cue.q_gm || cue.q_slot || cue.q_var)
        return ED_BE_GEN;
    return 0;
}
/* every ed_service pass: an import ends on its own when it idles, the host is gone (USB), or what it needs is gone (the session it
 * began on, a stopped transport, an idle generator); gm_scratch_live also lets the generator and the previews end it first */
static uint8_t edbe_usb;                             /* the USB state the last pass saw */
/* A connection transition (the host's first INFO, WATCH 0, USB configured or gone): every transfer token of the earlier
 * connection is stale and any import is over. Only the epoch moves: the musical bytes did not change, nothing is reset. */
static void edbe_conn(void)
{
    fm1_irq_off();
    be_sx_context_isr();
    fm1_irq_on();
    edbs_release();
}
static void edbe_tick(uint32_t now)
{
    uint8_t u = usb.config ? 1u : 0u;
    if (u != edbe_usb) {                             /* an edge, not every pass */
        edbe_usb = u;
        edbe_conn();
    }
    if (!gmrt.scratch)
        return;
    if (now - edbs.ms > ED_BE_SET_IDLE_MS || !usb.config || !gm_scratch_live() || edbe_set_busy())
        edbs_release();
}
static void edbs_busy_fail(uint32_t cmd, uint32_t b)
{
    edbs_release();
    ed_fail(cmd, ED_E_BUSY, ED_D_BE_BUSY + b, b == ED_BE_EXTCLK ? "CLK INT REQUIRED" : "NOT NOW");
}
/* the owner's gate for DATA / COMMIT: 1 to go on; else the reply is sent and the import is over (a wrong order keeps it) */
static int edbs_gate(uint32_t cmd, const uint8_t *a)
{
    uint32_t b;
    if (!gm_scratch_live()) {
        ed_fail(cmd, ED_E_STALE, ED_D_ORDER, "NO IMPORT");
        return 0;
    }
    if ((b = edbe_set_busy()) != 0u) {
        edbs_busy_fail(cmd, b);
        return 0;
    }
    if (ed_get_u35(a + 1) != gmrt.sc_e || ed_get_u35(a + 6) != gmrt.sc_r) {
        edbs_release();
        edbe_stale(cmd);
        return 0;
    }
    edbs.ms = fm1_ms;
    return 1;
}
static void edbs_received(uint32_t cmd, uint32_t op)
{
    edbe_ok(cmd, op);
    ed_u14(edbs.got);
    ed_send();
}
static void edbs_begin(uint32_t cmd, const uint8_t *a)
{
    uint32_t e = ed_get_u35(a + 1), r = ed_get_u35(a + 6), total = ed_get_u14(a + 11), b;
    edbs_release();                                  /* (a BEGIN restarts: one owner) */
    if (total != BE_SESSION_LEN) {
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
    if ((b = edbe_set_busy()) != 0u) {
        edbs_busy_fail(cmd, b);
        return;
    }
    if (!be_sx_current(e, r)) {
        edbe_stale(cmd);
        return;
    }
    edbs.got = 0;
    edbs.crc = ed_get_u35(a + 13);
    edbs.ms = fm1_ms;
    gmrt.sc_e = e;
    gmrt.sc_r = r;
    gmrt.sc_nrev = gmrt.next_rev;
    gmrt.scratch = 1;
    edbs_received(cmd, ED_BE_SET_BEGIN);
}
static void edbs_data(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    uint8_t buf[ED_PIECE];
    uint32_t off = ed_get_u14(a + 11), cnt = ed_get_u14(a + 13);
    uint8_t *scratch = (uint8_t *)&gmrt.out;
    if (cnt < 1u || cnt > ED_PIECE || off + cnt > BE_SESSION_LEN) {
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
    if (!ed_len(cmd, n, ED_LEN_BE_SET_DATA_MIN + cnt + (cnt + 6u) / 7u))
        return;
    if (ed_unpack7(a + 15, n - 15u, buf, cnt) != cnt) {
        ed_fail(cmd, ED_E_BAD, ED_D_LENGTH, "BAD LENGTH");
        return;
    }
    if (!edbs_gate(cmd, a))
        return;
    if (off == edbs.got) {
        memcpy(scratch + off, buf, cnt);
        edbs.got = (uint16_t)(off + cnt);
    } else if (off + cnt > edbs.got || memcmp(scratch + off, buf, cnt)) {   /* (only an exact repeat of taken bytes is a retry) */
        ed_fail(cmd, ED_E_STALE, ED_D_ORDER, "OUT OF ORDER");
        return;
    }
    edbs_received(cmd, ED_BE_SET_DATA);
}
static void edbs_commit(uint32_t cmd, const uint8_t *a)
{
    be_session s;
    const uint8_t *rec = (const uint8_t *)&gmrt.out;
    uint32_t e, r, k, busy, cur, changed = 0, nofm = 0;
    if (!edbs_gate(cmd, a))
        return;
    if (edbs.got != BE_SESSION_LEN) {
        ed_fail(cmd, ED_E_STALE, ED_D_ORDER, "INCOMPLETE");
        return;
    }
    if (be_crc32(0, rec, BE_SESSION_LEN) != edbs.crc) {
        edbs_release();
        ed_fail(cmd, ED_E_REFUSED, ED_D_CRC, "BAD CRC");
        return;
    }
    if (be_session_decode(rec, BE_SESSION_LEN, &s) != BE_SES_OK) {
        edbs_release();
        ed_fail(cmd, ED_E_REFUSED, ED_D_INVALID, "INVALID SESSION");
        return;
    }
    e = gmrt.sc_e;
    r = gmrt.sc_r;
    fm1_irq_off();                                   /* the whole take-over: a few hundred bytes, compared and copied */
    busy = edbe_set_busy();
    cur = gmrt.scratch && be_sx_is_isr(e, r) && gmrt.next_rev == gmrt.sc_nrev;   /* (STOP / CUT may have ended it since the gate) */
    if (!busy && cur) {
        for (k = 0; k < NTRK; k++)                   /* an enabled morph needs this track to be the FM voice its endpoints are of (be_morph_ready) */
            if (s.on[k] && (trk[k].p[P_MODEL] != DM_FM || s.ep[k][0].model != DM_FM))
                nofm = 1;
        if (!nofm) {
            changed = memcmp(be_act, s.rec, sizeof be_act) || memcmp(be_ep, s.ep, sizeof be_ep) || memcmp(be_mpos, s.pos, sizeof be_mpos) ||
                      memcmp(be_mon, s.on, sizeof be_mon) || memcmp(gmrt.lock, s.keep, sizeof gmrt.lock) || be_move != s.move;
            if (changed) {
                gm_touch_isr();                      /* (a candidate and the undo are of the old pattern) */
                gm_note.valid = 0;
                memcpy(be_act, s.rec, sizeof be_act);
                memcpy(be_undo, s.rec, sizeof be_undo);
                memcpy(be_ep, s.ep, sizeof be_ep);
                memcpy(be_mpos, s.pos, sizeof be_mpos);
                memcpy(be_mon, s.on, sizeof be_mon);
                memset(be_mlat, 0xFF, sizeof be_mlat);
                memcpy(gmrt.lock, s.keep, sizeof gmrt.lock);
                be_move = s.move;                    /* BE06: MOVE in the same guarded take-over (be_move_set's value, without its own bump) */
                be_sx_bump_isr();                    /* once, for all of it */
            }
            be_sx_token_isr(&e, &r);                 /* the token of the state this COMMIT left, before an ISR writer (a learned CC) can move it */
        }
    }
    fm1_irq_on();
    edbs_release();
    if (busy) {
        ed_fail(cmd, ED_E_BUSY, ED_D_BE_BUSY + busy, busy == ED_BE_EXTCLK ? "CLK INT REQUIRED" : "NOT NOW");
        return;
    }
    if (!cur) {
        edbe_stale(cmd);
        return;
    }
    if (nofm) {
        ed_fail(cmd, ED_E_REFUSED, ED_D_INVALID, "MORPH NEEDS AN FM VOICE");
        return;
    }
    edbe_ok(cmd, ED_BE_SET_COMMIT);
    edbe_token(e, r);
    ed_b(changed ? 1u : 0u);
    ed_send();
}

static void edbe_set(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (n < 1u) {
        ed_fail(cmd, ED_E_BAD, ED_D_LENGTH, "BAD LENGTH");
        return;
    }
    switch (a[0]) {
    case ED_BE_SET_BEGIN:
        if (ed_len(cmd, n, ED_LEN_BE_SET_BEGIN))
            edbs_begin(cmd, a);
        return;
    case ED_BE_SET_DATA:
        if (n < ED_LEN_BE_SET_DATA_MIN)
            ed_fail(cmd, ED_E_BAD, ED_D_LENGTH, "BAD LENGTH");
        else
            edbs_data(cmd, a, n);
        return;
    case ED_BE_SET_COMMIT:
        if (ed_len(cmd, n, ED_LEN_BE_SET_COMMIT))
            edbs_commit(cmd, a);
        return;
    case ED_BE_SET_ABORT:
        if (ed_len(cmd, n, ED_LEN_BE_SET_ABORT)) {
            edbs_release();
            edbe_ok(cmd, ED_BE_SET_ABORT);
            ed_send();
        }
        return;
    default:
        ed_fail(cmd, ED_E_BAD, ED_D_RANGE, "OUT OF RANGE");
        return;
    }
}

static void ed_be_cmd(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    if (cmd == ED_BE_GET)
        edbe_get(cmd, a, n);
    else
        edbe_set(cmd, a, n);
}
