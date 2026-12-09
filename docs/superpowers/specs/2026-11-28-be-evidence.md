# BRUTAL EVOLUTION: evidence ledger (BE05 and BE06)

This file records what was actually measured, per pull request and commit. A line without a source is not evidence.
Host and unit-test results are not target or device results; hardware stays OPEN (BE00.2).

## BE05 T12-T14 (PR 65, merged as main b795efd6)

| Fact | Value | Source |
|---|---|---|
| App RAM `.data+.bss` | 86,728 of 98,304 B (+44 B over 86,684; 11,576 B free) | CI run 48244208857, head 799c18e4, native lane |
| Image | 472,848 B (+10,408 B) | same run |
| Pool | 322,648 B, unchanged | same run |
| Flash ceiling | 581,564 B, 108,716 B free | same run |
| T03 call-site audit | PASS (`PASS: T03/audit` in the Foundation gate log) | same run; main run 48256102264 shows the same figures, its overall status is failure only because Performance was cancelled |

## BE06 T15-T17 (branch claude/be06-movement-179681881830982, base main ba9172bf)

| Commit | What | Evidence on this branch |
|---|---|---|
| 10c17651 | T15: MOVE scaling of approved LFO contributions (`lfo.c`, `be_scale_delta`, `ins_eff_type`) | host suites `be_move`, `be_revision` (199/199), `be_sound`, `be_runtime`; mutants for no scaling, RATIO allowed, double scaling at the hit resolver, per-slot R.TUN scaling, INSERT fade ignored, reset not restoring 100 each fail the suite |
| a9afe274 | T16: MOVE knob on the GRIND LIVE page, session export and import of MOVE | host suites `be_ui`, `be_session`, `be_move`, `editor`, `persist`, `pixel_*`; upstream `boot_test`, `ui_test`, `editor_pattern_test` at GRIND_NATIVE 0 and 1; simulator host link |
| 2bfe0b9b | capability 0x800 and protocol minor 7; web editor MOVE, refusal on firmware without 0x800 | `node web/editor/test_be_session.mjs` (103), `test_editor.mjs` (243), Playwright panel test (5, no MOVE case) |
| dffb91b4, c2e5c0f4, 00b882da, 597f0baa, 7969a5a6 | T17 integration tests: pending mutation keeps MOVE, MOVE not persisted, dormant native cells and undo, REC hit ends fresh undo, P-LOCK and MOTION own an LFO-modulated knob, roll latch against a MIDI hit, POS and MOVE survive a commit, context reset, session bundle round trip with MOVE 150 | `be_runtime`, `be_revision` (224/224), `be_move`, `persist`; one targeted mutant per group failed and was restored |

GRIND_NATIVE=0: the preprocessed `tests/boot_test.c` unit is byte-identical to the base (cmp), all new firmware lines are under `GRIND_NATIVE`.

### Not measured here

- Native RAM, image, pool and stack for the BE06 head: the pinned JieLi toolchain is not available in this environment. Static state added by the firmware: `be_move` (1 B, `.data`). The CI native lane gives the figure of record; AGENTS.md carries it after CI.
- `tools/check_untouched.py` printed SKIPPED locally (historical base unavailable); no frozen file is in the diff.
- WASM and browser smoke, instruction counts, device timing, hardware: not run, OPEN.
- Not covered by a test: steps are not part of the BEV1 record, so an import does not restore them (by design). Scenario "BRUT voice and insert types unchanged by an unrelated MOVE change" is covered only through the allowlist tests of T15, not by a separate integration test.
