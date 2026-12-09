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

- Native RAM, image and pool, CI run 48322742619 at head 1883b86d (firmware tree 840f3a8c, same as the audit pin): `image 473712 B; RAM .data+.bss 86728 B of 98304; pool 322648 B of 344064`, T03 `PASS: T03/audit`; Native0 identity, Host Core, Host Upstream, WASM and web, Asset/license and the Foundation gate green. Image +864 B against the BE05 baseline (472,848 B); RAM unchanged at 86,728 B. Not measured: stack, the target CPU cost of a non-neutral MOVE (the JieLi toolchain is not available locally) and device timing.
- Performance job of run 48322742619: cancelled by the runner, not a test result; no performance figure is claimed.
- `tools/check_untouched.py` printed SKIPPED locally (historical base unavailable); no frozen file is in the diff.
- Instruction counts, device timing, hardware: not run, OPEN.
- Not covered by a test: steps are not part of the BEV1 record, so an import does not restore them (by design). The scenario "BRUT voice and insert types unchanged by an unrelated MOVE change" is covered by 0cbfb59b (`be_move`).
- Known limitation, accepted by the owner (user decision on PR 67): after a cue or variation switch the R.TUN fine-pitch LFO contribution is cached for one block, so the first block after the switch can use the previous MOVE-scaled value. It pre-dates MOVE and is not changed here; Native0 is not touched for it.
