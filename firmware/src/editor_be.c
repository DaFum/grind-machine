/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* BE05 T14: the revision-bound session transfer of the web editor (BE_GET 32, BE_SET 33; capability ED_CAP_BE 0x400,
 * protocol minor 6; GRIND_NATIVE builds only). Included by felucca.c before editor.c, which calls ed_be_cmd. Main loop only.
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
    s->move = BE_MOVE_NEUTRAL;                       /* (BE06's: neutral until then) */
    return 1;
}

static void edbe_stale(uint32_t cmd) { ed_fail(cmd, ED_E_STALE, ED_D_CHANGED, "SESSION CHANGED"); }
static void edbe_token(uint32_t e, uint32_t r)
{
    ed_u35(e);
    ed_u35(r);
}

static void edbe_status(uint32_t cmd)
{
    be_session s;
    uint8_t rec[BE_SESSION_LEN];
    uint32_t e, r, busy = edbe_busy(), crc = 0, slot = ED_NONE, var = ED_NONE;
    int32_t ld;
    be_sx_token(&e, &r);
    if (!busy) {
        if (!edbe_gather(&s, e, r) || !be_sx_current(e, r)) {
            edbe_stale(cmd);
            return;
        }
        be_session_encode(&s, rec);
        crc = be_crc32(0, rec, BE_SESSION_LEN);
    }
    ld = proj_loaded();
    if (ld >= 0) {
        slot = (uint32_t)ld;
        var = var_cur;
    }
    ed_reply(cmd, ED_OK);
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
    ed_reply(cmd, ED_OK);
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
    ed_reply(cmd, ED_OK);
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
            ed_reply(cmd, ED_OK);
            edbe_token(ed_get_u35(a + 1), ed_get_u35(a + 6));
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
        ed_fail(cmd, ED_E_BAD, ED_D_NO_CAP, "NOT IN THIS FIRMWARE");   /* (BE_SET: the import, below) */
}
