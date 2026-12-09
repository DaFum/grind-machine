/* SPDX-License-Identifier: GPL-3.0-only */
/* BE05 T14: the canonical BEV1 session record. Portable: bytes in, bytes out, no firmware header. Layout (all
 * little-endian): header 16 B { 'B' 'E' 'V' '1', version 1, tracks 8, flags u16 = 0, total_len u16 = 576, MOVE u8,
 * reserved u8 = 0, CRC u32 }, then 8 recipes x 20 { key[3] u32, curve, amount, span, target, mode, brutal, locks,
 * flags }, 8 x 2 endpoints x 20 { p[8] i16, model, mode, brutal, flags }, 8 x { POS, ON }, KEEP 64 B. */
#include "be.h"

uint32_t be_crc32(uint32_t prev, const uint8_t *p, uint32_t n)
{
    uint32_t c = prev ^ 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c & 1u ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

enum { BES_O_REC = 16, BES_O_EP = BES_O_REC + 8 * 20, BES_O_PO = BES_O_EP + 8 * 2 * 20, BES_O_KEEP = BES_O_PO + 16, BES_O_END = BES_O_KEEP + 64 };
_Static_assert(BES_O_END == 576 && BE_SESSION_LEN == 576u && BE_SESSION_HEAD == 16u && BE_KEEP_BYTES == 64u, "BEV1: 16 + 160 + 320 + 16 + 64");

static void bes_w32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}
static uint32_t bes_r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void bes_rec_out(uint8_t *o, const be_recipe *r)
{
    bes_w32(o, r->key[0]);
    bes_w32(o + 4, r->key[1]);
    bes_w32(o + 8, r->key[2]);
    o[12] = r->curve;
    o[13] = r->amount;
    o[14] = r->span;
    o[15] = r->target;
    o[16] = r->mode;
    o[17] = r->brutal;
    o[18] = r->locks;
    o[19] = r->flags;
}
static void bes_rec_in(be_recipe *r, const uint8_t *o)
{
    r->key[0] = bes_r32(o);
    r->key[1] = bes_r32(o + 4);
    r->key[2] = bes_r32(o + 8);
    r->curve = o[12];
    r->amount = o[13];
    r->span = o[14];
    r->target = o[15];
    r->mode = o[16];
    r->brutal = o[17];
    r->locks = o[18];
    r->flags = o[19];
}
static void bes_ep_out(uint8_t *o, const be_endpoint *e)
{
    uint32_t i;
    for (i = 0; i < 20u; i++)
        o[i] = 0;
    if (!(e->flags & BE_EP_VALID))
        return;                                            /* (canonical: a never-captured endpoint is all zero) */
    for (i = 0; i < 8u; i++) {
        o[2u * i] = (uint8_t)((uint16_t)e->p[i]);
        o[2u * i + 1u] = (uint8_t)((uint16_t)e->p[i] >> 8);
    }
    o[16] = e->model;
    o[17] = e->mode;
    o[18] = e->brutal;
    o[19] = e->flags;
}
static void bes_ep_in(be_endpoint *e, const uint8_t *o)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        e->p[i] = (int16_t)(uint16_t)((uint32_t)o[2u * i] | (uint32_t)o[2u * i + 1u] << 8);
    e->model = o[16];
    e->mode = o[17];
    e->brutal = o[18];
    e->flags = o[19];
}

void be_session_encode(const be_session *s, uint8_t out[BE_SESSION_LEN])
{
    uint32_t i;
    for (i = 0; i < BE_SESSION_LEN; i++)
        out[i] = 0;
    out[0] = 'B';
    out[1] = 'E';
    out[2] = 'V';
    out[3] = '1';
    out[4] = 1;
    out[5] = 8;
    out[8] = (uint8_t)BE_SESSION_LEN;
    out[9] = (uint8_t)(BE_SESSION_LEN >> 8);
    out[10] = s->move;
    for (i = 0; i < 8u; i++) {
        bes_rec_out(out + BES_O_REC + 20u * i, &s->rec[i]);
        bes_ep_out(out + BES_O_EP + 40u * i, &s->ep[i][0]);
        bes_ep_out(out + BES_O_EP + 40u * i + 20u, &s->ep[i][1]);
        out[BES_O_PO + 2u * i] = s->pos[i];
        out[BES_O_PO + 2u * i + 1u] = s->on[i];
    }
    for (i = 0; i < BE_KEEP_BYTES; i++)
        out[BES_O_KEEP + i] = s->keep[i];
    bes_w32(out + 12, be_crc32(0, out, BE_SESSION_LEN));     /* (the CRC field is still zero here) */
}

/* A record's CRC: the whole record with the four CRC bytes read as zero. */
static uint32_t bes_rec_crc(const uint8_t *in)
{
    static const uint8_t z[4] = { 0, 0, 0, 0 };
    uint32_t c = be_crc32(0, in, 12);
    c = be_crc32(c, z, 4);
    return be_crc32(c, in + 16, BE_SESSION_LEN - 16u);
}

int be_session_decode(const uint8_t *in, uint32_t n, be_session *s)
{
    be_session t;
    uint32_t i, j;
    if (!in || !s || n != BE_SESSION_LEN)
        return BE_SES_SIZE;
    if (in[0] != 'B' || in[1] != 'E' || in[2] != 'V' || in[3] != '1')
        return BE_SES_MAGIC;
    if (in[4] != 1u)
        return BE_SES_VERSION;
    if (((uint32_t)in[8] | (uint32_t)in[9] << 8) != BE_SESSION_LEN)
        return BE_SES_SIZE;
    if (bes_r32(in + 12) != bes_rec_crc(in))
        return BE_SES_CRC;                                 /* (before any field, MOVE included) */
    if (in[5] != 8u || in[6] != 0u || in[7] != 0u || in[11] != 0u)
        return BE_SES_FIELD;
    if (in[10] > BE_MOVE_MAX)
        return BE_SES_FIELD;                               /* (BE06: any MOVE 0..200 is taken) */
    for (i = 0; i < 8u; i++) {
        bes_rec_in(&t.rec[i], in + BES_O_REC + 20u * i);
        if (!be_recipe_valid(&t.rec[i]))
            return BE_SES_FIELD;
        for (j = 0; j < 2u; j++) {
            const uint8_t *o = in + BES_O_EP + 40u * i + 20u * j;
            uint32_t k, any = 0;
            bes_ep_in(&t.ep[i][j], o);
            if (t.ep[i][j].flags & BE_EP_VALID) {
                if (!be_endpoint_valid(&t.ep[i][j]))
                    return BE_SES_FIELD;
            } else {
                for (k = 0; k < 20u; k++)
                    any |= o[k];
                if (any)
                    return BE_SES_FIELD;                   /* (an endpoint that is not valid is all zero) */
            }
        }
        t.pos[i] = in[BES_O_PO + 2u * i];
        t.on[i] = in[BES_O_PO + 2u * i + 1u];
        if (t.pos[i] > BE_POS_MAX || t.on[i] > 1u)
            return BE_SES_FIELD;
        if (t.on[i] && !be_morph_compatible(&t.ep[i][0], &t.ep[i][1]))
            return BE_SES_FIELD;                           /* (ON needs two valid endpoints that can be interpolated) */
    }
    for (i = 0; i < BE_KEEP_BYTES; i++)
        t.keep[i] = in[BES_O_KEEP + i];
    t.move = in[10];
    *s = t;
    return BE_SES_OK;
}
