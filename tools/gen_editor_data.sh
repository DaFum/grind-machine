#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Drum machine fork: 2026 DEADACTIVE
# The web editor's device data (tests/editor_ids.c) for its mock device, one file per firmware variant:
#   web/editor/device_data.json         GRIND_NATIVE=0 (the upstream tables; unchanged by GRIND-only additions)
#   web/editor/device_data_native.json  GRIND_NATIVE=1 (the same plus the appended INSERT type, the GRIND pages, insRow)
#   tools/gen_editor_data.sh            write both
#   tools/gen_editor_data.sh --check    fail when a committed file differs (the firmware's tables moved)
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
PY=${PYTHON:-python3}
[ -x "$ROOT/.venv/bin/python" ] && PY=${PYTHON:-$ROOT/.venv/bin/python}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
"$PY" -c 'import sys; sys.path.insert(0, sys.argv[2] + "/tools"); import build; from pathlib import Path; build.GEN = Path(sys.argv[1]).resolve(); build.generate()' "$T" "$ROOT" >/dev/null
awk '/static const int8_t FM1_KEYMAP/,/^};/' "$ROOT/firmware/hal/fm1_input.h" > "$T/sim_keymap.h"
# Match the simulator host build so unused target-only HAL functions are eliminated.
cc -O2 -w -I"$T" -I"$ROOT/firmware/src" -o "$T/editor_ids" "$ROOT/tests/editor_ids.c" -lm
cc -O2 -w -DGRIND_NATIVE=1 -I"$T" -I"$ROOT/firmware/src" -I"$ROOT/firmware/src/grind" -I"$ROOT/tests" -o "$T/editor_ids_native" "$ROOT/tests/editor_ids.c" -lm
(cd "$ROOT" && "$T/editor_ids") > "$T/device_data.json"
(cd "$ROOT" && "$T/editor_ids_native") > "$T/device_data_native.json"
for f in device_data device_data_native; do
    if [ "$1" = "--check" ]; then
        cmp -s "$T/$f.json" "$ROOT/web/editor/$f.json" ||
            { echo "web/editor/$f.json is stale: run tools/gen_editor_data.sh" >&2; exit 1; }
        echo "web/editor/$f.json matches the firmware"
    else
        mkdir -p "$ROOT/web/editor"
        cp "$T/$f.json" "$ROOT/web/editor/$f.json"
        echo "wrote web/editor/$f.json"
    fi
done
