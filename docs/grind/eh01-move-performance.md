# EH01.3 – BE06 MOVE performance evidence

Status: **host counts measured, static target analysis and device measurement OPEN.** Nothing here is a release gate, and
no production DSP code was changed. Evidence levels used below: SOURCE-VERIFIED, HOST-TESTED, TARGET-BUILT,
TARGET-MEASURED, DEVICE-TESTED, NOT VERIFIED.

## What MOVE costs, by source (SOURCE-VERIFIED)

| Where | Runs | MOVE 100 | MOVE other than 100 |
|---|---|---|---|
| `lfo_track()` (`firmware/src/lfo.c`) | once per track per control block while an LFO slot is routed | one compare, no call | `be_scale_delta` once for R.TUN's `rfine`, then once per routed destination that `lfo_move_ok()` accepts |
| `lfo_delta_unclamped()` | each time a hit's FM knobs are resolved (`be_fm_params`, `be_runtime.c`) | loop over the 4 slots, one `be_scale_delta` call that returns at once | the same, and the call takes the 64-bit path |
| `be_fm_params()` | once per FM hit | no call when no BE02 contour or SOUND MORPH is active | up to 1 contour scale + 8 resolves with SOUND MORPH (9 calls, 8 x 4 slot iterations); 2 calls with a contour only |
| `be_scale_delta()` (`be_math.c`) | see above | `return delta` | 0: `return 0`; otherwise 64-bit multiply, absolute value, `+ 50`, 64-bit divide by 100, sign, saturation |

The 64-bit divide by the constant 100 is either inlined as a multiply-shift or becomes a libgcc call on the PI32v2 target.
That cannot be decided from the C source: see "Open".

## Host execution counts (HOST-TESTED)

`sh tests/grind/move_cost.sh` builds `tests/grind/move_cost.c` with `--coverage`, runs each workload for 1000 control
blocks and reads gcov's execution counts. It counts executions and measures no time. Each cell: `be_scale_delta` calls
per block / how many of them took the 64-bit path.

| Workload | MOVE 0 | 50 | 100 | 150 | 200 |
|---|---|---|---|---|---|
| no active LFO | 0/0 | 0/0 | 0/0 | 0/0 | 0/0 |
| one eligible slot (LEVEL) | 2/0 | 2/2 | 0/0 | 2/2 | 2/2 |
| four slots, four eligible destinations | 5/0 | 5/5 | 0/0 | 5/5 | 5/5 |
| two slots on one destination (LEVEL) | 2/0 | 2/2 | 0/0 | 2/2 | 2/2 |
| R.TUN | 1/0 | 1/1 | 0/0 | 1/1 | 1/1 |
| hit-time resolve (`lfo_delta_unclamped`) | 1/0 | 1/1 | 1/0 | 1/1 | 1/1 |

Reading: at MOVE 100 `lfo_track` makes no call at all. At any other MOVE it makes `1 + n` calls per track per block
(`n` eligible destinations; two slots on one destination are one entry), and every call except MOVE 0 takes the 64-bit
path. The first call scales R.TUN's `rfine` even when no slot routes R.TUN: its delta is then 0 and the 64-bit work
returns 0. That is the one visible waste (see "Candidate"). Eight tracks with four distinct destinations each would be
at most 8 x 5 = 40 calls per control block; this was derived from the table, not run as a combined workload.

Not covered by the diagnostic (not measured, NOT VERIFIED): TIMBRE hit resolution, SOUND MORPH active, BRUTAL PERC,
SINE FOLDER, INSERT fade transitions, and cue or variation switching under MOVE. Their functional behaviour under MOVE is
covered by `sh tests/run_grind_tests.sh be_move|be_sound|be_sine`; their cost is not counted.

## The oracle (checked before every count)

`move_cost` refuses to count unless, independent of the code that is counted:

- DIST +30 and -10 at MOVE 0/50/100/150/200 give the hand-derived values (`60 + 30 * m / 100`, `60 - 10 * m / 100`);
- +7 and -7 at MOVE 50 and 150 round half away from zero (64, 56, 71, 49);
- an excluded destination (FM RATIO) keeps its legacy route at MOVE 0, 100 and 200;
- every workload is active: three different values at MOVE 0, 100 and 200, MOVE 200 doubling the resolved delta and
  R.TUN's `rfine`.

A mutant of `be_scale_delta` without the `+ 50` fails the rounding checks; the counting run is not reached.

## Existing checks

`sh tests/run_grind_tests.sh be_move`, `be_sound` and `be_sine` pass on the implementation head. The static instruction
budget (`tests/target_budget.py`) is unchanged and was not run: it needs `build/felucca.dis` from the pinned JieLi build.
`BUDGET_UPDATE=1` was not used.

## Open (not invented, not promoted to a gate)

1. **Static target analysis: OPEN.** The pinned JieLi toolchain is not installed in this session and was not fetched.
   Needed: `python3 tests/target_budget.py build/felucca.dis` on a disassembly of the intended SHA (the command reports a skip
   with exit 0 when the file is missing), and the generated code of `lfo_track`, `lfo_delta_unclamped`, `be_scale_delta`
   and the FM hit-time resolver, with inlining, 64-bit helper calls and the call counts above.
2. **Device measurement: OPEN.** Procedure for a later, separately approved session: use the existing BENCH facilities and
   the audio diagnostics (`HALF_FRAMES`, `FS`, `audio_max_us`, `felucca_dbg.late`, `song.sheds`, the half-buffer deadline) with
   identical patterns, seeds and duration at MOVE 100 and at 0/50/150/200; record maximum render time, average load, late
   buffers and shed voices. The existing BENCH cases do not isolate MOVE; a MOVE-specific case needs its own approved
   implementation. `tools/fm1_bench.py --yes` replaces in-memory musical state and was not run; no device was used.
3. **Candidate, not implemented:** skip `be_scale_delta(t->rfine, mv)` in `lfo_track` while `t->rfine == 0`, saving one of
   the 64-bit calls in every block without an R.TUN route. It would change firmware, so it needs its own tests-first plan and
   the owner's approval; no regression has been proven that would justify it.

## Resources

App RAM, image size, pool use and the existing DSP budgets for the implementation head come from the CI native lane (see
`eh01-engineering-hardening.md`); the MOVE diagnostic adds no firmware code.
