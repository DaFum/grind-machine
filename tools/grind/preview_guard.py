#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Guard for the preview release workflow (.github/workflows/grind-preview.yml).

A preview release is one commit: the git tag, the firmware package (grind-machine-<short>.fwsc), the release notes
and SHA256SUMS.txt must all name the commit the run built (GITHUB_SHA). The guard

  preflight  runs before anything is built or published and again right before the release is written: the tag, if
             it exists, must peel to GITHUB_SHA (lightweight and annotated tags), and an existing release must be
             a consistent release of this same commit. Nothing is written.
  verify     runs after the release was written and before GitHub Pages: the release has exactly the expected
             assets, they match the files built in this run and SHA256SUMS.txt, the notes name this commit and the
             tag still points at it.

With no tag (a dry run) both do nothing and read nothing. Any mismatch is an error: exit status 1, no repair.
"""
import argparse
import hashlib
import json
import re
import subprocess
import sys

STATIC = ('LICENSE', 'LICENSING.md', 'LICENSES.zip', 'SHA256SUMS.txt')
TAG_RE = re.compile(r'^grind-v[0-9]+(\.[0-9]+)*(-[A-Za-z0-9]+(\.[A-Za-z0-9]+)*)?$')
NOTE_RE = re.compile(r'from commit `([0-9a-f]+)`')


REMOTE_TIMEOUT = 60     # seconds: a remote that does not answer is a refusal, not a hang


class GuardError(Exception):
    pass


def tag_commit(remote, tag):
    """(commit, 'lightweight'|'annotated') of refs/tags/<tag> on the remote, or None. Peels annotated tags."""
    try:
        out = subprocess.run(['git', 'ls-remote', '--tags', remote, f'refs/tags/{tag}', f'refs/tags/{tag}^{{}}'],
                             capture_output=True, text=True, timeout=REMOTE_TIMEOUT)
    except subprocess.TimeoutExpired:
        raise GuardError(f'cannot read the tags of the remote: no answer within {REMOTE_TIMEOUT} s') from None
    if out.returncode != 0:
        raise GuardError(f'cannot read the tags of the remote: {out.stderr.strip()}')
    refs = {}
    for line in out.stdout.splitlines():
        sha, ref = line.split('\t')
        refs[ref] = sha
    if f'refs/tags/{tag}^{{}}' in refs:
        return refs[f'refs/tags/{tag}^{{}}'], 'annotated'
    if f'refs/tags/{tag}' in refs:
        return refs[f'refs/tags/{tag}'], 'lightweight'
    return None


def expected_names(short):
    return {f'grind-machine-{short}.fwsc', *STATIC}


def parse_sums(data):
    sums = {}
    for line in data.decode('utf-8').splitlines():
        m = re.fullmatch(r'([0-9a-f]{64})  (?:\S*/)?([^/\s]+)', line)
        if not m:
            raise GuardError(f'SHA256SUMS.txt has a line that is not a sum: {line!r}')
        sums[m.group(2)] = m.group(1)
    return sums


def check_tag(tag, sha, remote, must_exist):
    found = tag_commit(remote, tag)
    if found is None:
        if must_exist:
            raise GuardError(f'tag {tag} does not exist after publishing')
        return None
    commit, kind = found
    if commit != sha:
        raise GuardError(f'{kind} tag {tag} points at {commit}, but this run builds {sha}: '
                         'refusing to publish or change anything (use a new tag for a new commit)')
    return kind


def check_release(rel, short, fetch):
    """The release's assets and notes must belong to commit <short>, and its manifest must match its assets."""
    names = {a['name'] for a in rel['assets']}
    want = expected_names(short)
    if names - want:
        raise GuardError(f'the release has unexpected assets {sorted(names - want)} (expected only {sorted(want)})')
    if want - names:
        raise GuardError(f'the release has missing assets {sorted(want - names)}')
    m = NOTE_RE.search(rel.get('body') or '')
    if not m or m.group(1) != short:
        raise GuardError(f'the release notes name commit {m.group(1) if m else "none"}, expected {short}')
    by_name = {a['name']: a for a in rel['assets']}
    sums = parse_sums(fetch(by_name['SHA256SUMS.txt']['id']))
    if set(sums) != want - {'SHA256SUMS.txt'}:
        raise GuardError(f'SHA256SUMS.txt lists {sorted(sums)}, expected {sorted(want - {"SHA256SUMS.txt"})}')
    for name, digest in sums.items():
        have = (by_name[name].get('digest') or '').removeprefix('sha256:')
        if have != digest:
            raise GuardError(f'SHA256SUMS.txt does not match the asset {name} ({digest} vs {have or "no digest"})')


def preflight(tag, sha, short, remote, api, fetch, files=None):
    if not tag:
        return 'dry run: nothing is published, nothing is checked'
    if not TAG_RE.match(tag):
        raise GuardError(f'{tag!r} is not a grind release tag (grind-v<version>[-<label>])')
    if not sha.startswith(short):
        raise GuardError(f'short commit {short} is not a prefix of {sha}')
    kind = check_tag(tag, sha, remote, False)
    rel = api(f'repos/{{repo}}/releases/tags/{tag}')
    if rel is None:
        return f'ok: {"new tag" if kind is None else kind + " tag at this commit"}, no release yet'
    if kind is None:
        raise GuardError('a release exists but the tag does not: refusing to touch it')
    check_release(rel, short, fetch)
    return f'ok: republishing {tag} at the same commit {short}; the existing release is consistent'


def verify(tag, sha, short, remote, api, fetch, files=None):
    if not tag:
        return 'dry run: nothing was published'
    check_tag(tag, sha, remote, True)
    rel = api(f'repos/{{repo}}/releases/tags/{tag}')
    if rel is None:
        raise GuardError(f'there is no release for {tag} after publishing')
    check_release(rel, short, fetch)
    if files:
        by_name = {a['name']: a for a in rel['assets']}
        for name in sorted(expected_names(short)):
            with open(f'{files}/{name}', 'rb') as f:
                local = hashlib.sha256(f.read()).hexdigest()
            if (by_name[name].get('digest') or '').removeprefix('sha256:') != local:
                raise GuardError(f'the release asset {name} differs from the built file')
    return f'ok: {tag}, the package, the notes and SHA256SUMS.txt are consistent with commit {sha}'


def _gh(path, accept=None):
    cmd = ['gh', 'api', path]
    if accept:
        cmd[2:2] = ['-H', f'Accept: {accept}']
    return subprocess.run(cmd, capture_output=True)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('mode', choices=('preflight', 'verify'))
    ap.add_argument('--tag', default='')
    ap.add_argument('--sha', required=True)
    ap.add_argument('--short', required=True)
    ap.add_argument('--repo', required=True)
    ap.add_argument('--remote', required=True)
    ap.add_argument('--files', default=None)
    a = ap.parse_args(argv)

    def api(path):
        r = _gh(path.format(repo=a.repo))
        if r.returncode == 0:
            return json.loads(r.stdout)
        if b'Not Found' in r.stdout + r.stderr:
            return None
        raise GuardError('cannot read the release: ' + r.stderr.decode().strip())

    def fetch(asset_id):
        r = _gh(f'repos/{a.repo}/releases/assets/{asset_id}', 'application/octet-stream')
        if r.returncode != 0:
            raise GuardError('cannot download an asset: ' + r.stderr.decode().strip())
        return r.stdout

    try:
        print({'preflight': preflight, 'verify': verify}[a.mode](
            a.tag, a.sha, a.short, a.remote, api, fetch, a.files))
    except GuardError as e:
        print(f'ERROR: preview guard ({a.mode}): {e}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
