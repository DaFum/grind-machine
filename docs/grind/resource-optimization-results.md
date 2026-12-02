# Resource optimization results (RO01-RO06)

Compares against [B0](resource-optimization-baseline.md) (`1c5ab57`, CI run 46502423394: app RAM 95,724 B of 98,304 B, 2,580 B free).

**Status of the evidence.** Host regression: run on this branch (sandbox). Native sizes: [GRIND Foundation 46511368241](https://github.com/DaFum/grind-machine/actions/runs/46511368241) on `4e8cf64` (result commit of RO01/RO02), all jobs success except `Performance`, whose macOS runner never started (cancelled, no steps; not part of `foundation-gate`). The first run on `a1b0566` ([46508521976](https://github.com/DaFum/grind-machine/actions/runs/46508521976)) failed `target_budget.py` (`smp_render` was inlined, symbol missing); `noinline` on `smp_render` / `lay_render` fixed it. Nothing below is a measured device result.

## Candidate decisions

| # | Candidate | Decision | Reason |
|---|---|---|---|
| C1 | Compact layer voice (`lvoice_t`) | **Adopted** (RO01) | see below |
| C2 | Leaner `vg_trk` in the pool | Rejected | Pool is not the binding resource (20,724 B free, floor 8,192 B). The layer voices of `vg_trk` shrink with C1 anyway (2 x 380 B = 760 B of pool, taken from the type change, not a second saving). A separate track type would duplicate every model's `track_t *` interface. |
| C3 | `proj_old` shares `st_buf` | **Adopted** (RO02) | see below |
| C4 | Variation bank / lock bank cache re-use | Rejected | `var_buf[2]` and `lk_slot[4]` hold live data (the active and the parked variation bank, every loaded slot's lock bank, referenced by `chain.src[i].m`), not spare copies. A smaller cache needs XIP reads or decompression under quantized switching with a bounded latency for every case of RO02.3. No proof exists; the existing cache stays. No flash write on a switch, nothing in the audio ISR. |
| C5 | DSP idle shortcuts and LCD damage (RO03) | Not selected | No RAM effect. A shortcut must prove that delay, reverb, filter and feedback tails and the first hit after a pause stay sample-identical; the plan allows only changes with a measured gain, and no target timing is available here. Recorded as an open candidate, not as a saving. |
| RO04 | Feature reductions (stereo-only USB, modes, SONG, ping-pong) | **Default scope kept** | RO01 + RO02 free about 9.9 KB of app RAM (derived, see below), enough for the PIXEL FORGE budget of at most 512 B. No feature, voice cap, tail, project slot, undo or recovery path is removed. No product decision is open. |

## RO01: sample layers as a compact voice

**Change.** `track_t.lv[NDV]` is now `lvoice_t` (`core.h`): active, vel, age, decay factor, envelope, last sample, `voice_t sv`. Before, a layer was a whole `dvoice_t` of which only those fields were read, plus `ms.sl.mode`, which is always 0 for a layer.

- The decoder is one `always_inline` core `smp_render_core(voice_t *, smpl_loop_t *, ...)` with two thin wrappers: `smp_render` (model voice, with its LOOP state) and `lay_render` (layer voice, `0` for LOOP). `smp_edge`, `smp_edge_at`, `smp_step1`, `smp_steps` and `smp_go` take `voice_t *` and the loop state instead of a `dvoice_t *`, so there is no cast between different voice types.
- `dv_oldest` returns the voice as an index (`k < NDV` a model voice, else a layer) instead of a pointer, and `dv_cut_k` cuts by it. The order is unchanged: held ACID note last, LOW before HIGH priority, then the oldest. `lv_alloc` and `lv_cut` copy `dv_alloc` and `dv_cut`. Voice weight (layer 1, model its weight) and `DRUM_MAXV` are unchanged.

**Layout, derived** (`clang --target=i386`, not a target measurement): `dvoice_t` 444 B, `lvoice_t` 64 B. Per track 2 x 380 = 760 B, eight tracks **6,080 B of app RAM**, plus 760 B in `vg_trk` (pool). `track_t` falls from 2,516 B to 1,756 B. The layer is bit-identical, only the unused fields disappeared.

**Evidence, host.**
- New pin test `test_layer_pin` (`tests/drum_test.c`): an FNV-1a hash of rendered samples, voice counts and `dtail` for six layer configurations (both slots, stealing, cut, MUTE, sample end) and for a cap case over eight tracks. The value `0xe00cfd8f` was recorded on the **unchanged B0 code** and is still `0xe00cfd8f` after the change. Mutation check: disabling the layer render in `track_render` gives `0x0a2731ac`, the test fails. The size check `sizeof lv[0] <= 96` failed before the change (444 B) and passes now.
- `tests/drum_test.c` adapted only where it used `dv_oldest`'s pointer.

**Measured in CI (native, `4e8cf64`):** `smp_render` 288 instructions-cost, budget 296 (B0: 284, ok). `lay_render` has no budget line yet (open, not gating). Flash +832 B for the second copy of the decode loop.

## RO02: `proj_old` onto `st_buf`

**Change.** The converter for old project records (FDR1..FDRF) used its own 3,840 B `.bss` union `proj_old`. It is now a view of storage.c's `st_buf` (`#define proj_old (*(proj_old_t *)(void *)st_buf)`), with `_Static_assert(sizeof(proj_old_t) <= sizeof st_buf)`.

**Lifetime argument** (inspection, then test):
- `proj_old` is read and written only inside `proj_fetch` and `proj_from_old` (and `sizeof` in `editor_backup.c`). `proj_fetch` starts with `st_load`, which already fills `st_buf` with the record; the old `memcpy(&proj_old, q, n)` stays and copies the same bytes.
- `st_buf` has other users: the staged cue (`cue_stg`), the sample header (`editor_sample.c`), the lock bank and variation fetch. The documented invariant of the cue is "no flash is read or written through `st_buf` while the transport runs". `proj_fetch` is a flash read through `st_buf` (`st_load` clobbers it first), so no staged cue can exist during it; this holds before the change as well.
- `proj_from_old` calls no `st_*` routine and no ISR code reads it. FDRF (`ver == 15`) calls `proj_bank_fetch` after the conversion finished, which overwrites `st_buf` then; nothing reads `proj_old` after that.
- Boot (`persist_boot`) runs before audio; the main loop with the transport stopped covers LOAD, discard and restore.

**Evidence, host.** New check in `tests/boot_test.c`: `&proj_old == st_buf` and `sizeof proj_old <= sizeof st_buf`. It failed before the change and passes now. All existing old-format cases of `boot_test` (FDR1..FDRF conversions, hostile flash, ASan + UBSan) pass.

**Effect:** -3,840 B of app RAM (`.bss`), pool unchanged; the combined CI figure is in the balance below.

**Scope of the savings.** RO01 and RO02 are compiled for the GRIND build only (`GRIND_NATIVE=1`); the `GRIND_NATIVE=0` firmware keeps the base layout bit for bit (verified by whitespace-insensitive preprocessed-source identity against B0, not by an image hash). The figures below are therefore the GRIND build's.

## Net resource balance

| Region | B0 | Derived | Result (CI `4e8cf64`) | Result minus B0 |
|---|---:|---:|---:|---:|
| App RAM `.data+.bss` | 95,724 B | -9,920 B (-6,080 RO01, -3,840 RO02) | **85,804 B**, 12,500 B free | **-9,920 B** |
| Pool | 323,340 B | -760 B (`vg_trk`) | 322,580 B, 21,484 B free (floor 8,192 B) | -760 B |
| App flash | 436,784 B | second decode-loop copy | 437,616 B, 143,948 B free | +832 B |
| Main stack, static | 5,776 B | none | 5,776 B | 0 |
| Interrupt stack, static | 1,544 B | none | 1,532 B | -12 B |

Layout derivation and CI agree exactly for RAM and pool. RO01 and RO02 were not measured separately in CI; their split is the derivation. Redistribution: none (both savings are real removals). New metadata: none. Device timing, stack high-water marks and audio deadline: NOT MEASURED.

## Regression results (host)

Run on this branch at commit `a1b0566` (sandbox, Linux x86-64, GCC), commands of plan section RO05:

| Check | Result |
|---|---|
| `sh tests/run_drum_tests.sh` | 2,943 `ok` lines, no test `FAIL`; exit 1 only from the final `check_untouched` step (see below) |
| `sh tests/run_grind_tests.sh all` | exit 0 |
| `boot_test`, `ui_test`, `editor_pattern_test`, each with `GRIND_NATIVE=0` and `1` | all six exit 0 |
| `python tests/grind/test_edit_sites.py` | exit 0 |
| `python tools/check_untouched.py --available-reference` | **FAIL, environment**: `git merge-base --is-ancestor 44c9ad4... HEAD` is false because this checkout is shallow (`git rev-parse --is-shallow-repository`: true), so the upstream reference is not an ancestor. The change set touches no frozen file (`git diff --name-only 3226cf1 HEAD`: docs, `core.h`, `dm_sample.c`, `drum_core.c`, `project.c`, two tests). The frozen check counts as covered by the CI native lane (full history), not by this run. |

Not run here: WASM build and browser smoke, performance, native build. In CI run 46511368241: Host Core, Host Upstream, WASM and web, Native firmware and packages (includes the frozen-file check with full history), Asset and license evidence and Foundation gate are green; `Performance` is not measured (no macOS runner).

## Übergang zu PIXEL FORGE (RO06)

**B1 = `4e8cf64`** (code of RO01/RO02; later commits only change documents), confirmed by CI run 46511368241 except `Performance` (NOT MEASURED; the performance job's host instruction counters were also skipped at B0). PF budget: the planning target of at most 512 B of added static state against a measured free app RAM of 12,500 B and a pool reserve of 21,484 B. The 98,304 B rule of `AGENTS.md` stays the hard limit; `AGENTS.md`'s quoted 95,160 B is out of date (B0 is 95,724 B). Native0 (`GRIND_NATIVE=0`) hashes still have to be taken from a clean B0 checkout and compared with the result commit, since this change set touches shared files (`dm_sample.c`, `drum_core.c`, `core.h`, `project.c`). Nothing here merges, releases or writes to a device.
