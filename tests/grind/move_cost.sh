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
import glob, json, os, re, subprocess, sys
out, n = sys.argv[1], int(sys.argv[2])
names = ["no active LFO", "one eligible slot (LEVEL)", "four slots, four eligible destinations",
         "two slots on one destination (LEVEL)", "R.TUN", "hit-time resolve (lfo_delta_unclamped)"]
src = open("firmware/src/grind/be_math.c", encoding="utf-8").read().splitlines()
WIDE = next(i for i, l in enumerate(src, 1) if "int64_t p = (int64_t)delta * (int64_t)move;" in l)

def run(case, move, blocks):
    """(be_scale_delta calls, its 64-bit path executions) of ONE process run, the oracle's own calls included."""
    for p in glob.glob(f"{out}/*.gcda"):
        os.remove(p)
    subprocess.run([f"{out}/mc", str(case), str(move), str(blocks)], check=True, stdout=subprocess.DEVNULL)
    raw = subprocess.run(["gcov", "--json-format", "--stdout", "-o", out, glob.glob(f"{out}/*.gcda")[0]],
                         capture_output=True, text=True, check=True).stdout
    calls = wide = 0
    for line in raw.splitlines():
        for f in json.loads(line)["files"]:
            if not f["file"].endswith("be_math.c"):
                continue
            for fn in f["functions"]:
                if fn["name"] == "be_scale_delta":
                    calls += fn["execution_count"]
            for ln in f["lines"]:
                if ln["line_number"] == WIDE:
                    wide += ln["count"]
    return calls, wide

MV = (0, 50, 100, 150, 200)
print(f"blocks per run: {n}; each cell: be_scale_delta calls per block / of those on the 64-bit path (MOVE not 0, not 100)")
print("workload".ljust(46) + "".join(f"MOVE {m}".rjust(12) for m in MV))
for c, name in enumerate(names):
    row = []
    for m in MV:
        c0, w0 = run(c, m, 0)                       # the oracle's own executions: subtracted
        c1, w1 = run(c, m, n)
        row.append(f"{(c1 - c0) / n:g}/{(w1 - w0) / n:g}")
    print(name.ljust(46) + "".join(x.rjust(12) for x in row))
PY
