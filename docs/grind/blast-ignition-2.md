# BLAST IGNITION 2 — adaptive dirty columns

Base: `670404a254be1cab3be703222d611c2191ed435c`. Only the renderer and its focused regression suite change; no boot lifecycle, animation sampler, palette, timing, HAL, LCD driver, project or recovery changes.

## Rendering

The full scene and partial updates share one column painter. The column's visible state consists of revealed, cursor, and attack highlight bits. Adjacent dirty columns are coalesced into one window, and disjoint spans remain separate. Each run occupies y=131..190 inclusive; width is 12*(last-first)+10. This restores the old marker and active cells and clears inter-column gaps. Logo/impact changes retain the 201x88 window; READY divider changes use 192x2. WAKE transitions use a full draw because its footer is outside the dynamic regions. Identical frames transmit nothing. The existing canvas, synchronization and DMA protocol are preserved; no extra framebuffer or persistent state.

## Regression and transfer evidence

The repository's `tests/grind/test_boot_draw.c` now contains the original 1.x scene as a reference, all 35 full scenes and 1,225 ordered transitions (including skipped and reverse transitions, WAKE and FINISHED), bounded transfer checks and exact pixel/window budgets. Run `sh tests/run_grind_tests.sh boot_draw` in the normal toolchain; also run boot_anim, boot_ui, boot_recovery, boot_restore and editor, then both native build modes and the existing WASM lane.

A separate C99 harness with ASan/UBSan was executed in the implementation environment using the same dirty-column algorithm, framebuffer clipping and deterministic substitute glyphs rather than the original MD_F3 font. All 35 full scenes, 1,225 transitions, eight transfer budget cases and unchanged-frame checks passed. An independent arithmetic model agreed with the payload counts. The full repository host test suite was not executed: the environment could not resolve github.com for a local checkout. These are isolated logic/geometry results, not full repository or device acceptance.

| Transition | Old pixels | New pixels | New windows |
|---|---:|---:|---:|
| 0 -> 8 ms | 13440 | 1320 | 1 |
| 0 -> 30 ms | 13440 | 3480 | 1 |
| 120 -> 130 ms | 13440 | 1320 | 1 |
| 120 -> 160 ms | 13440 | 1200 | 2 |
| 199 -> 200 ms | 31128 | 19008 | 2 |
| 279 -> 280 ms | 31128 | 18672 | 3 |
| 280 -> 399 ms | 0 | 0 | 0 |
| 0 -> 280 ms | 31128 | 29472 | 3 |

At fixed 15 ms sampling, excluding the initial full frame and final native UI cleanup: 308424 -> 82848 pixels, 22 -> 29 LCD windows, 616848 -> 165696 bytes, 73.138% payload reduction. At nominal 12 MHz SPI, the ideal serialized pixel transfer time is 411.232 -> 110.464 ms (excludes command, CPU, DMA synchronization and scheduling overhead). The baseline cannot necessarily sustain this fixed sampling on physical hardware. More windows can add overhead; no measured end-to-end latency, FPS, audio stability, native linker size or hardware compatibility result is claimed.

The original 400 ms animation schedule and first/last full-screen transfers remain unchanged. The host framebuffer oracle with the actual font and the FM-1 hardware tests remain required for release validation.

## Independent validation and PLAY regression follow-up (2026-11-29)

The original PR head `fe2e555a41abc66a51c09c39d68cee9cae0f34e3` passed all six CI jobs and the Foundation gate in [GRIND Foundation #191](https://github.com/DaFum/grind-machine/actions/runs/46282667592). The [Host Core log](https://github.com/DaFum/grind-machine/actions/runs/46282667592/job/141408154477) confirms the actual renderer and MD_F3 font: all 35 scenes / 1,225 directed transitions, exact transfer budgets, 308424 → 82848 pixels, 22 → 29 windows and both boot UI build modes passed. The native firmware/package build and the WASM/web job also passed. These results apply to that commit.

[Independent CodeRabbit Verify](https://app.coderabbit.ai/change-stack/DaFum/grind-machine/pull/42/verify?qaRunId=f9639909-e70c-4d6a-aa56-62c5dd3013a4&qaView=history) compared independently built base and PR WASM scenes at 0, 60, 199, 200, 280 and 399 ms plus a repeated 399 ms request: zero mismatches across 403200 compared RGB565 pixels. Its overall scenario remained inconclusive because physical FM-1 power-on, LCD and PLAY controls were unavailable; no renderer defect was reported.

The subsequent test-only commit `116b09b3ef7c2bc04dae35412294aa0a2afce34f` addresses the software coverage gap in `tests/grind/test_boot_ui.c`. It uses the real UI input handler, native draw path and audio block consumer with modeled inputs/LCD, not simulated assignment of the playing flag.

| Test | Modeled starting point | Required result |
|---|---|---|
| BI2-T01 | PENDING before first active draw | PLAY cancels, normal UI draws, start request consumed by audio block |
| BI2-T02 | IGNITION at 60 ms | Same action starts transport and clears boot state |
| BI2-T03 | ATTACK at 160 ms | Same action starts transport and clears boot state |
| BI2-T04 | READY at 340 ms | Same action starts transport and clears boot state |
| BI2-T05 | ATTACK, PLAY held for 32 subsequent 15 ms UI passes | No repeated request or restart/stop, tick progresses; release does not toggle; next distinct PLAY edge stops |

For T01–T04 the request is asserted before the audio block, then `song.playing` and request consumption are checked afterward; T05 also checks each held iteration and the separate STOP request. The tests remain within `GRIND_NATIVE=1`; the existing off-build fixture remains intact. Run `sh tests/run_grind_tests.sh boot_ui` for both builds. The new commit needs its own CI result; previous green checks are not claimed as its test result. See [PR #42 checks](https://github.com/DaFum/grind-machine/pull/42/checks).

Physical FM-1 startup, actual input/audio/LCD timing and PLAY-to-transport behavior still require a device. No production firmware behavior was changed by this follow-up.
