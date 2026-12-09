/* SPDX-License-Identifier: GPL-3.0-only */
/* BE05 T14: the canonical BEV1 session record. The expected bytes are laid out by hand from the plan's table (header
 * 16 B, recipes 8x20, endpoints 8x2x20, POS/ON 8x2, KEEP 64) and the CRC is checked with an independent table-driven
 * CRC-32/ISO-HDLC, not with the code under test. */
#include "common.h"
#include "be.h"
#include <stdio.h>
#include <string.h>

static int fails;
static void check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}

static uint32_t ref_crc(const uint8_t *p, size_t n)            /* the reference: a 256-entry table, the reflected polynomial */
{
    static uint32_t t[256];
    uint32_t c, i, k;
    if (!t[1])
        for (i = 0; i < 256u; i++) {
            for (c = i, k = 0; k < 8u; k++)
                c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
    for (c = 0xFFFFFFFFu; n--; p++)
        c = t[(c ^ *p) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* a record whose CRC is re-sealed after a hand edit, so a field check is reached rather than the CRC one */
static void reseal(uint8_t *rec)
{
    uint8_t z[BE_SESSION_LEN];
    memcpy(z, rec, sizeof z);
    memset(z + 12, 0, 4);
    put32(rec + 12, ref_crc(z, sizeof z));
}

static be_endpoint ep(int16_t tune, int16_t index, uint8_t brutal)
{
    be_endpoint e;
    memset(&e, 0, sizeof e);
    e.p[0] = tune;
    e.p[2] = index;
    e.p[3] = 4;                                         /* RATIO */
    e.model = 2;
    e.mode = 1;
    e.brutal = brutal;
    e.flags = BE_EP_VALID;
    return e;
}

static be_session sample(void)
{
    be_session s;
    uint32_t t;
    memset(&s, 0, sizeof s);
    for (t = 0; t < 8u; t++) {
        s.rec[t].key[0] = 0x01020304u + t;
        s.rec[t].key[1] = 0x11121314u;
        s.rec[t].key[2] = 0xA1B2C3D4u;
        s.rec[t].curve = 1;
        s.rec[t].amount = 40;
        s.rec[t].span = 4;
        s.rec[t].target = 1;
        s.rec[t].span = 4;
    }
    s.ep[2][0] = ep(-24, 20, 30);
    s.ep[2][1] = ep(24, 100, 90);
    s.pos[2] = 37;
    s.on[2] = 1;
    s.keep[0] = 0x81;
    s.keep[63] = 0x80;
    s.move = 100;
    return s;
}

static void crc_vector(void)
{
    uint8_t a[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    uint32_t c;
    check("CRC-32/ISO-HDLC check vector '123456789' = 0xcbf43926", be_crc32(0, a, 9) == 0xcbf43926u);
    c = be_crc32(0, a, 4);
    c = be_crc32(c, a + 4, 5);
    check("the CRC chains over slices (4 + 5 bytes) to the same value", c == 0xcbf43926u);
    check("an empty slice leaves it", be_crc32(0, a, 0) == 0u && be_crc32(c, a, 0) == c);
}

static void layout(void)
{
    be_session s = sample();
    uint8_t b[BE_SESSION_LEN], z[BE_SESSION_LEN];
    uint32_t ok = 1, i;
    be_session_encode(&s, b);
    ok &= b[0] == 'B' && b[1] == 'E' && b[2] == 'V' && b[3] == '1' && b[4] == 1 && b[5] == 8;
    ok &= b[6] == 0 && b[7] == 0 && b[8] == 0x40 && b[9] == 0x02 && b[10] == 100 && b[11] == 0;   /* total_len 576 = 0x0240 LE */
    check("header: magic BEV1, version 1, 8 tracks, flags 0, total_len 576 LE, MOVE 100, reserved 0", ok);
    ok = get32(b + 12) != 0;
    memcpy(z, b, sizeof z);
    memset(z + 12, 0, 4);
    ok &= get32(b + 12) == ref_crc(z, sizeof z);
    check("the CRC field is CRC-32 over the whole record with its own four bytes zeroed", ok);
    ok = get32(b + 16 + 2 * 20) == 0x01020306u && b[16 + 2 * 20 + 12] == 1 && b[16 + 2 * 20 + 13] == 40 &&
         b[16 + 2 * 20 + 14] == 4 && b[16 + 2 * 20 + 15] == 1 && b[16 + 2 * 20 + 16] == 0 && b[16 + 2 * 20 + 19] == 0;
    check("recipe of track 2 at 16 + 2 x 20: key[0] LE, curve, amount, span, target, mode, flags", ok);
    {
        const uint8_t *e = b + 16 + 160 + (2 * 2 + 0) * 20;        /* track 2, endpoint A */
        ok = e[0] == 0xE8 && e[1] == 0xFF && e[4] == 20 && e[5] == 0 && e[6] == 4 && e[16] == 2 && e[17] == 1 && e[18] == 30 && e[19] == 1;
        check("endpoint A of track 2: TUNE -24 as i16 LE (E8 FF), INDEX 20, RATIO 4, model 2, MODE 1, BRUT 30, flags 1", ok);
        e = b + 16 + 160 + (2 * 2 + 1) * 20;
        ok = e[0] == 24 && e[1] == 0 && e[4] == 100 && e[18] == 90;
        check("endpoint B of track 2 follows its A", ok);
    }
    ok = b[16 + 160 + 320 + 2 * 2] == 37 && b[16 + 160 + 320 + 2 * 2 + 1] == 1 && b[16 + 160 + 320 + 0] == 0;
    check("POS / ON pairs at 496: track 2 = 37, 1", ok);
    ok = b[16 + 160 + 320 + 16] == 0x81 && b[16 + 160 + 320 + 16 + 63] == 0x80 && BE_SESSION_LEN == 576u;
    check("KEEP: the 64 native bytes follow, dormant bits included; the record is 576 B", ok);
    for (i = 0, ok = 1; i < 8u; i++)
        ok &= i == 2u || (b[16 + 160 + (i * 2) * 20 + 19] == 0 && b[16 + 160 + (i * 2) * 20 + 16] == 0);
    check("a track without endpoints is all zero (canonical)", ok);
}

static void round_trip(void)
{
    be_session s = sample(), d;
    uint8_t b[BE_SESSION_LEN], b2[BE_SESSION_LEN];
    be_session_encode(&s, b);
    memset(&d, 0xAA, sizeof d);
    check("a valid record decodes", be_session_decode(b, sizeof b, &d) == BE_SES_OK);
    be_session_encode(&d, b2);
    check("decode then encode gives the same 576 bytes", !memcmp(b, b2, sizeof b));
    check("the fields come back (key, endpoints, POS, ON, KEEP)", d.rec[2].key[0] == 0x01020306u && d.ep[2][0].p[0] == -24 && d.ep[2][1].p[2] == 100 &&
          d.pos[2] == 37 && d.on[2] == 1 && d.keep[0] == 0x81 && d.keep[63] == 0x80);
    s.on[2] = 0;
    be_session_encode(&s, b2);
    check("the same endpoints with ON off are a different record", memcmp(b, b2, sizeof b) && get32(b + 12) != get32(b2 + 12));
    s.on[2] = 1;
    s.pos[2] = 38;
    be_session_encode(&s, b2);
    check("... and with another POS too", memcmp(b, b2, sizeof b) && get32(b + 12) != get32(b2 + 12));
    memset(&s, 0, sizeof s);
    {
        uint32_t t;
        for (t = 0; t < 8u; t++)
            s.rec[t].span = 1;
        s.move = 100;
    }
    s.ep[0][0].p[0] = 99;                                  /* a never-captured endpoint's garbage is not written */
    be_session_encode(&s, b);
    check("an endpoint without its valid flag is written as zeros whatever its bytes", b[16 + 160] == 0 && b[16 + 160 + 1] == 0);
}

/* BE06 T16: MOVE 150 travels in header byte 10, sealed by the CRC, and comes back */
static void move_round_trip(void)
{
    be_session s = sample(), d;
    uint8_t b[BE_SESSION_LEN], z[BE_SESSION_LEN];
    s.move = 150;
    be_session_encode(&s, b);
    memcpy(z, b, sizeof z);
    z[12] = z[13] = z[14] = z[15] = 0;
    check("MOVE 150 is header byte 10 (0x96), the CRC covers it", b[10] == 0x96u && get32(b + 12) == be_crc32(0, z, sizeof z));
    check("... and decodes to the same session, MOVE 150, POS/ON, endpoints, recipe and KEEP included",
          be_session_decode(b, sizeof b, &d) == BE_SES_OK && d.move == 150u && d.pos[2] == 37u && d.on[2] == 1u &&
          !memcmp(d.ep, s.ep, sizeof d.ep) && !memcmp(d.rec, s.rec, sizeof d.rec) && !memcmp(d.keep, s.keep, sizeof d.keep));
}

static void corruption(void)
{
    be_session s = sample(), keep;
    uint8_t b[BE_SESSION_LEN], c[BE_SESSION_LEN];
    uint32_t i, ok = 1, n = 0;
    be_session_encode(&s, b);
    memcpy(c, b, sizeof c);
    c[10] ^= 0x01;                                         /* MOVE 100 -> 101, otherwise a legal record */
    memset(&keep, 0x55, sizeof keep);
    check("a flipped MOVE bit is caught by the CRC, before any field", be_session_decode(c, sizeof c, &keep) == BE_SES_CRC && keep.keep[0] == 0x55);
    memcpy(c, b, sizeof c);
    c[16 + 160 + 2 * 2 * 20 + 4] ^= 0x04;                  /* INDEX 20 -> 16: still a legal endpoint */
    check("a flipped endpoint bit is caught by the CRC", be_session_decode(c, sizeof c, &keep) == BE_SES_CRC);
    for (i = 0; i < sizeof b * 8u; i++) {                   /* every single-bit flip of the record is refused, none applied */
        memcpy(c, b, sizeof c);
        c[i >> 3] ^= (uint8_t)(1u << (i & 7u));
        n++;
        ok &= be_session_decode(c, sizeof c, &keep) != BE_SES_OK;
    }
    check("every one of the 4608 single-bit flips is refused", ok && n == 4608u);
    check("a refused record leaves the target untouched", keep.keep[0] == 0x55);
    check("a short or long record is refused", be_session_decode(b, sizeof b - 1u, &keep) == BE_SES_SIZE && be_session_decode(b, sizeof b + 1u, &keep) == BE_SES_SIZE);
}

static void fields(void)
{
    be_session s = sample(), d;
    uint8_t b[BE_SESSION_LEN];
    uint32_t e2 = 16 + 160 + 2 * 2 * 20;
    be_session_encode(&s, b);
    {
        uint8_t c[BE_SESSION_LEN];
        memcpy(c, b, sizeof c); c[0] = 'X'; reseal(c);
        check("a wrong magic is refused", be_session_decode(c, sizeof c, &d) == BE_SES_MAGIC);
        memcpy(c, b, sizeof c); c[4] = 2; reseal(c);
        check("another version is refused (no migration)", be_session_decode(c, sizeof c, &d) == BE_SES_VERSION);
        memcpy(c, b, sizeof c); c[5] = 7; reseal(c);
        check("a track count other than 8 is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[6] = 1; reseal(c);
        check("non-zero header flags are refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[8] = 0x41; reseal(c);
        check("a total_len other than 576 is refused", be_session_decode(c, sizeof c, &d) == BE_SES_SIZE);
        memcpy(c, b, sizeof c); c[11] = 1; reseal(c);
        check("a non-zero reserved byte is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[10] = 201; reseal(c);
        check("MOVE above 200 is out of range", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[10] = 120; reseal(c);
        check("BE06: a non-neutral MOVE (120) is taken and read as 120", be_session_decode(c, sizeof c, &d) == BE_SES_OK && d.move == 120u);
        memcpy(c, b, sizeof c); c[10] = 0; reseal(c);
        check("BE06: MOVE 0 and 200 are in range", be_session_decode(c, sizeof c, &d) == BE_SES_OK && d.move == 0u &&
              (c[10] = 200, reseal(c), be_session_decode(c, sizeof c, &d) == BE_SES_OK) && d.move == 200u);
        memcpy(c, b, sizeof c); c[10] = 120; reseal(c); c[10] ^= 0x04;
        check("BE06: one flipped MOVE bit after sealing is a CRC error, never a quietly other MOVE", be_session_decode(c, sizeof c, &d) == BE_SES_CRC);
        memcpy(c, b, sizeof c); c[e2 + 19] = 3; reseal(c);
        check("an unknown endpoint flag is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[e2 + 6] = 16; reseal(c);
        check("an endpoint knob out of its domain (RATIO 16) is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[e2 + 0] = 25; c[e2 + 1] = 0; reseal(c);
        check("TUNE +25 is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[16 + 160 + 0 * 2 * 20 + 4] = 9; reseal(c);
        check("an invalid endpoint (flag 0) with non-zero bytes is not canonical", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[16 + 160 + 320 + 2 * 2] = 101; reseal(c);
        check("POS above 100 is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[16 + 160 + 320 + 2 * 2 + 1] = 2; reseal(c);
        check("ON other than 0 / 1 is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[16 + 2 * 20 + 12] = 99; reseal(c);
        check("an invalid recipe (curve 99) is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[e2 + 20 + 6] = 5; reseal(c);
        check("ON with a pair that no longer matches (RATIO 4 vs 5) is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
        memcpy(c, b, sizeof c); c[e2 + 20 + 19] = 0; memset(c + e2 + 20, 0, 20); reseal(c);
        check("ON with B missing is refused", be_session_decode(c, sizeof c, &d) == BE_SES_FIELD);
    }
    s = sample();
    s.on[2] = 0;
    s.ep[2][1].p[3] = 9;                                   /* a mismatched pair is legal while ON is off (the page says MISMATCH) */
    be_session_encode(&s, b);
    check("a mismatched pair with ON off is a legal record", be_session_decode(b, sizeof b, &d) == BE_SES_OK && d.ep[2][1].p[3] == 9 && d.on[2] == 0);
}

int main(void)
{
    crc_vector();
    layout();
    round_trip();
    corruption();
    move_round_trip();
    fields();
    printf(fails ? "test_be_session: %d FAILED\n" : "test_be_session: all passed\n", fails);
    return fails != 0;
}
