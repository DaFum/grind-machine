#!/bin/sh
# EH01.3 host diagnostic (optional, not a release gate): execution counts of the MOVE arithmetic per control block.
# Builds tests/grind/move_cost.c with --coverage, runs every workload at MOVE 0/50/100/150/200 for N blocks and reads gcov's
# JSON: how often be_scale_delta ran, and how often its 64-bit path ran. Counts executions, not time. Needs cc, gcov, python3.
set -eu
CC=${CC:-cc}
N=${N:-1000}
OUT=build/move_cost
mkdir -p "$OUT"
rm -f "$OUT"/*.gcda "$OUT"/*.gcno "$OUT"/mc
python3 tools/build.py --gen-only > /dev/null
$CC -std=gnu11 -O1 -g --coverage -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Wno-date-time -UNDEBUG \
    -Ibuild/gen -Ifirmware/src -Itests -Ifirmware/src/grind tests/grind/move_cost.c -o "$OUT/mc" -lm
"$OUT/mc"                                           # the oracle first: nothing is counted when it fails
python3 - "$OUT" "$N" <<'PY'
import glob, os, subprocess, sys
sys.path.insert(0, "tests/grind")
import move_cost_gcov as G
out, n = sys.argv[1], int(sys.argv[2])
names = ["no active LFO", "one eligible slot (LEVEL)", "four slots, four eligible destinations",
         "two slots on one destination (LEVEL)", "R.TUN", "hit-time resolve (lfo_delta_unclamped)"]
src = open("firmware/src/grind/be_math.c", encoding="utf-8").read().splitlines()
WANT = "int64_t p = (int64_t)delta * (int64_t)move;"
WIDE = next((i for i, l in enumerate(src, 1) if WANT in l), None)
if WIDE is None:
    sys.exit(f"move_cost: the 64-bit line `{WANT}` is not in firmware/src/grind/be_math.c any more: update the diagnostic")

def run(case, move, blocks):
    """(be_scale_delta calls, its 64-bit path executions) of ONE process run, the oracle's own calls included."""
    for p in glob.glob(f"{out}/*.gcda"):
        os.remove(p)
    subprocess.run([f"{out}/mc", str(case), str(move), str(blocks)], check=True, stdout=subprocess.DEVNULL)
    raw = subprocess.run(["gcov", "--json-format", "--stdout", "-o", out, glob.glob(f"{out}/*.gcda")[0]],
                         capture_output=True, text=True, check=True).stdout
    return G.counts(raw, WIDE)                     # a missing or ambiguous record is an error, never a zero

MV = (0, 50, 100, 150, 200)
print(f"blocks per run: {n}; each cell: be_scale_delta calls per block / of those on the 64-bit path (MOVE not 0, not 100)")
print("workload".ljust(46) + "".join(f"MOVE {m}".rjust(12) for m in MV))
for c, name in enumerate(names):
    row = []
    for m in MV:
        dc, dw = G.delta(run(c, m, 0), run(c, m, n))   # the oracle's own executions are subtracted; the run may not execute less
        row.append(f"{dc / n:g}/{dw / n:g}")
    print(name.ljust(46) + "".join(x.rjust(12) for x in row))
PY
