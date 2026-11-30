# PIXEL FORGE baseline (PF00)

Start state for PF01 onward. Documentation only: no firmware change belongs to PF00. Optimisation history: [B0](resource-optimization-baseline.md) and [RO results / B1](resource-optimization-results.md).

## T01: identity and resources

| Item | Value |
|---|---|
| PF00 start (working tree) | `afe51b1e78a142940b4ee563b57544cc244276fd` on `claude/upbeat-mccarthy-7ko6i6`, clean |
| Firmware tree | identical to B1 `4e8cf64240627bf02f91fc06576e0545fdb7e5d4`: `git diff --stat 4e8cf64 HEAD` touches only `docs/grind/resource-optimization-results.md` |
| Contains B1 | yes (`4e8cf64` is an ancestor) |
| Upstream change since B1 | none checked on `main`; the branch is based on `3226cf1`. A newer `main` requires the affected evidence to be repeated before PF01 starts. |
| Matching CI run | [GRIND Foundation 46511368241](https://github.com/DaFum/grind-machine/actions/runs/46511368241), `workflow_dispatch`, `headSha` `4e8cf64`, run conclusion `failure` only because `Performance` was cancelled (macOS runner never started, no steps). Host Core, Host Upstream, WASM and web, Native firmware and packages, Asset and license evidence and Foundation gate: success. No run exists for `afe51b1` itself (documents only). |
| Native flags | `FELUCCA_BLE=0 DRUM_PACKAGE=1`, `GRIND_NATIVE` at the build default (native lane of `tools/grind/run_ci.sh`) |
| Toolchain / SDK | JieLi `jieli-linux-toolchains-20260730.1.tar.xz` (pi32v2 Clang 4.0.1) and AC79 SDK `AC79NN_SDK_V1.2.1_2023-12-13` commit `d179b448...91aa491047`, as B0 (the lane verifies both hashes) |
| Evidence retrieved | `gh run download 46511368241 --pattern 'grind-native-evidence-attempt-*'` (`resources.json`, `native-build.log`, `native-sha256.txt`, `T03/native.json`), read in this session |

### Resource table (independently retrieved, run 46511368241)

| Region | B0 `1c5ab57` | B1 = PF00 start `4e8cf64` | Limit | Free at PF00 | Floor |
|---|---:|---:|---:|---:|---:|
| App RAM `.data+.bss` | 95,724 B | **85,804 B** | 98,304 B | **12,500 B** | 0 |
| Pool | 323,340 B | 322,580 B | 344,064 B | 21,484 B | 8,192 B required |
| App flash | 436,784 B | 437,616 B | 581,564 B | 143,948 B | 0 |
| `.ram_text` | 909 insns | 909 insns, no calls | n/a | n/a | n/a |
| `.noinit` | `proj_slot[4]` 15,360 B | unchanged | n/a | n/a | n/a |
| Main stack, static path | 5,776 B | 5,776 B | 24,320 B | 18,544 B | 6,080 B |
| Interrupt stack, static path | 1,544 B | 1,532 B | 7,936 B | 6,404 B | 1,984 B |
| Main / ISR stack high-water, audio deadline | BLOCKED | BLOCKED | needs the FM-1 | n/a | n/a |

Separate regions are not added to the app free bytes: pool, `.noinit` and flash are different memories. `.noinit` is a derived figure from the declaration (`project.c`), not a separate native report line. Artifact hashes (SHA-256, from `native-sha256.txt` of the run): `felucca.bin` `e052cee0...e68da`, `ota.bin` `cc98eed2...bdf5d` (identical to B0: the loader is frozen), package `felucca-UNTESTED.fwsc` `2a442583...a6f3`, ELF `7c360058...9b445` (`resources.json`).

### Legacy reference (Native0)

Not available. The CI native lane builds the default configuration only; no `GRIND_NATIVE=0 FELUCCA_BLE=0` image and no toolchain exist in this environment, so there are no Native0 hashes for B0 or PF00. This is an open gap, not a PASS: before PIXEL FORGE ships, a clean B0 checkout has to be built with the pinned inputs (`GRIND_NATIVE=0 FELUCCA_BLE=0`, `sha256sum build/felucca.bin build/loader/ota.bin`) and compared with the same build at the result commit. Byte comparison additionally needs reproducible build timestamps; whether the build embeds them is not checked here and has to be stated when the comparison is made. The host `GRIND_NATIVE=0` behaviour is covered by the UI, boot and editor-pattern suites (T03).

### Historical, not current

`docs/PERFORMANCE.md` (BENCH on the FM-1, 2026-10-08, commit `243c58e`) and the 95,160 B in `AGENTS.md` are historical. They do not describe PF00. No measured resource reserve or timing is claimed for the current firmware on a device.
