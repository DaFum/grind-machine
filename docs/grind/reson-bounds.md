# RESON: the bounds proof

What each fixed-point expression of `firmware/src/reson.c` relies on, and where it is checked. Everything is
`tests/drum_test.c` `test_reson_bounds_proof`. `run_drum_tests.sh` runs the whole `drum_test` in both `GRIND_NATIVE` variants
plainly and again with `-fsanitize=signed-integer-overflow,undefined` (shift-base off, as elsewhere in the suite), so an
expression that left its range aborts the run. No algorithm changed; this is the evidence, not a fix.

"Track scale" is the host's per-track sample scale (the ring is clamped to +-131071).

| # | Expression (reson.c) | Operands | Result range | Why it holds | Checked by |
|---|---|---|---|---|---|
| 1 | `e = (d - lp) * k + lr` | `\|d - lp\| <= 65534`, `1 <= k <= 32768` (`RS_TONE_K`), `0 <= lr < 32768` | `< 2^31` | 65534 x 32768 + 32767 = 2,147,450,879 (still `< 2^31` = 2,147,483,648) | table scan (`RS_TONE_K` in [1, 32768]); state `lr` in [0, 32767] |
| 2 | `comp = ((32768 - k) << 8) / k` | `k >= 1` | `<= 8.4e6` | the divisor is never 0 | table scan |
| 3 | `((32768 - a) << 8) / (32768 + a)` | `a = -AP_MAX x STRCT / 127`, `AP_MAX = 31785 < 32768` | divisor `> 0` | `32768 + a >= 983` | table scan (`RS_AP_MAX < 32768`) |
| 4 | all-pass `q = (lp - apy) * a` | `\|lp - apy\| <= 131070`, `\|a\| < 32768` | fits `int64_t` | 64-bit product | by type |
| 5 | all-pass output `y` | `\|lp\| <= 32767`, `\|a\| = 0.97` | `\|y\| <= (1 + 2\|a\|) x 32767 = 96,333` **for a fixed `a` only** | a first-order all-pass has unity gain at every frequency; its impulse response sums to `1 + 2\|a\|`. `reson_setup` can change `a` (STRCT, TUNE, KEYF) while `apy` / `apx` are kept, and a zero coefficient leaves `apy` unchanged, so with a time-varying `a` this is **not proven** (**open analytical proof**, not a defect) | observed only: the sweep retunes under a ring and checks block-end state `\|apy\| <= 131070`; it does not see intra-block peaks |
| 6 | `rs_mz(rs_mz(y, 1) * g, 14)` | `\|y >> 1\| <= 65535`, `\|g\| <= RS_GMAX = 32700` | `< 2^31` | 65535 x 32700 = 2,142,994,500 | table scan (the same product with the real `AP_MAX`) |
| 7 | `v = clamp(... , -32767, 32767)` | any | `int16`, never -32768 | the clamp | state scan: no line sample is -32768 |
| 8 | `ring[i] += tap ? v - ln[tp] : v` | `\|v\|, \|ln\| <= 32767` | `\|.\| <= 65534` per line, 4 lines `<= 262,136` | CHORD sums 4 lines, STRNG/PIPE x4 | output scan |
| 9 | `b += (((o - b) >> 5) * mix) >> 10` | `\|o - b\| < 2^20`, `mix <= 127 x 258` | `< 2^31` | 2^15 x 32766 | output scan (`\|out\|, \|out - in\| < 2^20` for every block) |
| 10 | `rs_period`: `RS_PER[i] - RS_PER[i+1]` | unsigned | `>= 0` | the table is non-increasing | table scan (all 2048 pairs) |
| 11 | `RS_PER[i + 1]` | `i = nq >> 4`, `nq` clamped to `128 x 256 - 1` | `i <= 2047` | `RS_PER` has 2049 entries | table size + scan |
| 12 | `len = clamp(per - comp, 2<<8, (seg-2)<<8)` | any | `[2, seg - 2]` samples | the clamp | state scan: `len` in range every block |
| 13 | `tap = (len >> 8) x POS / 256 + 1` | `POS <= 127` | `< seg` | `< 0.5 x len + 1` | state scan: `tap < seg` |
| 14 | `e = ((len + comp) x dk) >> 16`, `>> (e >> 16)` | `int64_t`; guarded by `e >= 15 << 16` | shift `<= 14` | the guard | by construction (the guard) + the `g` check below |
| 15 | `g = RS_EXP2N[..] >> ..`, `<= RS_GMAX` | `RS_EXP2N <= 32767` | `<= 32700` | the cap | table scan; state `\|g\| <= RS_GMAX` |
| 16 | KEYF: `knt x kf x 256 / 127` | `knt` int8, `kf <= 127` | `\|.\| <= 32768` | int32 | the sweep retunes between +-extremes under a ring |
| 17 | glide `dq += dd` | between two valid lengths | `[2, seg - 2]` samples | linear between valid endpoints | the retune in the sweep; state `len` |
| 18 | MODAL: `(b & ink) x 2^6` | `\|b\| <= 131071` | `< 2^24` | int32 | the sweep (MODAL included) |
| 19 | MODAL: `clamp(y >> 4, +-131071)` | any | `+-131071` | the clamp | output scan |
| 20 | `r->w = (w + n) % seg` | `n = CTL` | `< seg` | modulo | source reasoning (`w` is reduced modulo `seg` every block; `rs_state_ok` does not check `w`). The corner sweep runs under UBSan only; ASan covers the separate randomized FX sweep (`tests/fx_bounds_test.c`) |
| 21 | `rs_chord = STRCT x 20 / 128` | `STRCT <= 127` | `<= 19` | `127 x 20 / 128 = 19` | static (`RS_NCHORD` = 20) |
| 22 | `RS_CHORD_IV[..][s] << 8` | `<= 36` semitones | `<= 9216` | small constant | static table |

Sweep (part 2 of the test): 4 models x TONE x STRCT x DECAY x TUNE x POS x KEYF x 3 worst-case inputs (full-scale
noise, DC, Nyquist), 1728 runs of 260 blocks each, a retune under the ring at block 130. A "rang" check requires the
sweep to produce a ringing track (an empty sweep proves nothing): 442,791 ringing blocks on the current source.

What this does **not** cover: per-sample bounds inside the 5 ms of a model change's fade, and the audible quality of
KEYF's glide. Both stay with the existing ring tests and the device checklist (`docs/DEVICE_INSTALL.md`, RESON).
