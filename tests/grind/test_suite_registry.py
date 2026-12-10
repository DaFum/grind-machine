# SPDX-License-Identifier: GPL-3.0-only
"""tests/run_grind_tests.sh registers each suite once: the name list, the `all` order and the failure paths."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
RUNNER = ROOT / 'tests' / 'run_grind_tests.sh'

# The order `all` ran in before the single registration (a literal oracle: not derived from the runner). A new suite may be
# registered anywhere without touching this list: it only has to keep these 39 in this relative order.
ALL_ORDER = [
    'grid', 'be_layers', 'be_timbre', 'be_morph', 'be_session', 'boot_anim', 'hit_variation', 'pixel_core',
    'pixel_motion', 'pixel_budget', 'rng', 'codec', 'rules', 'locks', 'morph', 'properties', 'golden', 'controller',
    'adapter', 'cue', 'ui', 'vary', 'be_runtime', 'be_ui', 'be_sound', 'be_move', 'be_revision', 'be_perc', 'be_sine',
    'master_fx', 'persist', 'menu', 'boot_draw', 'boot_ui', 'pixel_ui', 'pixel_feedback', 'boot_recovery',
    'boot_restore', 'editor',
]


def run(*args, **env):
    return subprocess.run(['sh', str(RUNNER), *args], cwd=ROOT, capture_output=True, text=True,
                          env={**os.environ, **env})


class SuiteRegistryTests(unittest.TestCase):
    def names(self):
        r = run('--list')
        self.assertEqual(r.returncode, 0, r.stderr)
        return r.stdout.split()

    def test_each_suite_is_registered_once_in_the_all_order(self):
        names = self.names()
        self.assertEqual(len(names), len(set(names)), 'a suite is registered twice')
        self.assertTrue(set(ALL_ORDER) <= set(names), f'missing: {sorted(set(ALL_ORDER) - set(names))}')
        self.assertEqual([n for n in names if n in ALL_ORDER], ALL_ORDER, 'the all order changed')

    def test_every_portable_and_native_fixture_file_is_registered(self):
        names = set(self.names())
        for f in (ROOT / 'tests' / 'grind').glob('test_*.c'):
            self.assertIn(f.stem[len('test_'):], names, f'{f.name} has no registration in run_grind_tests.sh')

    def test_list_runs_nothing(self):
        r = run('--list', CC='false')
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_unknown_suite_exits_2(self):
        r = run('no_such_suite')
        self.assertEqual((r.returncode, 'unknown suite: no_such_suite' in r.stderr), (2, True))

    def test_a_failing_suite_fails_the_run(self):
        # CC=false: the compile of the named suite fails, so the runner must not report success
        self.assertNotEqual(run('grid', CC='false').returncode, 0)
        self.assertNotEqual(run('all', CC='false').returncode, 0)

    def test_a_named_suite_runs_only_that_suite(self):
        # a fake compiler records which suite sources it is asked to build and leaves a passing stub: no real suite runs
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / 'tests').mkdir()
            shutil.copyfile(RUNNER, root / 'tests' / 'run_grind_tests.sh')
            log = root / 'cc.log'
            cc = root / 'fakecc'
            cc.write_text('#!/bin/sh\nout=\nfor a in "$@"; do\n  case "$a" in */test_*.c) echo "$a" >> "$FAKE_LOG" ;; esac\n'
                          '  [ "$prev" = -o ] && out=$a\n  prev=$a\ndone\n'
                          'printf "#!/bin/sh\\nexit 0\\n" > "$out"; chmod +x "$out"\n')
            cc.chmod(0o755)
            env = {**os.environ, 'CC': str(cc), 'FAKE_LOG': str(log), 'GRIND_WASM': '0'}
            for name in ('controller', 'boot_anim'):
                log.unlink(missing_ok=True)
                r = subprocess.run(['sh', str(root / 'tests' / 'run_grind_tests.sh'), name], cwd=root, capture_output=True,
                                   text=True, env=env)
                self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
                self.assertEqual(log.read_text().split(), [f'tests/grind/test_{name}.c'])

    def test_list_and_unknown_suite_create_no_output_directory(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / 'tests').mkdir()
            shutil.copyfile(RUNNER, root / 'tests' / 'run_grind_tests.sh')
            for args in (['--list'], ['no_such_suite']):
                subprocess.run(['sh', str(root / 'tests' / 'run_grind_tests.sh'), *args], cwd=root, capture_output=True)
                self.assertFalse((root / 'build').exists(), f'{args} created build/')


if __name__ == '__main__':
    unittest.main()
