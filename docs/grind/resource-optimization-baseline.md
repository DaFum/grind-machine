# Resource optimization baseline B0 (RO00)

Reference state for the RO01-RO06 packages of the [PIXEL FORGE implementation plan](../superpowers/plans/2026-11-30-grind-pixel-forge-implementation.md). Every optimisation is measured against this record.

## Identity

| Item | Value |
|---|---|
| Code commit B0 | `1c5ab570c88fbf9d39d86390710abcd3af20f2bd` (PR #47) |
| CI run | [GRIND Foundation 46502423394](https://github.com/DaFum/grind-machine/actions/runs/46502423394), conclusion `success`, all seven jobs green |
| CI head | `a67045e303223d2c2fb848b51ce44915f707736c` on `docs/grind-pixel-forge-v1.1`. Its only difference from B0 is the plan and spec documents (`git diff --stat 1c5ab57 a67045e`: two files under `docs/superpowers/`). The firmware tree is B0's. |
| Working tree for this report | `3226cf1` (B0 plus the merged plan, PR #48), clean |
| Native build flags | `FELUCCA_BLE=0 DRUM_PACKAGE=1`, `GRIND_NATIVE` at the build's default (`tools/grind/run_ci.sh native`) |
| Toolchain | JieLi `jieli-linux-toolchains-20260730.1.tar.xz`, SHA-256 `a1545cdd...647bd`, pi32v2 Clang 4.0.1 |
| SDK | AC79 `AC79NN_SDK_V1.2.1_2023-12-13`, commit `d179b448...91aa491047` |
| Evidence source | Run artifacts `grind-native-evidence-attempt-1` (`resources.json`, `native-build.log`, `native-sha256.txt`, `T03/native.json`) and `grind-performance-evidence-attempt-1` (`performance.log`) |

Image hashes of the run (SHA-256): `felucca.bin` `2ce2336c...f593d`, `ota.bin` `cc98eed2...bdf5d`, package `felucca-UNTESTED.fwsc` `8f45fece...e1495`. Stored at `build/grind-evidence/native-sha256.txt` of the run.

## Measured resources (target, from the native lane)

| Region | Used | Limit | Free | Floor | Status |
|---|---:|---:|---:|---:|---|
| App flash | 436,784 B | 581,564 B | 144,780 B | 0 | PASS |
| App RAM `.data+.bss` | 95,724 B | 98,304 B | **2,580 B** | 0 | PASS |
| Pool | 323,340 B | 344,064 B | 20,724 B | 8,192 B | PASS |
| `.ram_text` | 909 insns, no calls | | | | PASS |
| Main stack, static path | 5,776 B | 24,320 B | 18,544 B | 6,080 B | PASS (diagnostic) |
| Interrupt stack, static path | 1,544 B | 7,936 B | 6,392 B | 1,984 B | PASS (diagnostic) |

`AGENTS.md` still quotes 95,160 B for the app RAM. The measured B0 value is 95,724 B; the 564 B difference is what PR #47 added. **App RAM is the binding constraint, not the pool.**

Not measured, therefore BLOCKED or NOT MEASURED and not to be read as PASS: main and interrupt stack high-water marks, audio deadline (all need the FM-1), the upstream comparison (`frozen-base-11` object unavailable, reported as `SKIPPED` in `historical-ref.log`). The Native0 (`GRIND_NATIVE=0`) image hashes are **not** part of this run (it built the native configuration only). They have to be produced from a clean B0 checkout before any RO result is called Native0-identical; until then that comparison is open.

## Target cost budget (`tests/target_budget.py`, instruction counts)

Run output of the same build: all budgets `ok`. Entries relevant to the candidates below: `smp_render` 284 (budget 296), `mix_part` 734 (731), `rev_room` 227 (210), `reson_block` 588 (588), `perf_block` 824 (793), `slicer_track` 675 (632), `fm1_alnk0_irq` 11,817 (15,188). Several entries sit above the number in the budget column and report `ok`; the budget check evidently has a tolerance, so use the tool's own verdict and not this column as the limit.

## Layout derivation (not a target measurement)

32-bit sizes from `clang --target=i386-linux-gnu -fsyntax-only -Xclang -fdump-record-layouts` over `core.h` with `GRIND_NATIVE=1`. This is a derivation of the declared layout. It does not replace the linked ELF.

| Type | Bytes |
|---|---:|
| `voice_t` (sample decoder state) | 44 |
| `smpl_loop_t` (LOOP / PING-PONG state) | 264 |
| `hh_t` (largest other model state) | 268 |
| `dm_state_t` (union of all model states) | 268 |
| `dvoice_t` | 444 |
| `reson_t` | 132 |
| `track_t` | 2,516 |

## Ownership and lifetime map

| Object | Section | Size | Writers / readers | Lifetime | Notes |
|---|---|---:|---|---|---|
| `trk[NTRK]` | `.bss` (app) | 8 x 2,516 = 20,128 B | audio ISR renders, main thread edits | always | contains `v[2]` and `lv[2]` voices |
| `trk[i].lv[2]` (layer voices) | inside `trk` | 8 x 2 x 444 = 7,104 B | `dv_alloc` / `dv_cut` / `smp_go` (hit), `smp_render` (ISR) | while a layer sounds | uses `sv`, `env[0]`, `k[0]`, `last`, `vel`, `age` and, in the decoder, `ms.sl.mode` (always 0 for a layer) |
| `vg_trk` | `.pool` | 2,516 B | UI thread (`vg_hit`, `vg_render`), never the audio ISR | while the engine view renders | private scratch; `lv` unused there (no layer) |
| `proj_slot[4]` | `.noinit` | 4 x 3,840 = 15,360 B | persistence, boot restore | across reset | not app `.bss` |
| `proj_old` | `.bss` (app) | 3,840 B (union of old record formats) | `project.c` old-format convert, `editor_backup.c` sizes | during an old-format load / restore | scratch, to be checked in RO02 |
| `var_buf[2]` | `.bss` (plain), `.ram_bss` (BLE) | 2 x 3,584 = 7,168 B | variation cache: active bank and park buffer, `var_who` says whose | while a slot is loaded | live data, not a spare copy |
| `lk_slot[4]` | `.bss` | 4 x 3,208 = 12,832 B | persistence, song rows (`chain.src[i].m`), `mo.b` write-back | while slots are loaded | live data; `mo.b` is the active bank inside `motion.c` |
| `fx` buses, `rs_buf`, `ua8_ring` | `.pool` | (see pool total) | DSP / USB | always | pool, not app RAM |

Source anchors: `project.c` (`proj_slot` l.116, `lk_slot` l.135, `var_buf` l.151-153, `proj_old` l.357-361), `core.h` (`track_t`, `dvoice_t`, l.140-256), `dm_dsp.c:78` (`vg_trk`), `drum_core.c` (`dv_alloc`, `dv_cut`, `dv_oldest`).

## Behaviour references

Run on B0's tree in CI: Host Core, Host Upstream, WASM and web, Performance, Native firmware and packages, Asset and license evidence, Foundation gate: all success. The deterministic sample and UI references are those of the existing suites (`tests/drum_test.c`, `slot_test.c`, `sampenv_test.c`, `ui_test.c` ...), run per package.

Open: historical BENCH values are not used here; no FM-1 is attached, so device timing stays NOT MEASURED.

## Candidate list (RO00.5)

| # | Candidate | Expected effect | Risk / missing evidence | Fallback |
|---|---|---|---|---|
| C1 | Layer voices as a compact type (RO01) | App RAM: up to 16 x (444 - ~80) = ~5.8 KB, the only candidate larger than the 2,580 B free | audio hot path (`smp_render` cost budget), allocator and stealing; decoder reads `ms.sl.mode` | keep `dvoice_t` layers |
| C2 | Drop `track_t.lv` from `vg_trk` (RO01.4) | Pool 888 B | needs a second track type; pool is not the bottleneck | discard |
| C3 | Share `proj_old` with an exclusive scratch (RO02) | up to 3,840 B | all load / restore / boot callers must be disjoint from the other user; ISR must not touch it | keep |
| C4 | Variation / lock cache re-use (RO02) | up to 7,168 B / 12,832 B | live data with quantized switching; needs a full lifetime proof; no flash write on switch | keep |
| C5 | DSP idle shortcuts, LCD damage (RO03) | CPU, not RAM | tails and re-activation; no device timing here | discard unless a proven, behaviour-identical case turns up |

## Reproduce

```bash
git rev-parse HEAD
gh run view 46502423394 --repo DaFum/grind-machine
python tools/build.py --gen-only
sh tests/run_grind_tests.sh all
```
