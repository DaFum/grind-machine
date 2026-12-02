/* SPDX-License-Identifier: GPL-3.0-only */
/* PIXEL FORGE: the portable visual core (pure C99: no firmware header, heap, float or musical RNG). A logical 16 x 16
 * grid of palette indices (0 background, 1..5 colour) per scene; the UI draws rectangles from it. Visual state only:
 * nothing here reads or changes a pattern, a seed of the rhythm engine or the audio. Docs: PIXEL FORGE design, 4.1. */
#ifndef GRIND_PIXEL_H
#define GRIND_PIXEL_H
#include <stdint.h>

#define PF_ROLES 8u
#define PF_LEVEL_MAX 100u
#define PF_GRID 16u
#define PF_PALETTE_LEVELS 6u /* 0 is background; 1..5 are color */
#define PF_TILE 16u
#define PF_FULL_PIXELS 1024u /* initial, calibrate from PF00 */
#define PF_REDUCED_PIXELS 256u
#define PF_FULL_MS 67u
#define PF_REDUCED_MS 150u

typedef enum { PF_OFF = 0, PF_REDUCED = 1, PF_FULL = 2 } pf_profile;
typedef enum {
    PF_BLAST, PF_FRACTURE, PF_CHAOTIC, PF_VOID_RINGS,
    PF_MATH, PF_GLITCH, PF_DOOM, PF_SCAN, PF_FORM_COUNT
} pf_form;
typedef enum {
    PF_INFERNO, PF_BLOOD, PF_TOXIC, PF_IMPACT,
    PF_CIRCUIT, PF_VOID, PF_GLITCH_PAL, PF_NEUTRAL, PF_PAL_COUNT
} pf_palette;

typedef struct {
    uint32_t now_ms, origin_seed, mutation, native_revision, commits;
    uint16_t bpm, cpu_q8;
    uint32_t sheds;
    uint8_t origin_known, algorithm, grid_num, grid_den;
    uint8_t playing, aggression, density, chaos;
    uint8_t peak[PF_ROLES], step[PF_ROLES], length[PF_ROLES];
    uint32_t step_count[PF_ROLES];
} pf_snapshot;

typedef struct {
    uint32_t visual_seed;
    uint8_t form, palette, phase, energy, density, chaos, quality;
    uint8_t accent_role; /* 0..7; 0xff = no dominant role */
} pf_scene;

typedef struct {
    uint32_t last_ms, last_step_count;
    uint8_t phase, envelope, initialized, decay_rem;   /* decay_rem: ms of an unfinished decay step, kept across calls */
} pf_motion;

typedef struct {
    uint32_t last_sheds, low_since_ms, last_overload_ms;
    uint32_t window_ms;
    uint16_t pixels_left;
    uint8_t requested, effective, low_valid, initialized, due;
} pf_budget;

uint32_t pf_visual_hash(uint32_t x);
uint16_t pf_rgb565(uint8_t r, uint8_t g, uint8_t b);
uint16_t pf_palette_color(uint8_t palette, uint8_t index, uint16_t bg);
void pf_style_map(uint8_t known, uint8_t algorithm, uint8_t num,
                  uint8_t den, uint8_t *form, uint8_t *palette);
uint8_t pf_cell(const pf_scene *scene, uint8_t x, uint8_t y);
void pf_motion_reset(pf_motion *m);
void pf_scene_sample(pf_motion *m, const pf_snapshot *s, uint32_t session_seed,
                     uint8_t effective, pf_scene *out);
void pf_budget_reset(pf_budget *b, uint32_t now, uint32_t sheds);
void pf_budget_request(pf_budget *b, uint8_t requested);
void pf_budget_tick(pf_budget *b, uint32_t now, uint16_t cpu_q8,
                    uint32_t sheds, uint8_t blocked);
int pf_budget_take(pf_budget *b, uint16_t pixels);
/* like take, but an item larger than the grant may go alone in a window nothing was taken from (the window is then spent) */
int pf_budget_take_one(pf_budget *b, uint16_t pixels);
/* a measured draw overrun (the UI's own timing): one step lower, the quiet time for a recovery starts over */
void pf_budget_overrun(pf_budget *b, uint32_t now);
#endif
