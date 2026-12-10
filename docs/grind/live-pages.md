# GRIND pages (ARP, then ARP again)

Ten GRIND pages (numbered 1-10 here; on the screen the footer counts the whole ARP family, so they read 3/12 to 12/12 in Preview .21 and on main (3/11 to 11/11 in Preview .19, before the MORPH page) after the two GRIDS pages): nine with knobs and PIXEL FORGE, without knobs (below), in the GRIDS family, `SC_GRIND` scope (firmware/src/grind/ui.c, pages.c). Values live in `gm_v[]` and are not
all stored: only STYLE and WHEN are (the settings word).

| # | Knobs 1..4 | Notes |
|---|---|---|
| 1 | STYLE, AGGR, DENS, CHAOS | a style turn loads that style's factory controls |
| 2 | HUMAN, MUT, WHEN, KIT | |
| 3 | KEEP, UNDO, FREE, VARY | VARY 0..100: velocity swing per generated hit, up to +-8 at 100 (seq.c `hv_vel`, grind/hit_variation.h). Deterministic per PLAY (track, step count, roll ordinal). 0 = the exact old sound. It is a playback feel: it varies every ordinary drum step and its ratchets, hand-programmed and KEEP steps included (the firmware does not record which steps GRIND wrote). ACID/gated tracks (and their rolls), manual hits and MIDI are not varied. Not stored. |
| 4 | SINK, SWELL, CUT, MOVE | LIVE macros, see below: each macro's name and value large over a full-width bar, with a hint line; MOVE (BE06, in Preview .21) is shown as `MOVE ALL nnn%` |
| 5 | STYLE (browser), BANK, APPLY | looks at a style with a live preview; nothing changes until APPLY; leaving the page cancels |
| 6 | RHY, TIME, TMBR, MUT | LOCKS: the graph is a matrix of the eight tracks by the three layers (a filled cell: that layer is locked from MUT; the selected track's letter underlined) |

| 7 | CURV, AMT, SPAN, TARG | TIMBRE (BE02): the selected FM track's contour recipe; the graph is one bar per step of one SPAN pass from `be_contour` (up raises, down cuts the TARG knob). A track on another model says `FM ONLY` and keeps no recipe. Edits are live and never touch a step or timing byte; MOTION and PLOCK values keep priority at the hit |
| 8 | MODE, BRUT, TUNE, DEC | BRUTAL (BE03): the selected generic-FM track's percussion mode (OFF, METAL, GROWL, CHAOS, NOISE) and intensity 0..127. MODE and BRUT are session state in RAM (no saved project format; the session export is BE05/T14, see the MORPH page row) and are latched into each voice at its hit: a ringing voice keeps its mode, the next hit takes the new one. OFF or BRUT 0 is exactly the legacy FM voice. TUNE and DEC are the track's own FM TUNE and DECAY (normal edit path; a held step locks them). Another model says `FM ONLY`. A project, slot or variation switch, a model change to another voice and a committed preset load reset MODE and BRUT |
| 9 | POS, CAP A, CAP B, MORPH | SOUND MORPH (BE05 T12/T13): the selected generic-FM track's hit-wise morph between two captured sounds; the graph shows the state in words and A .. B with the POS marker. CAP A and CAP B (right detent) capture the track's FM sound, POS 0..100 places the next hit, MORPH switches it on (it needs two compatible endpoints: `MODEL MISMATCH`, `FM ONLY`, `CAP A AND B` say what is missing). A sounding voice keeps the values it started with; a POS turn is heard from the next step or roll, a roll under way keeps its latched POS only while the pair stays compatible (a later hit may use new endpoints or automation, and a recapture that breaks compatibility ends the morph for the rest of the roll; the TIMBRE contour, automation, locks and LFOs still apply). Session RAM state, exported only through the editor's session transfer (BE_GET/BE_SET, 576-byte BEV1 record); not saved in a project, and lost (layer locks stay) on a project load or a cue's pattern or variation switch even while powered: export the session first; returning to the former slot does not restore it. |
| 10 | none | PIXEL FORGE: the visualizer, see below |

## PIXEL FORGE (GRIND page 10, footer 12/12, after MORPH)

A read-only page (`GR_PIXEL`, no knob column, `pixel_ui.c`, `pixel_*.c`): a 160 x 128 px picture below the label, drawn from the committed style (the form and palette of the live pattern's origin, NEUTRAL when no style made the pattern), the transport phase and the tracks' peaks. Nothing it does reaches the music.

- **Panel.** K1..K4, PRESETS, REC and ENV do nothing here (KEYS and ENV keep their state for when the page is left). The pads play the tracks but never record, also with REC armed (`song.seq_mode` 4, `PF_SEQ_AUDITION`; a hit through `drum_hit`, not `input_hit`). FX, GLO, SEQ, SAVE, PLAY, the menu and navigation work as everywhere; HOME leaves.
- **Drawing.** The picture is 16 x 16 cells of 10 x 8 px (`PF_CELL_W`, `PF_CELL_H` in `ui.c`), drawn as 128 two-cell tiles through the existing LCD windows; the page caches the palette index of each cell and sends only the cells that changed (`pixel_ui.c`, `PF_TILES`). Each send takes its pixels from a budget; the grants per quality level are in `pixel_ui.c`, not repeated here. A sweep keeps one scene, so the picture changes tile by tile; a spent budget, a popup or message, the page's dissolve, a repaint of the strip or a quality change pauses or restarts it. The label, frame and hint are the page's own drawing and never wait.
- **Quality.** MENU > MOTION (OFF, REDUCED, FULL; FULL at power-on and after RESET TO DEFAULT; RAM only, not saved). The effective quality can only be lower: 70 % audio load (`song.cpu_q8` 180) gives REDUCED, a shed or 85 % (218) gives OFF at once, one step back up after 2 s below 60 %, never above the chosen one. A draw that takes more than 3 ms of the UI loop also lowers it one step, and an encoder turn waiting at the draw holds the tiles. These are starting values, not measured limits. OFF clears the picture once and sends nothing more.
- **Menu.** The system menu has 13 rows with GRIND_NATIVE: the list scrolls past 12 (the cursor row is always shown), the stock build keeps its 12.
- **State.** Static RAM measured from the native build: +84 B at the renderer step (see `pixel-forge-baseline.md`).

Colour and motion (GRIND_NATIVE only): the KEEP matrix, the LOCKS matrix and the macro bars use the roles' colours (the
selected track's row on the step pages as before). While the song plays, pages 1, 2 and 3 show a playhead per track:
a frame around the step on the knobs' preview, a bar under the step on the KEEP matrix, each with a trail: the step just
played is drawn dithered, the one before it (preview only) by its corners. Both redraw only when a track steps.

A GRIND page appears in a dissolve: drawn whole, kept only where a 4 x 4 Bayer matrix has reached, over seven pictures. Each picture is painted in three strips of 40 rows on consecutive frames (at most 9,600 px a frame) and
costs one window of the optional pixel budget; with no free window for three tries, or under load, the final graph comes at
once. Painting is therefore slower than the old whole-graph redraws: about one second of frames in FULL (REDUCED: two pictures). It follows a page change or HOME to a page; two bytes of state (`gx_page`, `gx_trans`).

### Walkthroughs (PIXEL FORGE, host-tested; not yet tried on a device)
1. **Open it.** Press ARP (or turn SELECT) until the footer reads `12/12` PIXEL FORGE. Press PLAY: the picture and the eight track indicators move with the pattern. Change the style on page 1 (STYLE) or the STYLE browser: the form and palette follow the committed style, not a preview.
2. **Pads.** Stop the transport and strike a pad: the track sounds and its indicator reacts. With a track armed and the transport running, nothing is recorded on this page; leaving it does not record a pad struck in the same moment.
3. **Quality.** Hold HOME for the system menu, choose MOTION, then OFF, REDUCED or FULL. FULL is the default after every power-up; a power cycle or RESET TO DEFAULT returns to it, nothing is saved. A high audio load lowers the quality by itself (REDUCED at 70 %, OFF at a shed or 85 %); OFF removes the art and the track row, the page's text stays.
4. **Preview versus live.** The STYLE browser (page 5) shows a preview of a style with its own eight-role picture; PIXEL FORGE shows the committed pattern only.
5. **Mutations.** After a committed change the touched cells are marked on the KEEP and LOCKS pages (marks follow the page's own acceptance rows in `pixel-forge-acceptance.md`); a timing-only commit has no cue (a known gap).
6. **Boot.** After SYSTEM WAKE the startup presentation runs about one second. Any key, encoder turn, dialog or recovery path ends it and acts as without it.

## STYLE browser (page 5)
STYLE (browse) picks one of the 23 entries, BANK scrolls the 16-step view of longer patterns. The preview is made by the
same path as a real request (`gm_runtime_make`: live pattern as base, KEEP respected) and shown as eight roles with
accents, ratchets and KEEP marks. It shows PREVIEW WAITS while a request is staged (KEEP DOES NOT FIT or NO PREVIEW when it cannot be made) and is regenerated when the pattern is edited.
APPLY is exactly a STYLE turn (stopped: now; playing: staged for the WHEN boundary).

## 7/4 (entry 23, MATH)
Technical on a 3+2+2 seven-quarter bar; see CHANGELOG. Style ids, saved bytes and golden patterns are unchanged.

## LIVE macros (page 4)
- **SINK** 0..100: the master sinks toward a lowpass. It drives perform.c's existing FILTER macro (LPF end): SINK replaces an HPF knob and any weaker LPF knob, a stronger LPF knob stays. 0: the normal sound.
- **SWELL** 0..100: more of the mix into the delay and reverb sends (the THROW macro), smoothed. No gain jump.
- **CUT**: a performance stop. Stops the transport (a queued cue is dropped), cuts every track's voices, cancels a staged
  or waiting GRIND change. The delay and reverb tails ring out. A later PLAY is an ordinary PLAY. It is not a recovery.
  Limits: on an FM-Link follower the leader's transport keeps driving the pattern, so CUT only silences the current voices; a REPEAT STEP button held (MIDI) keeps repeating after CUT, as after an ordinary STOP.
  With SINK and SWELL at 0 the output is bit-identical to a firmware without them. The levels are not stored; they reset on power-up and on TOOLS INIT.
- **MOVE** 0..200 % (BE06 T15/T16, `GRIND_NATIVE` only, in Preview .21; host tests only, device unmeasured): one value for ALL tracks
  (`be_move`, be_runtime.c; the knob `GU_MOVE` only proxies it through `be_move_set`). It scales the summed LFO contribution of a
  positive allowlist (`lfo_move_ok`, lfo.c) before the clamp around the set value: the generic FM model's TUNE, DECAY, INDEX,
  MDEC, SWEEP, FBK (not RATIO, VEL), LEVEL, PAN, the resonator's DECAY, MIX, TONE, POS, R.TUN fine pitch and STRCT on
  STRNG/PIPE/MODAL only, filter CUT/RESO, SRR, DST/CHO/DLY/REV, the INSERT's MIX and its A/B/C by the effective type (drives,
  swept types, SINE; CRUSH only C; none while OFF or while another type fades out), and the TIMBRE contour delta at the FM hit.
  100 is the original arithmetic; 0 leaves the set value and does not mute the source; LFO phase, rate, depth and random state
  never depend on MOVE. Every other route (VARY, SINK, SWELL, CUT, gate/velocity, clock/micro/swing, LFO speed/phase, discrete
  choices) is unchanged at any MOVE, 0 included. Not stored in a project (a save is byte-identical at any MOVE); back to 100 on
  boot, INIT ALL, a project load and a cue's pattern switch. The session record BEV1 carries it (header byte 10; editor
  capability 0x800, protocol minor 7, see `web/EDITOR_PROTOCOL.md`).

## Not built (RAM)
At 95,160 of 98,304 B app RAM (CI, PR #15) there are 3,144 B free. ANCHOR/RETURN and COMPARE (about 2.2 KB), Scene Morph
(depends on ANCHOR) and Tape (an 8 KB ring) were not built; AM and Phone and the per-style preferences (A2) were not built either.
