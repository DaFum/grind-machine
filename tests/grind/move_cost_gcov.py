# SPDX-License-Identifier: GPL-3.0-only
"""Reads gcov's JSON for tests/grind/move_cost.sh (an optional host diagnostic, not a release gate).

A missing record is not a zero count: absent or ambiguous source, function or line entries raise ValueError, so unavailable
evidence cannot look like a measured path that costs nothing. An explicit count of 0 is a measurement and is returned as 0."""
import json

SOURCE, FUNCTION = "be_math.c", "be_scale_delta"


def _count(v, what):
    if not isinstance(v, int) or isinstance(v, bool) or v < 0:
        raise ValueError(f"{what}: execution count {v!r} is not a nonnegative integer")
    return v


def counts(raw, wide_line):
    """(be_scale_delta calls, executions of its 64-bit line) from gcov's `--json-format --stdout` text."""
    files = []
    for line in raw.splitlines():
        if line.strip():
            files += [f for f in json.loads(line).get("files", []) if f.get("file", "").split("/")[-1] == SOURCE]
    if len(files) != 1:
        raise ValueError(f"expected exactly one {SOURCE} record in the gcov output, found {len(files)}")
    f = files[0]
    fns = [fn for fn in f.get("functions", []) if fn.get("name") == FUNCTION]
    lns = [ln for ln in f.get("lines", []) if ln.get("line_number") == wide_line]
    if len(fns) != 1:
        raise ValueError(f"expected exactly one {FUNCTION} function record, found {len(fns)}")
    if len(lns) != 1:
        raise ValueError(f"expected exactly one record for {SOURCE}:{wide_line}, found {len(lns)}")
    calls, wide = _count(fns[0].get("execution_count"), FUNCTION), _count(lns[0].get("count"), f"{SOURCE}:{wide_line}")
    if wide > calls:
        raise ValueError(f"the 64-bit line ran {wide} times but {FUNCTION} only {calls}")
    return calls, wide


def delta(base, run):
    """The run's counts minus the oracle-only baseline; a run can never have executed less than the baseline."""
    c, w = run[0] - base[0], run[1] - base[1]
    if c < 0 or w < 0:
        raise ValueError(f"the run executed less than its baseline ({run} vs {base})")
    return c, w
