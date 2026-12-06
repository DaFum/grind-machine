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
    printf(fails ? "test_be_sound: %d FAILED\n" : "test_be_sound: all passed\n", fails);
    return fails != 0;
}
