# EH01 – Engineering hardening: evidence report

Scope: IER-001 (cue boundary), exact-revision performance evidence, MOVE cost evidence, the session panel browser
regression. No new musical feature, no architecture change, no new release gate. Evidence levels: SOURCE-VERIFIED,
HOST-TESTED, WASM-TESTED, TARGET-BUILT, TARGET-MEASURED, DEVICE-TESTED, NOT VERIFIED.

Baseline refreshed before work: `main` `a9e07d87298503214f898277091f7e1ba43ac563`, firmware tree
`92ec55461c87a398b344611e953a4a1becfc3a8d` (equal to the Preview .21/.22 firmware tree). Work happened on branch
`claude/eh01-engineering-hardening`; nothing was merged, released or written to a device.

| Task | Implementation commits | Status |
|---|---|---|
| EH01.1 cue boundary (IER-001) | `41cfb62f` fix + tests, `d659a046` T03 record and documentation tripwire | fixed, HOST-TESTED, CI green |
| EH01.2 Foundation / Performance | no code change | Performance ran and succeeded on `7fcaf982` (macos-15; figures not read); NOT yet seen on the final head: see below |
| EH01.3 MOVE evidence | `docs/grind/eh01-move-performance.md`, `tests/grind/move_cost.{c,sh}` | host counts HOST-TESTED; target analysis and device OPEN |
| EH01.4 session panel browser test | `a6597122` | 35 checks executed in a real browser (after review round 1), strict mode added |

## EH01.1 – cue boundary (IER-001 confirmed valid at the baseline)

Finding, SOURCE-VERIFIED and reproduced: `gm_runtime_poll()` wrote `cue.now = 1` only for a STEP request and never
cleared it for an END request, and the replacement paths (`gm_runtime_submit`, `gm_stage_touch_isr`, `gm_runtime_stop`)
cleared `cue.q_gm` but not `cue.now`. An END request that replaced a staged STEP request, or followed one dropped by an
edit, inherited the next-step boundary.

Tests first (`tests/grind/test_cue.c`, real sequencer, independent step-boundary model):

| Test | On the unmodified code | With the fix |
|---|---|---|
| CUE-EH01-01 STEP replaced by END | FAIL: committed in block 776, expected the pattern end (block 1378) | pass |
| CUE-EH01-02 STEP dropped by an edit, then END; KEEP cell survives | FAIL (same early commit) | pass |
| CUE-EH01-03 END replaced by STEP | pass (documents the reverse) | pass |
| CUE-EH01-04 native cue keeps its own `cue.now`; GRIND waits, then uses its own boundary | pass (documents ownership) | pass |
| CUE-EH01-05 STOP, KEEP change, context change: nothing stale commits, no inherited STEP mode | FAIL | pass |
| BE compatibility (not numbered EH01-0n) | existing `superseded_step_request_clears_now()` in `test_be_runtime.c`, unchanged, passes | pass |
| CUE-EH01-06 poll owns the boundary (added in review round 2) | with only the `gm_runtime_poll()` assignment reverted: FAIL (an END request over a stale `cue.now = 1` committed at the next step) | pass |

Fix (`firmware/src/grind/runtime.c`): a local helper `gm_cue_release_isr()` clears `cue.q_gm` and, unless a native slot
or variation cue owns the queue, `cue.now`; it is used where GRIND gives up the queue. `gm_runtime_poll()` now writes
`cue.now = (r.at == STEP) ? 1 : 0` after the native-cue arbitration, inside the existing IRQ-off section. No loop, copy,
allocation or blocking call was added.

Mutation evidence. At `41cfb62f` .. `980b2114`: reverting only the `gm_runtime_poll()` line, or only the `gm_stage_touch_isr()`
use of the helper, left the suite green, because the other release points already clear the boundary; the first three
tests failed only when the whole change was reverted. Since review round 2, CUE-EH01-06 pins the poll line on its own
(it fails with only that line reverted). Reverting only the `gm_stage_touch_isr()` use of the helper is still not caught by
any test.

Other suites on the fix: `cue`, `be_runtime`, `controller`, `adapter`, `persist`, `editor`, `be_move`, `be_revision`,
`ui` all pass; `sh tests/run_grind_tests.sh all` exits 0; `python3 tests/grind/test_edit_sites.py` OK (the helper
writes no step or timing byte); the six upstream checks (`boot_test`, `ui_test`, `editor_pattern_test`, Native0 and
Native1, exact flags from `AGENTS.md`) all exit 0.

### T03 audit record and the documentation baseline

`docs/grind/callsite-audit.json`: five `runtime.c` caller lines re-anchored after the edit, `gm_cue_release_isr` added as
a new `cue.now` / `cue.q_gm` writer (call sites checked), `firmware_tree` set to the committed tree
`fb4bffab1e8c1446dd58615fc4a66361b577968c` (`git rev-parse 41cfb62f:firmware`), `unknowns` still empty. CI's T03
audit passed on that tree (run 48668318082, `a6597122`): historical evidence. Review round 2 changed `firmware/`
again, so the record now carries `2fa5762629fb4676215e5ccd7ab62f4bdf142e57` (see the last section); its CI result is
the one on the final PR head.

`docs/grind/product-contract.json` keeps the Preview .21 baseline (`92ec554…`): the published manuals document that
firmware. The new tree is recorded in `reviewed_firmware_trees` with the review result: the manuals already describe STEP
as the next step and END as the pattern end, so no document text changes. The tripwire test now accepts the baseline or a
recorded, reviewed tree and fails for any other firmware change. No preview tag or commit hash was invented. One
consequence for whoever publishes next: the manuals say a later preview "with the same firmware tree" is covered;
this firmware tree differs from the baseline, so that sentence no longer holds for a preview built from this branch, and the
owner decides whether the manuals get a new baseline then.

## EH01.2 – Foundation and Performance

Run 48659303782 (push, `a9e07d87`): Host Core, Host Upstream, WASM and web, Native0 identity, Asset and license, Native
firmware and Foundation gate succeeded. The Performance job (`runs-on: macos-15`, 30 minute timeout) shows no runner
name, started at 22:09:53 and was cancelled at 22:24:55 when the run ended: it never executed. That is an environment
fact (no runner was assigned), not a firmware benchmark failure. Why no macOS runner was available is unknown: there is no
job log. For `89e0702e` on the same day the same job ran and passed.

Exact-revision attempt: the existing workflow was dispatched on the branch head `a6597122` (run 48668318082; no
workflow change, no gate change). Result: all lanes green except Performance, which stayed queued without a runner for
the whole run. **Performance evidence for the implementation head: NOT obtained.** The local drum host suite
(`tests/run_drum_tests.sh`) reports its instruction measurements as SKIPPED because the host instruction counter is
unavailable on this Linux host; a skipped measurement is not a pass. That local run executed every stage and ended
with exit 1 at `tests/guard_test.sh`: the frozen-source guard's `git merge-base --is-ancestor 44c9ad4a… HEAD` fails in
this shallow clone, identically for `origin/main`, so it is an environment limit and not a result of this change; the
full-depth CI lane Host Upstream passed on the head. The drum host suite is therefore NOT VERIFIED as a local PASS.

## EH01.3 – MOVE evidence

See `docs/grind/eh01-move-performance.md`: operation counts per workload (HOST-TESTED), the source analysis, the open
static-target and device items, and one unimplemented candidate (skip the zero-delta R.TUN scale). No DSP code changed.

## EH01.4 – session panel browser regression

`web/editor/test_session_panel.mjs --require-browser`: a missing Playwright or Chromium exits 2 (the default stays an
explicit SKIPPED, exit 0); `web/editor/test_session_panel_gate.mjs` proves both modes by simulating the missing
dependency (`SESSION_PANEL_FAKE_MISSING`), without touching the installation. 35 checks (31 at `a6597122`, 35 after review round 1) run in a real Chromium against the
mock device: verified round trip read back independently, identical import (no revision), cancelled Apply (zero BE_SET
frames), MOVE capability transition (MOVE 100 stays applicable on a minor 6 firmware, a non-neutral MOVE sends nothing),
stale session between DATA and COMMIT, applied-but-unverified for a failed and for a differing read-back, corrupted
files (length, checksum, MOVE 201) and a reconnect during an import. Production editor files are unchanged: no defect was
found. Mutants of the production code (always verified; no confirmation; capability ignored; unchanged message) are each
caught. `node web/editor/test_be_session.mjs` (115) and `test_editor.mjs` (243) pass. In CI the browser test remains
skipped when Playwright is missing; nothing was added to the Foundation gate.

## Resources (CI native lane, `a6597122`; baseline from `AGENTS.md` / CI `a9e07d87`)

| | Baseline | Implementation head | Limit |
|---|---|---|---|
| App RAM `.data+.bss` | 86,712 B | 86,712 B | 98,304 B |
| App image | 473,376 B | 473,344 B (−32 B) | 581,564 B |
| Pool | 322,648 B | 322,648 B (reserve 21,416 B) | 344,064 B, floor 8,192 B reserve |

Native0 image identity, Host Core, Host Upstream, WASM and web, Asset and license and the Foundation gate are green on
that head; the existing DSP budgets (`tests/target_budget.py`) ran in the native lane under their current policy and
no `BUDGET_UPDATE` was used.

## Status of the acceptance matrix

AC01–AC05 met (HOST-TESTED). AC06 met (Native0 identity lane). AC07–AC09 met (CI figures above). AC10 met under the
existing policy (CI). **AC11 partial** (the Performance job succeeded on `7fcaf982` on a macos-15 runner: every step incl. `run_ci.sh performance` and the evidence upload; its figures were not read for this report; earlier runs never got a runner; the head moved afterwards, so the final head still needs its own run). **AC12 partial** (host counts; static
target analysis OPEN). AC13 met locally (35 checks, strict run), skipped in CI by design. AC14 met (CI T03 passes). AC15: `git diff origin/main` is empty for every frozen path (SOURCE-VERIFIED); `tools/check_untouched.py` itself is SKIPPED locally (rc 3: the frozen base commit is not in this shallow clone), so the guard result comes from CI's Host Core lane, which passed (its log was not read line by line). AC16 met (gate and policy unchanged). **AC17 OUTSTANDING: no independent
reviewer context was run.** AC18 unchanged: hardware qualification remains BLOCKED; no device was used.

## Review round 1 (PR 75, head `980b2114`)

An independent source review (EH01-R01..R04, test-only) and three automated findings were addressed in tests only; no
firmware file changed, so the T03 record and the reviewed firmware tree stay as they are.

- **R01 / SX-08:** the reconnect scenario now runs the mock's connection transition (`beConn()`) during the first DATA frame
  and proves the epoch changed, the old transfer is refused (never "done"), the live record, MOVE and revision are
  unchanged, import ownership is released, and a fresh read plus a new import succeeds. Mutant "no connection
  transition" fails three checks.
- **R04 / SX-07:** the MOVE 201 file is resealed (valid CRC), so only the range check can refuse it; each corrupted file
  must produce its own message (`load` waits for it), which also closes the stale-message gap CodeRabbit named.
- **Gate:** `SESSION_PANEL_FAKE_MISSING=chromium` no longer depends on Playwright being installed, and the gate asserts
  that each diagnostic names the missing dependency.
- **R02:** the gcov reader moved to `tests/grind/move_cost_gcov.py`; a missing or ambiguous source, function or line
  record, a negative or non-integer count, or a run that executed less than its baseline is an error, never a zero.
  Fixtures in `tests/grind/test_move_cost_gcov.py` cover absent, ambiguous, invalid and genuinely zero counts.
- **R03:** the R.TUN MOVE-zero value is measured (`be_move = 0`, `rfine` read after `lfo_track`), and each of the four
  routed destinations (LEVEL, DIST, IMIX, FCUT) is checked at MOVE 0/100/200. Mutants "R.TUN ignores MOVE 0" and "IMIX,
  FCUT or DIST route not MOVE-scaled" each fail the oracle.

Not done: the supplementary browser coverage of the full saved session package and its base mismatch stays OPEN.

## Review round 2 (code review of PR 75, head `7fcaf982`)

- The BE layer submit path (`be_submit_cfg`) now calls `gm_cue_release_isr()` instead of a hand-written copy; no behaviour
  change. This is a firmware change: the T03 record (`firmware_tree` `2fa57626…`, new fourth caller `be_runtime.c:477`,
  `be_runtime.c:749` re-anchored to `:747`) and `reviewed_firmware_trees` are refreshed.
- New test `cue EH01-06` leaves a stale `cue.now = 1` behind and admits an END request: it commits at the pattern end.
  Reverting the explicit `cue.now` assignment in `gm_runtime_poll()` makes it fail, so that line is now pinned by a test.
- The session panel `load()` waits for the message of its own file (its MOVE in the summary) instead of a generic one.
- `move_cost.c` drops the ineffective `rfine` preset; `move_cost.sh` exits with a message when the 64-bit source line is gone.
