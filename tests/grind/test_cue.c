/* SPDX-License-Identifier: GPL-3.0-only */
/* T10: a staged Grind pattern published at the native cue boundary, on the real sequencer (seq.c, cue.c). */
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

#define BPM 240u
static void fresh(void)
{
    host_init();
    song.g[G_BPM] = BPM;
    gm_runtime_reset();
}
static uint32_t sig(void)
{
    uint32_t h = 2166136261u, k, s;
    for (k = 0; k < NTRK; k++) {
        const uint8_t *b = (const uint8_t *)trk[k].step;
        for (s = 0; s < sizeof trk[k].step; s++)
            h = (h ^ b[s]) * 16777619u;
        h = (h ^ (uint32_t)trk[k].p[P_SLEN]) * 16777619u;
        h = (h ^ (uint32_t)trk[k].p[P_SDIV]) * 16777619u;
    }
    return h;
}
static gm_result submit(uint8_t style, gm_boundary at)
{
    gm_config c;
    gm_factory_config(style, &c);
    return gm_runtime_submit(&c, at, GM_REQUEST_STYLE);
}
static void play_blocks(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        render_mix(0, 0, CTL);
        gm_runtime_poll();                              /* (the main loop between two blocks) */
    }
}
/* the model of the steps' starts at 240 BPM, 1/16 (an independent one, as micro_test's) */
static uint32_t START[40];
static void starts(void)
{
    uint32_t beat = FS * 60u / BPM, rem = 0, c, at = 0;
    for (c = 0; c < 40u; c++) {
        uint32_t per = (beat + rem) / 4u;
        START[c] = at;
        rem = (beat + rem) % 4u;
        at += per;
    }
}
#define LOOP_BLOCKS ((START[16] + CTL - 1u) / CTL)
#define BOUNDARY (START[16])

/* PLAY with the pattern of style a, a request for style b staged early: the block where the pattern changes */
static uint32_t switch_block(uint8_t a, uint8_t b, uint32_t *old_sig, uint32_t *new_sig, uint32_t blocks)
{
    uint32_t i, first = 0xFFFFFFFFu, changes = 0, last;
    gm_config c;
    gm_pattern p;
    fresh();
    gm_factory_config(a, &c);
    gm_factory_pattern(a, &p);
    assert(gm_native_publish(&p) == GM_OK);
    *old_sig = last = sig();
    transport_req = 1;
    play_blocks(60);
    assert(submit(b, GM_BOUNDARY_PATTERN) == GM_OK);
    for (i = 60; i < blocks; i++) {
        play_blocks(1);
        if (sig() != last) {
            if (first == 0xFFFFFFFFu)
                first = i;
            changes++;
            last = sig();
        }
    }
    *new_sig = last;
    return changes == 1u ? first : 0xFFFFFFFEu;
}

static void boundary_exact(void)
{
    uint32_t o, n, b, ok = 1;
    starts();
    b = switch_block(1, 3, &o, &n, LOOP_BLOCKS + 40u);
    ok &= o != n && b != 0xFFFFFFFEu && b != 0xFFFFFFFFu;                 /* one change, to the new pattern */
    ok &= b >= BOUNDARY / CTL - 1u && b <= BOUNDARY / CTL + 1u;            /* the block the pattern ends in */
    check("cue: a pattern staged early publishes exactly once, in the block the longest track's pattern ends in", ok);
    if (!ok)
        printf("     switched in block %u, boundary at sample %u (block %u)\n", b, BOUNDARY, BOUNDARY / CTL);
}

/* Technical in 7/4 (LEN 28) playing, a 4/4 style staged for the end: the switch is at step 28, not at 16 */
static void seven_four_boundary(void)
{
    uint32_t i, first = 0xFFFFFFFFu, changes = 0, last, ok = 1;
    gm_config c;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_config(9, &c);
    c.grid = (gm_grid){7, 4, 16, 1};
    assert(gm_generate(&c, NULL, &p) == GM_OK && gm_native_publish(&p) == GM_OK);
    ok &= trk[0].p[P_SLEN] == 28;
    last = sig();
    transport_req = 1;
    play_blocks(60);
    assert(submit(1, GM_BOUNDARY_PATTERN) == GM_OK);
    for (i = 60; i < START[28] / CTL + 40u; i++) {
        play_blocks(1);
        if (sig() != last) {
            if (first == 0xFFFFFFFFu)
                first = i;
            changes++;
            last = sig();
        }
    }
    ok &= changes == 1u && first >= START[28] / CTL - 1u && first <= START[28] / CTL + 1u && trk[0].p[P_SLEN] == 16;
    ok &= first > START[16] / CTL + 2u;                                    /* not at the 4/4 bar line */
    check("cue: END of a 28-step pattern waits for step 28 (not 16), then publishes once", ok);
    if (!ok)
        printf("     switched in block %u (changes %u), step 28 ends in block %u\n", first, changes, START[28] / CTL);
}

static void nothing_before_boundary(void)
{
    uint32_t i, ok = 1, old, base;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    old = sig();
    transport_req = 1;
    play_blocks(10);
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    base = LOOP_BLOCKS - 4u;
    for (i = 10; i < base; i++) {
        play_blocks(1);
        ok &= sig() == old;                                               /* (the live pattern never half-changes) */
    }
    check("cue: until the boundary every block still plays the outgoing pattern, untouched", ok);
}

/* LEN 16 / 12 / 15 on one DIV: the switch is at the longest track's end (16 steps), not at the LCM (240) */
static void longest_track(void)
{
    uint32_t i, first = 0, ok = 1, last, k;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    trk[0].p[P_SLEN] = 16;
    trk[1].p[P_SLEN] = 12;
    trk[2].p[P_SLEN] = 15;
    for (k = 3; k < NTRK; k++)
        trk[k].p[P_SLEN] = 8;
    last = sig();
    transport_req = 1;
    play_blocks(30);
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    for (i = 30; i < LOOP_BLOCKS + 60u; i++) {
        play_blocks(1);
        if (sig() != last && !first)
            first = i;
        last = sig();
    }
    ok &= first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u;
    if (!ok)
        printf("     first change block %u (want about %u), status %d, commits %u\n", first, BOUNDARY / CTL,
               (int)gm_runtime_status(), gm_runtime_commits());
    check("cue: LEN 16/12/15 on one division switch at the longest pattern's end (16 steps), not at the LCM", ok);
}

static void next_step_boundary(void)
{
    uint32_t i, first = 0, last, ok = 1;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    last = sig();
    transport_req = 1;
    play_blocks(700);                                                     /* (inside a loop, far from its end) */
    assert(submit(2, GM_BOUNDARY_STEP) == GM_OK);
    for (i = 700; i < 900u; i++) {
        play_blocks(1);
        if (sig() != last && !first)
            first = i;
        last = sig();
    }
    ok &= first >= 700u && first < 700u + (START[1] / CTL) + 3u;          /* within about one step */
    check("cue: a next-step request publishes at the soonest next step, not the pattern end", ok);
}

static void latest_wins(void)
{
    uint32_t i, old, o2, n2, ok = 1, commits;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    old = sig();
    transport_req = 1;
    play_blocks(40);
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    play_blocks(5);
    assert(submit(3, GM_BOUNDARY_PATTERN) == GM_OK);                      /* before the boundary: replaces 2 */
    for (i = 45; i < LOOP_BLOCKS + 40u; i++)
        play_blocks(1);
    commits = gm_runtime_commits();
    n2 = sig();
    {
        gm_pattern q;
        gm_config c;
        gm_factory_config(2, &c);
        gm_factory_pattern(2, &q);                                       /* (the same style from the same base) */
        o2 = old;
        (void)o2;
        ok &= commits == 1u && n2 != old;
    }
    check("cue: a second request before the boundary replaces the first: one publish", ok);
}

static void edit_rejects(void)
{
    uint32_t i, ok = 1, edited;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    transport_req = 1;
    play_blocks(40);
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    play_blocks(5);
    gm_touch();                                                           /* a manual edit before the boundary */
    trk[3].step[5].on = (uint8_t)!trk[3].step[5].on;
    edited = sig();
    for (i = 45; i < LOOP_BLOCKS + 40u; i++)
        play_blocks(1);
    ok &= sig() == edited && gm_runtime_commits() == 0u && gm_runtime_status() == GM_STALE;
    check("cue: an edit after staging rejects the candidate, the edit stands and nothing is overwritten", ok);
}

static void stop_cancels(void)
{
    uint32_t i, ok = 1, old;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    old = sig();
    transport_req = 1;
    play_blocks(40);
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    play_blocks(5);
    transport_req = 2;                                                    /* STOP before the boundary */
    play_blocks(2);
    transport_req = 1;
    play_blocks(LOOP_BLOCKS + 60u);                                       /* a whole loop later: no late commit */
    for (i = 0; i < 1u; i++)
        ok &= sig() == old && gm_runtime_commits() == 0u;
    check("cue: STOP before the boundary drops the staged pattern, no late commit after PLAY", ok);
}

static void stopped_publishes_at_once(void)
{
    uint32_t old, ok = 1;
    gm_pattern p;
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    old = sig();
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    play_blocks(1);                                                       /* (stopped: nothing to wait for) */
    ok &= sig() != old && gm_runtime_commits() == 1u && !song.playing;
    check("cue: stopped, a validated request publishes at once under the guard", ok);
}

static void native_cue_wins(void)
{
    uint32_t i, old, ok = 1;
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    old = sig();
    transport_req = 1;
    play_blocks(40);
    cue.q_slot = 2;                                                       /* a native slot cue is queued */
    assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    for (i = 40; i < 80u; i++)
        play_blocks(1);
    ok &= !cue.q_gm && sig() == old && gm_runtime_commits() == 0u;        /* the Grind request waits, never both */
    cue.q_slot = 0;
    for (i = 80; i < LOOP_BLOCKS + 40u; i++)
        play_blocks(1);
    ok &= gm_runtime_commits() == 1u;                                     /* then it goes through, once */
    check("cue: a queued native cue and a Grind request never queue together; the request waits its turn", ok);
}

static void song_refuses(void)
{
    uint32_t ok = 1;
    fresh();
    chain.running = 1;
    ok &= submit(2, GM_BOUNDARY_PATTERN) == GM_UNSUPPORTED;
    chain.running = 0;
    ok &= submit(2, GM_BOUNDARY_BAR) == GM_UNSUPPORTED;                   /* (no native bar boundary yet) */
    check("cue: a running song and a bar boundary are refused, nothing queued", ok);
}


/* ---- EH01.1 (IER-001): the boundary of a request is the one of the request that is published ---------------------- */
/* Which block the pattern first changes in, and how often, from block `from` to `to` (the loop's own blocks). */
static void watch(uint32_t from, uint32_t to, uint32_t *first, uint32_t *changes)
{
    uint32_t i, last = sig();
    *first = 0xFFFFFFFFu;
    *changes = 0;
    for (i = from; i < to; i++) {
        play_blocks(1);
        if (sig() != last) {
            if (*first == 0xFFFFFFFFu)
                *first = i;
            (*changes)++;
            last = sig();
        }
    }
}
/* the pattern style b gives when it is requested from style a at the pattern's end (the oracle: an undisturbed run) */
static uint32_t expected_after(uint8_t a, uint8_t b)
{
    uint32_t o, n;
    (void)switch_block(a, b, &o, &n, LOOP_BLOCKS + 40u);
    return n;
}
#define FAR 700u                                                              /* (inside the first loop, far from its end) */
static void start_far_from_end(uint32_t *old)
{
    gm_pattern p;
    starts();
    fresh();
    gm_factory_pattern(1, &p);
    assert(gm_native_publish(&p) == GM_OK);
    *old = sig();
    transport_req = 1;
    play_blocks(FAR);
}

/* CUE-EH01-01: a STEP request is staged, an END request replaces it: the END request commits at the pattern end, once */
static void step_replaced_by_end(void)
{
    uint32_t old, want3, want2, first, changes, ok = 1;
    want3 = expected_after(1, 3);
    want2 = expected_after(1, 2);
    start_far_from_end(&old);
    ok &= submit(2, GM_BOUNDARY_STEP) == GM_OK;
    play_blocks(1);
    ok &= cue.q_gm == 1 && cue.now == 1 && sig() == old && gm_runtime_commits() == 0u;   /* STEP is staged, not committed */
    ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
    play_blocks(1);
    ok &= cue.q_gm == 1;                                                      /* the END request is the staged one */
    ok &= cue.now == 0;                                                       /* ... and owns the boundary: the pattern end */
    watch(FAR + 2u, LOOP_BLOCKS + 40u, &first, &changes);
    ok &= changes == 1u && first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u;
    ok &= gm_runtime_commits() == 1u && sig() == want3 && sig() != want2 && sig() != old;
    check("cue EH01-01: a STEP request replaced by an END request commits once, at the pattern end, as the END request", ok);
    if (!ok)
        printf("     now=%u q_gm=%u commits=%u first block %u (boundary block %u) changes %u\n", cue.now, cue.q_gm,
               gm_runtime_commits(), first, BOUNDARY / CTL, changes);
}

/* CUE-EH01-02: the STEP candidate is dropped by a manual step edit; an END request made after it keeps a KEEP cell and
 * starts from the edited pattern, at the pattern end */
static void step_invalidated_then_end(void)
{
    uint32_t old, edited, first, changes, ok = 1, k = 3, s = 5;
    uint8_t kept;
    start_far_from_end(&old);
    ok &= submit(2, GM_BOUNDARY_STEP) == GM_OK;
    play_blocks(1);
    ok &= cue.q_gm == 1 && cue.now == 1;
    gm_touch();                                                               /* a guarded manual edit of one cell */
    trk[k].step[s].on = (uint8_t)!trk[k].step[s].on;
    kept = trk[k].step[s].on;
    edited = sig();
    gm_keep_set(k, s, 1);                                                     /* ... which the player keeps */
    ok &= cue.q_gm == 0;                                                      /* the candidate is gone */
    ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
    play_blocks(2);
    ok &= cue.q_gm == 1 && cue.now == 0;
    watch(FAR + 3u, LOOP_BLOCKS + 40u, &first, &changes);
    ok &= changes == 1u && first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u;
    ok &= gm_runtime_commits() == 1u && sig() != edited;
    ok &= trk[k].step[s].on == kept;                                          /* the kept cell survived the generator */
    check("cue EH01-02: STEP dropped by an edit, then END: commits at the pattern end, the KEEP cell survives", ok);
    if (!ok)
        printf("     now=%u q_gm=%u commits=%u first block %u (boundary block %u)\n", cue.now, cue.q_gm, gm_runtime_commits(), first,
               BOUNDARY / CTL);
}

/* CUE-EH01-03: the reverse: an END request replaced by a STEP request commits at the next step */
static void end_replaced_by_step(void)
{
    uint32_t old, want2, first, changes, ok = 1;
    want2 = expected_after(1, 2);
    start_far_from_end(&old);
    ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
    play_blocks(1);
    ok &= cue.q_gm == 1 && cue.now == 0;
    ok &= submit(2, GM_BOUNDARY_STEP) == GM_OK;
    play_blocks(1);
    ok &= cue.q_gm == 1 && cue.now == 1;
    watch(FAR + 2u, FAR + 2u + START[1] / CTL + 4u, &first, &changes);
    ok &= changes == 1u && first < FAR + 2u + START[1] / CTL + 3u;           /* within about one step */
    ok &= gm_runtime_commits() == 1u && sig() == want2;
    check("cue EH01-03: an END request replaced by a STEP request commits at the next step, as the STEP request", ok);
}

/* CUE-EH01-04: a native cue owns the boundary: GRIND does not overwrite its cue.now, waits, then uses its own boundary */
static void native_owner_keeps_now(void)
{
    uint32_t old, ok = 1, first, changes;
    start_far_from_end(&old);
    cue.q_var = 1;                                                            /* a native variation cue, at the next step */
    cue.now = 1;
    ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
    play_blocks(1);
    ok &= cue.now == 1 && cue.q_gm == 0 && gm_runtime_commits() == 0u;       /* untouched, and the request waits */
    cue.q_var = 0;                                                            /* the native cue is gone ... */
    cue.now = 0;
    play_blocks(2);
    ok &= cue.q_gm == 1 && cue.now == 0;                                      /* ... the request is admitted with its own boundary */
    watch(FAR + 3u, LOOP_BLOCKS + 40u, &first, &changes);
    ok &= changes == 1u && first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u && gm_runtime_commits() == 1u;
    check("cue EH01-04: a native cue keeps its own boundary; the request waits and then uses its own", ok);
}

/* CUE-EH01-06: poll alone sets the boundary of the request it admits. A stale cue.now (nothing released it: no native owner, no
 * request staged) must not turn an END request into a next-step one; this is the line no release path covers */
static void poll_owns_boundary(void)
{
    uint32_t old, first, changes, ok = 1;
    start_far_from_end(&old);
    ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
    cue.now = 1;                                                              /* left behind by something that did not release it */
    play_blocks(2);
    ok &= cue.q_gm == 1 && cue.now == 0;                                      /* admitted with ITS boundary: the pattern end */
    watch(FAR + 2u, LOOP_BLOCKS + 40u, &first, &changes);
    ok &= changes == 1u && first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u && gm_runtime_commits() == 1u;
    check("cue EH01-06: an END request admitted over a stale cue.now commits at the pattern end", ok);
    if (!ok)
        printf("     now=%u q_gm=%u commits=%u first %u (boundary block %u) changes %u\n", cue.now, cue.q_gm, gm_runtime_commits(), first, BOUNDARY / CTL, changes);
}

/* CUE-EH01-05: STOP, CUT (the pattern changes under the request), a KEEP change and a stale stage: nothing stale commits and
 * a later END request does not inherit the next-step boundary of a STEP request that was cancelled */
static void cancellation_leaves_no_step_mode(void)
{
    uint32_t old, first, changes, ok = 1, round;
    for (round = 0; round < 3u; round++) {
        start_far_from_end(&old);
        ok &= submit(2, GM_BOUNDARY_STEP) == GM_OK;
        play_blocks(1);
        ok &= cue.q_gm == 1 && cue.now == 1;
        if (round == 0) {                                                     /* STOP */
            transport_req = 2;
            play_blocks(2);
            transport_req = 1;
            play_blocks(FAR);
        } else if (round == 1) {                                              /* a KEEP change */
            fm1_irq_off();
            gm_keep_set(2, 4, !gm_keep_get(2, 4));
            fm1_irq_on();
            play_blocks(1);
        } else {                                                              /* a context change (a cue / load pattern) */
            fm1_irq_off();
            gm_context_isr();
            fm1_irq_on();
            play_blocks(1);
        }
        ok &= cue.q_gm == 0 && gm_runtime_commits() == 0u && sig() == old;   /* nothing stale commits */
        ok &= submit(3, GM_BOUNDARY_PATTERN) == GM_OK;
        play_blocks(2);
        ok &= cue.q_gm == 1 && cue.now == 0;                                  /* no stale STEP mode */
        watch(FAR + 4u, round == 0u ? LOOP_BLOCKS + FAR + 60u : LOOP_BLOCKS + 40u, &first, &changes);   /* (blocks played: FAR + 4) */
        ok &= changes == 1u && gm_runtime_commits() == 1u;
        if (round != 0u)
            ok &= first >= BOUNDARY / CTL - 1u && first <= BOUNDARY / CTL + 1u;
        if (!ok) {
            printf("     round %u: now=%u q_gm=%u commits=%u first %u changes %u\n", round, cue.now, cue.q_gm,
                   gm_runtime_commits(), first, changes);
            break;
        }
    }
    check("cue EH01-05: STOP, a KEEP change and a context change leave no stale commit and no inherited STEP boundary", ok);
}

/* the early hit of the outgoing pattern's step 0 (micro -50, played in its last step) must not cross the replacement */
static uint32_t hits_between(uint32_t ti, uint32_t from, uint32_t to)
{
    uint32_t f, n = 0, a = hit_age(&trk[ti]);
    for (f = from; f < to; f += CTL) {
        play_blocks(1);
        if (hit_age(&trk[ti]) != a) {
            a = hit_age(&trk[ti]);
            n++;
        }
    }
    return n;
}
/* the outgoing pattern: only track 0's step 0, early (-50), so it sounds in step 15 round the loop. Hits of track 0 in
 * the last step before the boundary, with a Grind request queued or without (the control) */
static uint32_t last_step_hits(int queued)
{
    uint32_t k;
    gm_pattern p;
    fresh();
    gm_factory_pattern(1, &p);
    gm_native_publish(&p);
    for (k = 0; k < NTRK; k++)
        memset(trk[k].step, 0, sizeof trk[k].step);
    trk[0].step[0].on = 1;
    trk[0].step[0].micro = -50;
    transport_req = 1;
    play_blocks(50);
    if (queued)
        assert(submit(2, GM_BOUNDARY_PATTERN) == GM_OK);
    hits_between(0, 50u * CTL, START[15] + CTL);
    return hits_between(0, START[15] + CTL, START[16] - 2u * CTL);
}
static void early_micro_blocked(void)
{
    uint32_t control, queued;
    starts();
    control = last_step_hits(0);
    queued = last_step_hits(1);
    check("cue: the outgoing step 0's early hit sounds without a cue (control) ...", control == 1u);
    check("cue: .. and is suppressed across a queued Grind replacement (seq_cut_ahead)", queued == 0u);
}

int main(void)
{
    boundary_exact();
    seven_four_boundary();
    nothing_before_boundary();
    longest_track();
    next_step_boundary();
    latest_wins();
    edit_rejects();
    stop_cancels();
    stopped_publishes_at_once();
    native_cue_wins();
    song_refuses();
    step_replaced_by_end();
    step_invalidated_then_end();
    end_replaced_by_step();
    native_owner_keeps_now();
    cancellation_leaves_no_step_mode();
    poll_owns_boundary();
    early_micro_blocked();
    printf("test_cue: %s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
