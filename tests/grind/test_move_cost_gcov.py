# SPDX-License-Identifier: GPL-3.0-only
import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import move_cost_gcov as G

WIDE = 40


def doc(files):
    return json.dumps({"files": files})


def src(calls=5, wide=3, name="be_scale_delta", line=WIDE, path="firmware/src/grind/be_math.c"):
    return {"file": path, "functions": [{"name": name, "execution_count": calls}], "lines": [{"line_number": line, "count": wide}]}


class Parser(unittest.TestCase):
    def test_positive(self):
        self.assertEqual(G.counts(doc([src(5, 3)]), WIDE), (5, 3))

    def test_genuine_zero_is_a_measurement(self):
        self.assertEqual(G.counts(doc([src(0, 0)]), WIDE), (0, 0))

    def test_other_files_are_ignored(self):
        self.assertEqual(G.counts(doc([src(path="firmware/src/lfo.c", calls=9, wide=9), src(7, 2)]), WIDE), (7, 2))

    def test_absent_records_are_rejected(self):
        for raw in (doc([]), "", doc([src(path="firmware/src/lfo.c")]), doc([src(name="other")]), doc([src(line=41)])):
            with self.assertRaises(ValueError, msg=raw):
                G.counts(raw, WIDE)

    def test_ambiguous_records_are_rejected(self):
        two_files = doc([src(), src()])
        two_fns = src(); two_fns["functions"] *= 2
        two_lines = src(); two_lines["lines"] *= 2
        for raw in (two_files, doc([two_fns]), doc([two_lines])):
            with self.assertRaises(ValueError):
                G.counts(raw, WIDE)

    def test_bad_counts_are_rejected(self):
        for calls, wide in ((-1, 0), (5, -1), (None, 0), (5, None), ("5", 1), (True, 0), (2, 3)):
            with self.assertRaises(ValueError, msg=(calls, wide)):
                G.counts(doc([src(calls, wide)]), WIDE)

    def test_delta(self):
        self.assertEqual(G.delta((2, 1), (12, 6)), (10, 5))
        self.assertEqual(G.delta((2, 1), (2, 1)), (0, 0))
        with self.assertRaises(ValueError):
            G.delta((2, 1), (1, 1))


if __name__ == "__main__":
    unittest.main()
