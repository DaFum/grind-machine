# EH03 – Variation transaction integrity (IER-003, IER-004)

Status: HOST-TESTED on `claude/eh03-variation-transaction-integrity`, base `main` at `70a4293f8dd717378c9b7e33d30431c613ac0863`; the first round's reviewed head is `6d7e0243`, the follow-up (EH03-R01 to R04) is at the end.
Not merged, not released, no device used. Target build, target cost and CI are NOT VERIFIED at the time of writing (see Evidence).
Both findings were re-checked against the source and reproduced with failing tests before any firmware change.

## Disposition

| Finding | Verdict | Reproduction on the unchanged base |
|---|---|---|
| IER-003 (P1): the capacity of the outgoing variation is not guaranteed at the commit boundary | confirmed | `EH03-CAP`: 6 of 6 cells with an edit that no longer fits red; `EH03-CAP-07` (the editor's real `ED_STEPS_SET`) red |
| IER-004 (P2): `STG_COPY` captures no outgoing snapshot | confirmed | `EH03-SNAP`: 8 of 8 red, `SNAP-06` 2 of 2 red, `TX-01` red |

IER-003 mechanism. `cue_out_fits` judges the live pattern with a 192 B margin when a cue is admitted and once per frame in `cue_poll`.
Anything written after the last frame's check and before the boundary is judged by nobody. One `ED_STEPS_SET` with NUDGE (64 steps,
4 B each) is 256 B in one command. The ISR then switched, `cue_file_out` could not `var_put` the outgoing pattern into its entry
(VARIATIONS FULL), and the outgoing pattern's edit was gone, for an existing variation, for an unused one (the copy counts twice) and for a
slot switch. Recording cannot do this by itself: a frame's recording adds far less than the margin (see CAP-06).

IER-004 mechanism. A switch to a never-used variation changes nothing at the boundary: the live steps are the new variation's
copy, so `proj_cue_apply` swapped nothing and `cue_file_out` read the outgoing variation from `trk[k].step` and `trk[k].p[...]` later, in the main loop. A hit
recorded into the new variation in between was filed into the previous one.

## Architecture

Transaction phases and who owns what:

| Phase | Where | Owner of the outgoing state |
|---|---|---|
| STAGING | `cue_stage` (main loop, IRQ on) | the incoming state in the staging area (`cue_stage_t`, `st_buf`); a copy stages nothing |
| QUEUED | `cue.q_slot` / `q_var`, boundary `cue_tick` | live tracks (edits allowed) |
| COMMIT PREFLIGHT | `proj_cue_apply`: `cue_commit_fits()` (ISR, or the stopped main loop with the IRQ off) | live tracks, untouched |
| COMMIT | `proj_cue_apply`: swap (variation, slot) or snapshot copy (copy) | the staging area (`g->st`, `g->tm`; a slot also `g->p`) |
| FILE-OUT | `cue_poll` -> `cue_file_out` | the staging area only; the live tracks are not read for steps or timing of a copy any more |
| RETIRE | `cue_request_lock` / `cue_poll` file out before the next stage or queue touches the area | none |

A refusal at COMMIT PREFLIGHT returns `CUE_E_FULL` before `gm_context_isr()`, before `var_cur`, `var_play`, the live arrays or the lock bank
change. `cue_switch` already ends such a refusal visibly (`cue.err`, queue emptied, `cue_fade_up`, `cue_poll` says VARIATIONS FULL), so KEEP,
UNDO, the session revision, the lock banks and every slot are as they were, and a slot cue's fade recovers.

### EH03.1 capacity guarantee (`firmware/src/project.c`, `GRIND_NATIVE` only)

`cue_commit_fits()` asks the question `cue_out_fits` asks, with margin 0 and on the live pattern at the boundary: the bank must hold
`used - entry(var_cur) + need`, and for a copy additionally `- entry(copy) + need` (the outgoing entry and the new variation's first state are
both stored). It reads only; it uses a local pointer array (32 B of ISR stack) and never `var_sp`, which the main loop owns. Variation 1 lives in the record and uses no
bank space. `cue_out_fits` stays as the early refusal.

Bound. `var_need` is one pass over 512 cells. The pass is skipped when no pattern could outgrow the bank:
`used - entry(var_cur) + CUE_NEED_MAX <= VAR_CAP` with `CUE_NEED_MAX = 2 + 8*12 + 8*64*4 = 2146`. A copy always scans. There is no loop that
retries, no flash, no allocation. Worst case: one scan of 512 cells in the boundary block, plus the copy snapshot below.

### EH03.2 snapshot (`GRIND_NATIVE` only)

At the boundary of a copy, `proj_cue_apply` copies the 8 x 64 steps and the 32 timing values into `cue_stage_t` (unused for a copy; no new buffer).
`cue_file_out` reads them there (`CUE_OUT_G`), files the outgoing variation (or record), then stores the copy's own first state from the
same snapshot before `cue_poll` runs the write-back. `cue_poll` sets `live_sum0` only when the write-back succeeded; a failure says VARIATIONS FULL and
leaves the slot unsaved, so a later switch that would lose the live edits is refused by `cue_out_fits`.

Native0 (`GRIND_NATIVE=0`) is untouched: every change is inside `#if GRIND_NATIVE`. The Native0 assembler of `tests/cue_test.c`
(which includes `project.c`) is identical to `main`'s (0 differing lines, `-O1 -S`). **The same two defects exist in the shared historical
implementation and are NOT fixed there.** They need a separate owner decision because a shared fix changes the Native0 image.

## Tests

| Group | Where | What it pins | Base | Fixed |
|---|---|---|---|---|
| EH03-CAP (6 checks, 18 cells) | `tests/cue_test.c` | slot / existing variation / unused variation (copy) x END / STEP x room -1 / 0 / +1 B after a 64-cell NUDGE-sized edit that follows the last `cue_poll`; the admission passes (room >= 192 before the edit). Refusal: variation, live edits, bank, KEEP, UNDO, session revision, other slots, lock banks and the fade all intact. Fit (0, +1): the outgoing pattern filed whole, a copy stored too | 6 red | green |
| EH03-CAP-06 | `tests/cue_test.c` | eight tracks recording through `input_hit` while a cue waits, three room sizes: dropped on a frame with every hit live, or switched with the outgoing pattern as the last block left it | green | green (no defect: the margin covers a frame's recording) |
| EH03-CAP-07 | `tests/editor_pattern_test.c` | the real `ED_STEPS_SET` (NUDGE, 64 steps) between the last frame and the boundary, three rooms | red | green |
| EH03-SNAP (8 checks) | `tests/cue_test.c` | outgoing variation 2 and the record x a recorded hit (`input_hit`) and note, accent, tie, condition, microtiming, SWG and LEN edits x with and without another cue before the file-out: the outgoing variation is exactly its boundary state, the new one keeps its edits, back to A is exact | 8 red | green |
| EH03-SNAP-06 (2) | `tests/cue_test.c` | the copy grows after the boundary past the bank: outgoing and first state stored, live edits kept, `slot_dirty`, VARIATIONS FULL, leaving B refused | 2 red | green |
| EH03-TX-01 | `tests/cue_test.c` | STOP before the boundary: no queue, no snapshot owned, bank untouched; the next request files its own boundary state | red | green |
| EH03-TX-02 | `tests/cue_test.c` | a LOAD while a copy cue waits files the live edit into the old project only | green | green (EH02 pins it; kept as a neighbour) |
| EH03-TX-08 | `tests/cue_test.c` | A, B(copy), A, B, A with an edit each: each variation holds only its own edits | green | green |

Other requested cases: TX-04 / TX-05 / TX-07 / TX-09 are asserted inside EH03-CAP (KEEP, UNDO, session revision, fade, other slots and lock banks on a
refusal; KEEP and UNDO cleared on a success). TX-03 is the "another cue first" variant of EH03-SNAP. TX-06 (exclusive ownership) and TX-10 are the existing
EH01 / IER-002 / EH02 checks, all still green. External clock was not added to this matrix: the new checks use the internal clock; the existing `cue_follow` tests are unchanged and green.

Mutants (each applied alone to the final `project.c`, both test binaries rebuilt, all caught):

| Mutant | cue_test fails | editor_pattern_test fails |
|---|---|---|
| no commit preflight | 6 | 1 |
| copy filed from live tracks (snapshot unused) | 10 | 0 |
| write-back result ignored (false clean baseline) | 7 | 1 |
| copy's first state not stored | 2 | 0 |
| fast path skips the bank check | 4 | 1 |
| copy counted once in the preflight | 2 | 0 |

Runner. `tests/run_drum_tests.sh` now requires at least 20 `cue EH03-` checks from the Native1 `cue_test` and builds `editor_pattern_test` with
`GRIND_NATIVE=1`, requiring `EH03-CAP-07`.

## Evidence (classified)

| Item | Class | Result |
|---|---|---|
| IER-003 / IER-004 reproduced on the base | HOST-TESTED | 17 + 1 red on `main`'s `project.c` with the new tests |
| `cue_test` Native0 and Native1, ASan + UBSan | HOST-TESTED | all passed |
| `editor_pattern_test`, `boot_test`, `ui_test` x Native0 / 1 | HOST-TESTED | six runs, exit 0 |
| `sh tests/run_grind_tests.sh all` | HOST-TESTED | exit 0 |
| `tests/grind/test_edit_sites.py`, `python -m unittest discover -s tests/grind` | HOST-TESTED | OK, 185 tests |
| Native0 assembler of the cue test unit vs `main` | SOURCE-VERIFIED | 0 differing lines |
| T03 record (`docs/grind/callsite-audit.json`) | SOURCE-VERIFIED | `firmware_tree` is the committed tree of the final head (see the follow-up section); every `project.c` and `cue.c` caller line re-mapped from the diff hunks (the text at each mapped line equals the old text); CI's T03 result: NOT VERIFIED yet |
| `tests/run_drum_tests.sh` | NOT VERIFIED locally | the sandbox lacks the frozen base commit (`guard_test.sh`); the new runner lines were exercised by hand with the same flags |
| `tools/check_untouched.py`, WASM / browser suites, CI lanes | NOT VERIFIED | no frozen base, no Docker; CI is the reference |
| RAM, flash, pool | NOT VERIFIED | no new static state in the firmware (only code), so `.data + .bss` should not move, but the CI native lane's `RAM .data+.bss` line is the measurement |
| Stack | NOT VERIFIED | +32 B local array in `proj_cue_apply`'s inlined preflight; no target build to measure the frame |
| ISR cost | NOT MEASURED | analytic: one scan of 512 cells (about 5 thousand instructions at roughly 10 per cell) near a full bank, one 2.1 KB copy for a copy switch (the existing swap moves the same amount twice); the host instruction counter is unavailable here, so the `CUE_COST` check was skipped, not passed |
| Independent review | NOT DONE | the author's own review is not independent; a separate `grind-firmware-reviewer` context is owed |
| Hardware | NOT VERIFIED | no device, no hardware qualification claimed |

## Limitations

- Native0 keeps both defects (owner decision needed for a shared fix).
- The boundary's own capacity proof covers growth of the outgoing pattern. It does not reserve bank space against a flash-side change of the *incoming* bank; those are staged data and cannot change after `cue_stage`.
- `cue_file_out` and the main loop's `var_put` are not IRQ-off sections; a boundary that fires during them was already possible and is not changed here.
- No target or device timing exists for the extra boundary work. It must be measured before any claim about the audio deadline.

## Independent review follow-up (EH03-R01 to R04)

All four findings were revalidated against the source at `6d7e0243`.

| ID | Verdict | Reproduction | Fix |
|---|---|---|---|
| R01 clean fingerprint | confirmed | `EH03-R01` red: a hit recorded by the audio ISR after `proj_writeback` released the IRQ and before `live_sum()` left the slot clean although the stored image lacks the hit | `proj_writeback_g` reads an edit token (the `gm_touch_isr` counter plus the session revision and epoch, all only ever incremented; one `uint32_t`) inside its IRQ-off copy; `cue_poll` sets `live_sum0` only if the token is unchanged after the fingerprint, else the slot stays unsaved (conservative: a no-op edit in the window also leaves it unsaved) |
| R02 slot copy persistence | confirmed | `EH03-R02` red (a copy of a last-played variation and a copy of the record): the first state of a copy created by a slot switch was stored only by the later write-back, so a write-back that fails lost it | the stage remembers the copy's source (`cue.stg_src`, `out_src`: 2 B of cue state); `cue_file_out` rebuilds that source (the destination's entry, or its record, both unaffected by live edits) and stores the entry before the write-back |
| R03 performance evidence | confirmed gap | the cost checks ran for `GRIND_NATIVE=0` only | `cue_native_cost`: a copy switch over a dense pattern and the boundary refusal, each within the existing 10 % ceiling of a variation switch; the scenario also runs without the counter; `run_drum_tests.sh` builds and runs the Native1 cost binary. No budget touched, no new gate (the performance lane stays diagnostic) |
| R04 session token | test gap, not a defect | the refused and the successful switch checked the revision only; the epoch was never asserted | `EH03-CAP` asserts epoch and revision unchanged on every refusal and the epoch advanced on every success. The assertion is not vacuous: a mutant that bumps only the epoch on a refusal is caught only by it |

Mutants of the follow-up (each alone, all caught): fingerprint ignores the edit token (1 red), token read after the IRQ is back (1), no slot
copy stored (2), preflight placed after the context switch (6), refusal moves the session epoch (6).

Evidence added: `cue_test` Native1 and Native0 all passed (ASan + UBSan); the Native0 assembler of the cue test unit is still identical to
`main`'s (0 differing lines); `sh tests/run_grind_tests.sh all` exit 0, `test_edit_sites.py` OK, the six upstream runs exit 0, 185 Python tests OK.

**Resource and cost, unresolved.** RAM: +4 B (`wb_tok`) and +2 B (`stg_src`, `out_src`), `GRIND_NATIVE` only; the CI native lane's `RAM .data+.bss`
line is the measurement and has not been seen. The host instruction counter exists only on the macOS performance lane; locally every cost check is SKIPPED
(not passed), including the new Native1 ones. Target instruction cost, the worst-case IRQ-off time of the scan and the snapshot, and stack are NOT MEASURED.

## Snapshot ownership (EH03-R05)

Revalidated against `0084f687`. **Confirmed.** `cue_stage_t` is `st_buf` on the target (`FELUCCA_FLASH`). A switch leaves its outgoing
state there from the boundary until `cue_poll` files it (`cue_file_out`), and since EH03 a copy's snapshot depends on it too. STOP
(`cue_stop`) clears the queue but not a published `cue.done` / `cue.out`. Every `st_load` / `st_save` / `st_body` overwrites `st_buf`.

**Consumer audit** (every reader or writer of `st_buf`, direct or through storage.c):

| Consumer | Runs | Retires the cue first? |
|---|---|---|
| settings save (`settings_save`, deferred to `settings_poll`) | stopped | no: **fixed** (`CUE_OWN`) |
| MIDI LEARN map (`learn_save`) | stopped | no: **fixed** |
| user presets (`upr_write`, `preset_user_tick`) | stopped | no: **fixed** |
| slot rename (`project_rename`) | stopped | no: **fixed** |
| SAVE (`project_save_go`), `project_discard`, LOAD, PASTE | stopped | yes: `cue_cancel` / `cue_cancel_context` |
| editor sample END / RENAME, editor backup restore | stopped | yes: `cue_cancel` |
| BLUETOOTH settings (`bt_st_*`) | stopped | not needed: reads and programs through `st_read` / `st_prog`, never `st_buf` |
| editor backup read, console | any | not needed: XIP reads, `st_buf` untouched |
| boot (`persist_boot`, `preset_user_boot`, USR2 / USR3 clamp) | before any cue | not needed |

**Fix.** Explicit ownership instead of another buffer: `CUE_OWN()` (`project.c`, `GRIND_NATIVE` only) files a pending outgoing state through
`cue_poll` before the four storage callers above touch storage. It is a no-op when nothing is pending, and inside `cue_poll`'s own filing
(which has already taken `cue.done` / `cue.out`). Each caller checks `transport_busy()` first: a switch publishes only while the transport plays,
so nothing can publish after the check. No permanent buffer, `storage.c` untouched, no ISR change. State: 0 B.

**Tests** (`cue EH03-R05`, `tests/cue_test.c`, 40 checks, `FELUCCA_FLASH=1`, the real `settings_poll` / `project_rename` paths):
STG_VAR, STG_COPY and STG_SLOT x settings, MIDI LEARN, user presets and rename x (STOP after the publication; the same with the storage failing;
the ISR publishing and STOP landing at an IRQ-enable point between `cue_poll` and the save), plus 3 controls with no save waiting and a dirty-rename control (the unsaved slot 0, RAM only). Each cell requires the
outgoing pattern to be the boundary state in the record, a save that is written when storage works, and one not reported as written when it fails.
Failing first: 27 of 27 consumer cells red without the fix, the 3 controls green. Each of the four `CUE_OWN()` calls removed alone: 9 cells red (all caught).
The IRQ cell models the interleaving at one IRQ-enable point with the host render; it is not a hook inside `settings_poll`.

**Unchanged:** Native0 (the assembler of the cue test unit is identical to `main`'s, 0 differing lines). Native0 keeps this defect for stored-variation and
slot switches (it existed before EH03); a shared fix is an owner decision. A failed settings or MIDI LEARN save clears its pending flag and is retried only when the
content changes again (existing behaviour, not changed here).

**Not measured:** target RAM, flash, stack and cost (no JieLi toolchain here; the host instruction counter exists only on the macOS lane). Independent review: not done.

### Review finding on the clean baseline (found during R05 review)

A review named a concrete ISR-side writer that the edit token of R01 does not count: a learned CC for a knob that is not a motion parameter
(`ml_set`, `P_SLEN`). It writes `mo.base` while the live byte already holds the value, so the session revision does not move (the export reads the
live byte), but `live_sum()` hashes the base through `motion_rest()`. Confirmed in the source and reproduced first: `cue EH03-R01` with the base
moved at the write-back's IRQ release was red (the slot looked clean although the stored record has the old base).

Fix (`cue_poll`, `GRIND_NATIVE` only): the live state is fingerprinted before the write-back too, and the clean baseline is accepted only when
the token is unchanged **and** both sums are equal. Any change between the two, whatever its representation, leaves the slot unsaved (the safe
direction; a change before the copy is in the stored record but also reads as unsaved). Cost: one extra `live_sum()` in the main loop per filed switch;
the audio ISR is untouched. State: 0 B. Native0 unchanged (assembler of the cue test unit identical to `main`'s, 0 differing lines).

## CI values (recorded after merge, firmware tree `4238d87e`)

Source: CI on the follow-up head `f8116093` (docs and test changes only, the firmware tree is unchanged from PR #78's merged head `204f3fa2`; the same figures were logged there).

| Value | Result |
|---|---|
| Native lane | `image 474272 B; RAM .data+.bss 86712 B of 98304; pool 322648 B of 344064` (CI measurement; no earlier figure was compared) |
| Lanes | Foundation gate, Host Core, Host Upstream, WASM and web, Native firmware and packages, Native0 image identity, Asset and license evidence: success |
| Performance lane | completed, but every host cost check printed `SKIPPED ... (host instruction counter unavailable)`, including `cue switch cost` and `cue boundary cost (capacity scan, copy snapshot, refusal)`. **The EH03 boundary cost and the extra `live_sum()` in `cue_poll` are still NOT MEASURED.** |
| Target stack, flash timing, audio-ISR cost | NOT MEASURED (no target run) |
| Independent review, hardware qualification | none |
