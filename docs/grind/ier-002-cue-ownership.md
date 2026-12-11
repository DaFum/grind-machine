# IER-002 – one owner of the cue queue (native cue vs staged GRIND request)

Status: fixed on `claude/ier-002-cue-ownership`, HOST-TESTED. Not merged, not released, no device used.

## Defect (confirmed in source at `19953f36`)

`cue_queue()` (`project.c`) reset `cue.q_slot`, `cue.q_var` and `cue.now`, then queued the native cue, but left `cue.q_gm`
alone. `cue_switch()` (`cue.c`) prefers `q_gm` (`cue.q_gm ? gm_runtime_commit() : proj_cue_apply()`). A GRIND request that
was already staged for a boundary therefore committed at the boundary and the native slot or variation switch was silently
dropped, and the reset had already replaced the GRIND request's STEP boundary (`cue.now`) by the end-of-pattern one. The
native keys that queue nothing (the playing slot or variation, `cue_cancel()`, the FULL refusal) cleared `cue.now` too.
`runtime.c` already stated the intended priority for the other order ("a native cue came meanwhile: it wins, visibly").

## Fix

- `gm_cue_native_wins_isr()` (`runtime.c`, IRQ off): a staged GRIND request is cancelled and marked `GM_STALE` (NOT APPLIED),
  and its boundary is released, when a valid native cue is about to be queued (`cue_queue`, after `cue_stage` accepted it).
- `CUE_NATIVE_NOW_CLEAR()` (`cue.c`): native paths that queue nothing or drop their own cue clear `cue.now` only when no GRIND
  request owns the queue (`cue_queue`'s first reset, the playing-slot and playing-variation keys, `cue_cancel()`, the FULL
  refusal). With `GRIND_NATIVE=0` the macro is the original `cue.now = 0` and the stores keep their order: the Native0
  assembler of `tests/cue_test.c` (with `project.c` and `cue.c`) is identical to `main` (0 differing lines).
- No new clock, no second sequencer, no new state: one helper, one macro.

## Tests (tests/cue_test.c, `GRIND_NATIVE=1`, the real `project.c`; the cue harness of `tests/grind/test_cue.c` stubs it)

| Test | On `main` | Fixed |
|---|---|---|
| native slot cue and native variation cue after a staged GRIND request: native wins, GRIND stale, nothing GRIND commits | FAIL | pass |
| native keys that queue nothing (playing slot, playing variation, `cue_cancel()`): GRIND request and STEP boundary stand | FAIL | pass |
| native cue refused inside `cue_queue` (VARIATIONS FULL): GRIND request and boundary stand | FAIL | pass |
| native cue refused before `cue_queue` (empty slot): GRIND request stands | pass (guard) | pass |

Mutants of the fix (each caught): no `gm_cue_native_wins_isr()` call; the first reset of `cue_queue` clearing `cue.now`;
the playing-slot key, the playing-variation key, and `cue_cancel()` each clearing `cue.now` again.

## Other checks

`sh tests/run_grind_tests.sh all` exit 0; `tests/cue_test.c` passes in Native0 (ASan/UBSan) and Native1; `boot_test`,
`ui_test`, `editor_pattern_test` exit 0 in both variants; `tests/grind/test_edit_sites.py` OK; 185 Python tests OK.
The T03 record (`firmware_tree` `efd72571…`, the new writer `gm_cue_native_wins_isr`, caller lines re-mapped from the diff
hunks) and `reviewed_firmware_trees` are refreshed; CI's T03 result for this tree is not yet known. Resources (RAM, image,
pool) are not measured here: CI's native lane is the reference.

## Not covered

`CUE_E_SAME` inside `cue_queue` cannot be reached with a staged GRIND request (the key takes the cancel branch first), so
it has no test. The other direction (native cue first, GRIND request second) stays covered by `tests/grind/test_cue.c`.
