/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE budget: how much optional drawing a UI tick may spend, and the quality it runs at. Pure state machine,
 * sampled once per UI tick; the load (song.cpu_q8, 256 = 100 %) and the shed counter come in, nothing is stored and
 * nothing waits. The values are the design's starting points (8.1), to be calibrated on the device. */
#include "pixel.h"

#define PF_CPU_REDUCE 180u      /* ceil(0.70 * 256): FULL -> REDUCED */
#define PF_CPU_OFF 218u         /* ceil(0.85 * 256): OFF, temporary (the audio shed threshold itself is not touched) */
#define PF_CPU_CALM 154u        /* below ~60 %: a recovery may run its quiet time */
#define PF_CPU_ABORT 167u       /* from ~65 %: the quiet time starts over */
#define PF_RECOVER_MS 2000u     /* stable time for one recovery step */
#define PF_BACKWARD UINT32_C(0x80000000)   /* an unsigned difference this large is a clock that went back */

static uint32_t pf_interval(uint8_t q) { return q == PF_FULL ? PF_FULL_MS : PF_REDUCED_MS; }
static uint16_t pf_grant(uint8_t q) { return q == PF_FULL ? PF_FULL_PIXELS : q == PF_REDUCED ? PF_REDUCED_PIXELS : 0u; }

/* a lowered or raised quality drops what was granted and opens a fresh window at the next tick */
static void pf_requality(pf_budget *b, uint8_t q)
{
    if (b->effective != q) {
        b->effective = q;
        b->pixels_left = 0;
        b->initialized = 0;
    }
}

void pf_budget_reset(pf_budget *b, uint32_t now, uint32_t sheds)
{
    b->last_sheds = sheds;
    b->low_since_ms = now;
    b->last_overload_ms = now;
    b->window_ms = now;
    b->pixels_left = 0;
    b->requested = PF_FULL;
    b->effective = PF_FULL;
    b->low_valid = 0;
    b->initialized = 0;          /* the first tick opens the first window */
    b->due = 0;
}

void pf_budget_request(pf_budget *b, uint8_t requested)
{
    b->requested = requested <= PF_FULL ? requested : (uint8_t)PF_OFF;
    if (b->effective > b->requested)
        pf_requality(b, b->requested);   /* lowering is immediate; raising waits for the recovery rules */
}

void pf_budget_tick(pf_budget *b, uint32_t now, uint16_t cpu_q8, uint32_t sheds, uint8_t blocked)
{
    uint32_t diff;
    int shed = sheds != b->last_sheds;   /* a counter that moved (it may wrap) is a shed */
    b->last_sheds = sheds;
    if (b->requested == PF_OFF) {
        pf_requality(b, PF_OFF);
        b->low_valid = 0;
    } else if (shed || cpu_q8 >= PF_CPU_OFF) {
        pf_requality(b, PF_OFF);
        b->last_overload_ms = now;
        b->low_valid = 0;
    } else {
        if (cpu_q8 >= PF_CPU_REDUCE && b->effective == PF_FULL)
            pf_requality(b, PF_REDUCED);
        if (cpu_q8 >= PF_CPU_ABORT) {
            b->low_valid = 0;
        } else if (b->effective < b->requested && cpu_q8 < PF_CPU_CALM) {
            if (!b->low_valid) {
                b->low_valid = 1;
                b->low_since_ms = now;
            } else {
                diff = now - b->low_since_ms;
                if (diff >= PF_RECOVER_MS && diff < PF_BACKWARD) {
                    pf_requality(b, (uint8_t)(b->effective + 1u));   /* one step, the next needs its own quiet time */
                    b->low_valid = 0;
                } else if (diff >= PF_BACKWARD) {
                    b->low_since_ms = now;               /* the clock went back: the quiet time starts again here */
                }
            }
        }
    }
    if (blocked || b->effective == PF_OFF) {   /* a modal view has priority; OFF has no optional drawing */
        b->due = 0;
        return;
    }
    diff = now - b->window_ms;
    if (!b->initialized || (diff >= pf_interval(b->effective) && diff < PF_BACKWARD)) {
        b->pixels_left = pf_grant(b->effective);   /* one grant per window, never accumulated over a long gap */
        b->window_ms = now;
        b->initialized = 1;
    } else if (diff >= PF_BACKWARD) {
        b->window_ms = now;
    }
    b->due = 1;
}

int pf_budget_take(pf_budget *b, uint16_t pixels)
{
    if (!b->due || b->effective == PF_OFF || pixels == 0u || pixels > b->pixels_left)
        return 0;                                        /* (OFF grants nothing, whichever window was open when it was requested) */
    b->pixels_left = (uint16_t)(b->pixels_left - pixels);
    return 1;
}

int pf_budget_take_one(pf_budget *b, uint16_t pixels)
{
    if (!b->due || b->effective == PF_OFF || pixels == 0u)
        return 0;
    if (pixels <= b->pixels_left) {
        b->pixels_left = (uint16_t)(b->pixels_left - pixels);
        return 1;
    }
    if (b->pixels_left == pf_grant(b->effective)) {      /* an item larger than a grant goes alone in a fresh window: at most one per window */
        b->pixels_left = 0;
        return 1;
    }
    return 0;
}

void pf_budget_overrun(pf_budget *b, uint32_t now)
{
    if (b->effective > PF_OFF) {
        pf_requality(b, (uint8_t)(b->effective - 1u));
        b->last_overload_ms = now;
        b->low_valid = 0;
        b->due = 0;                                      /* no more optional drawing in this tick */
    }
}
