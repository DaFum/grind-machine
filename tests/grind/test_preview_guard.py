# SPDX-License-Identifier: GPL-3.0-only
"""The preview release guard: a tag, its commit, the package, the notes and SHA256SUMS name one commit (DF00)."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

try:
    import yaml
except ImportError:
    yaml = None

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/grind'))
import preview_guard as G  # noqa: E402

TAG = 'grind-v0.1.0-preview.99'
NAMES = ('LICENSE', 'LICENSING.md', 'LICENSES.zip')


def git(cwd, *args, env=None):
    full = dict(os.environ, GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@t', GIT_COMMITTER_NAME='t',
                GIT_COMMITTER_EMAIL='t@t')
    for k in [k for k in full if k.startswith('GIT_') and k not in
              ('GIT_AUTHOR_NAME', 'GIT_AUTHOR_EMAIL', 'GIT_COMMITTER_NAME', 'GIT_COMMITTER_EMAIL')]:
        del full[k]
    return subprocess.run(['git', *args], cwd=cwd, env=full, check=True, capture_output=True, text=True).stdout.strip()


def sha256(data):
    return hashlib.sha256(data).hexdigest()


class FakeRelease:
    """A release as the REST API reports it, assets included, plus what a download returns."""

    def __init__(self, short, full):
        self.short, self.full = short, full
        self.files = {f'grind-machine-{short}.fwsc': b'package ' + short.encode(),
                      'LICENSE': b'licence', 'LICENSING.md': b'licensing', 'LICENSES.zip': b'zip ' + short.encode()}
        self.write_sums()
        self.body = f'**Preview build.** It was built by a GitHub Actions run from commit `{short}` with the Grind engine.'

    def write_sums(self):
        self.files['SHA256SUMS.txt'] = ''.join(
            f'{sha256(v)}  publish/files/{k}\n' for k, v in sorted(self.files.items()) if k != 'SHA256SUMS.txt').encode()

    def payload(self):
        return {'id': 1, 'body': self.body, 'assets': [
            {'id': i, 'name': n, 'digest': 'sha256:' + sha256(v)} for i, (n, v) in enumerate(self.files.items(), 10)]}

    def fetch(self, asset_id):
        return list(self.files.values())[asset_id - 10]


class Fixture:
    """A bare 'remote' with a lightweight and an annotated tag, and a recorded fake API."""

    def __init__(self, tmp):
        self.tmp = Path(tmp)
        self.remote = self.tmp / 'remote.git'
        work = self.tmp / 'work'
        subprocess.run(['git', 'init', '-q', '--bare', str(self.remote)], check=True)
        subprocess.run(['git', 'init', '-q', '-b', 'main', str(work)], check=True)
        self.commits = []
        for n in range(2):
            (work / 'f').write_text(str(n))
            git(work, 'add', 'f')
            git(work, 'commit', '-qm', f'c{n}')
            self.commits.append(git(work, 'rev-parse', 'HEAD'))
        git(work, 'tag', 'grind-v0.1.0-light', self.commits[0])
        git(work, 'tag', '-a', '-m', 'annotated', 'grind-v0.1.0-annot', self.commits[0])
        git(work, 'push', '-q', str(self.remote), '--tags')
        self.work = work
        self.release = None        # FakeRelease or None
        self.calls = []

    def short(self, i):
        return self.commits[i][:7]

    def api(self, path):
        self.calls.append(path)
        return self.release.payload() if self.release else None

    def fetch(self, asset_id):
        self.calls.append(f'asset {asset_id}')
        return self.release.fetch(asset_id)

    def guard(self, tag, sha_index, release_of=None, **extra):
        if release_of is not None:
            self.release = FakeRelease(self.short(release_of), self.commits[release_of])
        return dict(tag=tag, sha=self.commits[sha_index], short=self.short(sha_index), remote=str(self.remote),
                    api=self.api, fetch=self.fetch, **extra)


class GuardTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self._tmp.cleanup)
        self.fx = Fixture(self._tmp.name)

    def tag_of(self, name, rev):
        git(self.fx.work, 'tag', '-f', name, self.fx.commits[rev])
        git(self.fx.work, 'push', '-q', '-f', str(self.fx.remote), f'refs/tags/{name}')

    # --- dry run -------------------------------------------------------------------------------------------------
    def test_dry_run_touches_nothing(self):
        for fn in (G.preflight, G.verify):
            self.fx.calls.clear()
            msg = fn(**self.fx.guard('', 0))
            self.assertIn('dry run', msg)
            self.assertEqual(self.fx.calls, [], 'a dry run must not read or write any release')

    # --- regular publication ---------------------------------------------------------------------------------------
    def test_new_tag_and_no_release_passes_preflight(self):
        self.assertIn('new', G.preflight(**self.fx.guard(TAG, 0)))

    def test_existing_tag_at_this_commit_without_release_passes(self):
        self.tag_of(TAG, 0)
        G.preflight(**self.fx.guard(TAG, 0))

    # --- tag revision, lightweight and annotated --------------------------------------------------------------------
    def test_lightweight_tag_at_another_commit_aborts(self):
        with self.assertRaisesRegex(G.GuardError, 'lightweight.*points at'):
            G.preflight(**self.fx.guard('grind-v0.1.0-light', 1))

    def test_annotated_tag_is_peeled_to_its_commit(self):
        G.preflight(**self.fx.guard('grind-v0.1.0-annot', 0))      # the tag object differs from the commit

    def test_annotated_tag_at_another_commit_aborts(self):
        with self.assertRaisesRegex(G.GuardError, 'annotated.*points at'):
            G.preflight(**self.fx.guard('grind-v0.1.0-annot', 1))

    def test_tag_object_id_is_not_mistaken_for_the_commit(self):
        obj = git(self.fx.work, 'rev-parse', 'grind-v0.1.0-annot')
        self.assertNotEqual(obj, self.fx.commits[0])
        info = G.tag_commit(str(self.fx.remote), 'grind-v0.1.0-annot')
        self.assertEqual(info, (self.fx.commits[0], 'annotated'))
        self.assertEqual(G.tag_commit(str(self.fx.remote), 'grind-v0.1.0-light'), (self.fx.commits[0], 'lightweight'))
        self.assertIsNone(G.tag_commit(str(self.fx.remote), 'grind-v0.0.0-none'))

    def test_unusable_tag_names_abort(self):
        for bad in ('v1', 'grind-v1 --prerelease', 'grind-v1;x', 'grind-v$(id)', 'grind-v1/../x'):
            with self.assertRaisesRegex(G.GuardError, 'not a grind release tag'):
                G.preflight(**self.fx.guard(bad, 0))

    # --- repeated publication of the same commit ------------------------------------------------------------------
    def test_repeat_of_the_same_commit_passes(self):
        self.tag_of(TAG, 0)
        G.preflight(**self.fx.guard(TAG, 0, release_of=0))

    def test_repeat_with_a_foreign_package_aborts(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 0, release_of=0)
        self.fx.release.files['grind-machine-deadbee.fwsc'] = b'x'
        with self.assertRaisesRegex(G.GuardError, 'unexpected assets.*deadbee'):
            G.preflight(**g)

    def test_repeat_with_a_missing_asset_aborts(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 0, release_of=0)
        del self.fx.release.files['LICENSES.zip']
        with self.assertRaisesRegex(G.GuardError, 'missing assets.*LICENSES.zip'):
            G.preflight(**g)

    def test_repeat_with_notes_of_another_commit_aborts(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 0, release_of=0)
        self.fx.release.body = self.fx.release.body.replace(self.fx.short(0), self.fx.short(1))
        with self.assertRaisesRegex(G.GuardError, 'notes name commit'):
            G.preflight(**g)

    def test_repeat_with_a_manifest_that_does_not_match_its_assets_aborts(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 0, release_of=0)
        self.fx.release.files['LICENSES.zip'] = b'overwritten'      # sums still list the old digest
        with self.assertRaisesRegex(G.GuardError, 'SHA256SUMS.*LICENSES.zip'):
            G.preflight(**g)

    # --- another commit: the preview .20 incident ------------------------------------------------------------------
    def test_release_of_an_older_commit_is_never_overwritten(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 1, release_of=0)                      # the tag stays at commit 0, we build commit 1
        with self.assertRaisesRegex(G.GuardError, 'points at'):
            G.preflight(**g)

    def test_release_without_its_tag_aborts(self):
        g = self.fx.guard(TAG, 0, release_of=0)
        with self.assertRaisesRegex(G.GuardError, 'release exists but the tag does not'):
            G.preflight(**g)

    def test_an_abort_happens_before_any_write(self):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 1, release_of=0)
        with self.assertRaises(G.GuardError):
            G.preflight(**g)
        self.assertTrue(all(c.startswith(('repos/', 'asset')) for c in self.fx.calls))   # reads only

    # --- the check after publishing -------------------------------------------------------------------------------
    def published(self, tmp_files=True):
        self.tag_of(TAG, 0)
        g = self.fx.guard(TAG, 0, release_of=0)
        d = self.fx.tmp / 'files'
        d.mkdir()
        for n, v in self.fx.release.files.items():
            (d / n).write_bytes(v)
        g['files'] = str(d)
        return g, d

    def test_verify_passes_for_one_consistent_release(self):
        g, _ = self.published()
        self.assertIn('consistent', G.verify(**g))

    def test_verify_fails_when_the_release_asset_differs_from_the_built_file(self):
        g, d = self.published()
        (d / 'LICENSES.zip').write_bytes(b'built again')
        with self.assertRaisesRegex(G.GuardError, 'LICENSES.zip.*differs from the built file'):
            G.verify(**g)

    def test_verify_fails_when_the_tag_moved(self):
        g, _ = self.published()
        self.tag_of(TAG, 1)
        with self.assertRaisesRegex(G.GuardError, 'points at'):
            G.verify(**g)

    def test_verify_fails_with_a_second_package(self):
        g, d = self.published()
        self.fx.release.files['grind-machine-0000000.fwsc'] = b'x'
        with self.assertRaisesRegex(G.GuardError, 'unexpected assets'):
            G.verify(**g)

    def test_verify_fails_when_the_release_is_missing(self):
        g, _ = self.published()
        self.fx.release = None
        with self.assertRaisesRegex(G.GuardError, 'no release'):
            G.verify(**g)


class WorkflowOrderTests(unittest.TestCase):
    """The workflow must call the guard before anything is built, released or published."""

    def setUp(self):
        text = (ROOT / '.github/workflows/grind-preview.yml').read_text(encoding='utf-8')
        self.text = text
        self.steps = re.split(r'\n      - ', text.split('\n    steps:\n', 1)[1])

    def index(self, needle):
        hits = [i for i, s in enumerate(self.steps) if needle in s]
        self.assertTrue(hits, needle)
        return hits[0]

    def test_guard_runs_first_and_again_before_publishing(self):
        pre = self.index('preview_guard.py preflight')
        self.assertLess(pre, self.index('Build the simulator'))
        self.assertLess(pre, self.index('name: Pre-release'))
        self.assertIn('preflight', self.steps[self.index('name: Pre-release')])

    def test_release_is_verified_before_pages(self):
        release = self.steps[self.index('name: Pre-release')]
        self.assertLess(release.index('preview_guard.py preflight'), release.index('gh release'))
        self.assertLess(self.index('preview_guard.py verify'), self.index('Installer on GitHub Pages'))
        self.assertLess(self.index('name: Pre-release'), self.index('preview_guard.py verify'))

    def test_publishing_steps_stay_off_in_a_dry_run(self):
        for name in ('name: Pre-release', 'Installer on GitHub Pages'):
            self.assertIn("if: env.PREVIEW_TAG != ''", self.steps[self.index(name)])

    @unittest.skipUnless(yaml, 'PyYAML is not installed')
    def test_workflow_is_valid_yaml_and_guard_steps_exist(self):
        steps = yaml.safe_load(self.text)['jobs']['build']['steps']
        names = [s.get('name', '') for s in steps]
        self.assertEqual(names[1], 'Check the release tag against this commit')
        self.assertEqual(steps[1]['id'], 'guard')

    def test_manifest_cannot_list_itself(self):
        step = self.steps[self.index('id: collect')]
        self.assertNotRegex(step, r'sha256sum[^\n]*\|\s*tee')       # a pipeline races the glob against tee
        sums = step.index('sums=$(sha256sum')
        self.assertLess(sums, step.index('> "$out/files/SHA256SUMS.txt"'))

    def test_notes_and_files_use_one_sha(self):
        self.assertEqual(len(re.findall(r'sha=\$\(git rev-parse --short HEAD\)', self.text)), 1)


if __name__ == '__main__':
    unittest.main()
