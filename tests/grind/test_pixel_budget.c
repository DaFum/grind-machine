/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include "pixel.h"

static void budget_contract(void)
{
    pf_budget b;
    pf_budget_reset(&b, 100u, 0u);
    assert(b.requested == PF_FULL && b.effective == PF_FULL);
    pf_budget_tick(&b, 100u, 100u, 0u, 0);
    assert(pf_budget_take(&b, 256u));
    assert(pf_budget_take(&b, 768u));
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 101u, 100u, 0u, 0);
    assert(!pf_budget_take(&b, 1u));                    /* same window: no refill */
    pf_budget_tick(&b, 200u, 180u, 0u, 0);              /* >= 70 % Q8 */
    assert(b.effective == PF_REDUCED);
    pf_budget_tick(&b, 201u, 100u, 1u, 0);              /* an actual shed */
    assert(b.effective == PF_OFF);
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 2201u, 100u, 1u, 0);
    assert(b.effective != PF_FULL);                     /* only one recovery step */
    pf_budget_request(&b, PF_OFF);
    pf_budget_tick(&b, 5000u, 0u, 1u, 0);
    assert(b.effective == PF_OFF && !pf_budget_take(&b, 1u));
    pf_budget_request(&b, PF_FULL);
    pf_budget_tick(&b, 5001u, 100u, 1u, 1);
    assert(!pf_budget_take(&b, 256u));                  /* modal priority */
}

static void thresholds(void)
{
    pf_budget b;
    pf_budget_reset(&b, 0u, 0u);
    pf_budget_tick(&b, 1u, 179u, 0u, 0);
    assert(b.effective == PF_FULL);
    pf_budget_tick(&b, 2u, 180u, 0u, 0);
    assert(b.effective == PF_REDUCED);
    pf_budget_reset(&b, 0u, 0u);
    pf_budget_tick(&b, 1u, 217u, 0u, 0);
    assert(b.effective == PF_REDUCED);                  /* 217: still only REDUCED */
    pf_budget_tick(&b, 2u, 218u, 0u, 0);
    assert(b.effective == PF_OFF);                      /* 218 = 85 %: OFF, temporary */
    pf_budget_reset(&b, 0u, 0u);
    pf_budget_tick(&b, 1u, 0xffffu, 0u, 0);             /* a load above 100 % does not wrap into "idle" */
    assert(b.effective == PF_OFF);
}

static void windows_and_take(void)
{
    pf_budget b;
    pf_budget_reset(&b, 1000u, 5u);
    assert(!pf_budget_take(&b, 1u));                    /* nothing before the first tick */
    pf_budget_tick(&b, 1000u, 0u, 5u, 0);
    assert(!pf_budget_take(&b, 0u));                    /* zero and oversize are refused, nothing subtracted */
    assert(!pf_budget_take(&b, 1025u));
    assert(pf_budget_take(&b, 1024u));
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 1066u, 0u, 5u, 0);               /* 66 ms: the window is not over */
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 1067u, 0u, 5u, 0);               /* 67 ms: refilled once, 1024 */
    assert(!pf_budget_take(&b, 1025u) && pf_budget_take(&b, 1000u) && pf_budget_take(&b, 24u) && !pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 1067u + 1000000u, 0u, 5u, 0);    /* a huge gap: one window, nothing accumulated */
    assert(!pf_budget_take(&b, 1025u) && pf_budget_take(&b, 1024u) && !pf_budget_take(&b, 1u));
    pf_budget_request(&b, PF_REDUCED);                  /* REDUCED: 256 px every 150 ms */
    assert(b.effective == PF_REDUCED);
    pf_budget_tick(&b, 2000000u, 0u, 5u, 0);
    assert(!pf_budget_take(&b, 257u) && pf_budget_take(&b, 256u) && !pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 2000149u, 0u, 5u, 0);
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 2000150u, 0u, 5u, 0);
    assert(pf_budget_take(&b, 256u));
    pf_budget_request(&b, PF_FULL);                     /* asking for FULL again never skips the recovery */
    assert(b.effective == PF_REDUCED);
}

static void quality_change_and_blocked(void)
{
    pf_budget b;
    pf_budget_reset(&b, 0u, 0u);
    pf_budget_tick(&b, 0u, 0u, 0u, 0);
    assert(pf_budget_take(&b, 100u));                   /* 924 left in the FULL window */
    pf_budget_request(&b, PF_REDUCED);                  /* lowered at once: the stale grant is gone */
    assert(!pf_budget_take(&b, 1u));
    pf_budget_tick(&b, 1u, 0u, 0u, 0);                  /* the new quality starts a fresh window at once */
    assert(!pf_budget_take(&b, 257u) && pf_budget_take(&b, 256u));
    pf_budget_request(&b, PF_FULL);
    pf_budget_tick(&b, 400u, 0u, 0u, 1);                /* blocked: no grant, the stored request is kept */
    assert(!pf_budget_take(&b, 1u) && b.requested == PF_FULL);
    pf_budget_tick(&b, 401u, 0u, 0u, 0);
    assert(pf_budget_take(&b, 1u));                     /* unblocked: due again (an interval has passed) */
    pf_budget_request(&b, 77);                          /* an invalid request is OFF */
    assert(b.requested == PF_OFF && b.effective == PF_OFF);
    pf_budget_request(&b, PF_FULL);
    assert(b.effective == PF_OFF);                      /* raising the request alone changes nothing */
}

static void recovery(void)
{
    pf_budget b;
    uint32_t t = 1000;
    pf_budget_reset(&b, t, 0u);
    pf_budget_tick(&b, t, 100u, 1u, 0);                 /* a shed: OFF */
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, t + 100u, 153u, 1u, 0);          /* below 154 starts the quiet time */
    pf_budget_tick(&b, t + 2099u, 153u, 1u, 0);
    assert(b.effective == PF_OFF);                      /* 1999 ms: not yet */
    pf_budget_tick(&b, t + 2100u, 153u, 1u, 0);
    assert(b.effective == PF_REDUCED);                  /* 2000 ms stable: one step */
    pf_budget_tick(&b, t + 2101u, 153u, 1u, 0);
    assert(b.effective == PF_REDUCED);                  /* the next step needs its own 2 s */
    pf_budget_tick(&b, t + 4101u, 153u, 1u, 0);
    assert(b.effective == PF_FULL);
    pf_budget_tick(&b, t + 4102u, 153u, 1u, 0);
    assert(b.effective == PF_FULL);                     /* never beyond the request */

    pf_budget_reset(&b, t, 0u);                         /* an interruption: >= 167 aborts the quiet time */
    pf_budget_tick(&b, t, 100u, 1u, 0);
    pf_budget_tick(&b, t + 10u, 100u, 1u, 0);
    pf_budget_tick(&b, t + 1500u, 167u, 1u, 0);
    pf_budget_tick(&b, t + 2500u, 100u, 1u, 0);        /* the timer restarted here */
    pf_budget_tick(&b, t + 4499u, 100u, 1u, 0);
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, t + 4500u, 100u, 1u, 0);
    assert(b.effective == PF_REDUCED);
    pf_budget_tick(&b, t + 4600u, 160u, 1u, 0);        /* 154..166: neither starts nor aborts */
    pf_budget_tick(&b, t + 6000u, 100u, 1u, 0);
    pf_budget_tick(&b, t + 6700u, 160u, 1u, 0);
    pf_budget_tick(&b, t + 8000u, 100u, 1u, 0);
    assert(b.effective == PF_FULL);

    pf_budget_reset(&b, t, 0u);                         /* the clock goes back during the quiet time: it starts again */
    pf_budget_tick(&b, t, 100u, 1u, 0);
    pf_budget_tick(&b, t + 100u, 100u, 1u, 0);          /* the quiet time starts here */
    pf_budget_tick(&b, t + 100u - 5000u, 100u, 1u, 0);  /* 5 s back: the timer restarts at this reading */
    pf_budget_tick(&b, t + 100u - 5000u + 1999u, 100u, 1u, 0);
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, t + 100u - 5000u + 2000u, 100u, 1u, 0);
    assert(b.effective == PF_REDUCED);                  /* 2 s after the jump, not 2 s after the old start */

    pf_budget_reset(&b, t, 0u);                         /* a requested REDUCED never reaches FULL */
    pf_budget_request(&b, PF_REDUCED);
    pf_budget_tick(&b, t, 100u, 0u, 0);
    pf_budget_tick(&b, t + 9000u, 0u, 0u, 0);
    pf_budget_tick(&b, t + 20000u, 0u, 0u, 0);
    assert(b.effective == PF_REDUCED);
}

static void counter_and_clock_wrap(void)
{
    pf_budget b;
    pf_budget_reset(&b, 0u, 0xfffffffeu);
    pf_budget_tick(&b, 1u, 0u, 0xfffffffeu, 0);
    assert(b.effective == PF_FULL);
    pf_budget_tick(&b, 2u, 0u, 0xffffffffu, 0);          /* the shed counter moved: a shed */
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, 3u, 0u, 0u, 0);                   /* and wrapped to 0: moved again, a shed again */
    assert(b.effective == PF_OFF && b.last_overload_ms == 3u);
    pf_budget_reset(&b, 0xfffffff0u, 0u);                /* the millisecond clock wraps inside a recovery */
    pf_budget_tick(&b, 0xfffffff0u, 100u, 1u, 0);
    pf_budget_tick(&b, 0xfffffff1u, 100u, 1u, 0);
    pf_budget_tick(&b, 0xfffffff1u + 1999u, 100u, 1u, 0);
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, 0xfffffff1u + 2000u, 100u, 1u, 0);
    assert(b.effective == PF_REDUCED);
}

/* a measured draw overrun lowers the quality one step, through the same controller as the load */
static void overrun(void)
{
    pf_budget b;
    uint32_t t = 100;
    pf_budget_reset(&b, t, 0u);
    pf_budget_tick(&b, t, 0u, 0u, 0);
    assert(pf_budget_take(&b, 256u));
    pf_budget_overrun(&b, t + 1u);
    assert(b.effective == PF_REDUCED && b.requested == PF_FULL);
    assert(!pf_budget_take(&b, 1u));                     /* the stale grant is gone */
    pf_budget_tick(&b, t + 2u, 0u, 0u, 0);
    assert(pf_budget_take(&b, 256u) && !pf_budget_take(&b, 1u));   /* a fresh REDUCED window */
    pf_budget_overrun(&b, t + 3u);
    assert(b.effective == PF_OFF);
    pf_budget_overrun(&b, t + 4u);                       /* already OFF: nothing to lower */
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, t + 1000u, 0u, 0u, 0);            /* the quiet time restarts at the overrun, 2 s to the next step */
    pf_budget_tick(&b, t + 2900u, 0u, 0u, 0);
    assert(b.effective == PF_OFF);
    pf_budget_tick(&b, t + 3000u, 0u, 0u, 0);
    assert(b.effective == PF_REDUCED);
    pf_budget_request(&b, PF_OFF);                       /* an explicit OFF is never raised by anything */
    pf_budget_overrun(&b, t + 3001u);
    assert(b.effective == PF_OFF && b.requested == PF_OFF);
}

static void take_one_larger_than_a_grant(void)
{
    pf_budget b;
    pf_budget_reset(&b, 0u, 0u);
    pf_budget_request(&b, PF_REDUCED);
    pf_budget_tick(&b, 1000u, 0u, 0u, 0);               /* a fresh REDUCED window: a grant of 256 px */
    assert(b.pixels_left == 256u);
    assert(!pf_budget_take(&b, 1160u));                 /* take refuses what is over the grant ... */
    assert(pf_budget_take_one(&b, 1160u));              /* ... take_one lets it go alone in a window nothing was taken from */
    assert(b.pixels_left == 0u);
    assert(!pf_budget_take_one(&b, 1u));                /* and the window is spent */
    pf_budget_tick(&b, 1150u, 0u, 0u, 0);               /* the next window */
    assert(pf_budget_take(&b, 100u));
    assert(!pf_budget_take_one(&b, 1160u));             /* partly spent: the large item waits for a fresh one */
    assert(!pf_budget_take_one(&b, 0u));                /* nothing to take */
    pf_budget_tick(&b, 1300u, 0u, 0u, 1);               /* blocked (a modal view): nothing is granted */
    assert(!pf_budget_take_one(&b, 10u));
}

/* OFF grants nothing, also between the request and the next tick (a window opened before it must not be spent) */
static void off_between_request_and_tick(void)
{
    pf_budget b;
    pf_budget_reset(&b, 100u, 0u);
    pf_budget_tick(&b, 100u, 0u, 0u, 0);                /* an unblocked FULL tick: a window is due */
    assert(b.effective == PF_FULL && b.due);
    pf_budget_request(&b, PF_OFF);                      /* OFF at once, no tick since */
    assert(b.effective == PF_OFF);
    assert(!pf_budget_take(&b, 1u));
    assert(!pf_budget_take_one(&b, 1u));
    assert(!pf_budget_take_one(&b, 5000u));
    pf_budget_reset(&b, 100u, 0u);                      /* the one-item rule outside OFF is as before */
    pf_budget_tick(&b, 100u, 0u, 0u, 0);
    assert(pf_budget_take_one(&b, 5000u));
    pf_budget_tick(&b, 400u, 0u, 0u, 0);
    assert(pf_budget_take(&b, 256u) && !pf_budget_take_one(&b, 5000u));
}

int main(void)
{
    budget_contract();
    thresholds();
    windows_and_take();
    quality_change_and_blocked();
    recovery();
    counter_and_clock_wrap();
    overrun();
    take_one_larger_than_a_grant();
    off_between_request_and_tick();
    puts("test_pixel_budget: all passed");
    return 0;
}
