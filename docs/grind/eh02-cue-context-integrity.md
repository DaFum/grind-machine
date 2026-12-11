# EH02 – cue ownership across a context change (IER-R01, IER-R02, IER-R03) – final verification

Status: HOST-TESTED on `claude/eh02-cue-context-integrity`. Not merged, not released, no device used. Source: the independent
review of `main` at `e0610f75`, each finding re-checked against the source before work.

## Arbitration contract: initiation, admission, publication

A request has three moments, and only admission decides who owns the queue.

| Moment | Native slot / variation cue | GRIND request |
|---|---|---|
| Initiation | the key (`cue_slot`, `cue_var`); the queue is untouched except that a key that queues nothing leaves a GRIND request and its boundary alone | `gm_runtime_submit`; the queue is untouched |
| Admission | the IRQ-off block of `cue_queue`, after `cue_stage` accepted the cue: `q_slot` / `q_var` set, a staged GRIND request cancelled visibly (`GM_STALE`, `gm_cue_native_wins_isr`) | `gm_runtime_poll` (main loop): `q_gm` and its own `cue.now`; it waits while a native cue is admitted |
| Publication | the boundary: `cue_switch` swaps the staged image in (`proj_cue_apply`), the outgoing live arrays are filed by `cue_poll` | the boundary: `cue_switch` publishes the stage (`gm_runtime_commit`) |

Rules. (1) Admission order decides, not initiation order. (2) A publication that happens before the other side's admission is
a done fact: the live pattern is then the published one. (3) A native cue is staged outside the IRQ (`cue_stage` copies), so a
GRIND publication can fall between its capacity check and its admission; admission therefore re-stages when the GRIND commit
counter changed since the check (`cue_queue`, `GRIND_NATIVE` only), so the capacity question is always asked of the live pattern
the cue will really file out. (4) A refused native cue changes nothing of an unrelated staged GRIND request.

## IER-R03 – the IER-002 tests ran in no CI lane (confirmed, fixed)

`tests/cue_test.c` was only compiled without `-DGRIND_NATIVE` in `tests/run_drum_tests.sh`. The runner now also builds it with
`-DGRIND_NATIVE=1` (ASan + UBSan) and fails when fewer than four `cue IER-002:` and four `cue EH02-0` checks print `ok`.

## IER-R02 – a LOAD did not end a staged GRIND request (confirmed, reproduced, fixed)

`cue_cancel_context()` drops the native cue and stops the GRIND request in one IRQ-off section, before the writeback.
`EH02-02` injects the audio ISR at the first 14 IRQ-on points of a LOAD: red before the fix (pattern lost at the 2nd and 3rd).

### A refused LOAD (documented, pinned by EH02-04)

Where the LOAD is refused decides what happens to a staged GRIND request:

- refused **before** the cancellation (`ui_locked()`, `STOP TO LOAD`): nothing happens, the request and its boundary stand;
- refused **after** it (`SAVE x FIRST`, `VARIATIONS FULL`, `EMPTY SLOT`): the request is gone (cancelled, no commit), the live pattern and
  its unsaved edits stand, and no load happens. A queued native cue is dropped the same way.

This is deliberate: the cancellation must precede the writeback of the outgoing slot, and those refusals are only known after it
(an empty RAM image can still be fetched from flash by `proj_load`, so the refusal cannot be predicted beforehand without
copying its checks). The cost is a dropped request on a refused LOAD, which the user sees as NOT APPLIED.

## IER-R01 – the staging window of `cue_queue()` (re-assessed twice; one real defect found and fixed)

First assessment: no loss. A GRIND request that publishes while a native cue is staged is filed as the outgoing state (the
stage is built from the saved slot and variation bank, the switch swaps the live arrays out). That holds, and `EH02-01` now pins
it for a slot cue, an existing variation, an unused variation (copy), STEP and END requests, with the publication before
`cue_stage` and between the capacity check and the cue's admission, through the real sequencer.

Defect found by the extended matrix (near-capacity bank, publication after the capacity check): the check had been made on the
pattern before the publication; the published pattern is larger (here 227 B against 104 B), so the cue was admitted and then
refused at the boundary with VARIATIONS FULL: no data lost (`cue_switch` checks before it changes), but the accepted cue was
silently dropped. Six cells of the matrix were red; the admission re-check turns them green (the cue is refused at the key press,
`CUE_E_FULL`, the published pattern plays on and every other variation is unchanged).

## Tests (tests/cue_test.c, `GRIND_NATIVE=1`, the real `project.c`)

| Test | Covers | Before the fix |
|---|---|---|
| EH02-01 | 24 cells: kind (slot, existing variation, unused copy) × publication before stage / between check and admission × STEP / END × normal / near-capacity bank. Each: published once, at its boundary (STEP: within a step; END: in the block holding the longest pattern's end), the cue queued and switching at the pattern end with outgoing steps and timing filed, or refused FULL with nothing lost; no other variation changed | 6 cells red (near capacity, between check and admission) |
| EH02-02 | LOAD with the ISR injected at 14 IRQ-on points | red |
| EH02-03 | refused native cue (empty slot, VARIATIONS FULL, SAVE C FIRST) × STEP / END: the unrelated GRIND request and its boundary stand, and it then publishes once at that boundary | passes (pins existing behaviour) |
| EH02-04 | refused LOAD: STOP TO LOAD keeps the request, SAVE C FIRST and EMPTY SLOT drop it | passes (pins documented behaviour) |

Mutants, each caught: no admission re-check (EH02-01); LOAD with `cue_cancel` instead of `cue_cancel_context` (EH02-02, EH02-04);
a native refusal clearing the GRIND boundary (IER-002 tests, EH02-01, EH02-03); a GRIND END request admitted with a STEP boundary
(EH02-01, EH02-03). Stopping the request after the IRQ comes back on in `cue_cancel_context` is an equivalent mutant (the
publication then precedes the writeback and is filed).

## Evidence

Native0: the assembler of `tests/cue_test.c` (with `project.c`) is identical to `main` (0 differing lines). `cue_test` passes in
Native0 and Native1 under ASan + UBSan. T03 record and `reviewed_firmware_trees` carry the tree `243d41b7…`; CI's T03, RAM, image
and Performance results for it are not known yet. No target measurement, no device.
