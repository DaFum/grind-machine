# GRIND acceptance evidence

What was run for BLAST IGNITION (the interruptible startup presentation, 400 ms until PF04 and one second since, `GRIND_NATIVE=1` only), with the result
actually observed. Nothing here is a device measurement unless it says so. Source: branch `feat/blast-ignition`, base
`8942e7f` (the commit before BA01).

## Host tests (Windows, `python -m ziglang cc`, Python 3.12, Node 25)

| Command | Result |
|---|---|
| `sh tests/run_grind_tests.sh boot_anim` | pass (portable sampler and clock, ASan/UBSan flags where the runner sets them) |
| `sh tests/run_grind_tests.sh boot_draw` | pass, `GRIND_NATIVE` 0 and 1 (pixel probes, palette only, incremental equals full) |
| `sh tests/run_grind_tests.sh boot_ui` | pass, 0 and 1 (natural run equals an unarmed baseline, input, encoder, wrap) |
| `sh tests/run_grind_tests.sh boot_recovery` | pass (`tests/boot_test.c` with `GRIND_NATIVE=1`: remembered, failed and absent project, SAFE START, persist note, new message, input) |
| `sh tests/run_grind_tests.sh boot_restore` | pass (`tests/editor_backup_test.c`: RESTORING cancels, no restart) |
| `sh tests/run_grind_tests.sh editor` | pass (update traffic through the real `ed.hush` and `usb.ota_req`) |
| the other GRIND suites, `tests/grind/test_edit_sites.py` | pass |
| upstream `boot_test`, `ui_test`, `editor_pattern_test`, each with `GRIND_NATIVE` 0 and 1 | pass (6 of 6) |
| `tests/sim_test.c` with `GRIND_NATIVE` 0 and 1 (simulator host core) | pass |
| `node tests/sim_boot_preview.mjs` | pass |

### PF04: one-second generative presentation (2026-12-01, host only)

Sampler: core wake 0..199 ms, ignition 200..449, fracture 450..749, READY 750..999, finished at 1000 ms (`GM_BOOT_DURATION_MS`).
The phase ids and the one-shot clock are unchanged; the layer on top is a seeded integer-hash kernel and shards inside one
200 x 68 band, in the same five-colour palette. The static SYSTEM WAKE card and the READY card are unchanged.

| Command | Result |
|---|---|
| `boot_anim` | pass (boundaries 0/199/200/449/450/749/750/999/1000, reverse sampling, wrap at 999/1000) |
| `boot_draw`, `GRIND_NATIVE` 1 | pass (independent pixel oracle with its own copy of the layer: 25 scenes, 625 directed transitions; exact window budgets; seed reproducible and moving; WAKE independent of the seed) |
| `boot_ui` | pass (PLAY, EDIT, a note, an encoder turn and HOME at every boundary have the outcome of an unarmed boot, no restart; ends at 1000 ms; wrap) |
| `boot_recovery`, `boot_restore`, upstream `boot_test`/`ui_test`/`editor_pattern_test` with `GRIND_NATIVE` 0 and 1, `tests/sim_test.c` 0 and 1, `node tests/sim_boot_preview.mjs` | pass |

Transfer (host counters, 15 ms sampling, nominal, not a device timing): 46 changed frames, 696,736 px in 51 windows, 26 % of
redrawing the screen each frame; a frame is one 13,600 px band, plus the 17,688 px title block at a phase or impact change. This
is more per frame than the 400 ms version's column windows (the effect moves across the band), and it is not measured on the FM-1.
The browser preview (`?boot=1`, power-on) now runs the same C sampler for 1000 ms at 1x (it was 400 ms at half speed).

CI on `6b832c5`: all jobs green, including WASM and web with the browser smoke test (the first red run on `c92b46a` was an old 399 ms value in `tests/sim_glue.mjs`).

Not measured: real FM-1 frame pacing, the audio deadline while the presentation draws.

`golden` fails on a Windows checkout with CRLF line endings; that is not a regression (see `AGENTS.md`).

## Not run here

- WASM build, `tests/sim_glue.mjs` and `tests/grind/browser_smoke.mjs`: they need Emscripten (Docker) and Chromium, which this
  machine does not have. The code is written and syntax-checked; the CI WASM lane is the first real run.
- The native firmware link and its RAM report: needs the pinned JieLi toolchain; CI's native lane is the reference. The
  change adds about 16 bytes of `.bss` (the adapter state); no animation framebuffer exists.
- Hardware (title, first PLAY or note, SAFE START, calibration return, update): not tested on a device. These fixtures model
  the boot and do not execute `fm1_cstart()`. Calibration cancelling (`panel_setup`) is a one-line call, not exercised by a
  host test (it blocks on hardware input).

## Protected paths

`git diff 8942e7f HEAD`, the same with `--cached`, and the working-tree diff, over `main.c`, `firmware/hal`,
`firmware/loader`, `ota.c`, `usb.c`, `usb_app.c`, `crt0.S`, `app.ld`, `storage.c`, `core.h`, `tools/check_untouched.py` and
`tools/frozen_base.txt`: empty. `tools/check_untouched.py --available-reference` fails on this Windows checkout, and it
fails the same way on an untouched checkout of the base (line endings); it runs on Linux in CI.
