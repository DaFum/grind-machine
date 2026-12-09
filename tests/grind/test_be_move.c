/* SPDX-License-Identifier: GPL-3.0-only */
/* BE06 T15: MOVE scales the approved modulation contributions. Every expected value is worked out by hand from the LFO
 * slot arithmetic (m = out * DEPTH / 64, a knob's share m * (max - min) / 32767, truncated toward zero; R.TUN m * 6144 /
 * 32767) and MOVE's rule (sum * MOVE / 100, halves away from zero); none is computed by the code under test. */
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

/* LFO outputs that give exact shares on a 0..127 knob at DEPTH 64: 7741 -> +30, -2581 -> -10, 1807 -> +7 */
#define O_P30 7741
#define O_M10 (-2581)
#define O_P7 1807

static void setup(void)
{
    host_init();
    gm_runtime_reset();
    memset(ins, 0, sizeof ins);
    be_move = 100;
}

/* slot 1 = LFO 1, slot 2 = LFO 2, both on dest; S&H at MORPH 0 and no new cycle: each LFO's output is its held point */
static void route(track_t *t, uint32_t dest, int32_t out1, int32_t depth1, int32_t out2, int32_t depth2)
{
    uint32_t l;
    t->p[P_LSRC1] = 0;
    t->p[P_LSRC2] = 1;
    t->p[P_LFO1 + LF_DEST] = (int16_t)(depth1 ? dest : 0u);
    t->p[P_LFO1 + LF_DEPTH] = (int16_t)depth1;
    t->p[P_LFO2 + LF_DEST] = (int16_t)(depth2 ? dest : 0u);
    t->p[P_LFO2 + LF_DEPTH] = (int16_t)depth2;
    t->p[P_LS3DEST] = t->p[P_LS4DEST] = 0;
    for (l = 0; l < 2u; l++) {
        t->p[(l ? P_LFO2 : P_LFO1) + LF_WAVE] = LW_SH;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_MORPH] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_PHASE] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_TRIG] = LT_FREE;
        memset(&t->lfo[l], 0, sizeof t->lfo[l]);
        t->lfo[l].to = (int16_t)(l ? out2 : out1);
        t->lfo[l].out = (int16_t)(l ? out2 : out1);
    }
    t->lon = 3;
}

/* one block (no time passes) at MOVE mv: the knob as the DSP reads it, then the set value back */
static int32_t block(uint32_t pid, uint32_t mv, int32_t *live)
{
    track_t *t = &trk[TR];
    int32_t v;
    be_move = (uint8_t)mv;
    t->lnum = 0;
    lfo_track(t, 0);
    v = t->p[pid];
    lfo_restore_track(t);
    if (live && !lfo_live(t, pid, live))
        *live = -999;
    return v;
}

static void knob(uint32_t dest, uint32_t pid, int16_t base, int32_t o1, int32_t o2, int32_t e0, int32_t e100, int32_t e200,
                 const char *what)
{
    char s[160];
    int32_t v0, v100, v200, l200;
    trk[TR].p[pid] = base;
    route(&trk[TR], dest, o1, 64, o2, 64);
    v0 = block(pid, 0, 0);
    v100 = block(pid, 100, 0);
    v200 = block(pid, 200, &l200);
    snprintf(s, sizeof s, "%s: MOVE 0/100/200 -> %ld/%ld/%ld (want %ld/%ld/%ld)", what, (long)v0, (long)v100, (long)v200,
             (long)e0, (long)e100, (long)e200);
    check(s, v0 == e0 && v100 == e100 && v200 == e200);
    snprintf(s, sizeof s, "%s: the display (lfo_live) is what the audio got at 200", what);
    check(s, l200 == v200);
    check("the set value is untouched", trk[TR].p[pid] == base);
}

static void sums(void)
{
    setup();
    knob(20, P_DIST, 60, O_P30, O_M10, 60, 80, 100, "DST, +30 and -10 around 60");
    knob(20, P_DIST, 60, -O_P30, -O_M10, 60, 40, 20, "DST, -30 and +10 around 60");
    knob(20, P_DIST, 120, O_P30, O_M10, 120, 127, 127, "DST saturating at the top");
    knob(20, P_DIST, 10, -O_P30, -O_M10, 10, 0, 0, "DST saturating at the bottom");
    knob(24, P_IMIX, 60, O_P30, O_M10, 60, 80, 100, "INSERT MIX");
    knob(9, P_LEVEL, 60, O_P30, O_M10, 60, 80, 100, "LEVEL");
    knob(17, P_FCUT, 60, O_P30, O_M10, 60, 80, 100, "FILTER CUT");
    knob(13, P_RMIX, 60, O_P30, O_M10, 60, 80, 100, "RESON MIX");
    /* halves away from zero: +7 at 50 % is 3.5 -> 4, -7 -> -4, at 150 % 10.5 -> 11 */
    trk[TR].p[P_DIST] = 60;
    route(&trk[TR], 20, O_P7, 64, 0, 0);
    check("+7 at MOVE 50: 64", block(P_DIST, 50, 0) == 64);
    check("+7 at MOVE 150: 71", block(P_DIST, 150, 0) == 71);
    route(&trk[TR], 20, -O_P7, 64, 0, 0);
    check("-7 at MOVE 50: 56", block(P_DIST, 50, 0) == 56);
}

static void excluded(void)
{
    char s[120];
    static const struct { uint32_t model, dest, pid; int16_t base; const char *what; } X[] = {
        {DM_FM, 4, P_E3, 5, "FM RATIO"},
        {DM_FM, 8, P_E7, 40, "FM VEL"},
    };
    uint32_t i;
    for (i = 0; i < sizeof X / sizeof X[0]; i++) {
        int32_t v0, v100, v200;
        setup();
        drum_set_model(&trk[TR], X[i].model);
        trk[TR].p[X[i].pid] = X[i].base;
        route(&trk[TR], X[i].dest, 32767, 64, 0, 0);
        v100 = block(X[i].pid, 100, 0);
        v0 = block(X[i].pid, 0, 0);
        v200 = block(X[i].pid, 200, 0);
        snprintf(s, sizeof s, "%s keeps the legacy route at MOVE 0 and 200 (%ld %ld %ld, base %d)", X[i].what, (long)v0,
                 (long)v100, (long)v200, X[i].base);
        check(s, v100 != X[i].base && v0 == v100 && v200 == v100);
    }
    /* the FM voice's INDEX scales; the same knob position on another model does not */
    setup();
    drum_set_model(&trk[TR], DM_FM);
    trk[TR].p[P_E2] = 60;
    route(&trk[TR], 3, O_P30, 64, O_M10, 64);
    check("FM INDEX scales (60/80/100)", block(P_E2, 0, 0) == 60 && block(P_E2, 100, 0) == 80 && block(P_E2, 200, 0) == 100);
    drum_set_model(&trk[TR], DM_FM == 0 ? 1u : 0u);
    {
        const param_desc_t *d = track_desc(&trk[TR], P_E2);
        int32_t v100;
        trk[TR].p[P_E2] = (int16_t)((d->min + d->max) / 2);
        route(&trk[TR], 3, 32767, 64, 0, 0);
        v100 = block(P_E2, 100, 0);
        check("another model's E2 keeps the legacy route", block(P_E2, 0, 0) == v100 && block(P_E2, 200, 0) == v100);
    }
    /* RESON STRCT: CHORD's chord type is a choice, STRNG's structure is continuous */
    setup();
    trk[TR].p[P_RMODEL] = RS_CHORD;
    trk[TR].p[P_RSTRCT] = 60;
    route(&trk[TR], 15, O_P30, 64, O_M10, 64);
    check("CHORD STRCT unaffected (80 at 0/100/200)", block(P_RSTRCT, 0, 0) == 80 && block(P_RSTRCT, 100, 0) == 80 &&
                                                         block(P_RSTRCT, 200, 0) == 80);
    trk[TR].p[P_RMODEL] = RS_STRNG;
    check("STRNG STRCT scales (60/80/100)", block(P_RSTRCT, 0, 0) == 60 && block(P_RSTRCT, 100, 0) == 80 &&
                                               block(P_RSTRCT, 200, 0) == 100);
}

static int32_t ins_at(uint32_t sel, int32_t run, int32_t w, uint32_t dest, uint32_t pid, uint32_t mv)
{
    trk[TR].p[P_ITYPE] = (int16_t)sel;
    ins[TR].type = (uint8_t)run;
    ins[TR].w = w;
    trk[TR].p[pid] = 60;
    route(&trk[TR], dest, O_P30, 64, O_M10, 64);
    return block(pid, mv, 0);
}

static void inserts(void)
{
    setup();
    check("CRUSH A (BITS) unaffected", ins_at(IT_CRUSH, IT_CRUSH, 1000, 25, P_IA, 0) == 80 &&
                                           ins_at(IT_CRUSH, IT_CRUSH, 1000, 25, P_IA, 200) == 80);
    check("CRUSH B (RATE) unaffected", ins_at(IT_CRUSH, IT_CRUSH, 1000, 26, P_IB, 0) == 80 &&
                                           ins_at(IT_CRUSH, IT_CRUSH, 1000, 26, P_IB, 200) == 80);
    check("CRUSH C (LPF) scales", ins_at(IT_CRUSH, IT_CRUSH, 1000, 27, P_IC, 0) == 60 &&
                                      ins_at(IT_CRUSH, IT_CRUSH, 1000, 27, P_IC, 200) == 100);
    check("CRUSH selected after a faded-out SOFT: C scales", ins_at(IT_CRUSH, IT_SOFT, 0, 27, P_IC, 0) == 60);
    check("a drive's A scales", ins_at(IT_SOFT, IT_SOFT, 1000, 25, P_IA, 200) == 100);
    check("SOFT selected while CRUSH still fades out: A legacy", ins_at(IT_SOFT, IT_CRUSH, 1000, 25, P_IA, 0) == 80 &&
                                                                   ins_at(IT_SOFT, IT_CRUSH, 1000, 25, P_IA, 200) == 80);
    check("CRUSH selected while SOFT still fades out: C legacy", ins_at(IT_CRUSH, IT_SOFT, 1000, 27, P_IC, 0) == 80);
    check("OFF: A legacy", ins_at(IT_OFF, IT_OFF, 0, 25, P_IA, 0) == 80);
    check("a swept type's B scales", ins_at(IT_PHASER, IT_PHASER, 1000, 26, P_IB, 0) == 60);
    check("SINE's C scales", ins_at(IT_SINE, IT_SINE, 1000, 27, P_IC, 200) == 100);
}

/* A BRUT voice already ringing: MOVE turned 100 -> 0 -> 200 -> 100 (be_move_set) between its blocks leaves every state word
 * the trigger latched and the render advances (x k inc ph env f rng last t) and the PCM exactly as in a control run that never
 * touched MOVE: no route, and an LFO on an excluded knob (RATIO, VEL) running through the blocks. */
typedef struct { dvoice_t v[NDV]; int32_t pcm[16 * CTL]; } brut_run_t;

static int dv_eq(const dvoice_t *a, const dvoice_t *b)
{
    return a->active == b->active && a->vel == b->vel && a->age == b->age && a->t == b->t &&
           !memcmp(a->ph, b->ph, sizeof a->ph) && !memcmp(a->inc, b->inc, sizeof a->inc) && !memcmp(a->env, b->env, sizeof a->env) &&
           !memcmp(a->k, b->k, sizeof a->k) && !memcmp(a->f, b->f, sizeof a->f) && !memcmp(a->x, b->x, sizeof a->x) &&
           a->rng == b->rng && a->last == b->last;
}

static int brut_eq(const brut_run_t *a, const brut_run_t *b)
{
    uint32_t i;
    for (i = 0; i < NDV; i++)
        if (!dv_eq(&a->v[i], &b->v[i]))
            return 0;
    return !memcmp(a->pcm, b->pcm, sizeof a->pcm);
}

/* touch: turn MOVE at blocks 4, 7, 10 (0, 200, 100); before: the voices after block 3, before the first turn. Returns how many
 * turns really changed MOVE, and whether the LFO wrote its knob in a block (lfo_hit) */
static uint32_t brut_run(uint32_t mode, uint32_t dest, uint32_t pid, int touch, brut_run_t *r, brut_run_t *before, int *lfo_hit)
{
    static const uint32_t TURN[3] = {0, 200, 100};
    track_t *t = &trk[TR];
    uint32_t b, i, turned = 0;
    int32_t blk[CTL];
    setup();
    drum_set_model(t, DM_FM);
    t->p[P_E2] = 70;                                   /* INDEX */
    t->p[P_E6] = 40;                                   /* FBK */
    t->p[P_E3] = 5;                                    /* RATIO */
    t->p[P_E7] = 40;                                   /* VEL */
    assert(be_recipe_set(TR, BE_SET_MODE, (uint8_t)mode) == GM_OK && be_recipe_set(TR, BE_SET_BRUTAL, 90) == GM_OK);
    if (dest) {
        route(t, dest, 32767, 64, 0, 0);
        t->p[P_LFO1 + LF_WAVE] = LW_SINE;              /* a free-running sine: the knob moves from block to block */
        t->p[P_LFO1 + LF_RATE] = 100;
    }
    *lfo_hit = 0;
    for (b = 0; b < 16u; b++) {
        if (touch && (b == 4u || b == 7u || b == 10u)) {
            uint32_t was = be_move;
            be_move_set(TURN[(b - 4u) / 3u]);
            turned += be_move != was;
        }
        t->lnum = 0;
        lfo_track(t, CTL);
        if (dest && t->p[pid] != (pid == P_E3 ? 5 : 40))
            *lfo_hit = 1;
        if (b == 0u)
            drum_hit(t, 100);
        drum_block_begin();
        track_render(t, blk, CTL);
        lfo_restore_track(t);
        for (i = 0; i < CTL; i++)
            r->pcm[b * CTL + i] = blk[i];
        if (b == 3u)
            memcpy(before->v, t->v, sizeof t->v);
    }
    memcpy(r->v, t->v, sizeof t->v);
    return turned;
}

static void brut_voice(void)
{
    static const struct { uint32_t dest, pid; const char *what; } R[] = {{0, 0, "no route"}, {4, P_E3, "LFO on RATIO"}, {8, P_E7, "LFO on VEL"}};
    static const uint32_t MODES[2] = {BE_GROWL, BE_NOISE};
    static brut_run_t ctl, mv, pre_c, pre_m;
    char s[160];
    uint32_t m, i;
    for (m = 0; m < 2u; m++)
        for (i = 0; i < sizeof R / sizeof R[0]; i++) {
            int hc, hm, active = 0;
            uint32_t turned, v;
            brut_run(MODES[m], R[i].dest, R[i].pid, 0, &ctl, &pre_c, &hc);
            turned = brut_run(MODES[m], R[i].dest, R[i].pid, 1, &mv, &pre_m, &hm);
            for (v = 0; v < NDV; v++)
                active |= pre_m.v[v].active && pre_m.v[v].k[2] == (0x10000u | MODES[m] << 8 | 90u);
            snprintf(s, sizeof s, "BRUT mode %lu, %s: a BRUT voice rings before MOVE turns, MOVE really turned 3 times%s",
                     (unsigned long)MODES[m], R[i].what, R[i].dest ? ", the LFO moves its knob" : "");
            check(s, active && brut_eq(&pre_c, &pre_m) && turned == 3u && be_move == 100 && (!R[i].dest || (hc && hm)));
            snprintf(s, sizeof s, "BRUT mode %lu, %s: voice state and PCM after the MOVE turns equal the control run",
                     (unsigned long)MODES[m], R[i].what);
            check(s, brut_eq(&ctl, &mv) && memcmp(&ctl.v, &pre_c.v, sizeof ctl.v) != 0);
        }
}

/* INSERT type transitions with an LFO on A, B or C (+30 and -10 on 0..127 around 60: legacy +20, MOVE 0 -> 0, 200 -> +40),
 * the fade running in track_insert, MOVE turned 0 / 100 / 200 from block to block. Each block: the contribution at all three
 * MOVE values. While the old type still fades out (ins[].w > 0, another type running) it is +20 at every MOVE; once faded,
 * the drives' and SINE's A B C and CRUSH's C give 0 / 20 / 40, CRUSH A B and OFF +20. */
static int32_t ins_contrib(uint32_t pid, uint32_t mv)
{
    track_t *t = &trk[TR];
    int32_t v;
    be_move_set(mv);
    t->lnum = 0;
    lfo_track(t, 0);
    v = t->p[pid] - 60;
    lfo_restore_track(t);
    return v;
}

static void ins_block(uint32_t f)
{
    static const uint32_t ROT[3] = {0, 100, 200};
    track_t *t = &trk[TR];
    int32_t blk[CTL];
    uint32_t i;
    be_move_set(ROT[f % 3u]);
    t->lnum = 0;
    lfo_track(t, 0);
    for (i = 0; i < CTL; i++)
        blk[i] = (int32_t)((f * CTL + i) * 997u % 40000u) - 20000;
    track_insert(t, blk, CTL);
    lfo_restore_track(t);
}

static void ins_transitions(void)
{
    static const struct { uint32_t dest, pid; const char *what; } K[] = {{25, P_IA, "A"}, {26, P_IB, "B"}, {27, P_IC, "C"}};
    static const int32_t NEXT[3] = {IT_CRUSH, IT_SINE, IT_OFF};
    static const char *const NAME[3] = {"SOFT -> CRUSH", "CRUSH -> SINE", "SINE -> OFF"};
    char s[160];
    uint32_t k, n, f, fc = 0;
    for (k = 0; k < 3u; k++) {
        track_t *t = &trk[TR];
        setup();
        t->p[P_ITYPE] = IT_SOFT;
        t->p[P_IMIX] = 127;
        t->p[K[k].pid] = 60;
        route(t, K[k].dest, O_P30, 64, O_M10, 64);
        for (f = 0; f < 8u; f++)
            ins_block(fc++);
        check("SOFT runs fully in before the first switch, its knob scales (0/20/40)",
              ins[TR].type == IT_SOFT && ins[TR].w == 32768 && ins_contrib(K[k].pid, 0) == 0 && ins_contrib(K[k].pid, 100) == 20 &&
                  ins_contrib(K[k].pid, 200) == 40);
        for (n = 0; n < 3u; n++) {
            uint32_t amb = 0, done = 0, bad = 0;
            int scales = NEXT[n] != IT_OFF && (NEXT[n] != IT_CRUSH || K[k].pid == P_IC);
            t->p[P_ITYPE] = (int16_t)NEXT[n];
            for (f = 0; f < 24u; f++) {
                int fading = ins[TR].type != (uint8_t)NEXT[n] && ins[TR].w != 0;
                int32_t c0 = ins_contrib(K[k].pid, 0), c100 = ins_contrib(K[k].pid, 100), c200 = ins_contrib(K[k].pid, 200);
                if (fading) {
                    amb++;
                    bad += !(c0 == 20 && c100 == 20 && c200 == 20);
                } else {
                    done++;
                    bad += scales ? !(c0 == 0 && c100 == 20 && c200 == 40) : !(c0 == 20 && c100 == 20 && c200 == 20);
                }
                ins_block(fc++);
            }
            snprintf(s, sizeof s, "INSERT %s, LFO on %s: %lu fading blocks legacy +20 at MOVE 0/100/200, %lu after it %s", NAME[n],
                     K[k].what, (unsigned long)amb, (unsigned long)done, scales ? "0/20/40" : "+20");
            check(s, amb >= 1u && done >= 1u && bad == 0 && (NEXT[n] == IT_OFF ? ins[TR].w == 0 : ins[TR].type == (uint8_t)NEXT[n]));
        }
    }
}

/* R.TUN: +6144 (DEPTH 64, out 32767) and -3071 (DEPTH -32: m -16383); sum 3073, scaled once: 50 % 1536.5 -> 1537 (per
 * slot it would be 3072 - 1536 = 1536), 200 % 6146 */
static void rtune(void)
{
    track_t *t = &trk[TR];
    int32_t live;
    setup();
    route(t, 11, 32767, 64, 32767, -32);
    be_move = 100;
    t->lnum = 0;
    lfo_track(t, 0);
    check("R.TUN at 100: 3073 (the old sum)", t->rfine == 3073);
    be_move = 50;
    lfo_track(t, 0);
    check("R.TUN at 50: 1537, the sum scaled once", t->rfine == 1537);
    t->p[P_RTUNE] = 48;
    check("R.TUN display follows it", lfo_live(t, P_RTUNE, &live) && live == 48 + 1537 / 256);
    be_move = 200;
    lfo_track(t, 0);
    check("R.TUN at 200: 6146", t->rfine == 6146);
    be_move = 0;
    lfo_track(t, 0);
    check("R.TUN at 0: 0", t->rfine == 0);
    lfo_restore_track(t);
}

/* the hit resolver: INDEX set 60, contour +10, the LFO's raw sum +20, each scaled exactly once.
 * MOVE 100: 60 + 10 + 20 = 90; 0: 60; 200: 60 + 20 + 40 = 120; 50: 60 + 5 + 10 = 75. Base 120 with the LFO +20 and
 * contour 0: the old knob saturates at 127, the resolver keeps the raw sum (MOVE 50: 130 -> 127, MOVE 0: 120). */
static int32_t hit(uint32_t mv, int16_t set, int8_t delta)
{
    int16_t buf[8];
    const int16_t *p;
    track_t *t = &trk[TR];
    t->lpid[0] = P_E2;
    t->lsave[0] = set;
    t->lnum = 1;
    t->p[P_E2] = 127;                                    /* (whatever the LFO wrote: the resolver reads the set value) */
    be_move = (uint8_t)mv;
    be_hit.on = 1;
    be_hit.track = TR;
    be_hit.target = BE_INDEX;
    be_hit.delta = delta;
    p = be_fm_params(t, buf);
    be_hit.on = 0;
    t->lnum = 0;
    return p[2];
}

static void resolver(void)
{
    char s[120];
    int32_t a = 0, b = 0, c = 0, d = 0;
    setup();
    drum_set_model(&trk[TR], DM_FM);
    route(&trk[TR], 3, O_P30, 64, O_M10, 64);
    a = hit(100, 60, 10);
    b = hit(0, 60, 10);
    c = hit(200, 60, 10);
    d = hit(50, 60, 10);
    snprintf(s, sizeof s, "FM hit: contour and LFO scaled once (%ld %ld %ld %ld, want 90 60 120 75)", (long)a, (long)b,
             (long)c, (long)d);
    check(s, a == 90 && b == 60 && c == 120 && d == 75);
    check("FM hit around a saturated set value: the raw sum (127 at 50, 120 at 0)", hit(50, 120, 0) == 127 && hit(0, 120, 0) == 120);
    check("FM hit, negative contour at 200: 60 - 20 + 40 = 80", hit(200, 60, -10) == 80);
}

/* MOVE never touches LFO state: phase, random draws, outputs over the same blocks are identical at 0 and 100, and a
 * return to 100 continues exactly as a run that stayed at 100 */
static void state(void)
{
    track_t *t = &trk[TR];
    lfo_state_t s0[2], s100[2];
    uint32_t rng0, rng100, i;
    int32_t v100 = 0, vmix = 0;
    setup();
    t->p[P_DIST] = 60;
    route(t, 20, 0, 64, 0, 40);
    t->p[P_LFO1 + LF_WAVE] = LW_SH;
    t->p[P_LFO1 + LF_RATE] = 100;
    t->p[P_LFO2 + LF_WAVE] = LW_TRI;
    t->p[P_LFO2 + LF_RATE] = 90;
    t->p[P_LFO1 + LF_MODE] = t->p[P_LFO2 + LF_MODE] = LM_HZ;
    t->lrng = 12345u;
    for (i = 0; i < 300u; i++) {
        be_move = 0;
        t->lnum = 0;
        lfo_track(t, 64);
        lfo_restore_track(t);
    }
    memcpy(s0, t->lfo, sizeof s0);
    rng0 = t->lrng;
    for (i = 0; i < 100u; i++) {
        be_move = 100;
        t->lnum = 0;
        lfo_track(t, 64);
        vmix += t->p[P_DIST] * (int32_t)(i + 1u);
        lfo_restore_track(t);
    }
    route(t, 20, 0, 64, 0, 40);
    t->p[P_LFO1 + LF_WAVE] = LW_SH;
    t->p[P_LFO2 + LF_WAVE] = LW_TRI;
    t->lrng = 12345u;
    for (i = 0; i < 300u; i++) {
        be_move = 100;
        t->lnum = 0;
        lfo_track(t, 64);
        lfo_restore_track(t);
    }
    memcpy(s100, t->lfo, sizeof s100);
    rng100 = t->lrng;
    check("300 blocks at MOVE 0 and 100: the same LFO phases, points, outputs and random state",
          !memcmp(s0, s100, sizeof s0) && rng0 == rng100 && s0[0].ph != 0);
    for (i = 0; i < 100u; i++) {
        be_move = 100;
        t->lnum = 0;
        lfo_track(t, 64);
        v100 += t->p[P_DIST] * (int32_t)(i + 1u);
        lfo_restore_track(t);
    }
    check("back at 100 the knob follows the run that stayed at 100", v100 == vmix && t->lon == 3);
}

static void session(void)
{
    uint32_t e0, r0, e1, r1, nr;
    uint8_t vary, sink, swell;
    setup();
    vary = gm_vary;
    sink = gm_sink;
    swell = gm_swell;
    check("boot / reset: MOVE 100", be_move == 100);
    nr = gmrt.ctl.native_revision;
    be_sx_token(&e0, &r0);
    be_move_set(40);
    be_sx_token(&e1, &r1);
    check("a real MOVE change moves the session token", be_move == 40 && e1 == e0 && r1 != r0);
    be_move_set(40);
    be_sx_token(&e0, &r0);
    check("the same MOVE again does not", e0 == e1 && r0 == r1);
    be_move_set(250);
    check("above 200 is 200", be_move == 200);
    check("nor the native revision (a queued mutation stays)", gmrt.ctl.native_revision == nr);
    check("VARY, SINK and SWELL unchanged", gm_vary == vary && gm_sink == sink && gm_swell == swell);
    be_context_reset();
    check("a context reset (a load, a cue's switch) brings MOVE 100", be_move == 100);
    be_move_set(0);
    gm_runtime_reset();
    check("INIT / runtime reset brings MOVE 100", be_move == 100);
    check("be_scale_delta wide: no wrap", be_scale_delta(INT32_MAX, 200) == INT32_MAX && be_scale_delta(INT32_MIN, 200) == INT32_MIN &&
                                               be_scale_delta(-3, 50) == -2 && be_scale_delta(3, 50) == 2);
}

/* BE06 T17: MOVE is live session state, not a pattern edit. A mutation queued for the END (another layer, another request)
 * stays READY through a MOVE turn and publishes; its commit, UNDO and REDO leave the newer MOVE (150) as the player set it. */
static void pending_mutation_keeps_move(void)
{
    gm_pattern p;
    uint32_t k, len = 0, longest = 0, commits, ok = 1;
    setup();
    song.g[G_BPM] = 120;
    assert(gm_factory_pattern(1, &p) == GM_OK);
    assert(gm_native_publish(&p) == GM_OK);
    gm_runtime_reset();
    be_move_set(60);
    ok &= be_move == 60;
    ok &= be_submit_cfg(2, BE_RHY | BE_TIME, &gmrt.ctl.active_config) == GM_OK;
    song.playing = 1;
    gm_runtime_poll();
    ok &= gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    be_move_set(150);                                             /* the live turn while the candidate waits */
    ok &= be_move == 150 && gmrt.ctl.stage_state == GM_STAGE_READY && cue.q_gm == 1;
    check("a MOVE turn leaves a queued mutation READY", ok);
    for (k = 0; k < NTRK; k++) {
        trk[k].seq_pos = trk[k].seq_idx = trk[k].seq_rem = trk[k].seq_cnt = 0;
        if ((uint32_t)trk[k].p[P_SLEN] > len) {
            len = (uint32_t)trk[k].p[P_SLEN];
            longest = k;
        }
    }
    trk[longest].seq_idx = len - 1u;                              /* the END of the longest pattern */
    commits = gm_runtime_commits();
    cue_tick(64, 1u << 20, 0);
    song.playing = 0;
    ok = gm_runtime_commits() == commits + 1u && cue.q_gm == 0;
    check("... it publishes at the END", ok);
    check("... and MOVE is still the newer 150 after the commit", be_move == 150);
    ok = gm_runtime_undo() == 1 && be_move == 150;
    ok &= gm_runtime_undo() == 1 && be_move == 150;
    check("UNDO and REDO of that commit leave MOVE 150", ok);
}

int main(void)
{
    sums();
    excluded();
    inserts();
    brut_voice();
    ins_transitions();
    rtune();
    resolver();
    state();
    session();
    pending_mutation_keeps_move();
    if (fails) {
        printf("test_be_move: %d FAILED\n", fails);
        return 1;
    }
    printf("test_be_move: all passed\n");
    return 0;
}
