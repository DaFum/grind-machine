# PIXEL FORGE: acceptance coverage (PF03, in progress)

## PF03 – Visual Refinement & Input Polish

The 9/9 page uses a fixed charcoal field, a compact title and status band, and eight track peak indicators. The firmware header and footer retain BPM, transport, selected track, and page number. Art occupies 160 × 128 px, compared with 128 × 80 px before this refinement. Eight higher-contrast RGB565 ramps use geometry, musical phase and energy for their shading. Pattern provenance and the phase and peak sources are unchanged. The Visualizer pad route remains audition-only.

The MANUAL rings and their track indicators use the violet VOID palette. A fresh GRIND build and RESET TO DEFAULT select RED INV. The GRIND browser simulator upgrades legacy RED settings records to RED INV at startup. **This is a deliberate product decision (owner, 2026-12-02):** an old record cannot tell a RED that was chosen on purpose from the former default (both are stored alike, and the missing marker only says the record is old), so every legacy RED becomes RED INV once and the old RED stays selectable. Other stored colors and a RED choice saved after the upgrade take precedence; project, zoom and the other settings are kept. Hardware persistence and `GRIND_NATIVE=0` are untouched.

[LCD before PF03](pixel-forge/stop-before.png) · [LCD with VOID RINGS and RED INV](pixel-forge/stop-red-inv.png)

The renderer freezes a scene for each sweep and retains the two last-sent palette indices per tile in one byte. It transfers only changed cells in 80 or 160 px LCD windows, within the existing FULL and REDUCED pixel grants. Entering the page uses the existing Bayer order to reveal dirty tiles over its static field. Profile or style changes can start a fresh sweep against the recorded cells. Palette changes clear obsolete colors. Required background and popup repairs use the existing clipped regions. Buttons, pad edges and encoder detents waiting for processing take priority over optional windows.

In the browser simulator, a touch hold on HOME releases at the end of the gesture, so SELECT and KNOB 1 can act as soon as the menu opens and HOME is released. The mobile Chromium smoke uses real touch for release and cancellation, and independently injects a capture-loss event into a real held touch. It verifies both menu controls via the firmware LCD and still checks FX touch latching.

### Transfer measurements

The Windows host harness counted pixels and windows issued to `lcd_fill` and `lcd_blit`. Both sides used the same MANUAL pattern and profile and the same virtual 70 ms step. The steady-state runs counted 160 UI frames following an 80-frame warm-up. These counts include normal header and footer updates. The first-appearance rows count the optional art and track row from an empty field until the first complete sweep. The baseline was `ce8e8f8`.

| Workload | RGB565 pixels before → after | LCD windows before → after |
|---|---:|---:|
| FULL, STOP, first complete sweep | 10,432 → 4,736 | 41 → 41 |
| REDUCED, STOP, first complete sweep | 10,432 → 4,736 | 41 → 29 |
| FULL, STOP, steady state | 163,840 → 118,080 | 640 → 922 |
| FULL, PLAY, steady state | 149,704 → 69,256 | 600 → 397 |
| REDUCED, STOP, steady state | 13,568 → 8,480 | 53 → 53 |
| REDUCED, PLAY, steady state | 13,576 → 9,448 | 55 → 55 |

The first sweep completed in 11 → 6 harness calls in FULL and 121 → 85 in REDUCED. FULL/STOP delivered fewer pixels through more windows during continuous animation. Window setup time, UI input latency, audio deadlines and actual animation cadence need FM-1 measurements.

### Resource and validation evidence

The renderer adds 128 bytes of packed cell indices and removes one 4-byte signature. It reuses the existing canvas, pool and audio buffers. The pre-change merge revision `c8e0021` measured 86,116 B of app RAM, 322,580 B of pool, and 450,384 B of app flash. A fresh native link and target-image comparison require the pinned JieLi toolchain and AC79 SDK. Stack high-water, bus transfer time and audio deadlines require an FM-1. [Pre-change native CI run](https://github.com/DaFum/grind-machine/actions/runs/46578959123)

The GRIND host suite passed in a checkout with the committed LF golden vectors. Boot, UI, editor-pattern and simulator host tests passed in both firmware variants. The edit-site audit passed. Both WASM glue runs and the simulator site and Playbook tests passed. Chromium smoke passed for standalone Native0, standalone Native1 and Native1 assembled with the test-only package.

The local historical frozen-file check skipped because `frozen-base-11` is absent from the checkout. The PF03 diff touches no protected file.

The local WASM builds used Zig with WASI because the Windows host lacks the pinned Emscripten Docker environment. The stripped Native0 WASM binaries before and after the firmware changes have the same SHA-256, `fa118e0873459f18c11a01d0d1ad9b6b337efb1c614b3cdc25f5bf11772b8493`. Browser LCD captures cover STOP, PLAY and a live pad hit. Host LCD captures cover all eight palettes, all eight forms and all six system themes. Evidence is under `build/pf03-evidence/`.

Coverage of design section 7 ("Unified UI Motion", 15 rows including NAVIGATION) by code and test. Read it with [pixel-forge-baseline.md](pixel-forge-baseline.md) (resources) and [live-pages.md](live-pages.md) (what the pages do). Evidence here is host-test evidence on a Linux x86-64 build (`tests/grind/test_pixel_ui.c`, `test_pixel_feedback.c`); it is not device evidence. **No screenshots were taken**: the host tests compare framebuffer contents pixel by pixel instead, so there are no `build/ui_shots` files for PIXEL FORGE. Nothing here qualifies the firmware on hardware.

How an accent is tested: the view is drawn twice from the same state, FULL and OFF, and (for REDUCED) a third time. The pictures may differ only inside the accent's own rectangle, must differ there, must match the expected cells (computed from the data, not from the accent code), and must not differ at all once the cause is gone or in OFF. The frame's two edge columns are ignored: their colour follows the UI clock.

| # | View | Code anchor | What is drawn, from which data | Test (`tests/grind/test_pixel_ui.c`) | REDUCED | Status |
|---|---|---|---|---|---|---|
| 1 | HOME | `ui_draw.c` `scope_paint` -> `pixel_ui.c` `pf_fx_home` | a row of up to 8 cells top right of the scope band, as many as the HOME level meter (`ui.lev_m`) says, in the style's palette | `fx_home_tracks_pads` (position), `exact_views` (cell count, colour) | half the cells, one colour | covered |
| 2 | TRACKS | `ui_draw.c` `mix_row` meter mark | the existing 1 px peak mark in the style's palette (level from `mx.meter`) | `fx_home_tracks_pads`, `nothing_cases` (a muted track keeps no accent) | one colour, no gradient | covered |
| 3 | PADS | `ui_draw.c` `draw_pads` meter bar | a 2 px tip at the meter's end in the palette | `fx_home_tracks_pads`, `exact_views` | 1 px tip, one colour | covered |
| 4 | STEP / PATTERN | `ui_draw.c` `graph_steps` -> `pf_fx_step_changed` | a 2 x 2 dot above each step the last commit changed (undo copy against the live step) | `exact_views` (exact steps, colour) | 1 x 1 dot | covered. Not tested: the Grids-source skip (code only) |
| 5 | GENERATE | `ui_draw.c` `graph_grind_preview` (live) | a corner mark on the preview steps the commit changed | `exact_views`, `nothing_cases` (rejected / locked / TMBR-only request, edit or undo before the look: none) | 1 x 1 | covered |
| 6 | HUMAN / MUT | the same function as 5 | the same marks, from the real commit mark (`pf_ui_feedback_poll`) | the commit mark itself: `test_pixel_feedback.c`; the view: as 5 | as 5 | covered for the style commit. **Unverified**: a MUT request kind specifically at view level (same code path, no separate test) |
| 7 | STYLE BROWSER | `ui_draw.c` `graph_grind_preview` (browse) -> `pf_fx_color_of` | the browsed style's palette as a 1 px line under a valid preview only | `fx_style`, `profile_follows` (OFF removes it at once; the live palette is read before and after) | up to level 3 | covered. **Unverified**: `PV_READY` with a stale index, leaving the browser |
| 8 | KEEP | `ui_draw.c` `graph_grind_keep` -> `pf_fx_keep` | the step whose keep bit just changed (frame-to-frame mask, 250 ms) | `exact_views` (exactly the two toggled steps) | 2 x 2 | covered |
| 9 | LOCKS | `ui_draw.c` `graph_grind_locks` -> `pf_fx_lock` | a bar in a cell whose lock just changed, or in the layer cell a commit really changed | `exact_views` (lock toggle), `fx_matrix_gaps` (layer commit: exactly its track and layer) | 1 px thick | covered. TMBR-only: refused before any commit, `nothing_cases` |
| 10 | SOUND (model, layer) | `pixel_ui.c` `pf_strip_frame` (kind 1) | a 64 x 4 px strip above the graph: the selected track's smoothed peak as cells that alternate in height | `fx_sound_fx_lfo` (model page: exact cells), `fx_matrix_gaps` (layer page) | at most 4 cells | covered |
| 11 | FX (filter, sends, insert, slicer, reson) | `pixel_ui.c` `pf_strip_frame` (kind 2) | the same strip as a flow (cells fill from the right, one runs along), only while the effect is on for the track (TYPE, MIX, MODEL, SLCR, a send > 0) | `fx_sound_fx_lfo` (filter on / off), `fx_matrix_gaps` (insert, reson, slicer, FX sends) | at most 4 cells | covered. The level is the track's peak, not the effect's own envelope or modulation: an approximation of "follows the parameter" |
| 12 | LFO / DEST | `ui_draw.c` `graph_lfo_half` | the running LFO's 5 x 5 marker in the palette (`track_t.lon`); an LFO that is off stays plain | `fx_sound_fx_lfo` | one colour | LFO covered. DEST: `graph_ldest` draws a modulating slot's meter in the palette (a slot with a routed target and an LFO output; an unrouted LFO stays plain), tested in `fx_p2` ("fx DEST"). Limit: the meter follows the LFO output, not the modulation depth actually applied |
| 13 | LIVE | `ui_draw.c` `graph_grind_macros` -> `pf_fx_macro` | a cap at the end of the SINK / SWELL bar that just moved | `exact_views` | 4 px high | SINK / SWELL covered. CUT: `gm_master_cut` counts a CUT only when it stopped something (`gm_cut_id`: the song playing, a queued Grind change in READY / WRITING, a queued PLAY, or a sounding voice; a RETIRED or READING stage is not counted), and the LIVE page underlines "CUT STOPS" for that count; tested in `fx_p2` (stopped song, idle, RETIRED stage, queued PLAY). Limit: the mark says a CUT did something, not what |
| 14 | SONG | `ui_draw.c` `graph_song` | a 2 px edge on the row that plays (`chain.running`, `chain.row`); the queued next row and a stopped song have none | `fx_song` (drawn directly: the row is faked, so no UI frames run) | 1 px | covered |
| 15 | NAVIGATION | `ui_draw.c` `gx_tick` / `gx_mask` -> `pf_ui_dissolve_steps` | the one 4 x 4 Bayer reveal follows the profile: FULL 7 levels, REDUCED 2, OFF none; a turn ends it, a new page replaces it | `dissolve_profiles`, `dissolve_cancelled` | 2 levels | covered with a deviation: each level repaints the whole graph (about 28,800 px); every picture before the last is charged to the optional budget and painted in three 40-row strips, an overload ends it (see Known gaps); a dialog or popup ending a dissolve is not tested; any drop below the quality a dissolve began with (REDUCED or OFF, by the load control) ends a running one (tested) |

## Rules from the design, and where they are checked

| Rule | Check |
|---|---|
| OFF draws no optional effect, the functional display stays | every `fx_*` test compares FULL against OFF; `art_profiles` (the art clears once) |
| REDUCED is simpler, not just recoloured | `exact_views` (fewer differing pixels in REDUCED for every geometry accent; TRACKS differs by colour only) |
| No second consumer of `trk[].peak`; one take per visible UI tick | HOME, TRACKS and PADS read the meters their view already keeps; the visualizer and the SOUND / FX strip each take on their own page only (`peaks`, `panel_is_read_only`) |
| Nothing writes to the music | `nothing_written`, `fx: drawing the marks changes nothing musical`, `test_edit_sites.py` |
| No whole-graph redraw per frame | the page signature gains `pf_fx_sig()` (a mark starts or ends, the profile changes): one redraw each; the strip has its own window and signature |
| A mark is true | `test_pixel_feedback.c` (identity, edit, undo, reset, wrap, coalescing); `nothing_cases` |
| `GRIND_NATIVE=0` unchanged | `ui_test`, `boot_test`, `editor_pattern_test`, `sim_test` with `GRIND_NATIVE=0`; all new drawing is under `GRIND_NATIVE` |

## Known gaps (not hidden)

- A popup that covers an accent only in part has no dedicated test; the graph is held still under a message, and the marks start when it is gone (`fx_view` waits for that).
- A mark that starts or ends by time (a commit's, KEEP's, LOCKS', the macros', CUT's) repaints only its band (a row of the view, at most 232 x 5 px; `ui_draw.c` `pfb_pass`), one band per window of the optional budget; a band larger than the grant goes alone in a fresh window (`pf_budget_take_one`). The page's own content changing (the commit moved the steps) still repaints the whole graph: that is content, not decoration. A band waits while an input is pending, a modal is up or the budget is spent, and counts against the draw-time limit like a tile. Host transfer counts: the expiry of a mark on PATTERN sent 24,000 px before and sends one band (1,160 px) now (`marks_are_banded`). Not measured on the device.
- The row, the SOUND / FX strip, the bands and the tiles all hold while an encoder detent waits and are timed against the same 3 ms limit (tested for the row and the strip with a pending input and an overrun).
- No device measurement exists for any of this (LCD window cost, UI loop time, CPU); the 3 ms draw limit, the 70 % / 85 % load thresholds and the 256 px tile are starting values.
- A commit that changes only a track's timing (length, division, swing, source) starts the commit pulse but has no step to mark, so the step views show nothing for it; a track-level timing indicator is not built (review finding, deferred).
- The GENERATE preview's commit marks belong to the first candidate made for the committed pattern (`pf_fx_pv_note`, `pf_fx_pv_ok`; bound only while the knobs still describe the committed config, so a candidate made from moved knobs is never adopted): a later candidate (a knob moved) drops them whole, TIME marks included; the on / accent / ratchet bits are still compared as well.
- Rendering deviation, narrowed after a review (2026-12-01): the Bayer dissolve repaints the whole graph per level (about 28,800 px, roughly 28 times the FULL grant of 1,024 px; nominal 38 ms of raw LCD transfer at 1.33 us/px, an estimate, not a measurement). Every picture before the last is now paid from the optional budget (`pf_dissolve_take`: an item larger than a grant goes alone in a fresh window, one picture per window); with no free window for three tries, or on an overload / no budget at all, the final graph comes at once. Then split (same day): a picture is painted in three strips of 40 rows (9,600 px) on consecutive frames, so no frame sends a whole 28,800 px picture; the budget is charged once per picture (a window), the strips of one picture run over about three frames, i.e. longer than one window. The cost is time: the dissolve now takes about a second of frames in FULL (it was about 200 ms). The mark bands are cut into pieces of at most 1,024 px (PATTERN 232 x 5 into 4 + 1 rows; in REDUCED a piece still goes alone in a 150 ms window, grant 256 px), and a SINK/SWELL mark repaints only the old and new 3 x 8 px cap (48 px), not its 238 x 8 px band. **Still open:** the 57,600 px bound of `drawing_work_table`, the final (whole) dissolve picture and any mandatory page repaint remain single transfers. The art sweep needs 40 tiles: nominal 0.67 s in FULL and 6 s in REDUCED, excluding competing work (budget-derived, not measured). Actual LCD transfer and input latency are to be measured in PF05.
- Native0 image identity is shown by the non-required CI job `Native0 image identity` (`felucca.bin` and `loader/ota.bin` byte-identical to B0 in the pinned environment); see PF05 below. It is one environment, not a proof for every toolchain.

## Observed results

Local host regression on `df0a841` (Linux x86-64, GCC, sandbox), commands of plan section RO05; CI evidence for the same code is run 46552135385 on `c85ab68` (all seven jobs success; the later commits add tests and documents only).

| Check | Exit code |
|---|---|
| `sh tests/run_grind_tests.sh all` (includes `pixel_core`, `pixel_motion`, `pixel_budget`, `pixel_ui`, `pixel_feedback`, both native variants where applicable) | 0 |
| `boot_test`, `GRIND_NATIVE=0` / `1` | 0 / 0 |
| `ui_test`, `GRIND_NATIVE=0` / `1` | 0 / 0 |
| `editor_pattern_test`, `GRIND_NATIVE=0` / `1` | 0 / 0 |
| `sim_test`, `GRIND_NATIVE=0` / `1` (generated `sim_keymap.h`, no Windows flags) | 0 / 0 |
| `python tests/grind/test_edit_sites.py` | 0 |

Not run in this environment: the WASM build and browser smoke, the performance lane's cost checks (instruction counter unavailable even where the job runs), a native build with the pinned toolchain; those are covered by CI only. Device lines of the design (timing, stack high-water, audio deadline) are NOT MEASURED.

## PF05: parity and drawing work (2026-12-01, host)

**Cross-target fixture (T21 step 1).** `tests/grind/test_pixel_core.c` hashes the whole portable matrix with one FNV-1a digest in a fixed
byte order: 8 forms x 8 palettes x 3 qualities x 16 phases, the 23 style entries at three grids plus the unknown (neutral) style,
and every palette colour. Pinned value `0x88e0c7ce`. The test runs in the host lane and, through `run_grind_tests.sh all`, in the
WASM core lane, so the two must give the same number. It was recorded from this build (parity, not an independent oracle); a changed
palette colour makes it fail. Two builds of one compiler family agreeing is not native pixel proof.

**Negative probes (T21 step 4), restored afterwards.** Neutral fallback replaced by INFERNO: `pixel_core` fails. Budget tick no longer
blocked by a modal: `pixel_ui` fails (two checks). Not probed this round: stale commit note, bypassed audition routing.

**Host drawing work (T22 step 2).** `drawing_work_table` in `test_pixel_ui.c`: every one of the 45 pages, 30 frames of 70 ms with a
peak on every track and no input, after the dissolve; counters of the host LCD model, not a draw time:

| Profile | pixels | windows | worst page | worst frame |
|---|---|---|---|---|
| OFF | 72 | 8 | 72 | 72 |
| REDUCED | 19,688 | 88 | 2,560 | 256 |
| FULL | 44,840 | 290 | 25,056 | 960 |

OFF <= REDUCED <= FULL holds, and no frame goes beyond the screen; the worst FULL frame (960 px) stays under the 1,024 px grant.
Which page is the worst one is not recorded by the test. This is not a frame rate.

**Native0 image identity (T21 step 3), CI run 46641796226 on `758e338`.** The new non-required job `Native0 image identity`
(`tools/grind/native0_identity.sh`) builds `felucca.bin` and `loader/ota.bin` with `GRIND_NATIVE=0` and the pinned toolchain from B0
`1c5ab57` and from HEAD, in the same run:

| Image | SHA-256 (reference = HEAD) |
|---|---|
| `felucca.bin` | `cbc8c4599e02156951df41a04b2068f7972d80e56586459bcea9ad9e48621e81` |
| `loader/ota.bin` | `cc98eed224299fa42ca22a546073e0f8b98d8362e26b5f325a9aaeab287bdf5d` |

Both are byte-identical to B0. This is the proof that the RO and PF work leaves the GRIND-off target images unchanged, for this
toolchain and this build environment; it is one run, and the Native0 source-level comparison stays as the earlier argument.

**Native memory on `758e338` (T22 step 1), same run, `GRIND_NATIVE=1`:** image 451,464 B; RAM `.data+.bss` 86,236 B of 98,304
(12,068 B free); pool 322,580 of 344,064 B (21,484 B free); main stack static path 6,072 B of 24,320 B. Measured by the
Foundation native lane from the linked artifact; stack high-water and device behaviour are not measured. The ceiling of 98,304 B
is respected. The Performance job of that run was cancelled by the runner after about 15 minutes without starting a step
(queueing, no code result); the Foundation gate itself passed.

**Still not done.** Device measurements (T22 step 3): NOT MEASURED. No budget constant was changed, so T22 step 4 has nothing to adjust.

## Acceptance table AC01-AC13 (T23)

Status as of the last full CI run, 46641796226 on `758e338`: Foundation gate success; Host Core, Host Upstream, WASM and web,
Native firmware and packages, Asset and license evidence and the diagnostic Native0 job succeeded; the Performance job was cancelled
by the runner before it started a step (no result). Later commits only restore LF endings in five boot files and edit docs; a
CI run on the final head is still needed before anything is claimed for it. All "host" results are from the host model, none from a device.

| AC | Result | Evidence | Gap |
|---|---|---|---|
| AC01 mapping, signatures | PASS (host, CI) | `pixel_core` matrix digest `0x88e0c7ce`, `pixel_motion` | native pixel output not compared with a device |
| AC02 seed isolation | PASS (host) | `seed_isolation` in `test_pixel_motion`, `audio_identity` in `test_pixel_ui`, `rng`, `golden` (not on a CRLF checkout) | |
| AC03 commit/cancel/undo, MATH, preview | PASS (host) | `test_pixel_feedback`, `test_pixel_ui` | timing-only commit has no cue (documented gap) |
| AC04 pad audition | PASS (host) | `pad_ownership*`, `held_gestures`, `keys_phrase_ends_on_the_page` | real pad hardware |
| AC05 menu, budget, hysteresis | PASS (host) | `test_pixel_budget`, `menu_window`, `overload_and_off`, `drawing_work_table` | no device load |
| AC06 peaks, MUTE, stale | PASS (host) after a review finding | `peaks`, `fx_*`, `peak_state_is_not_stale`: the strip's and the row's smoothed peaks were stale (a silent track selected after a loud one showed the old decay; the row's levels came back after OFF or a modal); now keyed by source and dropped when inactive, each regression red without the fix | the earlier PASS was overstated; 4 bytes of state added (`pfs.src`), the native RAM figure is not re-measured |
| AC07 layer commit, KEEP | PASS (host) | `layer_commit_binds_to_its_own_tempo`, KEEP/LOCKS cases | |
| AC08 page rows, marks, dissolve | PASS (host), partly documented deviation | `fx_*`, `marks_are_banded`, `dissolve_*` | each dissolve picture is paid from the budget and painted in strips (`dissolve_is_paid`, `dissolve_in_strips`: worst frame 7,680 -> 9,600 px, equal to a whole repaint at its level); mark bands are cut to <= 1,024 px (`mark_bands_within_the_grant`) |
| AC09 boot | PASS (host, CI WASM + browser smoke on `6b832c5`) | `boot_anim`, `boot_draw`, `boot_ui`, `boot_recovery`, `boot_restore`, `sim_boot_preview.mjs` | screenshot inspection at the eight times and device frame pacing: NOT DONE / NOT MEASURED |
| AC10 native0 unchanged | PASS (CI) | `felucca.bin` and `ota.bin` byte-identical to B0, run 46641796226; both-build upstream tests | one toolchain, one run |
| AC11 resources, audit, frozen | PASS (CI) | `resources` PASS: RAM 86,236 / 98,304 B, pool 322,580 / 344,064 B; `test_edit_sites.py`; `check_untouched` frozen audit (the historical reference is skipped on a checkout without it) | stack high-water not measured |
| AC12 cross-target parity | PASS (CI) | matrix digest in host and WASM lanes, WASM + browser smoke | |
| AC13 LCD work, device audio and latency | host counters PASS; device NOT MEASURED | `drawing_work_table`: FULL worst frame 960 px | no FM-1 run: audio deadline, `song.sheds`, latency unknown |

Diff scope (T23 step 3) against `origin/main` (merge base `3226cf1d`): 69 files; `git diff --check` clean; no frozen path touched (`firmware/hal/`,
`firmware/loader/`, `ota.c`, `usb*.c`, `crt0.S`, `app.ld`, `storage.c`, `main.c` all unchanged).

## Handoff (T24, 2026-12-01)

**Commits.** B0 `1c5ab57` (before the resource work), B1 `4e8cf64` (after RO), PF00 start `afe51b1`, PR #49 head `1df3153` (base `main`, open, not merged). No release has been cut from this head; the only release is the pre-release `grind-v0.1.0-preview.13` (built from `ce8e8f8`, before PF04 and the later fixes).

**CI on `1df3153`** (run 46649877756): Foundation gate, Host Core, Host Upstream, WASM and web, Native firmware and packages, Asset and license evidence and Native0 image identity succeeded. The Performance job (macOS) was cancelled because no hosted macOS runner was acquired ("capacity constraints"); it produced no result and has not passed on the PF04-era commits.

**Resources.** Native `GRIND_NATIVE=1`: RAM `.data+.bss` 86,236 B of 98,304 (12,068 B free; unchanged by the last two fixes), image 451,512 B, pool 322,580 of 344,064 B. `GRIND_NATIVE=0`: byte-identical images to B0.

**Limits, stated plainly.** Target hardware compatibility is not established: no FM-1 run, so audio deadline, `song.sheds`, input latency, LCD time and stack high-water are NOT MEASURED. Deviations kept open: the dissolve is slower (about a second of frames) and the final page repaint stays one transfer; in REDUCED a 1,024 px mark piece goes alone in a window; a timing-only commit has no cue; the boot screenshots at the eight times were not inspected. Docs updated: README, CHANGELOG, `live-pages.md` (walkthroughs), simulator and manual text for the one-second startup; the generated PDF manuals still say 400 ms.

## Review round 2026-12-01 (second): budget and ownership findings

| Finding | Result | Evidence |
|---|---|---|
| P1 dissolve bypasses the budget | fixed, with a cost | `dissolve_is_paid`, `dissolve_in_strips` (red with a wrong strip height): pictures before the last are paid, painted in 3 strips; no free window => the final graph. The dissolve is slower now |
| P2 palette change clears 20,480 px outside the budget | fixed | no clear: the sweep restarts and repaints the tiles within the grant; worst frame from the commit to the end of the sweep 3,146 px (it was 23,626 px), test `dark_field_and_style_switch` |
| P2 PRESETS detent in the leaving poll | fixed | `exit_poll_edges` (red without the fix; a family key leaves the page before the encoders are read) |
| P2 KEYS phrase end vs the two published values | fixed | `keys_phrase_ends_on_the_page` (red without the fix) |
| P2 strict aliasing of `st_buf` as `proj_old_t` | mitigated, no test | `__attribute__((may_alias))` on the union; no extra RAM. A compiler-dependent risk cannot be shown red on the host; the CI native build and its migration tests are the check |
| P2 budget tests too generous | mostly fixed | `marks_are_banded` and `mark_bands_within_the_grant` bound every frame by the FULL grant (probe: unsplit bands fail); the palette test measures from the commit; the 57,600 px bound of `drawing_work_table` is unchanged |

**CI on `9bcae58` (run 46670747691, after the strip / band work and the `may_alias` change).** Foundation gate, Host Core, Host Upstream, WASM and web (with the browser smoke), Native firmware and packages, Asset and license evidence and Native0 image identity succeeded: `felucca.bin` and `loader/ota.bin` are again byte-identical to B0. Native `GRIND_NATIVE=1`: image 452,312 B, RAM `.data+.bss` 86,276 B of 98,304 (12,028 B free; +40 B against the previous run, the band repair state), pool 322,580 B. The Performance job (macOS) was cancelled again without starting a step (no runner), so it has no result for these commits.

## Review round 2026-12-02 (owner re-review of `6186a6b`)

| Finding | Result | Evidence |
|---|---|---|
| F1 P1 pad edge pending for the UI when the page is left becomes a step on the next page | fixed | the edges pending at the end of the leaving poll are remembered once (`pf_ui_late`) and dropped by the next poll; `late_edge_is_not_a_step` (host IRQ hook in the middle of the poll, audio before and after the UI, press and release, STEPS on, positive control: a fresh press toggles the step). Red without the drop |
| F2 P2 later polls overwrite the exit snapshot | fixed | `pf_audit_notes` is taken once when the grace starts; `pad_after_exit_is_the_new_pages` runs 0, 1 and 2 extra polls before the audio block (a fresh pad sounds and is recorded). Red without the fix. The KEYS variant (a key that is no drum pad, KEYS on before the visit, with and without an extra poll) is its own check and red without the fix too |
| F3 P3 old peak levels come back after a popup and after SOUND -> PIXEL FORGE -> SOUND | fixed | the row's smoothing is dropped while a popup or message covers the page, the strip's level while the page is PIXEL FORGE; `peak_levels_do_not_come_back` (both paths, real draw, no new peak, direct page jump; new peaks show again). Red without the fix |
| F4 P3 a RED chosen before the marker is migrated to RED INV | decided, documented | kept on purpose (owner); see the top of this file. No code change, no test change |
| budget test oracle | fixed | `bands_worst_optional` names the page's own repaint by its content change (the graph signature), not by its size; an oversized optional whole-graph repaint injected as the largest transfer is seen (negative probe is part of the test). The 57,600 px bound of `drawing_work_table` now applies to every profile and is a coarse regression check only |
| `take_one` after a request for OFF | hardened | OFF grants nothing, also in a window that was open before the request; `off_between_request_and_tick` (red without the fix) |
| MUTE is not covered by the layer pin | covered separately | `test_layer_mute_mix`, Native0 and Native1: a muted hit starts no layer voice and the mix is silent, the unmuted control sounds, unmuting brings it back. The pin itself is unchanged and still renders below the mix. What a mute does to a voice that is already sounding is not asserted |
| `proj_old_t` alignment | **resolved for the target** | with the pinned toolchain (clang 4.0.1, `-target pi32v2`, `GRIND_NATIVE=1`, built locally at `796339e`; image 452,896 B and RAM 86,284 B match the CI line exactly): `_Alignof(uint64_t) == 4`, `_Alignof(proj_old_t) == 4`, `st_buf` is `aligned(4)` and sits at `0x01C16254` (`nm` of `build/felucca.elf`; the CI evidence has no map, a map is only written by the BLE build), so the cast reads a correctly aligned object. The earlier wasm32 failure was the simulator's ABI (`uint64_t` aligned to 8 there; wasm tolerates it). A `_Static_assert` now guards the target (`_Alignof(uint64_t) > 4 ||` skips it where `uint64_t` is 8-aligned); `st_buf`'s address moves with every build, its alignment (4) is what holds |
| two races in the pad hand-over (`pf_audit_publish`): two separate reads of `fm1_in.notes` and the pending edges, and the check of the grace against the audio block retiring it | fixed | the exit step runs with the IRQ off (`fm1_irq_off` / `fm1_irq_on`, as the other main-loop guards): the checks, both snapshots and the grace are seen wholly before or wholly after by the panel IRQ and the audio block. `exit_handover_is_one_step` runs the audio block exactly where the IRQ comes back on (host hook); red without the fix. The host stub of `fm1_irq_off` now has a one-shot hook (`host_irq_off_hook`): `handover_rechecks_after_retirement` lets the audio block retire the page just before the IRQ is masked and requires that nothing is handed over afterwards (red without the re-check). An IRQ between two loads still cannot be forced on the host, so the structure is pinned, not every interleaving. Found by an independent review of `f56ebeb` and by CodeRabbit |
| strip timing test | tightened | the next frame after the slow clock is set must lower the quality (not four frames later) |
| optional bands vs mandatory repaint in the same frame; REDUCED one-item rule per 150 ms window | covered | `bands_measure` / `mark_bands_within_the_grant`: the page's own repaint (a frame whose graph signature changed) is no longer dropped but bounded by its reference size (the same cause measured with no optional drawing: KEEP 26,537, LOCKS 24,000, LIVE 29,074 px) plus one optional grant (so an optional piece of more than a grant sharing its frame shows; an independent review had found the first version, a fixed whole-graph bound, too loose for KEEP and LOCKS); optional work is counted per frame (at most the FULL grant) and per budget window (`pfu.bud.window_ms` as it stood at the start of the frame, the budget tick runs after the draw; in REDUCED one oversized piece must be the only optional LCD window of its window, at most 1,024 px). Three negative probes are part of the test: an oversized optional repaint as the largest transfer, a 1,440 px piece inside the page's own repaint frame, and two band pieces in one REDUCED window. Production mutant (`pf_budget_take_one` lets a second oversized piece in) turns it red |
| staged cue + legacy LOAD, touch cancel / capture loss in the browser smoke | not done | optional / needs Chromium and the WASM build: first run in CI. No test was added |
| timing-only commit has no step hint | deferred, not new | kept as a documented deviation: a small budgeted track hint would be a new feature and needs the design decision; no code |

Still NOT MEASURED on the device: LCD bus time, input latency, audio deadline and sheds, stack high-water, load. No hardware PASS is claimed.
