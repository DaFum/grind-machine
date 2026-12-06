# FX bounds: what the sweep covers, what is derived, what is still open

`tests/fx_bounds_test.c` drives the whole mix (`fx.c` `mix_block`: the tracks' DIST, INSERT, FILTER and RESON, the
chorus / delay / reverb sends, COMP, the master level, DC block, limiter, soft clip) with all 8 tracks hit hard every 11
blocks. Every global FX knob and every track knob it touches takes a value from its **own legal range** (`GP` / `TP`):
a corner two thirds of the time, anything else the rest. The settings change every block (3 of 6 runs) or every 40
blocks. Six seeds of 1500 blocks, MASTER at 4096 or random. It runs with `-fsanitize=signed-integer-overflow` and with
ASan + UBSan (`run_drum_tests.sh`). No algorithm changed, and nothing here is a confirmed defect.

Result on the current source: no overflow, no out-of-line access, output never beyond +-32767 (loudest sample 30,717).
Measured, not asserted: peak `|wet|` 131,064; peak limiter envelope 1,228,548 (`LIM_T` 18,000).

| Block | Covered | Not covered here |
|---|---|---|
| tracks | a fixed model set of eight tracks (K909, SMPL, HNOIS, RIM, TOM) with RESON caps respected; the generic FM model is **not** in the set, so not every model is covered (see O1) | |
| REVERB (ROOM, SPRNG, HALL, TYPE changes) | size / damp extremes, type switches under a ring | per-model tests stay in `reverb_test.c` |
| DELAY (NORMAL / PING-PONG) | TIME, FEEDBACK, COLOR, MIX extremes, mode switches, BPM changes | exact echo timing (`delay_test.c`) |
| CHORUS | RATE / DEPTH extremes with the send at 0..127 | |
| INSERT / DIST / FILTER / SRR | every TYPE and A B C MIX, FILTER type / CUT / RESO | each insert's sound (`insert_test.c`) |
| COMPRESSOR | source, threshold, ratio, attack, release, knee, makeup (127 = limiter), ghost | fidelity (`comp_fidelity.c`, `comp_overflow.c`) |
| MASTER MIX | level, DC block, limiter, soft clip | |

## The estimates, from the code (legal parameters only)

Status: **derived** = follows from the source text and the types alone; **open** = depends on a range that is not yet
proven analytically (listed below). Open is not a defect.

### Track sum and the pre-master clamp (`mix_part`, `mix_block`)

| # | Quantity | Bound | Status |
|---|---|---|---|
| 1 | per track `x = clamp(((b >> 2) * lvl) >> 10, +-524287)` | `\|x\| <= 524287` (2^19) | derived (the clamp) |
| 2 | per track channel `(x * gl) >> 12`, `gl, gr <= 4096` | `<= 524287` | derived |
| 3 | sum of 8 tracks in `mix_l` | `<= 8 x 524287 = 4,194,296` (2^22) | derived |
| 4 | `(mix_l + wet) >> 2` against the pre-master clamp `+-524287`, then `* mg`, `mg <= 4096` (`master_q12` is `k10^2 >> 8`, at most ~4096; `MASTER_FULL`) | `524287 x 4096 = 2,147,479,552 < 2^31` | derived: the clamp is exactly what keeps the product in 32 bits |
| 5 | the clamp is reached when `mix_l + wet >= 2,097,148`, i.e. 8 tracks in phase at about half of their own clamp, or fewer tracks louder | reachable in principle | **open** (O1): the per-track `b` ceiling |
| 6 | measured in the sweep | `lim_env` was read at block end only: 1,228,548. The envelope never exceeds the largest `a` it followed, so `a` was at least that large at some point after the post-DC / low-cut stage. Actual input jumps and the pre-clamp peak were **not** measured, and the post-stage value cannot be mapped to a fraction of the pre-master clamp | measured (block-end envelope only) |

So the pre-master clamp is not dead code: without it, a sum that is possible by construction (row 3) overflows the
product. The sweep has not been seen to reach it, which is why removing it does not fail the test. It stays.

### Wet signals (`fx_buses`)

| # | Quantity | Bound | Status |
|---|---|---|---|
| 7 | send into a bus: `mulq15(xs, c)`, `xs <= xmax = 0x7FFFFFFF / max(c, d, r)` | product fits 32 bits by construction | derived |
| 8 | delay line store `(int16_t)clamp(.., -32768, 32767)` | the line is int16 | derived |
| 9 | delay's wet term `mulq15(x << 1, dmix)`, `\|x\| <= 32768`, `dmix <= 127 x 258` | `< 65,536` | derived |
| 10 | chorus term `cho_tick(..)` | not derived | **open** (O2) |
| 11 | reverb wet (ROOM combs, SPRING, HALL all-passes and lines) | not derived; the lines are int16, the sums and gains are not bounded here | **open** (O3) |
| 12 | measured: `\|wet\|` in the sweep | peak 131,064 (about 2^17); row 9 accounts for about half of it at most | measured |

### Limiter attack (`master_out`)

`lim_env` never falls below `LIM_T` (it starts there, and the release step `((env - LIM_T) >> 12) + 1` never exceeds the
distance to it). With `a = max(|l|, |r|)`:

| # | Quantity | Bound | Status |
|---|---|---|---|
| 13 | attack in one sample, integer shift included: `env' = env + ((a - env) >> 2) >= (a + 3 env - 3) / 4 >= E`, `E = (a + 3 LIM_T - 3) / 4` | `g = (LIM_T << 15) / env' <= LIM_T x 2^15 / E`, `LIM_T << 15 = 589,824,000 < 2^32` | derived |
| 14 | with the pre-shift (`\|l >> 4\| <= a / 16 + 1`): `(l >> 4) * g <= LIM_T x 2^13 x (a + 16) / (a + 3 LIM_T - 3) <= LIM_T x 2^13 = 1.47e8` | for every `a`; `a + 16 <= a + 3 LIM_T - 3` | derived: far under 2^31 |
| 15 | without the pre-shift: `l * g <= LIM_T x 2^17 x a / (a + 3 LIM_T - 3)`; this bound no longer excludes 2^31 once `a >= ~5.5e5` (the rounding term moves that by far less than 1 %) | an upper bound at a single-sample step from a low envelope; it does not by itself show an overflow | derived (bound only) |
| 16 | is such a step reachable? block-end `lim_env` reached 1.23 M in the sweep (row 6), but the sample-to-sample attack history is not visible from block-end values, so neither a rising approach nor a one-sample jump from `~LIM_T` to `>= 5.5e5` can be told apart | | **open** (O4) |

So the limiter pre-shift is a precision measure **and** the thing that keeps the attack product in range for large steps
(rows 14 and 15); it is not merely cosmetic. It stays. An earlier version of this page called it "precision, not
safety"; rows 14 to 16 replace that.

Soft clip: `i = |x| >> 8 <= 256`, the table has 257 entries, the interpolation product is small. DC block and
low-cut one-poles: error-feedback states bounded by their input; `spk_bass` adds a term not bounded here (**open**, O5).

## Open analytical proofs (not defects)

| ID | To prove | Why it matters |
|---|---|---|
| O1 | the ceiling of a track's `b` (every model, with LAYER, RESON, DIST, INSERT, SLICER, COMP makeup) | decides whether row 5 is reachable |
| O2 | the range of `cho_tick` | the chorus term of `wet` |
| O3 | the range of the three reverbs' wet output | the other term of `wet` |
| O4 | whether a one-sample step of `a >= 5.5e5` from a low envelope can happen with legal parameters | decides whether the limiter pre-shift is the only guard there |
| O5 | the range of `spk_bass((l + r) >> 1)` and the two low-cut stages | the master's last additive terms |
| O6 | a wrap-around in an int16 bus store after its clamp would be an audible glitch that the sweep does not detect: the limiter and soft clip bound the output | not an overflow; no failing case known |

No failing case is known for any of them. They are written down so that a future change near these expressions knows
which assumptions it leans on. None is a release gate.

## Negative gates

Removing the soft clip makes the test fail (the output leaves int16). Removing the pre-master clamp (row 4) or the
limiter's `>> 4` (rows 14, 15) does not: the sweep does not reach those states (rows 6 and 16). A surviving mutation establishes only that the sweep did not detect a failure, not that the guard is unnecessary; it is a statement
about the sweep's reach; rows 3 to 4 and 13 to 15 are the reason they
stay. Illegal parameters or unreachable states are not forced to make them fail.
