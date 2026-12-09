/* SPDX-License-Identifier: GPL-3.0-only */
/* BRUTAL EVOLUTION: portable per-track recipes and layer rules. No target headers, no state. */
#ifndef GRIND_BE_H
#define GRIND_BE_H

#include "grind.h"

/* The three independent layers of one track's mutation. */
enum { BE_RHY = 1u, BE_TIME = 2u, BE_TMBR = 4u, BE_ALL = 7u };
enum { BE_ASCEND, BE_DESCEND, BE_ALTERNATE, BE_CHAOTIC, BE_MOTIF, BE_PULSE, BE_CURVE_N };
enum { BE_INDEX, BE_MDEC, BE_FBK, BE_TARGET_N };
enum { BE_OFF, BE_METAL, BE_GROWL, BE_CHAOS, BE_NOISE, BE_MODE_N };
/* Random domains of the BE layers: 8..14 stay reserved for the DNA engine. */
enum { BE_DOMAIN_RHY = 15, BE_DOMAIN_TIME = 16, BE_DOMAIN_TMBR = 17 };
/* TIMBRE's own sub-domains (curve, target and amount picks, the CHAOTIC contour), kept apart from the layer keys. */
enum { BE_DOMAIN_CURVE = 18, BE_DOMAIN_TARGET = 19, BE_DOMAIN_AMOUNT = 20, BE_DOMAIN_CHAOS = 21 };
enum { BE_FLAG_TIMBRE = 1u, BE_FLAG_MASK = 1u, BE_SPAN_MAX = 64u, BE_AMOUNT_MAX = 100u, BE_BRUTAL_MAX = 127u };

/* One track's recipe. key[] are effective 32-bit keys in the order RHY, TIME, TMBR, never the UI request id.
 * locks has the BE_* bits that mutation must not change. */
typedef struct {
    uint32_t key[3];
    uint8_t curve, amount, span, target;
    uint8_t mode, brutal, locks, flags;
} be_recipe;
/* In memory only: the layout is the host's own, so a recipe or patch that is ever stored or sent must be written
 * field by field in a fixed byte order, never as these bytes. */
typedef char be_recipe_is_20[sizeof(be_recipe) == 20 ? 1 : -1];

/* What one accepted mutation publishes for one track. */
typedef struct {
    uint32_t request, base_revision, context;
    be_recipe next;
    uint8_t track, layers, changed, reserved;
} be_patch;
typedef char be_patch_is_36[sizeof(be_patch) == 36 ? 1 : -1];

uint32_t be_key_next(uint32_t key);
/* The neutral recipe of a track: keys derived from the seed, every layer free, no timbre contribution. */
void be_recipe_init(be_recipe *r, uint32_t seed, uint8_t track);
int be_recipe_valid(const be_recipe *r);

/* sign(n) * floor((|n| + d/2) / d): halves round away from zero. d <= 0 is refused (0). */
int32_t be_round_signed(int32_t n, int32_t d);
/* BE06 MOVE: a modulation contribution scaled by move/100 (0..200), halves away from zero, widened (no wrap, saturates at
 * the int32 range). 100 returns delta itself, 0 returns 0. */
int32_t be_scale_delta(int32_t delta, unsigned move);
/* The TIMBRE contour of one track at one logical step: the raw offset of the recipe's curve (-127..127, phase
 * step % span) scaled by amount/100, rounded. 0 for an invalid recipe. v1 contour math (curve, range and the
 * CHAOTIC mix are versioned with the recipe); the TIMBRE flag is the caller's switch, not read here. */
int16_t be_contour(const be_recipe *r, uint8_t track, uint8_t step);
/* The timbre-only mutation: the next TMBR key, one of the six curves, a supported target and an amount of 1..100,
 * from that key alone. span, mode, brutal and locks stay; the TIMBRE flag is set. A result equal to the recipe is
 * followed by the next key (a few times), then GM_NO_CHANGE. *next is written only on GM_OK. */
gm_result be_timbre_mutate(const be_recipe *cur, be_recipe *next);

/* Merge a candidate cell into the base for the named layers. RHY takes flags, cond and note, TIME takes micro,
 * TMBR never touches cell bytes. A protected cell stays exactly the base. *out is written only on GM_OK. */
gm_result be_merge_cell(gm_cell base, gm_cell candidate, unsigned layers, int protected_cell, gm_cell *out);
/* The micro-timing the TIME layer picks for one step, from its own key (cfg->mutation is not read). */
int8_t be_time_micro(const gm_config *cfg, uint32_t key, unsigned track, unsigned step, uint8_t swing);

/* BE05 SOUND MORPH: one captured sound of the generic FM voice, the A or B end of a hit-wise morph. p[] are the eight FM
 * knobs in their native domains (TUNE DECAY INDEX RATIO MDEC SWEEP FBK VEL); model, mode and brutal are the track's
 * model id and its BRUTAL MODE / BRUT. In memory only, like the recipe: never stored or sent as these bytes. */
typedef struct {
    int16_t p[8];
    uint8_t model, mode, brutal, flags;             /* flags: bit0 = captured and valid */
} be_endpoint;
typedef char be_endpoint_is_20[sizeof(be_endpoint) == 20 ? 1 : -1];
enum { BE_EP_VALID = 1u, BE_POS_MAX = 100u };

/* Every field inside its knob's domain (TUNE -24..24, RATIO 0..15, the others 0..127, MODE < BE_MODE_N, BRUT <= 127)
 * and only the known flag, set. An endpoint that fails is never used and never enabled. */
int be_endpoint_valid(const be_endpoint *e);
/* Two valid endpoints that may be interpolated: the same model, the same BRUTAL MODE and the same RATIO (an enum). */
int be_morph_compatible(const be_endpoint *a, const be_endpoint *b);
/* a + be_round_signed((b - a) * pos, 100), halves away from zero; pos above 100 is 100 (no extrapolation). */
int16_t be_lerp_i16(int16_t a, int16_t b, unsigned pos);
/* The eight knobs and the BRUT intensity at pos, for a compatible pair (RATIO and the mode are the shared ones). */
void be_morph_resolve(const be_endpoint *a, const be_endpoint *b, unsigned pos, int16_t out[8], uint8_t *brutal);

/* ---- BE05 T14: the canonical BEV1 session record (everything the host may carry that the device keeps in session RAM). */
enum { BE_SESSION_LEN = 576u, BE_SESSION_HEAD = 16u, BE_MOVE_NEUTRAL = 100u, BE_MOVE_MAX = 200u, BE_KEEP_BYTES = 64u };
typedef struct {
    be_recipe rec[8];                                /* the BRUTAL EVOLUTION recipe of each track */
    be_endpoint ep[8][2];                            /* SOUND MORPH A / B */
    uint8_t pos[8], on[8];
    uint8_t keep[BE_KEEP_BYTES];                     /* KEEP, the native bit mask (track * 64 + step), dormant bits too */
    uint8_t move;                                    /* MOVE 0..200, 100 neutral (BE06: the live be_move) */
} be_session;
enum { BE_SES_OK, BE_SES_MAGIC, BE_SES_VERSION, BE_SES_SIZE, BE_SES_CRC, BE_SES_FIELD, BE_SES_MOVE };
/* CRC-32/ISO-HDLC (reflected 0xEDB88320, init and final xor 0xFFFFFFFF), chained over slices: crc = be_crc32(prev, p, n)
 * with prev 0 to start; be_crc32(0, "123456789", 9) = 0xCBF43926. */
uint32_t be_crc32(uint32_t prev, const uint8_t *p, uint32_t n);
/* Written byte by byte, little-endian, an endpoint without its valid flag as zeros; the CRC field seals the record
 * (header with its own four bytes zeroed + payload). */
void be_session_encode(const be_session *s, uint8_t out[BE_SESSION_LEN]);
/* All or nothing: the size, the CRC, then every field (and ON only with two valid, compatible endpoints); *s is written
 * only on BE_SES_OK. MOVE 0..200 is taken (BE06), above is BE_SES_FIELD; BE_SES_MOVE was T14's interim refusal and is no longer returned. */
int be_session_decode(const uint8_t *in, uint32_t n, be_session *s);

#endif
