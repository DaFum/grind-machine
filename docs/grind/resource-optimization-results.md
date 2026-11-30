# Resource optimization results (RO01-RO06)

Compares against [B0](resource-optimization-baseline.md) (`1c5ab57`, CI run 46502423394: app RAM 95,724 B of 98,304 B, 2,580 B free).

**Status of the evidence.** The host regression results below were run on this branch. The native sizes after the changes (`RAM .data+.bss`, pool, flash, `target_budget` instruction counts) need the pinned JieLi toolchain, which is not available in this environment. They come from the CI native lane of the result commit and are marked *pending* until that run is linked. Nothing below is a measured device result.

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

**Open until CI:** native `RAM .data+.bss` (expected -6,080 B from layout), `smp_render` cost against its budget (284 of 296 at B0; the inlined core is two copies, expect flash growth of about the decode loop, the flash has 144,780 B free), `lay_render` is a new symbol with no budget line yet.

## RO02: `proj_old` onto `st_buf`

**Change.** The converter for old project records (FDR1..FDRF) used its own 3,840 B `.bss` union `proj_old`. It is now a view of storage.c's `st_buf` (`#define proj_old (*(proj_old_t *)(void *)st_buf)`), with `_Static_assert(sizeof(proj_old_t) <= sizeof st_buf)`.

**Lifetime argument** (inspection, then test):
- `proj_old` is read and written only inside `proj_fetch` and `proj_from_old` (and `sizeof` in `editor_backup.c`). `proj_fetch` starts with `st_load`, which already fills `st_buf` with the record; the old `memcpy(&proj_old, q, n)` stays and copies the same bytes.
- `st_buf` has other users: the staged cue (`cue_stg`), the sample header (`editor_sample.c`), the lock bank and variation fetch. The documented invariant of the cue is "no flash is read or written through `st_buf` while the transport runs". `proj_fetch` is a flash read through `st_buf` (`st_load` clobbers it first), so no staged cue can exist during it; this holds before the change as well.
- `proj_from_old` calls no `st_*` routine and no ISR code reads it. FDRF (`ver == 15`) calls `proj_bank_fetch` after the conversion finished, which overwrites `st_buf` then; nothing reads `proj_old` after that.
- Boot (`persist_boot`) runs before audio; the main loop with the transport stopped covers LOAD, discard and restore.

**Evidence, host.** New check in `tests/boot_test.c`: `&proj_old == st_buf` and `sizeof proj_old <= sizeof st_buf`. It failed before the change and passes now. All existing old-format cases of `boot_test` (FDR1..FDRF conversions, hostile flash, ASan + UBSan) pass.

**Effect, derived:** -3,840 B of app RAM (`.bss`); pool unchanged. Pending the CI figure.

## Net resource balance

| Region | B0 | Derived change | Expected after (derived) | CI measurement |
|---|---:|---:|---:|---|
| App RAM `.data+.bss` | 95,724 B | -6,080 (RO01), -3,840 (RO02) = **-9,920 B** | 85,804 B | pending |
| Pool | 323,340 B | -760 B (`vg_trk`) | 322,580 B | pending |
| App flash | 436,784 B | + the second copy of the decode loop | pending | pending |

The deltas are layout derivations; the CI native lane is the authority. Not counted: padding the linker may add, the added `dv_oldest` index code, new stack use (none beyond locals). Device timing, stack high-water marks and audio deadline: NOT MEASURED.

## Regression results (host)

Run on this branch at commit `a1b0566` (sandbox, Linux x86-64, GCC), commands of plan section RO05:

| Check | Result |
|---|---|
| `sh tests/run_drum_tests.sh` | 2,943 `ok` lines, no test `FAIL`; exit 1 only from the final `check_untouched` step (see below) |
| `sh tests/run_grind_tests.sh all` | exit 0 |
| `boot_test`, `ui_test`, `editor_pattern_test`, each with `GRIND_NATIVE=0` and `1` | all six exit 0 |
| `python tests/grind/test_edit_sites.py` | exit 0 |
| `python tools/check_untouched.py --available-reference` | **FAIL, environment**: `git merge-base --is-ancestor 44c9ad4... HEAD` is false because this checkout is shallow (`git rev-parse --is-shallow-repository`: true), so the upstream reference is not an ancestor. The change set touches no frozen file (`git diff --name-only 3226cf1 HEAD`: docs, `core.h`, `dm_sample.c`, `drum_core.c`, `project.c`, two tests). The frozen check counts as covered by the CI native lane (full history), not by this run. |

Not run here: WASM build and browser smoke (Docker / Chromium), `run_ci.sh performance` (no host instruction counter), native build (no toolchain). CI run 46508521976 on `a1b0566` is the source for those.

## Übergang zu PIXEL FORGE (RO06)

B1 is the commit that carries this document together with the green CI run linked in the table above; until then the state is *candidate B1*. Budget for PF once confirmed: the PF planning target of at most 512 B of added static state, against a derived free app RAM of about 12.5 KB (2,580 B + 9,920 B). The 98,304 B rule of `AGENTS.md` stays the hard limit; `AGENTS.md`'s quoted 95,160 B is out of date (B0 is 95,724 B). Native0 (`GRIND_NATIVE=0`) hashes still have to be taken from a clean B0 checkout and compared with the result commit, since this change set touches shared files (`dm_sample.c`, `drum_core.c`, `core.h`, `project.c`). Nothing here merges, releases or writes to a device.
