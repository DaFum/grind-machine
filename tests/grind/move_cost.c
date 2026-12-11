/* SPDX-License-Identifier: GPL-3.0-only */
/* EH01.3: how often the BE06 MOVE arithmetic runs per control block, per MOVE value and modulation workload. A host
 * DIAGNOSTIC, not a registered suite and not a release gate: it counts executions (deterministic), it does not time anything.
 *
 *   sh tests/grind/move_cost.sh        (build with --coverage, run each case, read gcov's execution counts)
 *   move_cost                     (no arguments: the oracle checks only)
 *   move_cost <case> <move> <blocks>
 *
 * The oracle checks come first and are independent of the counting: they prove the selected paths are active (MOVE 0, 100 and 200
 * give three different knob values), that each MOVE value is applied (hand-derived deltas: +30 -> 0/15/30/45/60 and -10 ->
 * 0/-5/-10/-15/-20 at 0/50/100/150/200), that 100 is the old arithmetic and that an excluded destination does not move. */
#define GRIND_NATIVE 1
#undef NDEBUG
#include <assert.h>
#include "../drum_host.h"

static int fails;
static int check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL  %s\n", what);
        fails++;
    }
    return ok;
}

#define TR 0u
#define O_P30 7741          /* out * 64 / 64 * 127 / 32767 = +30 on a 0..127 knob (as test_be_move.c) */
#define O_M10 (-2581)       /* -10 */

static void setup(void)
{
    host_init();
    gm_runtime_reset();
    memset(ins, 0, sizeof ins);
    be_move = 100;
}
static void slot(track_t *t, uint32_t s, uint32_t dest, int32_t out, int32_t depth)
{
    static const uint8_t SRC[4] = { P_LSRC1, P_LSRC2, P_LS3SRC, P_LS4SRC };
    static const uint8_t DST[4] = { P_LFO1 + LF_DEST, P_LFO2 + LF_DEST, P_LS3DEST, P_LS4DEST };
    static const uint8_t DEP[4] = { P_LFO1 + LF_DEPTH, P_LFO2 + LF_DEPTH, P_LS3DEPTH, P_LS4DEPTH };
    t->p[SRC[s]] = (int16_t)(s & 1u);                               /* (LFO 1 / LFO 2: the two held points below) */
    t->p[DST[s]] = (int16_t)(depth ? dest : 0u);
    t->p[DEP[s]] = (int16_t)depth;
}
static void lfos(track_t *t, int32_t out1, int32_t out2)
{
    uint32_t l;
    for (l = 0; l < 2u; l++) {
        t->p[(l ? P_LFO2 : P_LFO1) + LF_WAVE] = LW_SH;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_MORPH] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_PHASE] = 0;
        t->p[(l ? P_LFO2 : P_LFO1) + LF_TRIG] = LT_FREE;
        memset(&t->lfo[l], 0, sizeof t->lfo[l]);
        t->lfo[l].to = t->lfo[l].out = (int16_t)(l ? out2 : out1);
    }
    t->lon = 3;
}
static int32_t block(uint32_t pid, uint32_t mv)
{
    track_t *t = &trk[TR];
    int32_t v;
    be_move = (uint8_t)mv;
    t->lnum = 0;
    lfo_track(t, 0);
    v = t->p[pid];
    lfo_restore_track(t);
    return v;
}

/* the workloads (the same routes every time; nothing random) */
enum { C_NONE, C_ONE, C_FOUR, C_SAME, C_RTUN, C_RESOLVE, C_N };
static const char *const NAME[C_N] = { "no active LFO", "one eligible slot (LEVEL)", "four slots, four eligible destinations",
                                       "two slots on one destination (LEVEL)", "R.TUN", "hit-time resolve (lfo_delta_unclamped, LEVEL)" };
static void workload(unsigned c)
{
    track_t *t;
    setup();
    t = &trk[TR];
    memset(&t->p[P_LSRC1], 0, 1);
    t->p[P_LFO1 + LF_DEST] = t->p[P_LFO2 + LF_DEST] = t->p[P_LS3DEST] = t->p[P_LS4DEST] = 0;
    t->p[P_LEVEL] = 60; t->p[P_DIST] = 60; t->p[P_IMIX] = 60; t->p[P_FCUT] = 60;
    lfos(t, O_P30, O_M10);
    switch (c) {
    case C_NONE: t->lon = 0; break;
    case C_ONE: slot(t, 0, 9, 0, 64); break;
    case C_FOUR: slot(t, 0, 9, 0, 64); slot(t, 1, 20, 0, 64); slot(t, 2, 24, 0, 64); slot(t, 3, 17, 0, 64); break;
    case C_SAME: case C_RESOLVE: slot(t, 0, 9, 0, 64); slot(t, 1, 9, 0, 64); break;
    case C_RTUN: slot(t, 0, 11, 0, 64); lfos(t, 32767, 32767); break;
    }
}

static void oracle(void)
{
    static const int32_t want[5][2] = { { 60, 60 }, { 75, 55 }, { 90, 50 }, { 105, 45 }, { 120, 40 } };   /* 60 + 30*m/100, 60 - 10*m/100 */
    static const uint32_t MV[5] = { 0, 50, 100, 150, 200 };
    uint32_t i;
    int32_t a, b;
    char s[120];
    (void)want;
    for (i = 0; i < 5u; i++) {                                                  /* positive and negative delta, hand-derived */
        setup();
        slot(&trk[TR], 0, 20, 0, 64);                                          /* DIST: +30 from LFO 1 */
        trk[TR].p[P_DIST] = 60;
        lfos(&trk[TR], O_P30, O_M10);
        a = block(P_DIST, MV[i]);
        slot(&trk[TR], 0, 20, 0, 64);
        lfos(&trk[TR], O_M10, O_M10);                                          /* now -10 */
        b = block(P_DIST, MV[i]);
        snprintf(s, sizeof s, "DIST +30 at MOVE %u is %d (want %d)", MV[i], (int)a, (int)(60 + 30 * (int)MV[i] / 100));
        check(s, a == 60 + 30 * (int)MV[i] / 100);
        snprintf(s, sizeof s, "DIST -10 at MOVE %u is %d (want %d)", MV[i], (int)b, (int)(60 - 10 * (int)MV[i] / 100));
        check(s, b == 60 - 10 * (int)MV[i] / 100);
    }
    {                                                                           /* halves away from zero, hand-derived: +7 at 50 = 3.5 -> 4, -7 -> -4, +7 at 150 = 10.5 -> 11 */
        static const struct { int32_t out; uint32_t mv; int32_t want; } H[] = { { 1807, 50, 64 }, { -1807, 50, 56 }, { 1807, 150, 71 }, { -1807, 150, 49 } };
        for (i = 0; i < 4u; i++) {
            setup();
            trk[TR].p[P_DIST] = 60;
            slot(&trk[TR], 0, 20, 0, 64);
            lfos(&trk[TR], H[i].out, 0);
            a = block(P_DIST, H[i].mv);
            snprintf(s, sizeof s, "DIST %+d at MOVE %u rounds to %d (want %d)", H[i].out > 0 ? 7 : -7, H[i].mv, (int)a, (int)H[i].want);
            check(s, a == H[i].want);
        }
    }
    {                                                                           /* an excluded destination does not move (FM RATIO, as test_be_move.c) */
        int32_t v0, v100, v200;
        setup();
        drum_set_model(&trk[TR], DM_FM);
        trk[TR].p[P_E3] = 5;
        slot(&trk[TR], 0, 4, 0, 64);
        lfos(&trk[TR], 32767, 0);
        v100 = block(P_E3, 100); v0 = block(P_E3, 0); v200 = block(P_E3, 200);
        check("excluded destination (FM RATIO) keeps its legacy route at every MOVE", v100 != 5 && v0 == v100 && v200 == v100);
    }
    for (i = 0; i < C_N; i++) {                                                 /* the selected workloads really modulate (three distinct values) */
        int32_t v0, v100, v200;
        uint32_t pid = i == C_RTUN ? P_RTUNE : P_LEVEL;
        if (i == C_NONE)
            continue;
        workload(i);
        if (i == C_RESOLVE) {
            int32_t d100, d200;
            be_move = 100; d100 = lfo_delta_unclamped(&trk[TR], P_LEVEL);
            be_move = 200; d200 = lfo_delta_unclamped(&trk[TR], P_LEVEL);
            snprintf(s, sizeof s, "workload '%s': MOVE 200 doubles the resolved delta (%d -> %d)", NAME[i], (int)d100, (int)d200);
            check(s, d100 != 0 && d200 == 2 * d100);
            continue;
        }
        if (i == C_RTUN) {                                                      /* MOVE 0 is MEASURED: rfine is read from the real path, not assigned */
            be_move = 100; trk[TR].lnum = 0; lfo_track(&trk[TR], 0); v100 = trk[TR].rfine;
            be_move = 200; trk[TR].lnum = 0; lfo_track(&trk[TR], 0); v200 = trk[TR].rfine;
            be_move = 0; trk[TR].lnum = 0; lfo_track(&trk[TR], 0); v0 = trk[TR].rfine;   /* (lfo_track zeroes rfine itself, then the slots sum it: this reads what MOVE 0 leaves) */
            snprintf(s, sizeof s, "workload '%s': rfine at 0/100/200 = %d/%d/%d", NAME[i], (int)v0, (int)v100, (int)v200);
            check(s, v100 != 0 && v200 == 2 * v100 && v0 == 0);
            continue;
        }
        if (i == C_FOUR) {                                                      /* all four routed destinations, one by one: slot 0/2 ride LFO 1 (+30), slot 1/3 LFO 2 (-10) */
            static const struct { uint32_t pid; int32_t d100; const char *n; } R[4] = {
                { P_LEVEL, +30, "LEVEL" }, { P_DIST, -10, "DIST" }, { P_IMIX, +30, "IMIX" }, { P_FCUT, -10, "FCUT" } };
            uint32_t r;
            for (r = 0; r < 4u; r++) {
                workload(C_FOUR);
                v0 = block(R[r].pid, 0); v100 = block(R[r].pid, 100); v200 = block(R[r].pid, 200);
                snprintf(s, sizeof s, "workload '%s': %s at MOVE 0/100/200 = %d/%d/%d (want 60/%d/%d)", NAME[i], R[r].n,
                         (int)v0, (int)v100, (int)v200, (int)(60 + R[r].d100), (int)(60 + 2 * R[r].d100));
                check(s, v0 == 60 && v100 == 60 + R[r].d100 && v200 == 60 + 2 * R[r].d100);
            }
            continue;
        }
        v0 = block(pid, 0); v100 = block(pid, 100); v200 = block(pid, 200);
        snprintf(s, sizeof s, "workload '%s' is active: MOVE 0/100/200 give %d/%d/%d", NAME[i], (int)v0, (int)v100, (int)v200);
        check(s, v0 == 60 && v100 != v0 && v200 != v100);
    }
}

int main(int argc, char **argv)
{
    oracle();
    if (fails) {
        printf("move_cost: oracle FAILED (%d)\n", fails);
        return 1;
    }
    if (argc == 4) {                                                            /* the counting run: gcov reads what executed */
        unsigned c = (unsigned)atoi(argv[1]), mv = (unsigned)atoi(argv[2]), n = (unsigned)atoi(argv[3]), i;
        volatile int32_t sink = 0;
        if (c >= C_N)
            return 2;
        workload(c);
        be_move = (uint8_t)mv;
        for (i = 0; i < n; i++) {
            if (c == C_RESOLVE) {
                sink += lfo_delta_unclamped(&trk[TR], P_LEVEL);
            } else {
                trk[TR].lnum = 0;
                lfo_track(&trk[TR], 0);
                sink += trk[TR].p[P_LEVEL];
                lfo_restore_track(&trk[TR]);
            }
        }
        (void)sink;
        return 0;
    }
    printf("move_cost: oracle passed (%u workloads)\n", (unsigned)C_N);
    return 0;
}
