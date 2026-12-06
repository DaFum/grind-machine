# FX bounds: what the sweep covers

`tests/fx_bounds_test.c` drives the whole mix (`fx.c` `mix_block`: the tracks' DIST, INSERT, FILTER and RESON, the
chorus / delay / reverb sends, COMP, the master level, DC block, limiter, soft clip) with all 8 tracks hit hard every 11
blocks. Every global FX knob and every track knob it touches takes a value from its **own legal range** (`GP` / `TP`):
a corner two thirds of the time, anything else the rest. The settings change every block (3 of 6 runs) or every 40
blocks. Six seeds of 1500 blocks, MASTER at 4096 or random. It runs with `-fsanitize=signed-integer-overflow` and with
ASan + UBSan (`run_drum_tests.sh`). No algorithm changed.

Result on the current source: no overflow, no out-of-line access, output never beyond +-32767 (loudest sample 30,717).

| Block | Covered | Not covered here |
|---|---|---|
| REVERB (ROOM, SPRNG, HALL, TYPE changes) | size / damp extremes, type switches under a ring | the reverb's own per-model tests stay in `reverb_test.c` |
| DELAY (NORMAL / PING-PONG) | TIME, FEEDBACK, COLOR, MIX extremes, mode switches, BPM changes | exact echo timing (`delay_test.c`) |
| CHORUS | RATE / DEPTH extremes with the send at 0..127 | |
| INSERT / DIST / FILTER / SRR | every TYPE and A B C MIX, FILTER type / CUT / RESO | each insert's sound (`insert_test.c`) |
| COMPRESSOR | source, threshold, ratio, attack, release, knee, makeup (127 = limiter), ghost | fidelity against the reference (`comp_fidelity.c`, `comp_overflow.c`) |
| MASTER MIX | level, DC block, limiter, soft clip | |

**Negative gates, and what they say.** Removing the soft clip makes the test fail (the output leaves int16). Removing
the pre-master clamp (`clamp(.., -524287, 524287)` in `mix_block`) and removing the `>> 4` pre-shift in the limiter do
**not** make it fail, and the reason is the finding: with legal parameters neither expression can overflow (8 tracks of
at most 2^17 times MASTER 4096 stays under 2^31, and the limiter's gain is the inverse of its envelope with
`LIM_T = 18000`). They are defence in depth and precision, not what keeps the signal in range, so the sweep cannot prove
them necessary. A wrap-around inside a bus (a delay line stored through `(int16_t)` after its clamp) would be an
audible glitch that this sweep does not detect either: the limiter and soft clip bound the output.

**Confirmed overflows:** none. Nothing was changed in the firmware.
