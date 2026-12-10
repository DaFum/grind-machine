"""tools/grind/release_notes.py: generated build identity plus the optional per-release text, and its workflow wiring."""
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'grind'))
import release_notes as R  # noqa: E402

SHA = 'a' * 40
TREE = 'b' * 40
DIGEST = 'c' * 64
TAG = 'grind-v0.1.0-preview.22'


def args(root):
    return dict(tag=TAG, sha=SHA, short=SHA[:7], package=f'grind-machine-{SHA[:7]}.fwsc', package_sha256=DIGEST,
                firmware_tree=TREE, root=root)


class ReleaseNotes(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        (self.root / 'docs' / 'releases').mkdir(parents=True)

    def tearDown(self):
        self.tmp.cleanup()

    def test_without_a_release_file_the_title_is_the_default_and_identity_is_generated(self):
        title, body = R.compose(**args(self.root))
        self.assertEqual(title, f'GRIND MACHINE preview {TAG}')
        for needle in (SHA, DIGEST, TREE, 'GRIND_NATIVE=1', 'VERSION.txt `1.0.1`', f'grind-machine-{SHA[:7]}.fwsc'):
            self.assertIn(needle, body)

    def test_release_file_sets_title_and_text_but_never_the_identity(self):
        (self.root / 'docs/releases' / f'{TAG}.md').write_text('# Title X\n\n- point one\n', encoding='utf-8')
        title, body = R.compose(**args(self.root))
        self.assertEqual(title, 'Title X')
        self.assertIn('- point one', body)
        self.assertNotIn('# Title X', body)
        self.assertIn(SHA, body)                       # still generated, not taken from the file

    def test_release_file_without_a_title_line_is_refused(self):
        (self.root / 'docs/releases' / f'{TAG}.md').write_text('no title\n', encoding='utf-8')
        with self.assertRaises(R.NotesError):
            R.compose(**args(self.root))

    def test_bad_identity_is_refused(self):
        for patch in ({'sha': 'zz'}, {'firmware_tree': 'short'}, {'package_sha256': 'D' * 64}, {'short': 'b' * 7}):
            with self.subTest(patch), self.assertRaises(R.NotesError):
                R.compose(**{**args(self.root), **patch})

    def test_cli_writes_both_files(self):
        out = self.root / 'out'
        out.mkdir()
        r = subprocess.run([sys.executable, str(ROOT / 'tools/grind/release_notes.py'), '--tag', TAG, '--sha', SHA,
                            '--short', SHA[:7], '--package', 'p.fwsc', '--package-sha256', DIGEST, '--firmware-tree', TREE,
                            '--title-out', str(out / 't'), '--notes-append', str(out / 'n')], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn(TREE, (out / 'n').read_text())
        bad = subprocess.run([sys.executable, str(ROOT / 'tools/grind/release_notes.py'), '--tag', TAG, '--sha', 'x',
                              '--short', 'x', '--package', 'p', '--package-sha256', DIGEST, '--firmware-tree', TREE,
                              '--title-out', str(out / 't2'), '--notes-append', str(out / 'n2')], capture_output=True, text=True)
        self.assertEqual(bad.returncode, 1)
        self.assertFalse((out / 't2').exists())


class RepositoryReleaseFile(unittest.TestCase):
    def test_preview_22_file_is_valid_and_states_the_limits(self):
        title, body = R.read_extra(TAG)
        self.assertEqual(title, 'GRIND MACHINE Preview .22 – Documentation & Reliability')
        self.assertIn('No new firmware features', body)
        self.assertIn('Not qualified on physical FM-1 hardware', body)
        self.assertNotRegex(body, r'\b[0-9a-f]{7,40}\b.*\bcommit\b|\bcommit\b.*\b[0-9a-f]{40}\b')   # never names its own commit

    def test_workflow_uses_the_script_before_creating_the_release(self):
        text = (ROOT / '.github/workflows/grind-preview.yml').read_text(encoding='utf-8')
        self.assertLess(text.index('release_notes.py'), text.index('gh release create'))
        self.assertNotIn('--title "GRIND MACHINE preview $PREVIEW_TAG"', text)
        self.assertEqual(text.count('--title "$title"'), 2)


if __name__ == '__main__':
    unittest.main()
