#!/usr/bin/env python3
"""Title and build-identity section of a GRIND preview release.

The workflow (.github/workflows/grind-preview.yml) writes the first paragraph of the notes itself (it names the commit
the guard checks). This script adds the part that is generated from the build, and the human-written part of the
release, if the repository has one: docs/releases/<tag>.md. Its first line is `# <release title>`, the rest is
appended to the notes. Nothing in that file names the commit that contains it, so a release can be documented in the
same pull request that changes the documentation without a circular hash.

    release_notes.py --tag T --sha FULL --short SHORT --package NAME --package-sha256 HEX --firmware-tree HEX \
        --title-out FILE --notes-append FILE
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEX = re.compile(r'^[0-9a-f]{40,64}$')


class NotesError(Exception):
    pass


def default_title(tag):
    return f'GRIND MACHINE preview {tag}'


def read_extra(tag, root=ROOT):
    """(title, body) of docs/releases/<tag>.md, or (None, '') when there is none."""
    path = Path(root) / 'docs' / 'releases' / f'{tag}.md'
    if not path.is_file():
        return None, ''
    lines = path.read_text(encoding='utf-8').replace('\r\n', '\n').split('\n')
    m = re.match(r'^# (\S.*)$', lines[0])
    if not m:
        raise NotesError(f"{path} must start with '# <release title>'")
    return m.group(1).strip(), '\n'.join(lines[1:]).strip('\n')


def identity_section(sha, short, package, package_sha256, firmware_tree):
    if not sha.startswith(short):
        raise NotesError(f'short commit {short} is not a prefix of {sha}')
    if not HEX.match(sha) or not HEX.match(firmware_tree) or not re.fullmatch(r'[0-9a-f]{64}', package_sha256):
        raise NotesError('commit, firmware tree and package digest must be lowercase hex of the right length')
    return (
        '**Build identity**\n\n'
        f'- Source commit: `{sha}`\n'
        '- Build variant: `GRIND_NATIVE=1` (Native1), VERSION.txt `1.0.1`\n'
        f'- Package: `{package}`, SHA-256 `{package_sha256}`\n'
        f'- Firmware tree (`git rev-parse HEAD:firmware`): `{firmware_tree}`; compare it with the firmware tree of another '
        'release to see whether the firmware sources differ\n'
        '- All other digests: `SHA256SUMS.txt`; licences: `LICENSING.md`, `LICENSES.zip`\n')


def compose(tag, sha, short, package, package_sha256, firmware_tree, root=ROOT):
    title, extra = read_extra(tag, root)
    body = identity_section(sha, short, package, package_sha256, firmware_tree)
    if extra:
        body += '\n' + extra + '\n'
    return title or default_title(tag), body


def main(argv=None):
    ap = argparse.ArgumentParser()
    for name in ('tag', 'sha', 'short', 'package', 'package-sha256', 'firmware-tree', 'title-out', 'notes-append'):
        ap.add_argument('--' + name, required=True)
    a = ap.parse_args(argv)
    try:
        title, body = compose(a.tag, a.sha, a.short, a.package, a.package_sha256, a.firmware_tree)
    except NotesError as e:
        print(f'release_notes: {e}', file=sys.stderr)
        return 1
    Path(a.title_out).write_text(title + '\n', encoding='utf-8')
    Path(a.notes_append).write_text('\n' + body, encoding='utf-8')
    return 0


if __name__ == '__main__':
    sys.exit(main())
