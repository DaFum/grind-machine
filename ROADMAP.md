# GRIND MACHINE — Development Roadmap

> **Status snapshot: 2026-12-03, updated 2026-12-09 (BE05 T14 merged in #65, main b795efd6).** Source of truth for implementation status at the audited main commit, not a substitute for the design specifications, acceptance reports, or existing release policy. This document distinguishes merged code, preview publication, test evidence, and real-device qualification. Proposed ordering below is not a new product-scope approval or release gate.

## 1. Current baseline

| Item | Evidence |
| --- | --- |
| Audited main | [`976019ecf26b5de5e4ef4c77d637bc434fd28eb9`](https://github.com/DaFum/grind-machine/commit/976019ecf26b5de5e4ef4c77d637bc434fd28eb9), merged 2026-12-02 |
| Firmware baseline of the documentation | [grind-v0.1.0-preview.21](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.21), published 2026-12-10 from `ce2b278` (firmware tree `92ec554`; a documentation-only preview such as .22 is described by its own notes in `docs/releases/` and by its generated build identity, never by a hash inside the documentation it ships) (main after #72; BE01 to BE06, ten GRIND pages); tag, package, notes and `SHA256SUMS.txt` name that one commit; hardware-unqualified. Earlier: [preview.19](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.19) (2026-12-07, `b926606`; BE02 and BE03, nine GRIND pages) is historical |
| Preview .20 (known inconsistent, left as it is) | The tag `grind-v0.1.0-preview.20` points at `39958fb` (#67, BE06), where the release was first published on 2026-12-09. On 2026-12-10 the workflow was run again with that tag from `ce2b278`: the release then carried a second package (`grind-machine-ce2b278.fwsc`), a `SHA256SUMS.txt` and `LICENSES.zip` of `ce2b278`, and notes naming `ce2b278`. The owner decided to leave it unchanged; do not install from it, use .21. The cause (a workflow that accepted an existing release without comparing its tag with the built commit) is closed by the preview guard in [#73](https://github.com/DaFum/grind-machine/pull/73) (`tools/grind/preview_guard.py`). |
| Latest implementation merge | [#49 — RO00–RO06 and PF00–PF05](https://github.com/DaFum/grind-machine/pull/49); [#50](https://github.com/DaFum/grind-machine/pull/50) was stacked on the implementation branch before #49 |
| Foundation CI | [46835038836](https://github.com/DaFum/grind-machine/actions/runs/46835038836): all eight jobs successful on the audited commit |
| Preview build / publish | [46835071830](https://github.com/DaFum/grind-machine/actions/runs/46835071830): success on the same commit |
| Main since the snapshot | Advanced to [`26eb6f8`](https://github.com/DaFum/grind-machine/commit/26eb6f8aa9010b1353f54379eb15ea7bdff6c40f) (2026-12-05: #53 TALON findings, #54 artwork, [#55](https://github.com/DaFum/grind-machine/pull/55) GM-016 SKIN exciter range and the per-block MIDI event bound); preview [grind-v0.1.0-preview.18](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.18) was published from it. The CI rows and resource figures in this document are still those of 976019e; BE02 was merged as [#56](https://github.com/DaFum/grind-machine/pull/56) (67276fb, 2026-12-06); its native lane measured `RAM .data+.bss` 86,320 B of 98,304 B. The Native0 pin moved to 26eb6f8 (the merged #55) and the job passes: `felucca.bin` and `ota.bin` are identical to it. PR #70 (S20-F01, one classifier for the 16 project record formats, shared by the boot path and the device backup) changes shared code outside `GRIND_NATIVE`: the Native0 job showed `felucca.bin` differing from 26eb6f8 (its only firmware change), the owner approved variant A, and the pin moved to its firmware commit 3918d344. PR #71 (S20-F02, one linked-bank matching rule for boot, backup, restore and write protection) is the next shared change outside `GRIND_NATIVE`: `felucca.bin` differed from 3918d344 (GRIND_NATIVE=0 image 412,492 B to 412,396 B, `RAM .data+.bss` 88,312 B and pool 323,376 B unchanged, `loader/ota.bin` identical), the owner approved the re-pin, and the pin moved to its firmware commit a1b9628f. |
| DSP integrity package (merged, #57; published in Preview .19) | Tests and evidence only, no firmware change: the declick contract (`tests/drum_test.c`), the RESON bounds proof ([docs/grind/reson-bounds.md](docs/grind/reson-bounds.md)) and the FX bounds sweep (`tests/fx_bounds_test.c`, [docs/grind/fx-bounds.md](docs/grind/fx-bounds.md)). FX bounds package closed: no overflow found with legal parameters, no DSP change; the master pre-clamp and the limiter pre-shift stay as they are; the unproven ranges (O1 to O6 in that page: per-track ceiling, chorus and reverb wet, limiter step, `spk_bass`, bus wrap-around) are open analytical proofs, not defects, and not release gates. |
| Engineering hardening EH03 (merged, PR #78, in Preview .23) | IER-003 / IER-004 plus follow-ups R01-R05: the boundary proves variation capacity itself, a copy switch files the outgoing variation from a boundary snapshot, the cue's clean baseline survives concurrent edits, and deferred storage callers file a published cue's outgoing pattern before they overwrite the staging buffer. HOST-TESTED and CI-built; native RAM .data+.bss 86712 of 98304 B (CI). Boundary and `cue_poll` cost NOT MEASURED (the Performance lane's cost checks were skipped: no host counter), no independent review yet, Native0 keeps the defects (owner decision). [docs/grind/eh03-variation-transaction-integrity.md](docs/grind/eh03-variation-transaction-integrity.md) |
| Preview.24 hardening R01-R07 (feature branch, not merged) | R01 REC hold over an open question, R04 reply-cache expiry, R06 live picture while blocked (all GRIND_NATIVE only), R05 shared pointer gestures, R02 installer selection, R03 revocable editor connect. R07 (BLE scan ordering) deferred: callback context and stack baseline unproven. HOST-TESTED only; target cost, RAM and CI NOT VERIFIED, no independent review. [docs/grind/preview24-hardening.md](docs/grind/preview24-hardening.md) |
| Open PRs | None returned at the snapshot (all states checked separately; no inference about unpublished/local work) |
| Device qualification | BLOCKED / NOT MEASURED; no demonstrated physical FM-1 validation for this preview |
| Build scope | GRIND_NATIVE=1, plain non-BLE preview; GRIND_NATIVE=0 stays the default and is byte-identical to B0 in the pinned comparison |

**What is available now:** 22 portable algorithm IDs plus the selectable 7/4 MATH entry (23 style choices), eight tracks, native pattern generation and boundary publication, ROLE KIT, KEEP/UNDO/FREE/VARY, style browser, SINK/SWELL/CUT/MOVE, SOUND MORPH, RHY/TIME layer mutation and LOCKS, PADS, music-reactive PIXEL FORGE (ARP 12/12 in Preview .21; 11/11 in Preview .19), MOTION OFF/REDUCED/FULL, one-second interruptible BLAST IGNITION, shared-source WASM simulator, USB web editor, preview installer and bilingual interactive playbook. These are source/preview capabilities, not a claim that every physical device works.

### Status vocabulary

| Status | Meaning |
| --- | --- |
| IMPLEMENTED | Merged functional code and relevant evidence exist; not synonymous with hardware qualification. |
| IMPLEMENTED WITH GAPS | Main functional scope is merged, but named deviations or incomplete acceptance remain. |
| PARTIAL | Subset of the approved scope is implemented. |
| PLANNED | Design/plan exists; the described feature implementation was not found on audited main. |
| OPEN / BLOCKED | Work, decision or evidence is outstanding; BLOCKED names a prerequisite that is absent. |
| INHERITED | Existing upstream capability and/or regression evidence; original historical plan acceptance was not fully re-audited. |

## 2. Resource budget and test evidence

The baseline B0 is the firmware at 1c5ab57, B1 is the resource-optimization reference at 4e8cf64, and the final column is the current native CI measurement. B0/B1 are documented historical measurements, not current HEAD.

| Region | B0 | B1 | Current main | Remaining |
| --- | ---: | ---: | ---: | ---: |
| App RAM (.data+.bss) | 95,724 B | 85,804 B | **86,728 B** | **11,576 B / 98,304 B limit** |
| Pool | 323,340 B | 322,580 B | 322,648 B | 21,416 B raw; 13,224 B above the 8,192 B floor |
| App image / flash | 436,784 B | 437,616 B | 472,848 B | 108,716 B against the documented 581,564 B ceiling |

- RO saved 9,920 B app RAM (6,080 B compact sample-layer voices + 3,840 B shared conversion scratch); no features, voice cap or cache capacity removed. Pool saving: 760 B. RO03 DSP/LCD optimization candidates were not selected; RO04 feature removal was unnecessary.
- PIXEL FORGE and subsequent changes consume 924 B of app RAM relative to B1 (180% of the 512 B planning target, which was a planning figure and not a hard allocation; the later BRUTAL EVOLUTION work accounts for most of it). Net app RAM improvement versus B0: 8,996 B. Re-measure every future build; do not treat the free reserve as a feature allocation.
- [Native CI log](https://github.com/DaFum/grind-machine/actions/runs/48244208857) (PR #65 head 799c18e4, merged as main b795efd6; BE05 T12+T13 was 3f4f4c42: image 462,440 B, app RAM 86,684 B): image 472,848 B, app RAM 86,728 B, pool 322,648 B (unchanged), `fm_render` 77 (budget 83), `ins_sine` 80; all eight lanes green incl. Performance and Native0 image identity; the Foundation gate reports T03 PASS; the [merged-main run](https://github.com/DaFum/grind-machine/actions/runs/48256102264) for b795efd6 reports the same native figures and T03 PASS, but its overall conclusion is failure because its Performance job was cancelled, so the all-green run above is the reference; hardware_status BLOCKED (the earlier B1 table is from run 46835038836). BE05 T14 cost +44 B of app RAM and +10,408 B of image (the BE_GET/BE_SET session transfer and the equality-aware writer hooks). [RO baseline](docs/grind/resource-optimization-baseline.md) · [RO results](docs/grind/resource-optimization-results.md) · [PF baseline](docs/grind/pixel-forge-baseline.md).

| Verification lane | Current result | Qualification / caveat |
| --- | --- | --- |
| Host Core | PASS | Core and GRIND suites; not a physical target test. |
| Host Upstream | PASS | Existing firmware regressions; Native0/1 host paths. |
| WASM and web | PASS | Actual shared-source simulator and browser lane; not LCD bus timing. |
| Native firmware and packages | PASS | Linked target resource evidence and existing static checks; hardware status BLOCKED. |
| Native0 image identity (diagnostic) | PASS | felucca.bin and loader/ota.bin byte-identical to B0 in the pinned toolchain/environment. |
| Performance | Job PASS; cost measurements partly SKIPPED | Host instruction counter unavailable; historical comparison unavailable. Do not infer measured CPU or device headroom. |
| Asset and license evidence | PASS | Existing manifest/evidence checks; distribution limitations in LICENSING.md still apply. |
| T03 call-site audit | PASS (CI, PR #65 head 799c18e4) | `docs/grind/callsite-audit.json` pins the reviewed firmware tree and lists 62 integration points in all nine areas, none open; `tools/grind/run_ci.sh t03` is BLOCKED outside CI because native, host, WASM and resource facts come from the CI lanes. The audit must be re-reviewed whenever `firmware/` changes. |
| Foundation gate | PASS | Existing gate only; not a hardware release approval. |

[Native0 comparison log](https://github.com/DaFum/grind-machine/actions/runs/46835038836/job/143301282024) · [Performance log](https://github.com/DaFum/grind-machine/actions/runs/46835038836/job/143301281988). Native0 identity is one pinned environment, not all toolchains. The historical frozen-base-11 object and the official V15 recovery fixture were unavailable in the current logs. These skipped checks are not PASS.

## 3. GRIND-specific plan register (7 of 42 tracked implementation plans)

| Plan | Status | Current scope / remainder |
| --- | --- | --- |
| [GRIND MACHINE foundation and product plan](docs/superpowers/plans/2026-11-27-grind-machine-implementation.md) | PARTIAL | P01–P04 implemented; P05 substantial; P06–P09 remaining product/integration work; P10–P11 device/release work open. |
| [Community feature expansion](docs/superpowers/plans/2026-11-27-grind-community-feature-expansion.md) | PARTIAL | 4 of 9 selected features implemented; 5 deferred. |
| [BLAST IGNITION](docs/superpowers/plans/2026-11-27-grind-blast-ignition-implementation.md) | IMPLEMENTED | Original startup presentation merged in #23; dirty-column improvements #42; superseded by the one-second generative PF04 presentation in #49. |
| [GRIND DNA ENGINE](docs/superpowers/plans/2026-11-27-grind-dna-engine-implementation.md) | PLANNED | D01–D07 not implemented as a standalone DNA engine; existing rhythm core and song-pattern utility are prerequisites, not completion. |
| [BRUTAL EVOLUTION](docs/superpowers/plans/2026-11-28-brutal-evolution-implementation-v2.md) | IMPLEMENTED (BE01 to BE06; host and CI evidence only) | BE00 static baseline and BE01 RHY/TIME locks and mutation on main; BE02 (#56) and BE03 (#58) released in Preview .19; BE04 (#61), BE05 T12 to T14 (#62, #64, #65) and BE06 T15 to T17 (#67, main 39958fb6) merged and in Preview .21. Open: the target cost of a non-neutral MOVE and all hardware behaviour. |
| [FM-1 UI spec adoption](docs/superpowers/plans/2026-11-29-fm1-ui-spec-adoption.md) | IMPLEMENTED | PADS 4×2 grid, meters and step counter (#39); subsequent live graphs, role colours and motion (#40, #41, #47, #49). |
| [RESOURCE OPTIMIZATION + PIXEL FORGE v1.1](docs/superpowers/plans/2026-11-30-grind-pixel-forge-implementation.md) | IMPLEMENTED WITH GAPS | RO00–RO06 and PF00–PF05 merged in #49; host/native/WASM evidence available; documented deviations and all real-device timing remain open. |

### 3.1 Original product plan P01–P11

| Package | Status | Implemented / remaining |
| --- | --- | --- |
| P01 Foundation | IMPLEMENTED | Pinned upstream, architecture audit, existing CI and preview pipeline. Historical reference/physical evidence caveats remain. |
| P02 Portable contracts | IMPLEMENTED | Portable C core, canonical codec, reference fixtures. |
| P03 Rhythm engine | IMPLEMENTED | Styles, morph controls, rules, protection, deterministic tests and 7/4 extension. |
| P04 Native adapter | IMPLEMENTED | Native controller, revision-bound stage/commit, WHEN STEP/END, cancellation and undo; existing audio scheduler authoritative. |
| P05 UI and simulator | IMPLEMENTED (core scope) | GRIND UI, KEEP/UNDO, live preview, actual WASM, PADS and PIXEL FORGE; remaining P06/P07 product controls and device checks follow their own packages. |
| P06 Sound design / kits | PARTIAL | ROLE KIT exists; independent BRUTAL DEATH, RAW GRIND, INDUSTRIAL HELL and DOOM ABYSS factory kits and their listening/headroom evidence remain open. |
| P07 LIVE ASSAULT | PARTIAL | SINK/SWELL/CUT and inherited PERFORM/FILL exist; full six-action GRIND performance system (BLAST, DOUBLE, FILL, BREAK, MUTATE, CHOKE), shared ownership and held-action/undo contract still open. |
| P08 Persistence | PARTIAL | Native projects and STYLE/WHEN settings persist; full GRIND recipe/provenance metadata and compatible versioned linked storage are not complete. KEEP and other transient state must not be described as saved. |
| P09 Integration | PARTIAL | Shared WASM, GRIND-capable USB editor, preview publishing, manuals/playbook present; original end-to-end feature coverage and export/storage compatibility matrix remain incomplete. |
| P10 Hardware beta | BLOCKED | Need exact device identity, backup/recovery prerequisites, approved test procedure and actual authorized device evidence. |
| P11 Final release | OPEN | Preview.19 is published; qualified v1.0 not established. Existing release rules remain. |

Evidence: [portable core](docs/grind/portable-core.md), [native runtime](firmware/src/grind/runtime.c), [live pages](docs/grind/live-pages.md), [storage layout](docs/grind/storage-layout.md), [simulator](docs/SIMULATOR.md), [editor protocol](web/EDITOR_PROTOCOL.md), [compatibility](docs/grind/compatibility.md), [changelog](CHANGELOG.md). Some of these documents include historical snapshots.

### 3.2 Community extensions (4/9)

| Selection | Status | Note |
| --- | --- | --- |
| A1 — STYLE BROWSER | IMPLEMENTED | Read-only candidate preview; APPLY uses normal STYLE request. |
| A2 — Per-style kit and morph settings | PLANNED | Need capacity and compatible persistence audit; do not extend settings blindly. |
| A3 — Natural hit variation | IMPLEMENTED | VARY, deterministic velocity variation; not persisted. |
| A4 — MATHCORE 7/4 | IMPLEMENTED | TECH-based 23rd style entry, 3+2+2 grouping. |
| B1 — ANCHOR / RETURN | PLANNED | Separate snapshot ownership and restore semantics; cannot alias active stage/undo. |
| B2 — SCENE MORPH | PLANNED | Depends on ANCHOR and compatible scene ownership; distinguish from BE05 SOUND MORPH. |
| B3 — SINK / CUT / SWELL | IMPLEMENTED | LIVE macros; CUT retains existing clock/transport limitations. |
| B4 — COMPARE | PLANNED | Needs safe A/B state ownership; separate from BE05. |
| B5 — UNDERGROUND FX (Tape, AM, Phone) | PLANNED | Re-evaluate DSP and pool ownership; no automatic allocation of the previously proposed 8 KiB ring. |

The earlier ~3 KiB memory constraint is now historical. The new reserve makes these candidates worth re-measuring, but does not implement them or prove they fit. Evidence: [community plan](docs/superpowers/plans/2026-11-27-grind-community-feature-expansion.md), [GRIND live pages](docs/grind/live-pages.md).

### 3.3 BRUTAL EVOLUTION

| Package | Status | Scope / dependency |
| --- | --- | --- |
| BE00 Resource baseline | IMPLEMENTED (static) | Previous evidence exists; refresh against the post-PF main baseline before new work. Hardware evidence still absent. |
| BE01 LAYER LOCKS | IMPLEMENTED | RHY/TIME mutations, per-layer locks, known-config provenance, undo and matrix UI; TMBR can be locked but its mutation is unsupported. |
| BE02 TIMBRE DNA | IMPLEMENTED (merged in #56; released in Preview .19; host and CI evidence, no device check) | T05 six contours + timbre-only mutation (`be_contour`, `be_timbre_mutate`, TMBR layer in `be_submit_cfg`/`be_build`); T06 hit context and ratchet latch (`be_hit_ctx`, `be_fm_params`, unclamped LFO delta, call sites in `step_fire`/`rat_due`, `fm_trigger`); T07 TIMBRE page (CURV AMT SPAN TARG, `be_recipe_set`, FM-only gating, TMBR lock functional). Details below. |
| BE03 BRUTAL PERC | IMPLEMENTED (released in Preview .19; host evidence only; native RAM/flash, WASM and target DSP cost come from the PR's CI, device unmeasured) | T08 four latched FM modes (`fm_render_brutal`, `be_fm_brutal`; OFF or BRUT 0 is the legacy render, pinned by a pre-change PCM hash); T09 BRUTAL page after TIMBRE (approved deviation from the planned EDIT location: it edits the same BE recipe). MODE/BRUT are session RAM state without a saved format; export stays in BE05/T14. |
| BE04 SINE FOLDER | IMPLEMENTED (merged in #61 as 4a308cbb; in Preview .21) | IT_SINE appended after CHOR (native only): zero-centred sine fold on the existing table, FOLD/SYMM/BIAS, latched A/B/C during the fade-out, graph and stored TYPE through the existing field. Suite `be_sine` (both builds, incl. full decay to exact zero and the legal input extremes under ASan/UBSan); web editor and mock device take TYPE 9 from separate Native0/Native1 data. Measured by CI on the pinned toolchain (merged main 4a308cbb, run 48001729992, all eight lanes green; the review fixes included): `ins_sine` 103 instructions, 72 in loops, 1 divide (per block), target cost 80 (budget line added; 75 before the review fixes' input clamp and mixer-idle reset; `ins_drive` 351, `ins_swept` 230); native RAM `.data+.bss` 86,320 B of 98,304, pool 322,648 B of 344,064, image 459,860 B. |
| BE05 SOUND MORPH | IMPLEMENTED (T12 engine and T13 MORPH page merged in #62 as 3f4f4c42; T14 session transfer merged in #64 and #65 as b795efd6; in Preview .21; host and CI evidence only, device unmeasured) | T12: portable endpoint maths (`be_endpoint`, `be_lerp_i16`, `be_morph_compatible`, `be_morph_resolve`; suite `be_morph`), session-RAM A/B endpoints with POS/ON per track, resolved at the actual `fm_trigger` (TUNE reaches the oscillator), latched per roll (a latched POS is honoured only while the pair stays compatible), below MOTION/PLOCK ownership and around the BE02 contour and the LFO; ON ends on a manual base edit, INIT SOUND, a committed preset, a BRUTAL MODE/BRUT edit or a non-FM model; a PRESETS audition suspends it. T13: MORPH page (POS, CAP A, CAP B, ON) after BRUTAL, per-track state, staged-commit/undo keep the newer morph state. T12/T13 measured by CI on main 3f4f4c42 (run 48040606887): native RAM 86,684 B (+364 B over BE04's 86,320; plan target 640 B), pool 322,648 B, image 462,440 B (+2,580 B). T14 (session export/import, still no saved format on the device): #64 adds a session revision and context epoch (equality-aware `be_sx_*` writer hooks on every byte the export reads, so an unchanged write never advances the revision; the audit in `tests/grind/test_be_revision.c`); #65 adds the editor commands BE_GET (32: STATUS, READ_META, READ_BASE, END) and BE_SET (33: BEGIN, DATA, COMMIT, ABORT) (protocol minor 6, capability 0x400, `GRIND_NATIVE` builds), a 576-byte BEV1 record (16 B header with CRC-32, 8 recipes, 8 x 2 morph endpoints, POS/ON per track, 64 B KEEP mask) read as one coherent snapshot under a token and imported through a scratch stage that commits atomically only if nothing changed meanwhile (a player's edit, STOP/CUT, a connection change or a preset audition ends or refuses it; a changed import drops UNDO, an identical import is a no-op). The browser editor gets a Session panel (`web/editor/be_session.mjs`, `tab_grind.mjs`) that saves and loads a `grind-be-session` JSON package or a metadata-only `.bev1`; preset references (samples, presets) stay unverified; after a commit the panel reads the record back and says "Applied and verified" when it matches, or marks the import applied-but-unverified when the read-back fails or differs. Measured by CI on PR #65 head 799c18e4 (run 48244208857, all eight lanes green): native RAM 86,728 B (+44 B), pool 322,648 B (unchanged), image 472,848 B (+10,408 B), `fm_render` unchanged. Evidence limits: the stack and IRQ-latency evidence is host-proxy only; the browser panel test runs locally with Playwright and is skipped in CI. |
| BE06 MOVEMENT | IMPLEMENTED (T15 to T17 merged in #67 as 39958fb6; in Preview .21; native lane at the branch head 1883b86d: image 473,712 B, RAM 86,728 of 98,304 B; on main ce2b278 the native lane reads image 473,376 B, RAM 86,712 B, pool 322,648 B; R.TUN one-block cache after a cue or variation switch accepted by the owner; **target cost of a non-neutral MOVE and every hardware behaviour are OPEN**) | T15 (10c17651): one session-wide MOVE 0..200 % (100 neutral, `be_move`) scales only the summed LFO contribution of a positive allowlist (`lfo_move_ok`, lfo.c): the generic FM model's E0/E1/E2/E4/E5/E6 (not RATIO E3, VEL E7), LEVEL, PAN, the resonator's DECAY/MIX/TONE/POS and R.TUN fine pitch, STRCT only on STRNG/PIPE/MODAL, filter CUT/RESO, SRR, DST/CHO/DLY/REV, INSERT MIX and A/B/C by the effective type (`ins_eff_type`: drives, swept types, SINE; CRUSH only C; none while OFF or fading), and the BE02 contour delta at the FM hit. Base values, POS/ON, endpoints and LFO depth/phase/rate/random state are untouched; MOVE 0 does not mute the source; excluded routes keep the legacy contribution at any MOVE (suite `be_move`). T16 (a9afe274, 2bfe0b9b): MOVE is the LIVE page's fourth knob (`MOVE ALL nnn%`), back to 100 on boot, INIT ALL, a project load and a cue's pattern switch, never stored in a project; the BEV1 record carries it in header byte 10 (no layout change), an export is STALE if MOVE changes, an import applies a MOVE-only difference as one revision; native builds advertise capability 0x800 and protocol minor 7, and the web editor refuses a non-neutral MOVE on firmware with 0x400 but no 0x800. T17 first part (dffb91b4): host tests that a queued mutation, its UNDO and REDO keep the newer MOVE and that a project saved at MOVE 150 is byte-identical to one at 100. |

Evidence: [PR #26](https://github.com/DaFum/grind-machine/pull/26), [BE runtime](firmware/src/grind/be_runtime.c), [BE layer core](firmware/src/grind/be_layers.c), [BE tests](tests/grind/test_be_runtime.c), [BE plan v2](docs/superpowers/plans/2026-11-28-brutal-evolution-implementation-v2.md). Historical, up to the audited snapshot (before #56): the runtime stripped BE_TMBR and returned GM_UNSUPPORTED for a timbre-only request, and the TMBR lock UI was not TIMBRE DNA. Since #56 a timbre-only request is supported (see below).

**BE02** (merged in #56 on 2026-12-06; host evidence and CI's native build, no device check):

- Deviations from the plan text, deliberate: the CHAOTIC contour uses a named domain constant (`BE_DOMAIN_CHAOS`, `gm_mix32(key[2] ^ (track<<8) ^ i ^ domain)`) instead of the literal `15u`, because domains 15–17 are the layer keys; sub-picks use 18–21 and 8–14 stay reserved for DNA. The roll latch is one `int8_t` per track (`be_lat[8]`) plus a 4-byte scoped context, not a 4-byte struct per track; no field was added to the voice or track.
- Test evidence (host): `be_timbre` (independent Python vectors from `tools/grind/be_reference.py`), `be_sound` (real sequencer and `fm_trigger` voices: neutral, per-step contour, other targets, ratchet latch including a direct hit mid-roll, MOTION/PLOCK ownership, unclamped LFO), `be_runtime`, `be_ui` (page, bounds, FM-only gating, TMBR lock, all step bytes unchanged), plus the full `run_grind_tests.sh all` (exit 0), the six upstream firmware runs (`boot_test`, `ui_test`, `editor_pattern_test` at `GRIND_NATIVE` 0 and 1), `test_edit_sites.py`, `check_untouched.py` and the simulator host test. The portable WASM lane was not run locally (no Emscripten).
- Resources: measured by CI's native lane on dc2b27b: `RAM .data+.bss` 86,320 B of 98,304 B (main 86,284 B at 976019e, so +36 B: `be_lat`, `be_lat_target`, `be_hit` plus alignment), pool 322,616 B of 344,064 B, image 457,172 B.
- Model changes reach the timbre recipe through `drum_set_model` and through a committed preset load (`preset_load`: it resets the recipe and drops a queued TMBR candidate); an audition (`preset_apply`) and its cancel (`preset_put`) leave it alone. A manual TIMBRE edit also carries the CHAOTIC key into the undo snapshot, so UNDO / REDO never change the sounding contour of the edit (host-tested with the whole contour vector).
- PIXEL FORGE feedback for TMBR commits is in this branch: a layer commit that carried TMBR is marked when the track's timbre recipe really differs from the undo copy (a knob edit does not pulse), as the contour-shaped mark on the LOCKS page and top right of the TIMBRE page; host-tested (`pixel_feedback`), not seen on a device.
- Open: target cost of the extra `fm_trigger` indirection, an LCD screenshot of the TIMBRE page per theme, and any real-device check. The page count of the ARP family is now 10 (PIXEL FORGE last); test expectations were updated accordingly.

### 3.4 RESOURCE OPTIMIZATION and PIXEL FORGE

| Package | Status | Evidence / remainder |
| --- | --- | --- |
| RO00–RO02 | IMPLEMENTED | B0 and B1 measured; compact layer voices and proj_old reuse, GRIND-only guards, may_alias and target alignment evidence. |
| RO03 | EVALUATED / NOT SELECTED | No substantiated device-time gain from candidate DSP/idle shortcuts; retain existing behavior. |
| RO04 | EVALUATED / NOT SELECTED | Existing feature scope retained. |
| RO05–RO06 | IMPLEMENTED (static/CI) | Regression and resource comparison; Native0 image identity confirmed on current main. Physical timing remains unmeasured. |
| PF00 | IMPLEMENTED | Post-optimization baseline and ownership audit. |
| PF01 | IMPLEMENTED | Eight form families, eight RGB565 palettes, independent deterministic visual seed, motion and budget tests. |
| PF02 | IMPLEMENTED | ARP 9/9 read-only pad-audition page, session-only MOTION profile, load adaptation, clipped renderer. |
| PF03 | IMPLEMENTED WITH GAPS | All 15 integration areas have code/evidence, including global effects, DEST and CUT. Later owner refinements: 160×128 charcoal art, violet MANUAL rings, dirty-cell transfers and RED INV default; input ownership reviewed. See detailed limitations below. |
| PF04 | IMPLEMENTED | 1,000 ms seeded BLAST IGNITION; same C sampler in browser; interruption/recovery tests. |
| PF05 | IMPLEMENTED WITH GAPS | AC01–AC13 evidence table, host/WASM digest, drawing counts, Native0 identity and handoff. Device measurements and documented deviations remain open. |

**Follow-up backlog (do not mark fully accepted solely because #49 merged):**

- [ ] Track-level feedback for a timing-only commit (length/division/swing/source) is absent by documented decision; agree on a small budgeted hint before implementation.
- [ ] Device-calibrate dirty-cell sweep, Bayer strips, mandatory redraw and boot transfer costs. The dissolve takes about one second of UI frames in FULL, vs the earlier ~200 ms; a strip can transfer 9,600 px and final mandatory repaint is not split. REDUCED permits one oversized mark piece (up to 1,024 px) per 150 ms window as a documented exception, not the normal 256 px tile grant.
- [ ] Validate actual FM-1 input latency, audio deadline, shed counters, stack high-water and load under OFF/REDUCED/FULL, dense patterns/FX, external clock and rapid input. Host pixel counts are not device milliseconds.
- [ ] Close remaining evidence gaps from the acceptance matrix: partial-popup overlap/dissolve cancellation, GRIDS-source step-mark skip, view-level MUT request and stale/leaving STYLE preview cases; inspect boot captures at specified boundaries. Confirm exact remaining scope against current fixtures before adding redundant tests.
- [ ] Review approximation boundaries: FX flow follows track peak rather than actual effect envelope; DEST reflects LFO output rather than applied depth. Existing effects remain functional; any stricter behavior needs scoped implementation/acceptance.

Current renderer supersedes older 128×80 / 40-tile full-sweep documentation. The current [acceptance report](docs/grind/pixel-forge-acceptance.md) records 160×128 art, 80/160 px dirty-cell windows, and host FULL/PLAY steady-state transfer reduction from 149,704 to 69,256 px in its 160-frame workload; FULL/STOP uses more windows despite fewer pixels. These counts are from the cited harness comparison, not head-specific hardware measurements. Boot details: [acceptance](docs/grind/acceptance.md), [boot duration constant](firmware/src/grind/boot_anim.h).

### 3.5 GRIND DNA ENGINE

| Package | Status | Remaining work / prerequisite |
| --- | --- | --- |
| D01 DNA Foundation | PLANNED | GDN1/GDR1 codecs and local groove extractor. P02/P03 foundation exists. |
| D02 GENETIC BREEDING | PLANNED | Deterministic crossover and protected candidate scoring; D01. |
| D03 DRUMMER BRAIN | PLANNED | Six profiles and limb allocation; D02. |
| D04 RIFF INTELLIGENCE | PLANNED | Pure classifier and native MIDI capture/ownership; D01/P04. |
| D05 Native integration | PLANNED | Candidate publication, metadata undo, CAPTURE/FOLLOW; D02–D04 and applicable P04/P07. |
| D06 DNA Lab and controls | PLANNED | Local lab, native controls, capability-gated editor; D01/D05 and applicable P05/P09. |
| D07 End-to-end | PLANNED | Parity, compatible project behavior and manual; D05/D06 and applicable P08/EA/EB/P09. |

The existing song-pattern utility and rhythm engine are not DNA extraction, breeding, drummer intelligence or native RIFF FOLLOW. No dedicated dna_*.c or DNA test suite was found in the complete audited tree. [DNA plan](docs/superpowers/plans/2026-11-27-grind-dna-engine-implementation.md). Offline D01–D03 and pure classifier work may run independently as allowed by that plan; do not hold the original hardware alpha hostage to optional extensions.

## 4. Inherited Hortator/Felucca plans (35)

All historical plan files are indexed below for navigation. The functional areas are present in inherited source, documentation and/or current test suites; this is **not** a fresh line-by-line completion audit of each October plan. The Device Readiness plan remains partly open. BLE is experimental. See [history](CHANGELOG.md), [upstream](UPSTREAM.md), [tests](tests/) and [manuals](docs/manual/).

| Area | Plans | Status / caveat |
| --- | --- | --- |
| Core and device UI (5) | [m1a-host-drum-core](docs/superpowers/plans/2026-10-05-m1a-host-drum-core.md), [m1b-device-ui-and-build](docs/superpowers/plans/2026-10-05-m1b-device-ui-and-build.md), [m1c-drum-models](docs/superpowers/plans/2026-10-05-m1c-drum-models.md), [m2-sequencer](docs/superpowers/plans/2026-10-05-m2-sequencer.md), [m3-compressor](docs/superpowers/plans/2026-10-05-m3-compressor.md) | INHERITED — Available as inherited core/UI; drum, UI and sequencer tests run in CI. |
| Infrastructure and storage (4) | [frozen-baseline-stage2](docs/superpowers/plans/2026-10-06-frozen-baseline-stage2.md), [storage-hardening](docs/superpowers/plans/2026-10-06-storage-hardening.md), [trs-midi](docs/superpowers/plans/2026-10-06-trs-midi.md), [usb-midi-stage2](docs/superpowers/plans/2026-10-06-usb-midi-stage2.md) | INHERITED — Available as inherited infrastructure; historical reference comparison and stock recovery fixture remain skipped. |
| Sound and modulation (9) | [lfo](docs/superpowers/plans/2026-10-06-lfo.md), [resonator](docs/superpowers/plans/2026-10-06-resonator.md), [sound-pack](docs/superpowers/plans/2026-10-06-sound-pack.md), [phys](docs/superpowers/plans/2026-10-07-phys.md), [filter](docs/superpowers/plans/2026-10-08-filter.md), [fm](docs/superpowers/plans/2026-10-08-fm.md), [acid-a-engine](docs/superpowers/plans/2026-10-09-acid-a-engine.md), [acid-b-ui](docs/superpowers/plans/2026-10-09-acid-b-ui.md), [presets](docs/superpowers/plans/2026-10-19-presets.md) | INHERITED — Available as inherited synthesis, sample, FX and modulation features; exact original task acceptance not re-audited. |
| Arrangement and performance (5) | [motion](docs/superpowers/plans/2026-10-07-motion.md), [perform](docs/superpowers/plans/2026-10-07-perform.md), [song-chain-names](docs/superpowers/plans/2026-10-07-song-chain-names.md), [parameter-locks](docs/superpowers/plans/2026-10-24-parameter-locks.md), [cue-variations-fill-copy](docs/superpowers/plans/2026-10-26-cue-variations-fill-copy.md) | INHERITED — Available as inherited SONG, automation, locks, cue and variation support; not the planned new GRIND LIVE ASSAULT system. |
| Connectivity (5) | [midi-clock](docs/superpowers/plans/2026-10-07-midi-clock.md), [usb-audio](docs/superpowers/plans/2026-10-07-usb-audio.md), [ble-part1a](docs/superpowers/plans/2026-10-08-ble-part1a.md), [ble-part1b](docs/superpowers/plans/2026-10-08-ble-part1b.md), [midi-bt-smc](docs/superpowers/plans/2026-10-10-midi-bt-smc.md) | INHERITED — Available in source and regression suites; experimental BLE is not the qualified GRIND preview target. |
| Web simulator (4) | [websim](docs/superpowers/plans/2026-10-06-websim.md), [websim-hero](docs/superpowers/plans/2026-10-07-websim-hero.md), [websim-landing](docs/superpowers/plans/2026-10-07-websim-landing.md), [websim-features-lab](docs/superpowers/plans/2026-10-09-websim-features-lab.md) | INHERITED — Available: shared-source WASM simulator, editor and published preview site; original marketing/layout details not individually re-audited. |
| UI fixes and layout (2) | [fixes](docs/superpowers/plans/2026-10-11-fixes.md), [md-ui](docs/superpowers/plans/2026-10-19-md-ui.md) | INHERITED — Inherited fixes and UI work present; individual historical acceptance not re-run. |
| Device readiness (1) | [device-readiness](docs/superpowers/plans/2026-10-05-device-readiness.md) | PARTIAL — SAFE START, calibration, backup and recovery paths exist; real-device installation/recovery is not verified. |

## 5. Proposed next development order

The following is a prioritization recommendation, not a new implementation mandate. Existing approved plans and dependency contracts prevail; exact package scope should be refreshed against current main before coding.

| Priority | Workstream | Next deliverable / dependency |
| --- | --- | --- |
| 1 | Stabilize and measure current preview | Close the PF03/PF05 documented gaps with targeted tests; refresh README/manual status and screenshots; use an authorized hardware workstream for the existing P10 prerequisites. |
| 2 | BE02 / BE03 / BE04 | BE02 (#56), the DSP integrity package (#57) and BE03 BRUTAL PERC (#58) are merged and published in Preview .19. BE04 SINE FOLDER (#61), BE05 T12-T14 (#62, #64, #65) and BE06 MOVE (#67) are merged and in Preview .21: `ins_sine` target cost 80, native RAM 86,728 B and image 472,848 B (CI, PR #65 head), and on main ce2b278 RAM 86,712 B, image 473,376 B, pool 322,648 B (CI of the later head 89b654f5). All of it is CI and host evidence; nothing is measured on a device. |
| 3 | BE05 / BE06 and community state features | Safe A/B and scene/anchor ownership (ANCHOR/RETURN, COMPARE, SCENE MORPH) with explicit interaction contracts; avoid duplicate full snapshots. |
| 4 | Complete product sound and performance scope | Four factory kits, remaining LIVE ASSAULT actions; style preferences and versioned metadata only with capacity/recovery proof; UNDERGROUND FX after measured DSP/pool audit. |
| 5 | DNA ENGINE | D01–D07 in dependency order; portable/offline modules can be parallelized per plan; native integration must retain revision/clock/lock ownership. |
| Parallel track | Hardware beta and release readiness | Pursue P10 as soon as the prerequisites and explicit device authorization exist; validate actual firmware, not a mock. P11 requires existing hardware/recovery/licensing evidence. Do not delay P10 solely for optional BE/community/DNA work. |

## 6. Maintenance and evidence rules

- Update this document on significant merges and preview publications. Record the audited main SHA, release tag/source SHA, actual CI run and native resource measurement. Label feature branches separately from main and previews separately from qualified releases.
- Change a package's status only when its code or evidence exists. Use plan IDs and code/test anchors; do not equate an unchecked historical plan checkbox with no implementation, or a merged documentation PR with implemented functionality.
- Keep explicitly deferred, skipped, blocked and not-measured cases visible. Existing architecture rules in [AGENTS.md](AGENTS.md) apply (Native0 identity, frozen paths, gm_touch edit audit, textual includes, no voice-cap/pool-floor reduction). No new global gate is introduced here.
- Do not automatically merge, release or write to hardware. Keep device-write authorization and validated rollback separate from repository work.
- Documentation drift to reconcile in a separate docs change: README still cites Preview.4, five GRIND pages and unimplemented BLAST IGNITION; live-pages retains the older 128×80 geometry, 3/8–8/8 labels and pre-RO RAM note; the PF acceptance file has historical headings/handoff snapshots and older screenshots notes; compatibility text has an obsolete P01-era statement that native builds have not run. Generated PDF manuals were reported as retaining the 400 ms boot description. Preserve historical evidence but update current-facing summaries. Latest audited SHA/CI and source take precedence over those older statements.

**Scope of this snapshot:** repository inspection, source/plan comparison and retrieval of existing CI evidence. No new firmware tests, physical measurements, build, merge, release or device write were performed to create the roadmap. The 42-file plan inventory is complete at the audited main commit; detailed legacy checklist acceptance and all unpushed work are outside this audit.
