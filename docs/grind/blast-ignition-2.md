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
