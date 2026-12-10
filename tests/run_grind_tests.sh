#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
set -eu
cd "$(dirname "$0")/.."

WASM=${GRIND_WASM:-0}
if [ "$WASM" = 1 ]; then
    CC=${CC:-emcc}
    OUT=build/grind-wasm
else
    CC=${CC:-cc}
    OUT=build/grind-host
fi
CFLAGS="-std=c99 -O1 -g -Wall -Wextra -Werror -UNDEBUG ${GRIND_SAN_FLAGS:-}"
CORE=firmware/src/grind

run_test() {
    suite=$1
    shift
    if [ "$WASM" = 1 ]; then
        case "$suite" in
            rng) set -- "$@" --embed-file tests/grind/golden/rng-v1.txt@/tests/grind/golden/rng-v1.txt ;;
            rules) set -- "$@" --embed-file tests/grind/golden/styles-v1.csv@/tests/grind/golden/styles-v1.csv ;;
            golden) set -- "$@" --embed-file tests/grind/golden/patterns-v1.bin@/tests/grind/golden/patterns-v1.bin ;;
        esac
        $CC $CFLAGS -sEXIT_RUNTIME=1 -sSTACK_SIZE=256KB -I"$CORE" "tests/grind/test_$suite.c" "$@" -o "$OUT/test_$suite.js"
        "${NODE:-node}" "$OUT/test_$suite.js"
    else
        $CC $CFLAGS -I"$CORE" "tests/grind/test_$suite.c" "$@" -o "$OUT/test_$suite"
        "$OUT/test_$suite"
    fi
}

run_rng() {
    "${PYTHON:-python3}" tools/grind/rng_reference.py > "$OUT/rng-reference.txt"
    cmp tests/grind/golden/rng-v1.txt "$OUT/rng-reference.txt"
    run_test rng "$CORE/rng.c"
}

run_pattern_test() {
    run_test "$1" "$CORE/grid.c" "$CORE/rules.c" "$CORE/core.c" "$CORE/locks.c" \
        "$CORE/rng.c" "$CORE/serialize.c"
}

run_golden() {
    "${PYTHON:-python3}" tools/grind/check_vectors.py
    run_pattern_test golden
}

# The native adapter suites compile the real firmware sources (tests/drum_host.h) with the upstream host flags,
# including its sanitizer exception: the firmware's fixed-point code shifts negative values left.
run_native() {
    suite=$1
    [ "$WASM" = 1 ] && { echo "$suite: native fixture is host-only" >&2; return 0; }
    "${PYTHON:-python3}" tools/build.py --gen-only > /dev/null
    $CC -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Wno-date-time         ${GRIND_SAN_FLAGS:+${GRIND_SAN_FLAGS} -fno-sanitize=shift-base} -UNDEBUG -Ibuild/gen -Ifirmware/src -Itests -I"$CORE"         "tests/grind/test_$suite.c" -o "$OUT/test_$suite" -lm
    "$OUT/test_$suite"
}

run_boot_native() {
    suite=$1
    [ "$WASM" = 1 ] && { echo "$suite: native fixture is host-only"; return 0; }
    "${PYTHON:-python3}" tools/build.py --gen-only > /dev/null
    for native in 0 1; do
        $CC -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Wno-date-time ${GRIND_SAN_FLAGS:+${GRIND_SAN_FLAGS} -fno-sanitize=shift-base} -UNDEBUG -DGRIND_NATIVE="$native" -DGRIND_BOOT_LCD_ASSERT=1 -Ibuild/gen -Ifirmware/src -Itests -I"$CORE" "tests/grind/test_$suite.c" -o "$OUT/test_${suite}_$native" -lm
        "$OUT/test_${suite}_$native"
    done
}

run_boot_existing() {
    suite=$1
    boot_source=$2
    [ "$WASM" = 1 ] && { echo "$suite: native fixture is host-only"; return 0; }
    "${PYTHON:-python3}" tools/build.py --gen-only > /dev/null
    mkdir -p build/ui_shots/fixes build/ui_shots/themes   # (the upstream fixtures write screenshots)
    $CC -std=gnu11 -O1 -g -Wall -Wno-unused-function -Wno-int-to-pointer-cast         -Wno-macro-redefined -Wno-date-time         ${GRIND_SAN_FLAGS:+${GRIND_SAN_FLAGS} -fno-sanitize=shift-base}         -UNDEBUG -DGRIND_NATIVE=1 -Ibuild/gen -Ifirmware/src -Itests -I"$CORE"         "$boot_source" -o "$OUT/test_$suite" -lm
    "$OUT/test_$suite"
}

run_grind_editor() {
    [ "$WASM" = 1 ] && return 0
    "${PYTHON:-python3}" tools/build.py --gen-only > /dev/null
    $CC -DGRIND_NATIVE=1 -std=gnu11 -O1 -g -Wno-int-to-pointer-cast \
        -Ibuild/gen -Ifirmware/src tests/editor_test.c -o "$OUT/test_editor" -lm
    "$OUT/test_editor"
}

# One registration per suite. `all` runs every registration in this order; a name runs just that one; `--list` prints
# the names in order without running anything (tests/grind/test_suite_registry.py). A new suite is one line here.
want=${1:-all}
ran=0
suite() {
    name=$1
    shift
    if [ "$want" = --list ]; then
        echo "$name"
    elif [ "$want" = all ] || [ "$want" = "$name" ]; then
        ran=1
        mkdir -p "$OUT"                                   # (only a run that executes something makes the output directory)
        "$@"
    fi
}

suite grid run_test grid "$CORE/grid.c"
suite be_layers run_test be_layers "$CORE/be_layers.c" "$CORE/be_math.c" "$CORE/grid.c" "$CORE/rules.c" "$CORE/core.c" \
    "$CORE/locks.c" "$CORE/rng.c" "$CORE/serialize.c"
suite be_timbre run_test be_timbre "$CORE/be_math.c" "$CORE/rng.c"
suite be_morph run_test be_morph "$CORE/be_math.c" "$CORE/rng.c"
suite be_session run_test be_session "$CORE/be_math.c" "$CORE/be_session.c" "$CORE/rng.c"
suite boot_anim run_test boot_anim "$CORE/boot_anim.c"
suite hit_variation run_test hit_variation
suite pixel_core run_test pixel_core "$CORE/pixel_core.c" "$CORE/pixel_palette.c"
suite pixel_motion run_test pixel_motion "$CORE/pixel_motion.c" "$CORE/pixel_core.c" "$CORE/pixel_palette.c"
suite pixel_budget run_test pixel_budget "$CORE/pixel_budget.c"
suite rng run_rng
suite codec run_test codec "$CORE/serialize.c" "$CORE/grid.c"
suite rules run_test rules "$CORE/rules.c" "$CORE/grid.c"
suite locks run_test locks "$CORE/locks.c"
suite morph run_pattern_test morph
suite properties run_pattern_test properties
suite golden run_golden
suite controller run_test controller "$CORE/controller.c" "$CORE/grid.c" "$CORE/rules.c" "$CORE/core.c" "$CORE/locks.c" \
    "$CORE/rng.c" "$CORE/serialize.c"
suite adapter run_native adapter
suite cue run_native cue
suite ui run_native ui
suite vary run_native vary
suite be_runtime run_native be_runtime
suite be_ui run_native be_ui
suite be_sound run_native be_sound
suite be_move run_native be_move
suite be_revision run_native be_revision
suite be_perc run_native be_perc
suite be_sine run_boot_native be_sine
suite master_fx run_native master_fx
suite persist run_native persist
suite record_class run_native record_class
suite menu run_native menu
suite boot_draw run_boot_native boot_draw
suite boot_ui run_boot_native boot_ui
suite pixel_ui run_boot_native pixel_ui
suite pixel_feedback run_boot_native pixel_feedback
suite boot_recovery run_boot_existing boot_recovery tests/boot_test.c
suite boot_restore run_boot_existing boot_restore tests/editor_backup_test.c
suite editor run_grind_editor

if [ "$want" != --list ] && [ "$want" != all ] && [ "$ran" = 0 ]; then
    echo "unknown suite: $want" >&2
    exit 2
fi
