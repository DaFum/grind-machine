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

Superseded (2026-12-01): the non-required CI job `Native0 image identity` now builds B0 and the result commit with `GRIND_NATIVE=0` and the pinned inputs; `felucca.bin` and `loader/ota.bin` are byte-identical (hashes in `pixel-forge-acceptance.md`, run 46649877756 on `1df3153` and earlier runs). The text below is the state at PF00, kept as history. Not available then: the CI native lane built the default configuration only; no `GRIND_NATIVE=0 FELUCCA_BLE=0` image and no toolchain exist in this environment, so there are no Native0 hashes for B0 or PF00. This is an open gap, not a PASS: before PIXEL FORGE ships, a clean B0 checkout has to be built with the pinned inputs (`GRIND_NATIVE=0 FELUCCA_BLE=0`, `sha256sum build/felucca.bin build/loader/ota.bin`) and compared with the same build at the result commit. Byte comparison additionally needs reproducible build timestamps; whether the build embeds them is not checked here and has to be stated when the comparison is made. The host `GRIND_NATIVE=0` behaviour is covered by the UI, boot and editor-pattern suites (T03).

### Historical, not current

`docs/PERFORMANCE.md` (BENCH on the FM-1, 2026-10-08, commit `243c58e`) and the 95,160 B in `AGENTS.md` are historical. They do not describe PF00. No measured resource reserve or timing is claimed for the current firmware on a device.

## T02: ownership, native dependencies and available peak sources

Read from `b61b58d` (firmware tree of B1). Commands: the three `git grep` patterns of plan T02 Step 1 over `firmware/src`, `firmware/src/grind`, `tests`, `tests/grind`. Line numbers are anchors; the symbol is the contract.

### Key / recording route (what decides an audio-only mode)

| Symbol | Where | Role |
|---|---|---|
| `seq_mode_now()` | `ui.c:246` | returns 0 drum keys, 1 the UI owns the keys (STEP grid, COMP, TRACKS, NAME), 2 TRACKS armed (keys play and record), 3 KEYS; set into `song.seq_mode` at `ui.c:270/282/296/365`, `ui_input.c:1334/1515`, `ui_name.c:78/206`, `ui_preset.c:163/319` |
| `keyboard_block()` | `seq.c:601`, called `seq.c:1033` | consumes `fm1_in.notes`: PERFORM and MUTE layers first (no note, no MIDI, nothing recorded), then `song.seq_mode == 3` (`keys_on`), `== 1` (presses dropped, releases kept), else the drum keys |
| `input_hit()` / `rec_hit()` | `seq.c:467` / `seq.c:420` | `input_hit` hits the drum and, if recording is armed, calls `rec_hit`; also reached from MIDI (`seq.c:757`) and `keys_on` (`seq.c:515`) |
| `keys_tie()` | `seq.c:533` | KEYS live record's TIEs |
| consumers outside seq/ui | `perform.c`, `midi_learn.c`, `ui_learn.c`, `ui_tools.c`, `bt_midi.c` (comments name `keyboard_block`) | the layers that take keys before the hit |
| tests that fix the contract | `drum_test.c:1245-1277`, `sampenv_test.c:639/751`, `ui_test.c:1234/1286/1318/1327/2493/2701`, `micro_test.c`, `acid_test.c`, `editor_backup_test.c:659`, `tests/grind/test_be_runtime.c:263` | any new mode must not change these |

Consequence: a purely visual or audible-only mode must be placed **after** `seq_mode_now()` has decided and must not add a fifth `song.seq_mode` value that existing `== 1` / `== 3` tests would misread; recording happens only inside `input_hit`/`rec_hit`, so there is exactly one place to gate recording.

### Peak sources (`trk[].peak`)

Writers: the audio render per track (`track_t.peak`, `fx.c`). Readers that **also clear**: `draw_mix` (`ui_draw.c:1603`), `draw_pads` (`ui_draw.c:1699`), `draw_home_lev` (`ui_draw.c:3180`). Meter state: `mx.meter[]` (`ui_draw.c:1578-1606, 1686-1702`, `MX_LW 34`). Other peaks (`reson.c` `peak`, `comp.peak` at `comp.c:189/205`) are per-effect, not per-track level. Consequence: three pages clear the same value, so a visualizer must read `peak` **without** clearing it or hold its own copy; two consumers in one frame would otherwise see 0.

### LCD region and damage

| Item | Source value |
|---|---|
| Graph strip | `Y_GRAPH 61`, `H_GRAPH 120` (`ui.c:56-57`), canvas `CV_MAX = 240 x 124` (`gfx.c:13`) |
| Pads | `PD_W 56`, `PD_H 44`, `PD_GAP 4`, 4 x 2 pads from `Y_GRAPH + 4`, counter row `PD_CNT_Y` (`ui_draw.c:1651-1656`) |
| Damage | `rg_plan(&sig, signature, x, y, w, h)` (`ui_draw.c:147`): the whole rectangle or, after a popup, the parts it left; callers at `ui_draw.c:1704/1714/1727/2412/2557/2606/2851/2858` and `ui_preset.c:397` |
| Full repaint trigger | `graph_signature()` (`ui_draw.c:2264`), `gx_mask()` (`ui_draw.c:2253`, the dissolve) |
| Menu | `MI_COUNT` = 12 rows in both variants (`COLOR` .. `BACK`; native has BLUETOOTH where stock has USB AUDIO), `MENU_Y0 40`, `MENU_DY 13`, hints `MENU_HY 196` (`ui_menu.c:10-26`). The twelfth row ends at y 196: a 13th row overlaps the hints. |

### Pages

`PAGES[]` (`pages.c:36-90`) has 44 rows with `GRIND_NATIVE=1` and 38 with `GRIND_NATIVE=0`: the six `GRIND` pages (`SC_GRIND`) sit inside `#if GRIND_NATIVE` (`pages.c:75-82`). Scopes: `SC_TRACK`, `SC_GLOBAL`, `SC_GRID`, `SC_MIX`, `SC_GRIND` (`pages.c:7`); empty columns are `0xFF`; pages `STEP`, `MOTION`, `SONG`, `DEST`, `TRACKS` have no knob columns. Add page-count assertions only after PF01 settles the style list; the stock count 38 is the Native0 invariant.

### Commit / undo fields (native runtime)

`gmrt.ctl.native_revision` (`controller.c:34-97`, bumped on every accepted change of the live pattern), `gmrt.undo_id` (`runtime.c:41/78/131/174`, advanced by every publish, edit and undo), `be_cfg_known` / `be_undo_known` (`be_runtime.c:18-253`: whether the live pattern's config is known or only the panel's), `be_post_commit` (`be_runtime.c:271`), `be_undo_hook` (`be_runtime.c:280`), `gm_runtime_commits()` (`runtime.c:60`). Any visual state derived from the active style must use `active_config` only when `be_cfg_known` is set.

### Include order and test hooks

`felucca.c` includes (order, native part): `seq.c` (l.66), `grind/amalgam.c`, `grind/seq_adapter.c`, `grind/runtime.c`, `grind/ui.c` (l.68-71), `bench.c`, `audio.c`, `enc.c`, `panel.c`, `pages.c`, `ui.c`, `ui_draw.c`, `ui_menu.c`, `ui_input.c` (l.73-81), later `storage.c`, `project.c`, `editor*.c`, and `grind/boot_ui.c` (l.217, after UI, project and editor). Host harnesses: `tests/ui_host.h`, `tests/sim_host.h` (both must define any new `ui*.c` hook or the simulator link fails), `tests/drum_host.h` (includes `seq.c` directly: any `seq.c` change needs it too).

Host timing and counters: `fm1_ticks()` (host: 1 ms per call, `ui_host.h:66`; sim: from `sim_samples`, `sim_host.h:29`), `fm1_ms` (`core.h:293`, `sim_host.h:27`), `song.cpu_q8` and `song.sheds` (`core.h:275/277`, written by `audio.c:57/125-126`), LCD counters `host_fill_px` and `host_wins` (`ui_host.h:18-43`). `felucca_dbg` exists in `audio.c:14-19` (real struct, `.noinit`) and as a different stub in `ui_host.h:92` (`stage, page, home, ui_frames` only): portable or native UI code must not read `felucca_dbg.late` or `last_us`.

### Danger matrix

| Risk | Path / symbol | Consequence for PF |
|---|---|---|
| Hidden REC and preset turns | `seq_mode_now()`, `input_hit` -> `rec_hit`, `ui_preset.c:163/319` | an audio-only mode must not arm or disarm recording; presets own the keys (`pl_on`) and force mode 0 |
| Candidate vs active config | `be_cfg_known`, `gmrt.ctl.active_config` | a visual form chosen from a candidate (not committed) would show a style that does not play |
| Stale undo after a manual edit | `gmrt.undo_id`, `native_revision` | a cached visual identity must be keyed on the revision, not on the page |
| Duplicate peak clearing | `ui_draw.c:1603/1699/3180` | visualizer must not clear `peak` (see above) |
| Full-graph repaint | `graph_signature()` (`ui_draw.c:2264`) | a changing visual feeds the signature: a naive animation repaints the whole 240x120 every frame; use the existing `rg_plan` windows |
| Popup redraw and quality switch | `rg_plan` partial repair, `ui.graph_sig` | switching quality must reset the signature once, not per frame |
| 13th menu row | `MENU_DY 13`, `MENU_HY 196` | a PIXEL FORGE option needs an existing row, a sub-page, or a re-layout: a new row overlaps the hints |
| Boot deadlines | `GM_BOOT_DURATION_MS 400u` (`boot_anim.h:5`), `tests/grind/test_boot_draw.c:64/174/221`, `test_boot_ui.c:43/55/270` | BLAST IGNITION's timing is pinned by those tests; `270` samples near the 32-bit wrap |
| Web scene sampler | `web/sim/boot-preview.js`, `tools/build_sim.sh`, `tests/grind/browser_smoke.mjs` | the simulator renders the same frames; native and stock builds are both smoke-tested |
| Native0 identity | `#if GRIND_NATIVE` | every PF symbol stays behind it; 38 pages and unchanged output with the flag off |

No blocker found that stops PF01. Open item carried from T01: no Native0 image hashes.

## T03: measurement procedure (no new gate)

### Baseline host evidence (this session, `afe51b1`, Linux x86-64, GCC, firmware tree = B1)

| Suite | Result |
|---|---|
| `sh tests/run_grind_tests.sh all` | exit 0 |
| `tests/ui_test.c`, `-DGRIND_NATIVE=0` | exit 0 |
| `tests/ui_test.c`, `-DGRIND_NATIVE=1` | exit 0 |
| CI Host Upstream, Host Core, WASM and web, Native, Asset and license, Foundation gate (run 46511368241) | success |
| CI Performance (`tools/grind/run_ci.sh performance`, macOS, host instruction counter) | **not measured**: the `macos-15` job never started and was cancelled. The same lane reports `SKIPPED` for its cost checks without a counter (B0 log: LFO slot, drum render, boot, HALL/ROOM cost). |
| Frozen-file check (`check_untouched.py`) | green only in the CI native lane; locally it fails on the shallow clone (T01 / RO05) |

LCD pixel and window counts come from the existing host counters `host_fill_px` and `host_wins` (`tests/ui_host.h:18-43`), read by the existing playhead, boot and pad cases of `ui_test.c`, `tests/grind/test_ui.c` and `test_boot_draw.c`. PF tests reuse those counters; no wall clock is mocked. Baseline numbers of those fixtures are recorded by the PF05 comparison runs, not re-derived here.

### Device workload matrix (like for like, no flashing by this plan)

Only on a device the user has explicitly authorised, with the exact PF00 build already on it. Same kit, pattern, tempo and effects in every row; each compared with PIXEL FORGE OFF, REDUCED and FULL, and once with external clock:

1. normal PLAY, dense blast at high tempo;
2. 7/4;
3. heavy synth / FX kit;
4. rapid page and encoder changes;
5. STOP and manual hits;
6. popup and restore paths.

Record `song.cpu_q8`, `song.sheds`, `felucca_dbg.late` and `last_us` where the build has them, UI update time, and pixels / windows per update. BENCH (`tools/fm1_bench.py`) mutes output and disables shedding, so it is not a substitute for normal playback; it is not run here. Without an authorised device every device row is **BLOCKED / not measured**, and no real-time claim is made.

### Initial optional budgets (starting values, to be amended after measurement)

| Parameter | Starting value |
|---|---|
| Tile | `PF_TILE = 16` |
| Pixels per update | 1,024 (FULL) / 256 (REDUCED) |
| Nominal scheduling | 67 ms (FULL) / 150 ms (REDUCED) |
| FULL -> REDUCED | about 70 % CPU (Q8) |
| OFF (temporary) | on a shed or above 85 % |
| Recovery | below 60 % for 2 s |

These are the specification's defaults, not measured limits. A 128 x 80 artistic area is an envelope, not a whole-frame redraw at 15 Hz: sweeping 40 tiles at 4 tiles per update takes 10 updates, so the design prefers a smaller moving region or sparse dirty regions over claiming 15 full-image frames per second, and must stay legible on the smaller region.

### RAM accounting

- Planning target: at most **512 B** of added static state across all PF packages, relative to the verified start (app RAM 85,804 B, 12,500 B free). It is a planning value, not a new hard limit.
- RO savings (-9,920 B app RAM, -760 B pool, +832 B flash) are reported separately from PF growth; no single unexplained net figure.
- Each PF package records measured app, pool, flash, stack and ISR deltas from the CI native lane (`resources.json`), not from layout derivations.
- If app RAM would exceed 98,304 B: stop and report the measured total (AGENTS.md); do not reduce the voice cap or the pool floor. If the 512 B estimate is exceeded but the limits pass, explain the trade-off and shrink state before adding features.

## PF00 completion

RO06 is complete and linked (B0, B1, results). This report holds exact commits and CI run, the measurements available and missing (Native0 hashes, Performance, all device values), the starting assumptions and the comparison workloads. It is not a release gate and does not qualify the firmware on hardware.

## PF02 measurements so far (native CI lane, PF growth separate from the RO savings)

All runs: `workflow_dispatch` on `claude/upbeat-mccarthy-7ko6i6`, native lane `FELUCCA_BLE=0 DRUM_PACKAGE=1`. Deltas are against B1 (`4e8cf64`, run 46511368241). Layout derivations are not used here.

| Package / commit | CI run | App RAM | Pool | App flash | Main stack (static) | ISR stack (static) | Result |
|---|---|---:|---:|---:|---:|---:|---|
| B1 | 46511368241 | 85,804 B | 322,580 B | 437,616 B | 5,776 B | 1,532 B | PASS |
| T08 `71dab7e` (adapter, not yet referenced) | 46520621954 | 85,804 B (+0) | 322,580 B (+0) | 439,424 B (+1,808) | 5,776 B | 1,532 B | PASS |
| T09 + T10 `98d82bd` (page, audition, MOTION row) | 46530458228 | 85,864 B (+60) | 322,580 B (+0) | 440,036 B (+2,420) | 5,772 B | 1,532 B | PASS |
| T11 `94ae7d2` (renderer) | 46535433723 | **85,888 B (+84)** | 322,580 B (+0) | 441,572 B (+3,956) | 5,916 B (+140) | 1,532 B (+0) | PASS |
| T12 `4a27823` (load policy, overrun, input hold) | 46538703617 | **85,888 B (+84)** | 322,580 B (+0) | 441,732 B (+4,116) | 5,916 B (+140) | 1,532 B (+0) | PASS |
| T13 + T14 `bc9bc81` (commit feedback, profile-driven dissolve) | 46545787680 | **85,940 B (+136)** | 322,580 B (+0) | 442,708 B (+5,092) | 6,428 B (+652) | 1,532 B (+0) | PASS |
| T15 + T16 `c85ab68` (ten view accents, review fixes, SOUND/FX strip, LFO, SONG) | 46552135385 | **86,016 B (+212)** | 322,580 B (+0) | 446,260 B (+8,644) | 6,432 B (+656) | 1,532 B (+0) | PASS |
| PF03 review rounds `5f7f22e` (Native0 gating, Q33 shapes, buses / DEST / CUT, page rows, review fixes) | 46569204836 | **86,068 B (+264)** | 322,580 B (+0) | 449,120 B (+11,504) | 6,068 B (+292) | 1,532 B (+0) | PASS |
| PF03 after the owner follow-up `6ab756a` (pad ownership, banded marks, source phase, SONG origin, optional-window guards) | 46574302066 | **86,116 B (+312)** | 322,580 B (+0) | 450,224 B (+12,608) | 6,072 B (+296) | 1,532 B (+0) | PASS |

- PF growth of app RAM so far: **+84 B against the planning target of at most 512 B** (about 16 %), 12,416 B app RAM free. This is the linked, measured figure; the first two rows show that unreferenced static state is dropped by the linker and says nothing about its size. The pool is untouched; flash growth 3,956 B of 139,992 B free.
- The static main stack path grew by 140 B (5,916 B of 24,320 B, 18,404 B free), the interrupt path did not change. Both stay diagnostic; high-water marks are NOT MEASURED.
- Run 46535433723: all seven jobs success, including `Performance` (macOS). Its host instruction-counter checks still report `SKIPPED` (counter unavailable), so no render-cost figure was produced; this is not a performance PASS for the renderer.
- Open: device timing (LCD window cost, `song.cpu_q8`, sheds) NOT MEASURED; Native0 hashes still missing.

**PF02 status (T08-T12 done).** All seven CI jobs of run 46538703617 are success, `Performance` included (its instruction-counter cost checks still `SKIPPED`, see above). PIXEL FORGE costs **84 B of static app RAM**, 0 B pool and 4,116 B flash against B1; the T12 policy added no RAM (the controller state was already linked at T11). App RAM stays at 85,888 B of 98,304 B with 12,416 B free, the pool floor is untouched (21,484 B free, 8,192 B required). Against the planning target of at most 512 B this is about 16 %. Not measured: device timing of the LCD tiles and the draw loop, `song.cpu_q8` and sheds under PIXEL FORGE, stack high-water marks, Native0 image hashes. The 3 ms draw limit, the 70 % / 85 % thresholds and the 256 px tile are starting values.

**PF03 so far (T13, T14).** Run 46545787680 on `bc9bc81`: all seven CI jobs success. PIXEL FORGE costs **136 B of static app RAM** against B1 (+52 B for the commit note and the feedback record), still about 27 % of the 512 B planning target, 12,364 B app RAM free. The static main-loop stack path grew by 512 B (6,428 B of 24,320 B): `pf_ui_feedback_poll` holds two 64-step spans (2 x 256 B) on the stack for the bounded copy; it is a diagnostic figure, not a high-water mark, and the stack stays far from its limit. Possible later reduction: copy only the visible bank for whole-pattern commits. T14's dissolve per-step whole-graph redraw is unchanged and not charged to the pixel budget.

**PF03 T15/T16.** Run 46552135385 on `c85ab68`: all seven CI jobs success. PIXEL FORGE now costs **212 B of static app RAM** against B1 (+76 B for the KEEP / LOCKS / LIVE marks, the strip state and the commit identity), about 41 % of the 512 B planning target; 12,288 B app RAM free, pool untouched (21,484 B free). Flash +8,644 B against B1 (135,304 B free). The static main-loop stack path stays at 6,432 B of 24,320 B. Not measured: device timing of the strip and mark redraws, the cost of the extra graph redraw each mark causes (a mark starts and ends once per cause), stack high-water marks, Native0 image hashes.

**PF03 after the review rounds (earlier measurement).** Run 46569204836 on `5f7f22e`: all seven CI jobs success. App RAM 86,068 B (+264 against B1, 12,236 B free), about 52 % of the 512 B planning target; pool unchanged (322,580 B, 21,484 B free, floor 8,192 B); app flash 449,120 B (+11,504 against B1, 132,444 B free); static main stack 6,068 B of 24,320 B, interrupt stack 1,532 B. The RO01 / RO02 savings apply to the GRIND build only (`GRIND_NATIVE=1`); the `GRIND_NATIVE=0` source is identical to the base by preprocessed-source comparison, with no binary-hash comparison yet. Still not measured: device timing, LCD transfer and input latency (the dissolve repaints the whole graph per level), stack high-water marks, Native0 image hashes.
