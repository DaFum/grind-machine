#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Does GRIND_NATIVE=0 still build the same target images as the reference commit? Builds felucca.bin and loader/ota.bin
# twice with the pinned toolchain - from the reference commit and from HEAD - and compares SHA-256. Diagnostic: a difference
# is reported, not explained (a build timestamp or path inside the image would also differ); equal hashes are the proof.
# Usage: native0_identity.sh <jieli archive> <ac79 sdk> [reference commit]
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
archive=${1:?JieLi archive}
sdk=${2:?AC79 SDK}
ref=${3:-1c5ab570c88fbf9d39d86390710abcd3af20f2bd}      # B0: the last commit before the GRIND resource work
out=build/grind-evidence/native0
mkdir -p "$out" || exit 1
tool_dir=$(mktemp -d "$PWD/$out/jieli.XXXXXX") || exit 1
ref_tree=$(mktemp -d "${RUNNER_TEMP:-/tmp}/native0-ref.XXXXXX") || exit 1
cleanup() { rm -rf -- "$tool_dir"; git worktree remove --force "$ref_tree" >/dev/null 2>&1; rm -rf -- "$ref_tree"; }
trap cleanup EXIT
python3 tools/grind/native_inputs.py "$archive" "$sdk" "$tool_dir" > "$out/inputs.log" 2>&1 || { echo "BLOCKED: native inputs"; exit 2; }
export JIELI_TOOLCHAIN="$tool_dir/jieli-linux-toolchains-20260730.1"
AC79_SDK=$(cd "$sdk" && pwd)
export AC79_SDK FELUCCA_BLE=0 DRUM_SITE=0 JIELI_DOCKER=0 GRIND_NATIVE=0
export PATH="$PWD/.venv/bin:$PATH"
[[ -x .venv/bin/python ]] || { echo "BLOCKED: .venv"; exit 2; }
repo=$PWD
build_tree() {
    local tree=$1 label=$2
    ( cd "$tree" && rm -rf build/felucca.bin build/loader/ota.bin && ./build.sh ) > "$out/$label-build.log" 2>&1 || return 1
    cp "$tree/build/felucca.bin" "$out/$label-felucca.bin" && cp "$tree/build/loader/ota.bin" "$out/$label-ota.bin"
}
build_tree "$repo" head || { echo "FAIL: build of HEAD"; tail -n 15 "$out/head-build.log"; exit 1; }
rmdir "$ref_tree" 2>/dev/null
git worktree add --detach "$ref_tree" "$ref" > "$out/worktree.log" 2>&1 || { echo "BLOCKED: reference commit $ref not available"; exit 2; }
ln -s "$repo/.venv" "$ref_tree/.venv" 2>/dev/null
build_tree "$ref_tree" ref || { echo "FAIL: build of $ref"; tail -n 15 "$out/ref-build.log"; exit 1; }
( cd "$out" && sha256sum ref-felucca.bin head-felucca.bin ref-ota.bin head-ota.bin ) | tee "$out/native0-sha256.txt"
status=0
cmp -s "$out/ref-felucca.bin" "$out/head-felucca.bin" && echo "PASS: felucca.bin identical to $ref" || { echo "DIFF: felucca.bin differs from $ref"; status=1; }
cmp -s "$out/ref-ota.bin" "$out/head-ota.bin" && echo "PASS: loader/ota.bin identical to $ref" || { echo "DIFF: loader/ota.bin differs from $ref"; status=1; }
exit $status
