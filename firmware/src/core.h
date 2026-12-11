/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE */
/* Drum machine core types: 8 drum tracks; each plays one drum model (1 or 2 voices) and an
 * optional sample layer, through Felucca's per-track DIST / INSERT / SLICER / sends (fx.c). */
#include <stdint.h>
#include "dm_state.h"
/* GRIND (grind/runtime.c): the portable rhythm engine published at the native cue boundary. Off by default: the
 * image, its RAM and its ISR are then exactly what they were. gm_touch() is called before a native step is
 * written by anything but the engine (the user, the editor, a tool, a load, live recording): it invalidates a
 * staged candidate made from the old pattern. gm_touch_isr() is the same from the audio ISR (no guard). */
#ifndef GRIND_NATIVE
#define GRIND_NATIVE 0
#endif
#if GRIND_NATIVE
static void gm_touch(void);
static void gm_macros_reset(void);
static volatile uint8_t gm_sink, gm_swell;      /* B3: master SINK / SWELL macro levels 0..100 (perform.c reads them, 0 = off; not stored) */
static volatile uint8_t gm_vary;                       /* A3: natural hit variation, 0..100 (0 = off; GRIND page, not stored) */
static void gm_touch_isr(void);
static void gm_ui_sync_sel(void);
static void gm_context_isr(void);
static void gm_runtime_stop(void);
static void gm_cue_native_wins_isr(void);
static int gm_runtime_commit(void);
static void gm_runtime_cancel(void);
static void be_events_changed_isr(uint32_t track, uint32_t step);   /* a parameter lock / motion event was added (IRQ off) */
#define gm_events_changed_isr(k, s) be_events_changed_isr(k, s)
#define be_base_edited(k, id) be_morph_base_edited((k), (id))   /* BE05: a manual edit of knob id of track k (SOUND MORPH's ON ends) */
#define be_rest_decl(v, k, id) int16_t v = motion_rest((k), (id))   /* BE05: the resting base of knob id before an edit overwrites it (motion.c) */
#define be_base_moved(v, k, id, nv) do { if ((v) != (int16_t)(nv)) be_morph_base_edited((k), (id)); } while (0)   /* ... ON ends only when the base really changed */
static uint8_t be_move;                                 /* BE06 T15: MOVE 0..200 (100 neutral); be_runtime.c holds it, lfo.c reads it per block */
int32_t be_scale_delta(int32_t delta, unsigned move);   /* grind/be_math.c: a modulation contribution scaled by MOVE (100: exact) */
static int ins_eff_type(uint32_t k);                    /* insert.c: the INSERT type track k runs unambiguously, -1 while another fades out */
static void be_sx_bump_isr(void);                      /* BE05 T14: the exported session state really changed (IRQ off, or in the ISR) */
static void be_sx_bump(void);                          /* ... the same from the main loop outside an IRQ guard */
static void be_sx_context_isr(void);                   /* ... the whole context was replaced (IRQ off, or in the ISR): a new epoch */
/* BE05 T14: change detection by an exact copy, never a hash (a collision would leave a stale token current). The snapshot
 * holds what track k's sound export reads (be_runtime.c be_sx_snap_take checks that it fits). */
typedef struct be_sx_snap_s be_sx_snap_t;                /* (complete below, once P_COUNT is known) */
static void be_sx_snap_take(be_sx_snap_t *s, uint32_t k);
static int be_sx_snap_differs(const be_sx_snap_t *s, uint32_t k);   /* 1: any byte of it is not what the copy holds */
static int be_sx_is_isr(uint32_t epoch, uint32_t rev);
static void be_sx_token_isr(uint32_t *epoch, uint32_t *rev);       /* ... the token itself (IRQ off, or in the ISR) */           /* 1: the token is current (IRQ off, or in the ISR) */
static uint32_t be_sx_epoch_isr(void);                          /* (its epoch alone: IRQ off, or in the ISR; the guard is not nestable) */
static int be_sx_current(uint32_t epoch, uint32_t rev);          /* (main loop: takes its own guard) */
static void be_sx_token(uint32_t *epoch, uint32_t *rev);       /* (the session token: epoch moves with a context change) */
static int be_sx_recipes_differ(void);                   /* (the live recipes against the ones kept for UNDO) */
#define be_sx_rest(k, id) (motion_param(id) ? motion_rest((k), (id)) : *motion_slot(&trk[k], (id)))   /* what the export reads: a knob motion can record rests in motion's base, any other in its own byte (the base is a stale copy of it) */
#define be_sx_rest_decl(v, k, id) int16_t v = be_sx_rest((k), (id))
#define be_sx_rest_chk_isr(v, k, id) do { if ((v) != be_sx_rest((k), (id))) be_sx_bump_isr(); } while (0)   /* a resting knob compared with its value before the write (be_rest_decl) */
#define be_sx_rest_chk(v, k, id) do { if ((v) != be_sx_rest((k), (id))) be_sx_bump(); } while (0)
#define be_sx_if_isr(cond) do { if (cond) be_sx_bump_isr(); } while (0)   /* a condition that exists only for the revision (IRQ off) */
#define be_lk_put(b, key, v, lock) lk_put_diff((b), (key), (v), (lock))   /* the lock bank's put: -1 full, 0 the bytes are as they were, 1 changed */
#define be_sx_chg_isr(r) do { if ((r) > 0) be_sx_bump_isr(); } while (0)  /* a bank edit's verdict (IRQ off) */
#define be_sx_n_isr(n) do { if ((n) > 0) be_sx_bump_isr(); } while (0)    /* events removed (IRQ off) */
#define be_sx_step_decl(v, s) step_t v = *(s)                              /* a step cell before ... */
#define be_sx_step_chk(v, s) do { if (memcmp(&(v), (s), sizeof(v))) be_sx_bump(); } while (0)   /* ... and after (the main loop outside a guard) */
#define be_sx_step_chk_isr(v, s) do { if (memcmp(&(v), (s), sizeof(v))) be_sx_bump_isr(); } while (0)   /* (IRQ off, or the ISR) */
#define be_sx_steps_decl(v, t) step_t v[NSTEP]; memcpy(v, (t)->step, sizeof v)                  /* a track's whole pattern before (a copy) ... */
#define be_sx_steps_chk(v, t) do { if (memcmp(v, (t)->step, sizeof v)) be_sx_bump(); } while (0)
#define be_sx_fp_decl(v, k) be_sx_snap_t v; be_sx_snap_take(&v, (k))      /* a compound writer: the track's exported sound before (a copy) ... */
#define be_sx_fp_chk_isr(v, k) do { if (be_sx_snap_differs(&v, (k))) be_sx_bump_isr(); } while (0)   /* ... and after (IRQ off) */
#define be_sx_fp_chk(v, k) do { if (be_sx_snap_differs(&v, (k))) be_sx_bump(); } while (0)           /* ... the main loop outside a guard */
/* the globals a session export reads: the stored ones (G_BPM .. G_DMODE) but not the readouts, the slot / name pickers and the GO buttons */
#define be_sx_global(id) ((id) < G_COUNT && ((id) >= 32u || !((((1u << G_MIDI) | (1u << G_INFO) | (1u << G_SLOT) | (1u << G_NAME) | (1u << G_LOAD) | (1u << G_SAVE) | (1u << G_CLRSEQ) | (1u << G_INITSND)) >> (id)) & 1u)))   /* (ids past 31 are all exported: the shift stays below the mask's width) */
#define be_sx_rh_hold(t, i) (be_rh_trk = (uint8_t)trk_index(t), be_rh_idx = (uint8_t)(i), be_rh_old = (t)->step[i])   /* rec_hit: the cell before a recorded hit ... */
#define be_sx_rh_chk() do { if (memcmp(&be_rh_old, &trk[be_rh_trk].step[be_rh_idx], sizeof be_rh_old)) be_sx_bump_isr(); } while (0)   /* ... and after the caller's own write too (IRQ off, or the ISR) */
#define be_sx_store16_isr(p, v) do { int16_t o_ = *(p); *(p) = (int16_t)(v); if (o_ != *(p)) be_sx_bump_isr(); } while (0)   /* ... the same in the ISR or with the IRQ off */
#define be_sx_store16(p, v) do { int16_t o_ = *(p); *(p) = (int16_t)(v); if (o_ != *(p)) be_sx_bump(); } while (0)   /* a global's store, bumped when it changed */
#define GM_TIMING_ID(id) ((id) == P_SLEN || (id) == P_SDIV || (id) == P_SSWING || (id) == P_SRC)
#define gm_touch_param(id) do { if (GM_TIMING_ID(id)) gm_touch(); } while (0)          /* LEN DIV SWG SRC */
#define gm_touch_param_isr(id) do { if (GM_TIMING_ID(id)) gm_touch_isr(); } while (0)
#else
#define gm_touch() ((void)0)
#define be_sx_bump_isr() ((void)0)
#define be_sx_bump() ((void)0)
#define be_sx_context_isr() ((void)0)
#define be_sx_rest_decl(v, k, id)
#define be_sx_rest_chk_isr(v, k, id) ((void)0)
#define be_sx_rest_chk(v, k, id) ((void)0)
#define be_sx_if_isr(cond) ((void)0)
#define be_lk_put(b, key, v, lock) lk_put((b), (key), (v), (lock))
#define be_sx_chg_isr(r) ((void)(r))
#define be_sx_n_isr(n) ((void)(n))
#define be_sx_step_decl(v, s)
#define be_sx_step_chk(v, s) ((void)0)
#define be_sx_step_chk_isr(v, s) ((void)0)
#define be_sx_steps_decl(v, t)
#define be_sx_steps_chk(v, t) ((void)0)
#define be_sx_fp_decl(v, k)
#define be_sx_fp_chk_isr(v, k) ((void)0)
#define be_sx_fp_chk(v, k) ((void)0)
#define be_sx_store16(p, v) (*(p) = (int16_t)(v))
#define be_sx_store16_isr(p, v) (*(p) = (int16_t)(v))
#define be_sx_recipes_differ() 0
#define be_sx_rh_hold(t, i) ((void)0)
#define be_sx_rh_chk() ((void)0)
#define gm_events_changed_isr(k, s) ((void)0)
#define be_base_edited(k, id) ((void)0)
#define be_rest_decl(v, k, id)
#define be_base_moved(v, k, id, nv) ((void)0)
#define gm_touch_isr() ((void)0)
#define gm_context_isr() ((void)0)
#define gm_touch_param(id) ((void)0)
#define gm_touch_param_isr(id) ((void)0)
#endif
#define NTRK 8                   /* drum tracks */
#define NPART NTRK               /* fx.c / slicer.c: every track is mixed the same way */
#define NDV 2                    /* voices per track; a model uses 1 or 2 */
#define NSTEP 64
#define HALF_FRAMES 256          /* I2S half buffer: 5.8 ms at 44.1 kHz */
#define UP_SLOTS 32u             /* user preset slots (storage layout; presets are off in M1) */

/* ------------------------------------------------------- parameters --- */
enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS, F_CTHR, F_CRAT, F_CATK, F_CREL, F_CMKUP, F_LRATE1, F_LRATE2, F_LDEST, F_LPHASE,
    F_NOTEO, F_RDECAY, F_FDEC, F_SRR, F_SLOT, F_LSLOT   /* SLOT: the SAMPLE model's (its SET), the LAYER's (LAYER SET) */
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;   /* F_ENUM */
    const char *unit;           /* F_INT / F_ENUM optional unit */
} param_desc_t;
#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

enum { LF_WAVE, LF_MODE, LF_RATE, LF_MORPH, LF_DEPTH, LF_DEST, LF_TRIG, LF_PHASE, LF_N };   /* an LFO's knobs */
enum { LW_SQUARE, LW_SAW, LW_RSAW, LW_SINE, LW_TRI, LW_SH, LW_WANDER, LW_EXPUP, LW_EXPDN, LW_RWALK, LW_COUNT };   /* LFO waves (lfo.c) */
enum { LM_SYNC, LM_HZ, LM_TIME };
enum { LT_FREE, LT_HIT, LT_PLAY };
enum { RS_OFF, RS_STRNG, RS_PIPE, RS_CHORD, RS_MODAL, RS_NMODEL };   /* RESON models (reson.c); MODAL: the modal core (phys_dsp.c) */
enum { FT_OFF, FT_LP, FT_BP, FT_HP, FT_NOTCH, FT_N };   /* FILTER types (filter.c) */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS,
#if GRIND_NATIVE
       IT_SINE,                                    /* BE04: the zero-centred sine folder (appended; native only) */
#endif
       IT_N };                                     /* INSERT types (insert.c; stored: append only) */
#define RS_NCHORD 20                                 /* CHORD types (reson.c RS_CHORD_IV, params.c N_RCHORD) */

enum {                          /* per-track parameters */
    P_MODEL,
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,   /* the model's: TUNE DECAY TONE CHAR + 4 extras */
    P_LEVEL, P_PAN, P_MUTE, P_CHOKE, P_NOTE,
    P_DIST, P_CHOR, P_DLY, P_REV,
    P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH,
    P_SLEN, P_SDIV, P_SSWING,
    P_LSET, P_LKEY, P_LLEVEL, P_LTUNE, P_LDEC,       /* sample layer */
    P_SRC,                       /* what the track plays: 0 its steps, 1..3 a Grids channel (kick, snare, hats) */
    P_DUCK,                      /* M3: the COMP source ducks this track */
    P_LFO1,                      /* LFO 1: LF_N knobs (lfo.c) */
    P_LFO2 = P_LFO1 + LF_N,      /* LFO 2 */
    P_RMODEL = P_LFO2 + LF_N,    /* RESON (reson.c): MODEL TUNE DECAY MIX, TONE STRCT POS */
    P_RTUNE, P_RDECAY, P_RMIX, P_RTONE, P_RSTRCT, P_RPOS,
    P_FTYPE, P_FCUT, P_FRESO, P_FENV, P_FDEC,   /* FILTER (filter.c): TYPE CUT RESO ENV DECAY */
    P_PRIO,                      /* 0 HIGH, 1 LOW: a LOW track's voice goes first (the voice cap, a CPU shed; FDRC) */
    P_LSRC1, P_LSRC2,            /* the LFO DEST slots (lfo.c LS_ID; FDRE): slot 1 / 2's SRC (0 LFO 1, 1 LFO 2); their
                                  * DEST / DEPTH are LFO 1's / LFO 2's own (P_LFO1 / P_LFO2 + LF_DEST, LF_DEPTH) */
    P_LS3SRC, P_LS3DEST, P_LS3DEPTH,   /* slot 3: SRC DEST DEPTH */
    P_LS4SRC, P_LS4DEST, P_LS4DEPTH,   /* slot 4 */
    P_RKEY,                      /* RESON KEYF (reson.c): how far the ring follows the hit's note from C4, 0..127 = 0..100 %.
                                  * Past the project's parameter block (FDRE fills its sector): stored in the steps' spare
                                  * byte (project.c) */
    P_SRR,                       /* SRR (insert.c): sample rate reduction before DIST, 0 off .. 127 (347 Hz) */
    P_ITYPE, P_IA, P_IB, P_IC, P_IMIX,   /* INSERT (insert.c, Skiff's from Felucca 1.5): TYPE, its A B C, MIX */
    P_SATK, P_SSUS, P_SREL, P_SLOOP,     /* the SAMPLE model's envelope and loop (dm_sample.c): ATK SUS REL LOOP, its
                                          * SOUND page 5/5. Stored past the project's xp (project.c xp2) */
    P_SPLAY,                     /* the SAMPLE model's PLAY (dm_sample.c): 0 KEY (as before), 1 CHOP (a hit's note picks
                                  * the set's sample); SOUND 4/5. project.c xp3 */
    P_SCUT,                      /* .. CUT: 0 OFF (as before: hits overlap), 1 ON (a hit cuts the sounding one); xp3 */
    P_COUNT
};
#if GRIND_NATIVE
struct be_sx_snap_s {                                    /* what track k's sound export reads (be_runtime.c): typed members, each read as its own type; the recipe and the endpoints as bytes (memcpy) */
    int16_t rest[P_COUNT];
    uint8_t act[20], ep[2][20], pos, on, pre_lo, pre_hi, pre_ed;
};
#endif
#define P_NSTORED P_RKEY         /* the parameters in a project's block (FDRE: P_MODEL .. P_LS4DEPTH) */

enum {                          /* global parameters */
    G_BPM, G_SWING, G_CLOCK,
    G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX,
    G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH,
    G_MIDI, G_SYNC, G_ROUTE, G_INFO,   /* G_MIDI: the USB state (shown); SYNC: MIDI clock out (SY_ bits, midi_out.c);
                                        * ROUT: MIDI in routing (RT_, seq.c midi_block); both stored, 0 before */
    G_SLOT, G_NAME, G_LOAD, G_SAVE,
    G_CLRSEQ, G_INITSND,
    G_DRCH,                      /* MIDI channel of the drum tracks, 1..16 */
    G_GMODE, G_GX, G_GY, G_GCHAOS,                   /* Grids (grids.c): MAP / EUCLID, the map point, chaos */
    G_GFILL1, G_GFILL2, G_GFILL3,                    /* fill per channel (kick, snare, hats) */
    G_GLEN1, G_GLEN2, G_GLEN3,                       /* Euclidean length per channel, 1..32 sixteenths */
    G_CSRC, G_CTHR, G_CRAT, G_CREL,                  /* COMP (comp.c): source track (0 off), threshold, ratio, release */
    G_CATK, G_CKNEE, G_CMKUP,                        /* attack, soft knee, makeup (127 = limiter) */
    G_CGHOST,                                        /* a muted / any source heard: CG_MUTE CG_KEEP CG_HIDE (fx.c) */
    G_RTYPE,                                         /* REVERB TYPE (fx.c): 0 ROOM, 1 SPRING (sound pack, FDR7), 2 HALL */
    G_DMODE,                                         /* DLY MODE (fx.c): 0 NORMAL, 1 PING-PONG. Past the project's
                                                      * globals (G_NSTORED): stored in its reserved byte rsv[0]
                                                      * (project.c; every earlier firmware wrote 0 there: NORMAL) */
    G_COUNT
};
#define G_NSTORED G_DMODE        /* the globals in a project's block (FDR7 .. FDRF: G_BPM .. G_RTYPE) */
enum { CG_MUTE, CG_KEEP, CG_HIDE };                 /* GHOST: muted = muted; muted still keys; never heard, keys */
enum { G_CLRALL = G_COUNT, G_INITALL, G_MUTEBAR, G_METRO, G_COPY, G_PASTE, G_THRU, G_QUANT };   /* TOOLS actions, the
                                                     * MUTE and METRO settings, COPY / PASTE of a slot (spec 2026-10-26),
                                                     * the THRU setting (midi_out.c), QUANT (seq.c rec_quant, spec
                                                     * 2026-10-31): shown like globals, not stored in projects */
#define SY_USB 1u                                   /* G_SYNC: the outputs the clock goes to (OFF 0, USB 1, BLE 2, BOTH 3) */
#define SY_BLE 2u
enum { RT_NOTE, RT_SEL, RT_TRACK };                 /* G_ROUTE: a note on CH plays the tracks with its NOTE; on CH, the
                                                     * selected track pitched from C4; channel 1..8 track 1..8, pitched */

/* ----------------------------------------------------------- voices --- */
typedef struct {                 /* sample playback state (eng_sample.c sample_next, dm_sample.c) */
    uint32_t ph[3];              /* ph[0] position, ph[1] fraction Q16 */
    int32_t s[8];                /* s[0] predictor, s[1] step index, s[2..3] interpolation, s[4] zone,
                                  * s[5] step Q16, s[6] tone state */
} voice_t;

typedef struct { int32_t a1, a2, a3, k; } dsvf_t;   /* dm_dsp.c: SVF with LP / BP / HP */

typedef struct {                 /* one drum voice; the fields' meaning is the model's */
    uint8_t active, vel;
    uint32_t age;                /* hit order (voice stealing) */
    uint32_t t;                  /* samples since the hit (models that need it) */
    uint32_t ph[3], inc[3];      /* oscillator phases and increments */
    int32_t env[3];              /* envelopes, Q24 (1 << 24 = full) */
    uint32_t k[3];               /* their per-sample factors, Q16 (DECAY_K) */
    dsvf_t c[2];                 /* filters */
    int32_t f[4];                /* filter states (2 per filter) */
    int32_t x[4];                /* model scratch: gains, amounts */
    int32_t rng;                 /* noise state, seeded per hit */
    int32_t last;                /* last sample added to the output (declick when cut) */
    voice_t sv;                  /* sample playback (SAMPLE model, layer) */
    dm_state_t ms;               /* M1-C model state (dm_state.h) */
} dvoice_t;

#if GRIND_NATIVE
typedef struct {                 /* a sample layer's voice (drum_core.c, dm_sample.c lay_render): what the SAMPLE decoder
                                  * needs of a dvoice_t (no model state, no LOOP) */
    uint8_t active, vel;
    uint32_t age;                /* hit order (voice stealing) */
    uint32_t k;                  /* the envelope's per-sample factor, Q16 (DECAY_K) */
    int32_t env;                 /* its envelope, Q24 */
    int32_t last;                /* last sample added to the output (declick when cut) */
    voice_t sv;                  /* sample playback */
} lvoice_t;

#endif
struct track;
typedef struct {
    const char *name;            /* <= 5 chars (UI value) */
    uint8_t voices;              /* 1 or 2 */
    uint8_t choke;               /* default choke group, 0 = none */
    param_desc_t edit[8];        /* P_E0..P_E7: TUNE DECAY TONE CHAR + 4 extras */
    void (*trigger)(struct track *t, dvoice_t *v);
    void (*render)(struct track *t, dvoice_t *v, int32_t *out, uint32_t n);
    uint8_t weight;              /* what a voice counts toward DRUM_MAXV: 0 / 1 = 1, 2 = a heavy model (M1-C) */
    void (*glide)(struct track *t, dvoice_t *v);         /* ACID: the voice moves to the track's note, no restart */
    void (*gate)(struct track *t, dvoice_t *v, int open); /* ACID: 0 = the gate closes (release) */
} dmodel_t;

/* ------------------------------------------------------------ track --- */
typedef struct {                 /* one sequencer step (4 B, stored as is); all zero = a plain step, off, at C4 */
    uint8_t on : 1, acc : 1;     /* hit; accent (velocity 127, else 96) */
    uint8_t slide : 1, tie : 1;  /* ACID: glide into the next note / hold the sounding note through this step */
    uint8_t rat : 2;             /* RATCH: hits - 1 (0..3) */
    uint8_t : 2;
    uint8_t cond;                /* PROB: 0 = 100 %, 1..20 = 0..95 %, 21 = 1-SHOT, 22..56 = A/B (params.c cond_*) */
    int8_t nt;                   /* NOTE - 60 (C4 = 0): a drum's transpose, ACID's note (NT_MIN..NT_MAX) */
    union {                      /* MICRO (spec 2026-10-31 §1): the hit moved by micro / 100 of a step, -50..+50 (seq.c
                                  * step_micro); the byte was the spare one (rsv, 0 before): its old name kept */
        int8_t micro;
        uint8_t rsv;
    };
} step_t;
#define MICRO_MAX 50
#define NT_MIN (-60)
#define NT_MAX 67
#define GATE_HELD 0xFFFFFFFFu     /* track_t.gate_n: the gate stays open, the next step decides (seq.c acid_step) */

typedef struct { uint32_t ph, sub; int32_t out, from, to; uint8_t fresh; } lfo_state_t;   /* lfo.c: phase, sub-phase,
                                                                           * outputs, restarted */

typedef struct {                 /* RESON runtime (reson.c): per line (STRNG / PIPE 1, CHORD 4) */
    uint32_t len[4];             /* the line's delay, Q8 samples (the loop filters' delay taken off) */
    int32_t g[4];                /* loop gain, Q15 (PIPE: negative) */
    int32_t lp[4], lr[4], apx[4], apy[4];   /* damping low-pass and its step's remainder; the all-pass' x, y[n-1] */
    int32_t k, a;                /* damping coefficient (Q15), all-pass coefficient (Q15, <= 0) */
    uint16_t tap[4];             /* POS: the second pickup tap (0 = none) */
    uint16_t w, seg, quiet, peak;   /* write position, segment length, quiet blocks, last block's line peak */
    uint8_t ns, model, ring, kill;  /* lines, the model running, ringing, fade out this block */
    uint8_t hold;                /* after a cut: no input until the track's next hit (its declick tail excites nothing) */
    int8_t knt;                  /* KEYF: the last hit's note (offset from C4) */
    int32_t kq;                  /* KEYF: the pitch offset playing, 1/256 semitone (glides to knt x KEYF while it rings) */
} reson_t;

typedef struct track {
    int16_t p[P_COUNT];
    uint8_t model;               /* model the voices were started with (a change cuts them) */
    dvoice_t v[NDV];             /* model voices */
#if GRIND_NATIVE
    lvoice_t lv[NDV];            /* sample-layer voices */
#else
    dvoice_t lv[NDV];            /* sample-layer voices */
#endif
    int32_t dtail;               /* declick: last output of cut voices, decaying */
    /* sequencer */
    step_t step[NSTEP];
    int8_t nt;                   /* the playing note's offset from C4 (the step's, 0 for MIDI, keys): models read TUNE through dm_tune */
    uint32_t gate_n;             /* ACID: samples until its gate closes, GATE_HELD while the next step decides, 0 closed */
    uint8_t slide_in;            /* ACID: the previous step slides into this one */
    int8_t rat_nt;               /* RATCH: the roll's note (a live hit between its hits leaves it) */
    int8_t key_nt;               /* the note KEYS played or recorded last on this track (0 = C4): a new step's (§2) */
    uint32_t seq_pos;            /* samples into the current step */
    uint16_t seq_idx;
    uint32_t seq_cnt;            /* steps played since PLAY: swing pairs follow it, so any length stays on the bar */
    uint8_t seq_rem;             /* the step length's remainder carried to the next step (seq.c div_period) */
    uint8_t seq_par;             /* the swing pairs' phase: a song's row keeps them on the bar (song.c) */
    uint8_t rskip, rskip_idx;    /* live recording put a hit into the step about to play: skip it once */
    uint32_t rng;                /* PROB: the track's random sequence (LCG), seeded at PLAY */
    uint32_t rat_len;            /* RATCH: the playing roll's step length (samples) */
    uint8_t rat_n, rat_k, rat_vel;   /* its hits, the next hit, their velocity; rat_n 0 = no roll */
    int32_t rat_off;             /* MICRO: where the roll's first hit was, in the playing step's samples (0 unnudged;
                                  * an early hit's < 0 once its own step plays) */
    uint8_t mic, mic_idx;        /* MICRO (seq.c): MIC_DUE the playing step's late hit is to come, MIC_EARLY step
                                  * mic_idx's early hit has played (the step before it playing) */
    uint16_t gfade;              /* M3 ghost key: how silenced the COMP source's sound is (0 heard .. 32767 muted) */
    lfo_state_t lfo[2];          /* LFO 1 / 2 runtime (lfo.c) */
    reson_t rs;                  /* RESON runtime (reson.c) */
    int32_t rfine;               /* RESON fine pitch from the LFOs (R.TUN), 1/256 semitone (lfo.c) */
    uint32_t lrng;               /* random generator of S&H / WANDER / RWALK, reseeded at PLAY */
    uint8_t lon, lnum, lpid[4];  /* the LFOs on (bit l), the knobs written this block (at most the 4 DEST slots'), which */
    int16_t lsave[4], lval[4];   /* their set values (restored at the end of the block), the modulated values */
    /* mix runtime (fx.c) */
    int32_t peak;
    int32_t dist_hp, dist_lp1, dist_lp2;   /* DIST insert state */
    uint8_t tail;                /* blocks to mix after the last voice (the DIST tail) */
    int32_t fs[2];               /* FILTER (filter.c): the SVF's states */
    int32_t fenv;                /* its envelope, Q24 (a hit: 1 << 24) */
    uint8_t fvel, fmode, fring;  /* the hit's velocity, the TYPE running (a change: from silence), ringing */
    int32_t srr_h, srr_a;        /* SRR (insert.c track_srr): the held sample, what is left of it (Q8 samples) */
    int32_t wow;                 /* ACID: the accent smoother, Q24 (accented notes charge it, track_render decays it
                                  * every block: it carries over consecutive accents, as the 303's) */
    uint16_t pre;                /* presets.c: the preset id the voice was loaded from (PRE_NONE: none; projects: FDRD) */
    uint8_t pre_ed;              /* .. a SOUND knob moved since (preset_touch) */
} track_t;
#if GRIND_NATIVE
/* BE02: the timbre contour at an FM hit (grind/be_runtime.c, which is included last): the hit context a sequenced step
 * sets around its drum_play, and the FM knobs fm_trigger reads (the track's own array when no contour applies) */
static void be_hit_ctx(track_t *t, int first);
static void be_hit_end(void);
static const int16_t *be_fm_params(const track_t *t, int16_t *buf);
static uint32_t be_fm_brutal(const track_t *t);          /* BE03: 1 << 16 | MODE << 8 | BRUT latched at the hit, 0 = legacy */
static void be_model_changed(track_t *t, uint32_t model);
static void be_morph_clear(uint32_t k);                 /* BE05: forward (be_model_changed calls it before the state API) */
static void be_morph_base_edited(uint32_t k, uint32_t id);
static void be_brutal_reset(track_t *t);                 /* BE03: a committed preset load: MODE / BRUT back to OFF / 0, the rest of the recipe kept */
#endif

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t rec;                 /* live recording armed: bit per track */
    uint8_t sel;                 /* selected track 0..NTRK-1: keys, pages, editor */
    int8_t octave;               /* KEYS: the keyboard's octave, -2..+2 (OCT- / OCT+), never stored */
    uint32_t tick;               /* blocks since play */
    uint32_t cpu_q8;             /* audio ISR load, 1/256 */
    uint32_t cpu_rem;            /* its average's remainder (audio.c) */
    uint32_t sheds;              /* overload sheds (audio.c shed_voice): the top bar's CPU icon (ui_draw.c) */
    uint32_t master_q12;
    int32_t batt_raw;            /* smoothed ADC ch3 (battery divider), 0 = not read yet */
    int16_t act[6];              /* TOOLS action knobs CLR* INIT* (G_CLRALL ..): GO buttons, never stored; MUTE: a
                                  * copy of settings.mutebar; METRO: of fx_metro; THRU: of midi_thru; QUANT: of
                                  * rec_quant */
    uint8_t mute_q;              /* mutes to flip on the next bar (bit per track; seq.c) */
    uint8_t solo;                /* SOLO (the SMC-Mixer): bit per track, runtime only (trk_silent) */
    uint8_t lfo_in;              /* lfo.c: inside an audio block, between lfo_apply and lfo_restore */
    uint8_t lslot;               /* the LFO DEST page's slot 0..3 (KNOB 1): screen state, never stored */
} song_t;
#if GRIND_NATIVE
#define PF_SEQ_AUDITION 4u     /* song.seq_mode on the PIXEL FORGE page (ui.c seq_mode_now): the pads sound, record nothing */
/* PIXEL FORGE owns the plain pads: published by the UI with the page itself (not with the transient PERFORM overlay), so the audio
 * block that sees FX already let go still treats a pad as an audition; leaving the page takes effect when the audio block has handled the
 * keys once (a pad edge still pending is the page's: nothing is recorded, however many polls ran before that block) */
static volatile uint8_t pf_audit, pf_audit_grace;
static volatile uint32_t pf_ui_late;                     /* pad edges still pending for the UI when PIXEL FORGE was left: the page's, not the next page's */
static volatile uint32_t pf_audit_notes;                 /* the keys as the poll that left PIXEL FORGE saw them: a pad edge on top of them is new */
#endif

static track_t trk[NTRK];
static song_t song;
#define TSEL (&trk[song.sel])    /* the selected track */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */
/* boot-loop guard (main.c): two boots in a row that die in the first 30 s -> UBOOT */
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
