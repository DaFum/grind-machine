/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE motion: turns one snapshot of the musical state into the scene to draw, once per UI tick. Reads the
 * snapshot, keeps a tiny envelope of its own, draws no random from the rhythm engine and never takes a peak (the UI
 * reads trk[].peak once a frame and hands the value in). Unsigned time differences only: no loop depends on time. */
#include "pixel.h"

#define PF_SEED_SALT UINT32_C(0x50464f52)               /* "PFOR": the visual namespace */
#define PF_IDLE_DENSITY 50u                             /* an unknown origin: neutral density / chaos */
#define PF_IDLE_CHAOS 20u
#define PF_DECAY_MS 12u                                 /* the envelope falls 1 per 12 ms (100 in 1.2 s) */
#define PF_STOP_PHASE_MS 250u                           /* STOP: one quiet phase step per 250 ms */

static unsigned pf_min_u(unsigned a, unsigned b) { return a < b ? a : b; }

void pf_motion_reset(pf_motion *m)
{
    const pf_motion zero = {0, 0, 0, 0, 0, 0};
    *m = zero;
}

void pf_scene_sample(pf_motion *m, const pf_snapshot *s, uint32_t session_seed, uint8_t effective, pf_scene *out)
{
    uint32_t elapsed = 0, seed;
    unsigned i, lead = PF_ROLES, best = 0, env, peak = 0, phase = 0, energy;
    uint8_t form, palette;

    if (m->initialized) {
        elapsed = s->now_ms - m->last_ms;
        if (elapsed >= UINT32_C(0x80000000))            /* the clock went back: no time passed */
            elapsed = 0;
    }
    /* the envelope: falls with time, jumps to the loudest peak (a peak is audio energy, not a hit count) */
    {
        uint32_t total = pf_min_u(elapsed, UINT32_C(100000)) + m->decay_rem;   /* the part of a step left from the last call counts */
        unsigned drop = pf_min_u(100u, total / PF_DECAY_MS);
        m->decay_rem = (uint8_t)(total % PF_DECAY_MS);
        env = m->envelope > drop ? m->envelope - drop : 0u;
    }
    out->accent_role = 0xffu;
    for (i = 0; i < PF_ROLES; i++) {
        unsigned p = pf_min_u(s->peak[i], PF_LEVEL_MAX);
        if (p > best) {                                 /* the loudest; equal peaks: the lower role */
            best = p;
            out->accent_role = (uint8_t)i;
        }
        if (p > peak)
            peak = p;
    }
    if (peak > env)
        env = peak;
    for (i = 0; i < PF_ROLES; i++)                      /* the leading track: the first with a length */
        if (s->length[i]) {
            lead = i;
            break;
        }
    pf_style_map(s->origin_known, s->algorithm, s->grid_num, s->grid_den, &form, &palette);
    if (s->playing && lead < PF_ROLES) {
        phase = (s->step[lead] % s->length[lead]) * 16u / s->length[lead];   /* the position the track really plays (its source:
                                                         * native, a Grids pattern, a song row) and its length: 7/4 (3+2+2)
                                                         * needs no assumption of four beats. The native counter is only an event count */
        if (form == PF_DOOM)
            phase >>= 1;                                /* a slow front */
        m->last_step_count = s->step_count[lead];
    } else if (!s->playing) {
        phase = (s->now_ms / PF_STOP_PHASE_MS) & 15u;
    }
    energy = env;
    if (s->playing && pf_min_u(s->aggression, PF_LEVEL_MAX) / 4u > energy)
        energy = pf_min_u(s->aggression, PF_LEVEL_MAX) / 4u;   /* a restrained floor from AGGR, only while playing */
    seed = session_seed ^ PF_SEED_SALT;
    if (s->origin_known)
        seed ^= s->origin_seed ^ (s->mutation * UINT32_C(0x9e3779b9)) ^ ((uint32_t)s->algorithm * UINT32_C(0x85ebca6b));
    m->envelope = (uint8_t)env;
    m->phase = (uint8_t)phase;
    m->last_ms = s->now_ms;
    m->initialized = 1;

    out->visual_seed = pf_visual_hash(seed);
    out->form = form;
    out->palette = palette == PF_NEUTRAL ? PF_VOID : palette;  /* MANUAL rings use violet; other views keep neutral accents */
    out->phase = (uint8_t)phase;
    out->quality = effective <= PF_FULL ? effective : (uint8_t)PF_OFF;
    out->energy = out->quality == PF_OFF ? 0u : (uint8_t)energy;     /* OFF: the status only, no optional motion */
    out->density = (uint8_t)(s->origin_known ? pf_min_u(s->density, PF_LEVEL_MAX) : PF_IDLE_DENSITY);
    out->chaos = (uint8_t)(s->origin_known ? pf_min_u(s->chaos, PF_LEVEL_MAX) : PF_IDLE_CHAOS);
}
