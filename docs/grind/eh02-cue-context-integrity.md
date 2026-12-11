# EH02 – cue ownership across a context change (IER-R01, IER-R02, IER-R03)

Status: HOST-TESTED on `claude/eh02-cue-context-integrity`. Not merged, not released, no device used. Source: the independent
review of `main` at `e0610f75`, each finding re-checked against the source before work.

## IER-R03 – the IER-002 tests ran in no CI lane (confirmed)

`tests/cue_test.c` was only compiled by `tests/run_drum_tests.sh`, without `-DGRIND_NATIVE`, so every `#if GRIND_NATIVE` test
(IER-002, and the tests below) was skipped there; PR 76's green CI said nothing about them. The runner now also builds the
real `cue_test.c` with `-DGRIND_NATIVE=1` (ASan + UBSan, the existing flags) and fails when fewer than four `cue IER-002:`
checks printed `ok`. No new gate or workflow: the Host Upstream lane runs this script.

## IER-R02 – a LOAD did not end a staged GRIND request (confirmed, reproduced on the host)

`proj_load_from()` used `cue_cancel()`, which since IER-002 drops native requests only. A staged GRIND request stayed, and the
audio ISR could publish it after the outgoing slot was written back and before the LOAD replaced the live project: the pattern
was in no slot. `EH02-02` injects the ISR (`host_irq_hook`) at each of the first 14 IRQ-on points of a LOAD; on `main` the
published pattern was lost at the 2nd and 3rd. Fix (`GRIND_NATIVE` builds only): `cue_cancel_context()` drops the native cue and
calls `gm_runtime_stop()` in one IRQ-off section, before the writeback. With the fix the request is gone before the first IRQ-on, so all 14 iterations of `EH02-02` check the cancellation
(no publication, commit counter unchanged); the filed-pattern comparison is only reached on the baseline, where the request
still publishes (before the writeback it is filed, after it the pattern is lost, which is what turns the test red). A refused LOAD (empty slot) drops the request too, as it
already dropped a queued native cue. A mutant that stops the request after the IRQ comes back on is equivalent (the
publication then precedes the writeback) and is not distinguishable by the filed-or-not invariant; removing the stop is caught.

## IER-R01 – the staging window of `cue_queue()` (re-assessed: no loss; pinned, no code change)

`cue_stage()` runs with the IRQ on, so a staged GRIND request whose boundary falls there publishes before
`gm_cue_native_wins_isr()`. Re-read of `cue_stage` / `cue_switch` / `cue_file_out`: the stage is built from the saved slot and
variation bank, not from the live pattern, and the switch swaps the live arrays out and files them as the outgoing state. The
published GRIND pattern is therefore filed into the slot it leaves; it is not overwritten, and the native cue is queued
afterwards for its own boundary. Time order decides: the request whose boundary came first publishes first. `EH02-01` pins this
(the ISR runs inside the window; the request publishes once; the native cue is queued and switches; the pattern is in slot A).
It passes on `main` too: it records existing behaviour, it does not fix a defect. Making `cue_stage` IRQ-off is not done
(its copy work is the reason it runs outside the IRQ).

## Evidence

Native0: the assembler of `tests/cue_test.c` (with `project.c`) is identical to `main` (0 differing lines). `cue_test` passes in
Native0 and Native1 under ASan + UBSan. T03 record and `reviewed_firmware_trees` carry the new tree; CI's T03, RAM, image and
Performance results for it are not known yet. No target measurement, no device.
