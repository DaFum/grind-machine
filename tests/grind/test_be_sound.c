/* SPDX-License-Identifier: GPL-3.0-only */
/* BE02 T06: the TIMBRE contour at the actual FM hit, on the real sequencer. Expected values come from the independent
 * integer model in tools/grind/be_reference.py (BE02 T05 section), not from the code. */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
#include "../drum_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

#define TR 0u
#define MAXHITS 64u
static int16_t hit_idx[MAXHITS], hit_mdec[MAXHITS], hit_fbk[MAXHITS];
static int32_t hit_x1[MAXHITS], hit_k0[MAXHITS], hit_k2[MAXHITS];
static uint32_t hit_inc0[MAXHITS], hit_inc1[MAXHITS];
static uint32_t hit_n, seen_age;
static uint32_t swap_mode, swap_at;                    /* a model change once swap_at hits were heard: 1 drum_set_model, 2 a committed preset load */

/* the FM voices that started since the last scan, oldest first: what fm_trigger resolved */
static void scan(void)
{
    for (;;) {
        dvoice_t *best = 0;
        uint32_t i;
        for (i = 0; i < NDV; i++) {
            dvoice_t *v = &trk[TR].v[i];
            if (v->active && v->age > seen_age && (!best || v->age < best->age))
                best = v;
        }
        if (!best)
            return;
        seen_age = best->age;
        if (hit_n < MAXHITS) {
            hit_idx[hit_n] = (int16_t)best->x[0];
            hit_fbk[hit_n] = (int16_t)best->x[2];
            hit_mdec[hit_n] = (int16_t)best->k[1];
            hit_x1[hit_n] = best->x[1];
            hit_k0[hit_n] = (int32_t)best->k[0];
            hit_k2[hit_n] = (int32_t)best->k[2];
            hit_inc0[hit_n] = best->inc[0];
            hit_inc1[hit_n] = best->inc[1];
            hit_n++;
        }
    }
}

static void recipe(uint8_t curve, uint8_t amount, uint8_t span, uint8_t target)
{
    be_act[TR].curve = curve;
    be_act[TR].amount = amount;
    be_act[TR].span = span;
    be_act[TR].target = target;
    be_act[TR].flags = BE_FLAG_TIMBRE;
}

/* FM, 16 steps all on, INDEX 60, VEL 0 (the velocity term is zero: INDEX alone shows the offset) */
static void setup(void)
{
    uint32_t i;
    host_init();
    song.g[G_BPM] = 240;
    gm_runtime_reset();
    drum_set_model(&trk[TR], DM_FM);
    for (i = 0; i < 16u; i++) {
        trk[TR].step[i].on = 1;
        trk[TR].step[i].rat = 0;
        trk[TR].step[i].micro = 0;
    }
    trk[TR].p[P_SLEN] = 16;
    trk[TR].p[P_E2] = 60;                              /* INDEX */
    trk[TR].p[P_E4] = 40;                              /* MDEC */
    trk[TR].p[P_E6] = 0;                               /* FBK */
    trk[TR].p[P_E7] = 0;                               /* VEL */
    hit_n = 0;
    seen_age = 0;
    swap_mode = 0;
}

static void play(uint32_t blocks, uint32_t inject_at)
{
    uint32_t b;
    int injected = 0;
    transport_req = 1;
    for (b = 0; b < blocks && hit_n < MAXHITS; b++) {
        render_mix(0, 0, CTL);
        scan();
        if (inject_at && !injected && hit_n >= inject_at) {
            drum_hit(&trk[TR], 100);                   /* a direct hit during the roll */
            injected = 1;
        }
        if (swap_mode && hit_n >= swap_at) {
            if (swap_mode == 1u) {
                drum_set_model(&trk[TR], DM_K808);
                drum_set_model(&trk[TR], DM_FM);
            } else {
                preset_load(&trk[TR], preset_first_of(DM_K808));
                preset_load(&trk[TR], preset_first_of(DM_FM));
            }
            swap_mode = 0;
        }
    }
    scan();
}

static int same(const int16_t *got, const int16_t *want, uint32_t n)
{
    uint32_t i;
    if (hit_n < n)
        return 0;
    for (i = 0; i < n; i++)
        if (got[i] != want[i])
            return 0;
    return 1;
}

static void neutral(void)
{
    int16_t flat[16], got[16];
    uint32_t i;
    setup();
    play(1400, 0);
    memcpy(got, hit_idx, sizeof got);
    for (i = 0; i < 16u; i++)
        flat[i] = 60;
    check("no recipe: every hit plays the INDEX knob exactly", same(got, flat, 16));

    setup();
    recipe(BE_ASCEND, 0, 5, BE_INDEX);                 /* AMT 0: exactly neutral */
    play(1400, 0);
    check("AMT 0: the same hits as no recipe", same(hit_idx, flat, 16));

    setup();
    recipe(BE_ASCEND, 20, 5, BE_INDEX);
    be_act[TR].flags = 0;                              /* a recipe that is not switched on contributes nothing */
    play(1400, 0);
    check("TIMBRE flag off: the same hits as no recipe", same(hit_idx, flat, 16));
}

static void contour_per_step(void)
{
    /* ASCEND span 5 amount 20 on INDEX 60: independent model */
    static const int16_t want[16] = {35, 47, 60, 73, 85, 35, 47, 60, 73, 85, 35, 47, 60, 73, 85, 35};
    setup();
    recipe(BE_ASCEND, 20, 5, BE_INDEX);
    play(1400, 0);
    check("each sequenced hit plays INDEX plus its own step's contour", same(hit_idx, want, 16));
    check("the other FM knobs are untouched", hit_mdec[0] == hit_mdec[5] && hit_fbk[0] == 0 && hit_fbk[7] == 0);
}

static void other_targets(void)
{
    uint32_t base_k;
    setup();
    recipe(BE_ASCEND, 100, 5, BE_FBK);
    play(1400, 0);
    check("FBK target: FBK follows the contour (a silent -127 step plays 0), INDEX stays",
          hit_fbk[0] == 0 && hit_fbk[4] > hit_fbk[2] && hit_idx[0] == 60 && hit_idx[4] == 60);
    setup();
    play(200, 0);
    base_k = (uint32_t)hit_mdec[0];
    setup();
    recipe(BE_ASCEND, 100, 5, BE_MDEC);
    play(1400, 0);
    check("MDEC target: the modulator decay follows the contour, INDEX stays",
          hit_mdec[0] != (int16_t)base_k && hit_mdec[0] != hit_mdec[4] && hit_idx[0] == 60);
}

static void ratchet_latch(void)
{
    /* ALTERNATE amount 20: even steps 35, odd steps 85. Step 9 rolls (4 hits) and plays early (micro -30): the hits
     * before the boundary and the ones after it are all step 9's. Step 8 and 10 are even (35) and would give them away */
    int16_t want[MAXHITS];
    uint32_t i, n = 0;
    setup();
    recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
    trk[TR].step[9].rat = 3;
    trk[TR].step[9].micro = -30;
    play(1500, 0);
    for (i = 0; i < 9u; i++)
        want[n++] = (i & 1u) ? 85 : 35;
    for (i = 0; i < 4u; i++)
        want[n++] = 85;
    for (i = 10; i < 16u; i++)
        want[n++] = (i & 1u) ? 85 : 35;
    check("an early ratcheted step: every hit of the roll, before and after the boundary, carries its own step's contour",
          hit_n >= n && same(hit_idx, want, n));

    setup();
    recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
    trk[TR].step[9].rat = 3;
    play(1500, 10);                                    /* a direct hit after the first hit of step 9 */
    check("a direct hit during a roll gets no contour and does not disturb the roll",
          hit_idx[9] == 85 && hit_idx[10] == 60 && hit_idx[11] == 85 && hit_idx[12] == 85 && hit_idx[13] == 85);
}

static void automation_taking_over_mid_roll(void)
{
    /* an early roll on step 9 (micro -30): its first hit plays before the boundary where a MOTION value of step 9 is not applied
     * yet; the hits after it must not add the contour on top of the lock's absolute value (80) */
    uint32_t i, n = 0, locked = 0;
    setup();
    recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
    trk[TR].step[9].rat = 3;
    trk[TR].step[9].micro = -30;
    motion_add(TR, 9, P_E2, 80);                       /* a recorded MOTION value for step 9 */
    mo.b.on |= 1u << TR;
    play(1500, 0);
    for (i = 0; i < hit_n; i++)
        locked += hit_idx[i] == 80;
    n = hit_n;
    check("a MOTION value that takes the knob at the boundary of an early roll owns the hits after it (no contour on top)",
          n >= 13u && locked >= 3u && hit_idx[9] == 85 && hit_idx[10] == 80 && hit_idx[11] == 80 && hit_idx[12] == 80);
}

static void ownership_ending_mid_roll(void)
{
    /* the inverse: a MOTION value of step 15 still owns INDEX when step 0's early roll (micro -30) starts; the boundary
     * restores the knob and the rest of the roll must play step 0's contour (ALTERNATE: 35), not the plain 60 */
    uint32_t i, first = 0, owned = 0, plain = 0;
    setup();
    recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
    trk[TR].step[0].rat = 3;
    trk[TR].step[0].micro = -30;
    motion_add(TR, 15, P_E2, 80);
    mo.b.on |= 1u << TR;
    play(3000, 0);
    for (i = 16; i < hit_n && i < 16u + 6u; i++) {         /* the second pass: step 15's value owns the knob into step 0 */
        first += hit_idx[i] == 80;
        owned += hit_idx[i] == 35;
        plain += hit_idx[i] == 60;
    }
    check("ownership that ends at an early roll's boundary: the rest of the roll plays the latched contour, not the plain knob",
          first >= 1u && owned >= 1u && plain == 0u);
}

static void model_change_mid_roll(void)
{
    /* step 9 rolls (4 hits, ALTERNATE: 85). A model change after its first hit (FM -> K808 -> FM, the panel or a committed preset
     * load) resets the recipe: the rest of the roll must play what the same change plays without a recipe, not the old 85 */
    int16_t plain[MAXHITS];
    uint32_t mode, i, same_rest;
    for (mode = 1; mode <= 2u; mode++) {
        setup();
        recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
        be_act[TR].flags = 0;                          /* the reference run: no recipe at all */
        trk[TR].step[9].rat = 3;
        swap_mode = mode;
        swap_at = 10;
        play(1500, 0);
        memcpy(plain, hit_idx, sizeof plain);
        setup();
        recipe(BE_ALTERNATE, 20, 16, BE_INDEX);
        trk[TR].step[9].rat = 3;
        swap_mode = mode;
        swap_at = 10;
        play(1500, 0);
        for (same_rest = 1, i = 10; i < 14u; i++)
            same_rest &= hit_n > i && hit_idx[i] == plain[i];
        check(mode == 1u ? "a MODEL change in the middle of a roll: the rest of the roll carries no contour of the old recipe"
                         : "a committed preset load in the middle of a roll: the rest of the roll carries no contour of the old recipe",
              hit_n >= 14u && hit_idx[9] == 85 && plain[9] != 85 && same_rest);
    }
}

static void automation_owns_the_value(void)
{
    static const int16_t want[8] = {35, 47, 60, 80, 60, 35, 47, 60};   /* steps 3 and 4 are locked: 80, and 60 = the base */
    setup();
    recipe(BE_ASCEND, 20, 5, BE_INDEX);
    lock_set(TR, 3, P_E2, 80);
    lock_set(TR, 4, P_E2, 60);                         /* a lock equal to the base still owns the value */
    play(1400, 0);
    check("a parameter lock owns its step: no contour on top, even when it equals the base", same(hit_idx, want, 8));
    check("the lock bank and the knob are not corrupted by the contour", trk[TR].p[P_E2] == 60);
}

static void lfo_lower_bound(void)
{
    /* base 10, contour -25 (clamps to 0), an LFO adding +30: 0 + 30 = 30, not 10 + 30 - 25 = 15 */
    int16_t buf[8];
    const int16_t *p;
    setup();
    trk[TR].p[P_LFO1 + LF_DEST] = 3;
    trk[TR].p[P_LFO1 + LF_DEPTH] = 64;
    trk[TR].lfo[0].out = 30 * 32767 / 127;
    trk[TR].lpid[0] = P_E2;
    trk[TR].lsave[0] = 10;
    trk[TR].lnum = 1;
    trk[TR].p[P_E2] = 40;                              /* what the LFO wrote: 10 + 30 */
    be_hit.on = 1;
    be_hit.track = TR;
    be_hit.target = BE_INDEX;
    be_hit.delta = -25;
    p = be_fm_params(&trk[TR], buf);
    be_hit.on = 0;
    check("the lower clamp too: clamp(clamp(base + dna) + lfo), the LFO kept unclamped", p == buf && p[2] >= 29 && p[2] <= 31);
    check("the stored knob and the other knobs are untouched", trk[TR].p[P_E2] == 40 && p[1] == trk[TR].p[P_E1] && p[4] == trk[TR].p[P_E4]);
}

static void lfo_is_kept_unclamped(void)
{
    /* base 120, contour +25 (clamps to 127), an LFO adding -30: 127 - 30 = 97, not 120 + (-30) = 90 and not 127 - 5 */
    int16_t buf[8];
    const int16_t *p;
    setup();
    trk[TR].p[P_LFO1 + LF_DEST] = 3;                   /* INDEX */
    trk[TR].p[P_LFO1 + LF_DEPTH] = 64;
    trk[TR].lfo[0].out = -(30 * 32767 / 127);          /* its output now: -30 on a 0..127 knob */
    trk[TR].lpid[0] = P_E2;
    trk[TR].lsave[0] = 120;
    trk[TR].lnum = 1;
    trk[TR].p[P_E2] = 90;                              /* what the LFO wrote (its set value 120 clamped nothing here) */
    be_hit.on = 1;
    be_hit.track = TR;
    be_hit.target = BE_INDEX;
    be_hit.delta = 25;
    p = be_fm_params(&trk[TR], buf);
    be_hit.on = 0;
    check("the LFO's contribution is kept unclamped: clamp(clamp(base + dna) + lfo), not the saturated difference",
          p == buf && p[2] >= 96 && p[2] <= 98);
    check("the other knobs are copied unchanged", p[1] == trk[TR].p[P_E1] && p[4] == trk[TR].p[P_E4] && p[7] == trk[TR].p[P_E7]);
}


/* ---- BE05 T12: SOUND MORPH at the actual hit. The oracle is the plain voice: a morph at POS must start exactly the voice
 * that the same eight knobs, set by hand to the values worked out in test_be_morph.c, start with morph off. */
typedef struct { int32_t x0, x1, x2, k0, k1, k2; uint32_t inc0, inc1; } vstate;
static vstate vs_of(uint32_t i) { vstate v = {hit_idx[i], hit_x1[i], 0, hit_k0[i], hit_mdec[i], hit_k2[i], hit_inc0[i], hit_inc1[i]}; v.x2 = hit_fbk[i]; return v; }
static int vs_eq(vstate a, vstate b) { return !memcmp(&a, &b, sizeof a); }

static const int16_t EP_A[8] = {-24, 50, 20, 4, 40, 0, 10, 64}, EP_B[8] = {24, 90, 100, 4, 90, 30, 70, 0};
static const int16_t STALE[8] = {3, 11, 77, 9, 12, 100, 100, 5};   /* a base that differs from both ends and the middle in every knob */
static const int16_t EP_37[8] = {-6, 65, 50, 4, 59, 11, 32, 40};   /* POS 37, worked by hand (test_be_morph.c) */

static void knobs(const int16_t *k)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        trk[TR].p[P_E0 + i] = k[i];
}

static void morph_on(uint32_t pos)                       /* A, B captured through the real path, then POS and ON */
{
    knobs(EP_A);
    check("capture A", be_morph_capture(TR, 0) == 0);
    knobs(EP_B);
    check("capture B", be_morph_capture(TR, 1) == 0);
    knobs(STALE);                                        /* the base knobs are not what a hit plays under ON: any of them leaking would show */
    be_morph_set_pos(TR, pos);
    check("ON accepted for a compatible pair", be_morph_set_on(TR, 1) == 0);
}

static vstate direct_hit(uint32_t vel)
{
    scan();                                              /* (what rings already is not this hit's) */
    hit_n = 0;
    drum_hit(&trk[TR], vel);
    scan();
    return vs_of(0);
}

static void morph_equals_plain_knobs(void)
{
    vstate plain, got;
    setup();
    knobs(EP_37);
    plain = direct_hit(127);                             /* the oracle: plain knobs, no morph */
    check("oracle: the plain knobs play INDEX 50 and VEL scales it (velocity 127 > 96)", plain.x0 == 50 + 40 * 31 / 127);
    setup();
    morph_on(37);
    got = direct_hit(127);
    check("POS 37: a direct hit starts exactly the voice the interpolated knobs start (INDEX 50, TUNE, DECAY, MDEC, SWEEP, FBK, VEL)",
          vs_eq(plain, got));
    setup();
    morph_on(37);
    play(1400, 0);
    knobs(EP_37);
    check("POS 37: every sequenced hit plays the interpolated INDEX 50 (VEL 0 here), not the stale base 77", hit_n >= 16u && hit_idx[0] == 50 && hit_idx[9] == 50);
    {
        vstate seq = vs_of(3);
        setup();
        morph_on(37);
        got = direct_hit(96);                            /* the plain step velocity: VEL changes nothing */
        check("a direct hit and a sequenced hit use the same resolver (INDEX 50 at the plain velocity)", got.x0 == 50 && seq.x0 == 50);
    }
}

static void pos_ends_and_equal_endpoints(void)
{
    vstate a, b, got;
    setup();
    knobs(EP_A);
    a = direct_hit(96);
    setup();
    knobs(EP_B);
    b = direct_hit(96);
    setup();
    morph_on(0);
    got = direct_hit(96);
    check("POS 0 starts endpoint A's voice exactly", vs_eq(a, got) && got.x0 == 20);
    setup();
    morph_on(100);
    got = direct_hit(96);
    check("POS 100 starts endpoint B's voice exactly", vs_eq(b, got) && got.x0 == 100);
    setup();
    knobs(EP_A);
    be_morph_capture(TR, 0);
    be_morph_capture(TR, 1);
    be_morph_set_pos(TR, 61);
    be_morph_set_on(TR, 1);
    got = direct_hit(96);
    check("A = B: unchanged at any POS", vs_eq(a, got));
}

static void tune_reaches_the_oscillator(void)
{
    uint32_t want;
    vstate got;
    setup();
    morph_on(37);
    seen_age = 0;
    hit_n = 0;
    drum_play(&trk[TR], 96, 5);                          /* the played note: +5 semitones */
    scan();
    got = vs_of(0);
    want = inc_tune(HZ(220), -6 + 5);                    /* resolved TUNE -6 plus the played note, by the tuner's own formula */
    check("TUNE moves the real oscillator increment: inc_tune(220 Hz, resolved TUNE + note), not the TUNE -24 / 24 of the ends",
          got.inc0 == want && want != inc_tune(HZ(220), -24 + 5) && want != inc_tune(HZ(220), 24 + 5));
    check("the modulator follows through the RATIO enum", got.inc1 == (uint32_t)(((uint64_t)want * 512u) >> 8));
}

static void legacy_bypass(void)
{
    vstate none, off;
    static int32_t pcm_a[1024], pcm_b[1024];
    uint32_t f, i;
    int32_t blk[CTL];
    setup();
    none = direct_hit(100);
    for (f = 0; f < 1024u; f += CTL) {
        drum_block_begin();
        track_render(&trk[TR], blk, CTL);
        for (i = 0; i < CTL; i++)
            pcm_a[f + i] = blk[i];
    }
    setup();
    knobs(EP_A);
    be_morph_capture(TR, 0);
    knobs(EP_B);
    be_morph_capture(TR, 1);
    be_morph_set_pos(TR, 37);                            /* captured and positioned but ON never set */
    trk[TR].p[P_E2] = 60;
    trk[TR].p[P_E4] = 40;
    trk[TR].p[P_E6] = 0;
    trk[TR].p[P_E7] = 0;
    trk[TR].p[P_E0] = 0;
    trk[TR].p[P_E1] = 50;
    trk[TR].p[P_E3] = 2;
    trk[TR].p[P_E5] = 0;
    off = direct_hit(100);
    for (f = 0; f < 1024u; f += CTL) {
        drum_block_begin();
        track_render(&trk[TR], blk, CTL);
        for (i = 0; i < CTL; i++)
            pcm_b[f + i] = blk[i];
    }
    check("morph OFF (endpoints held, POS set): the same voice as with no morph at all", vs_eq(none, off));
    check("morph OFF: the same PCM sample for sample", memcmp(pcm_a, pcm_b, sizeof pcm_a) == 0);
}

static void compatibility_and_refusals(void)
{
    be_endpoint keep;
    setup();
    check("ON refused with no endpoints", be_morph_set_on(TR, 1) != 0 && !be_mon[TR]);
    knobs(EP_A);
    be_morph_capture(TR, 0);
    check("ON refused with one endpoint", be_morph_set_on(TR, 1) != 0 && !be_mon[TR]);
    trk[TR].p[P_E3] = 9;                                 /* a different RATIO */
    be_morph_capture(TR, 1);
    check("ON refused for different RATIO (an enum is never interpolated)", be_morph_set_on(TR, 1) != 0 && !be_mon[TR]);
    knobs(EP_B);
    be_morph_capture(TR, 1);
    check("ON accepted once compatible", be_morph_set_on(TR, 1) == 0 && be_mon[TR] == 1);
    trk[TR].p[P_E3] = 9;
    be_morph_capture(TR, 1);                             /* a re-capture that stops them matching: ON goes off, noticed */
    check("a re-capture that makes the pair incompatible turns ON off", !be_mon[TR]);
    be_act[TR].mode = BE_METAL;
    knobs(EP_B);
    be_morph_capture(TR, 1);
    check("a different BRUTAL MODE is incompatible too (not enabled unnoticed)", be_morph_set_on(TR, 1) != 0);
    be_act[TR].mode = BE_OFF;
    be_morph_capture(TR, 1);
    be_morph_set_on(TR, 1);
    be_morph_set_pos(TR, 500);
    check("POS is clamped to 100", be_mpos[TR] == 100);
    drum_set_model(&trk[TR], DM_K808);
    keep = be_ep[TR][0];
    check("a failed capture (the track is not on the FM model) changes nothing", be_morph_capture(TR, 0) != 0 && !memcmp(&keep, &be_ep[TR][0], sizeof keep));
    check("leaving the FM model clears the endpoints and ON", !be_mon[TR] && !be_ep[TR][0].flags && !be_ep[TR][1].flags);
}

static void tracks_are_isolated(void)
{
    setup();
    drum_set_model(&trk[TR + 1u], DM_K808);
    knobs(EP_A);
    check("capture succeeds on the FM track", be_morph_capture(TR, 0) == 0);
    check("capture is refused on a track that is not FM", be_morph_capture(TR + 1u, 0) != 0);
    check("...and that track's state is untouched, the FM track's endpoint is its own", be_ep[TR][0].flags == BE_EP_VALID && !be_ep[TR + 1u][0].flags);
    be_morph_set_pos(TR, 10);
    be_morph_set_pos(TR + 1u, 40);
    check("POS is per track", be_mpos[TR] == 10 && be_mpos[TR + 1u] == 40);
}

static void ratchet_latches_pos(void)
{
    vstate p37, p100;
    uint32_t i, ok = 1;
    setup();
    morph_on(37);
    trk[TR].step[9].rat = 3;
    {
        uint32_t b;
        transport_req = 1;
        for (b = 0; b < 1500u && hit_n < MAXHITS; b++) {
            render_mix(0, 0, CTL);
            scan();
            if (hit_n == 10u && be_mpos[TR] == 37u)
                be_morph_set_pos(TR, 100);               /* a POS edit after the first hit of step 9's roll */
        }
        scan();
    }
    p37 = vs_of(0);
    p100 = vs_of(hit_n > 14u ? 14u : hit_n - 1u);
    for (i = 9; i < 13u; i++)
        ok &= hit_n > i && hit_idx[i] == 50;
    check("a POS change in the middle of a roll does not change the roll: every repeat keeps the first hit's morph", ok);
    check("the next step plays the new POS (INDEX 100)", hit_n > 13u && hit_idx[13] == 100 && p37.x0 == 50 && p100.x0 == 100);
}

static void ratchet_latch_ends_with_compatibility(void)
{
    uint32_t i, ok = 1, b;
    setup();
    morph_on(37);
    trk[TR].step[9].rat = 3;
    transport_req = 1;
    for (b = 0; b < 1500u && hit_n < MAXHITS; b++) {
        render_mix(0, 0, CTL);
        scan();
        if (hit_n == 10u && be_mon[TR]) {
            trk[TR].p[P_E3] = 7;                         /* RATIO: the recaptured B no longer matches A */
            check("the incompatible recapture is accepted as a capture", be_morph_capture(TR, 1) == 0);
            check("...and turns ON off", be_mon[TR] == 0 && !be_morph_ready(TR));
            trk[TR].p[P_E3] = EP_A[3];                   /* compatibility restored inside the same roll, ON still off */
            mo.base[TR][P_E3] = EP_A[3];                 /* (motion plays here: the resting base is what a capture reads) */
            check("a compatible recapture is accepted", be_morph_capture(TR, 1) == 0 && be_morph_ready(TR) && be_mon[TR] == 0);
            check("a compatible recapture is accepted", be_morph_ready(TR) && be_mon[TR] == 0);
        }
    }
    scan();
    for (i = 9; i < 10u; i++)
        ok &= hit_n > i && hit_idx[i] == 50;
    check("the hit before the recapture played the morph", ok);
    for (ok = 1, i = 10; i < 13u; i++)
        ok &= hit_n > i && hit_idx[i] == 77;
    check("a roll's remaining hits do not resolve the newly incompatible pair, nor a compatible one restored in the same roll without ON: they play the plain knob", ok);
}

static void automation_precedence(void)
{
    vstate got;
    setup();
    morph_on(37);
    lock_set(TR, 3, P_E2, 77);                           /* a lock whose value equals the stale base 77 still owns the knob */
    lock_set(TR, 4, P_E2, 50);                           /* and one equal to the morph value */
    motion_add(TR, 6, P_E2, 80);
    mo.b.on |= 1u << TR;
    play(1400, 0);
    check("a PLOCK owns INDEX at its step, even equal to the old base; unlocked steps play the morph",
          hit_n >= 8u && hit_idx[0] == 50 && hit_idx[1] == 50 && hit_idx[3] == 77 && hit_idx[4] == 50 && hit_idx[5] == 50);
    check("a MOTION value owns INDEX from its step (80), not the morph", hit_n >= 8u && hit_idx[6] == 80);
    got = vs_of(1);
    check("the stored knobs, the lock bank and the endpoints are not corrupted", trk[TR].p[P_E2] == 77 && be_ep[TR][0].p[2] == 20 && be_ep[TR][1].p[2] == 100 && got.x0 == 50);
}

static void lfo_around_the_morph_center(void)
{
    int16_t buf[8];
    const int16_t *p;
    int16_t pa[8] = {0, 50, 60, 4, 40, 0, 10, 0};
    setup();
    knobs(pa);
    be_morph_capture(TR, 0);
    be_morph_capture(TR, 1);
    be_morph_set_on(TR, 1);
    trk[TR].p[P_LFO1 + LF_DEST] = 3;                     /* INDEX */
    trk[TR].p[P_LFO1 + LF_DEPTH] = 64;
    trk[TR].lfo[0].out = 30 * 32767 / 127;
    trk[TR].lpid[0] = P_E2;
    trk[TR].lsave[0] = 120;                              /* the set value the LFO moves around */
    trk[TR].lnum = 1;
    trk[TR].p[P_E2] = 127;                               /* what it wrote: 120 + 30 saturated */
    p = be_fm_params(&trk[TR], buf);
    check("an LFO adds around the morph's centre unclamped: INDEX 60 + 30 = 90, not the saturated 127 - 30", p[2] >= 89 && p[2] <= 91);
}

static void capture_takes_resting_values(void)
{
    setup();
    trk[TR].p[P_LFO1 + LF_DEST] = 3;
    trk[TR].lpid[0] = P_E2;
    trk[TR].lsave[0] = 33;                               /* the set value */
    trk[TR].lnum = 1;
    trk[TR].p[P_E2] = 51;                                /* the LFO's transient value */
    be_morph_capture(TR, 0);
    check("a capture while an LFO runs stores the resting INDEX (33), not the transient 51", be_ep[TR][0].p[2] == 33);
}

static void ringing_voice_is_latched(void)
{
    vstate before, after;
    setup();
    morph_on(37);
    seen_age = 0;
    hit_n = 0;
    drum_hit(&trk[TR], 96);
    scan();
    before = vs_of(0);
    be_morph_set_pos(TR, 100);
    {
        dvoice_t *v = 0;
        uint32_t i;
        for (i = 0; i < NDV; i++)
            if (trk[TR].v[i].active)
                v = &trk[TR].v[i];
        after = v ? (vstate){(int16_t)v->x[0], v->x[1], (int16_t)v->x[2], (int32_t)v->k[0], (int16_t)v->k[1], (int32_t)v->k[2], v->inc[0], v->inc[1]} : before;
    }
    check("a POS change after a hit does not touch the ringing voice (state is latched at the trigger)", vs_eq(before, after));
    check("the next hit plays the new POS", direct_hit(96).x0 == 100);
}

static void brutal_follows_the_endpoint(void)
{
    vstate got;
    setup();
    be_act[TR].mode = BE_GROWL;
    be_act[TR].brutal = 20;
    knobs(EP_A);
    be_morph_capture(TR, 0);
    be_act[TR].brutal = 100;
    knobs(EP_B);
    be_morph_capture(TR, 1);
    be_act[TR].brutal = 0;                               /* the base BRUT is not what a hit plays under ON */
    be_morph_set_pos(TR, 37);
    check("ON with the same MODE and different BRUT intensities", be_morph_set_on(TR, 1) == 0);
    got = direct_hit(96);
    check("the BRUT the hit latches is the interpolated 20 -> 100 at POS 37 (= 50) in the endpoint's MODE",
          got.k2 == (int32_t)(0x10000u | (uint32_t)BE_GROWL << 8 | 50u));
}

static void manual_base_edit_turns_on_off(void)
{
    setup();
    morph_on(37);
    be_morph_base_edited(TR, P_E2);
    check("a manual edit of a morphed knob turns ON off and keeps the endpoints", !be_mon[TR] && be_ep[TR][0].flags && be_ep[TR][1].flags);
    be_morph_set_on(TR, 1);
    be_morph_base_edited(TR, P_SLEN);
    check("an edit of an unrelated parameter does not", be_mon[TR] == 1);
}

static void real_edit_paths_end_on(void)
{
    setup();                                             /* (the editor's SET path is in tests/editor_test.c: t_morph_edit) */
    morph_on(37);
    ml_set(&trk[TR], P_LEVEL, 90);
    check("a learned CC on an unrelated parameter keeps ON", be_mon[TR] == 1);
    ml_set(&trk[TR], P_E1, 70);
    check("a learned CC on a morphed knob (DECAY) ends ON", be_mon[TR] == 0);
    be_morph_set_on(TR, 1);
    mo.base_ok |= 1u << TR;                              /* MOTION holds INDEX at 80 over a resting base of 20: a CC of 80 changes the base only */
    mo.base[TR][P_E2] = 20;
    trk[TR].p[P_E2] = 80;
    ml_set(&trk[TR], P_E2, 80);
    check("a learned CC that changes only MOTION's resting base ends ON (the knob already shows that value)", be_mon[TR] == 0 && mo.base[TR][P_E2] == 80);
    mo.base_ok &= ~(1u << TR);
    be_morph_set_on(TR, 1);
    motion_capture(&trk[TR], P_LEVEL);
    check("a panel knob turn of an unrelated parameter keeps ON", be_mon[TR] == 1);
    be_morph_set_on(TR, 1);
    ml_set(&trk[TR], P_E1, 70);
    be_morph_set_on(TR, 1);
    ml_set(&trk[TR], P_E1, 70);
    check("a learned CC equal to the resting value (a no-op) keeps ON", be_mon[TR] == 1);
    preset_load(&trk[TR], preset_first_of(DM_FM));
    check("a committed preset load (also FM to FM) ends ON", be_mon[TR] == 0 && be_ep[TR][0].flags);
    be_morph_set_on(TR, 1);
    check("a MODE edit to the same value keeps ON", be_recipe_set(TR, BE_SET_MODE, be_act[TR].mode) == GM_OK && be_mon[TR] == 1);
    check("a BRUT edit to the same value keeps ON", be_recipe_set(TR, BE_SET_BRUTAL, be_act[TR].brutal) == GM_OK && be_mon[TR] == 1);
    check("a BRUT edit to another value ends ON", be_recipe_set(TR, BE_SET_BRUTAL, be_act[TR].brutal ^ 5u) == GM_OK && be_mon[TR] == 0);
    be_morph_set_on(TR, 1);
    check("a BRUTAL page MODE edit ends ON", be_recipe_set(TR, BE_SET_MODE, BE_GROWL) == GM_OK && be_mon[TR] == 0);
}

int main(void)
{
    neutral();
    contour_per_step();
    other_targets();
    ratchet_latch();
    automation_taking_over_mid_roll();
    ownership_ending_mid_roll();
    model_change_mid_roll();
    automation_owns_the_value();
    lfo_is_kept_unclamped();
    lfo_lower_bound();
    morph_equals_plain_knobs();
    pos_ends_and_equal_endpoints();
    tune_reaches_the_oscillator();
    legacy_bypass();
    compatibility_and_refusals();
    tracks_are_isolated();
    ratchet_latches_pos();
    ratchet_latch_ends_with_compatibility();
    automation_precedence();
    lfo_around_the_morph_center();
    capture_takes_resting_values();
    ringing_voice_is_latched();
    brutal_follows_the_endpoint();
    manual_base_edit_turns_on_off();
    real_edit_paths_end_on();
    printf(fails ? "test_be_sound: %d FAILED\n" : "test_be_sound: all passed\n", fails);
    return fails != 0;
}
