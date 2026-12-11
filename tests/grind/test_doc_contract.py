# SPDX-License-Identifier: GPL-3.0-only
"""The documents agree with the firmware sources and with each other (DF03, DF07).

The contract (docs/grind/product-contract.json) is checked against firmware/src/pages.c and editor_proto.h, then every
current document is checked against the contract: page count and footers, the published preview, the editor
capabilities, no claim that a merged feature is unreleased, the same structure in the English and German manual, and the
same page list in both playbooks. Historical statements are allowed only where they name an older preview.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools/grind'))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
import build_manual_pdf  # noqa: E402
import preview_guard  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
C = json.loads((ROOT / 'docs/grind/product-contract.json').read_text(encoding='utf-8'))
EN = ROOT / 'docs/GRIND-MACHINE-User-Manual-EN.md'
DE = ROOT / 'docs/GRIND-MACHINE-Benutzerhandbuch-DE.md'
PLAYBOOK = ROOT / 'docs/GRIND MACHINE — Interaktives FM-1 Playbook.html'
PLAYDATA = ROOT / 'web/sim/playbook_data.js'
CURRENT = [ROOT / p for p in ('README.md', 'ROADMAP.md', 'docs/GRIND_INSTALL.md', 'docs/SIMULATOR.md',
                              'docs/grind/live-pages.md')] + [EN, DE, PLAYBOOK, PLAYDATA]


def read(p):
    return Path(p).read_text(encoding='utf-8')


def grind_rows():
    """The GRIND page rows of firmware/src/pages.c: (graph, [knob ids])."""
    text = read(ROOT / 'firmware/src/pages.c')
    start = text.index('the portable rhythm engine: ARP again, after GRIDS')
    block = text[start:text.index('#endif', start)]
    rows = re.findall(r'\{"(?:GRIND|PIXEL FORGE)", FAM_GRIDS, SC_GRIND, (GR_\w+), \{([^}]*)\}\}', block)
    return [(g, [k.strip() for k in ks.split(',')]) for g, ks in rows]


def firmware_labels():
    """GU_* id -> the knob label of firmware/src/grind/ui.c."""
    return dict(re.findall(r'\[(GU_\w+)\]\s*=\s*\w+\("([^"]+)"', read(ROOT / 'firmware/src/grind/ui.c')))


def page_slots_by_footer(text):
    """{footer: {slot: label}} from the manuals' page tables (| name | `N/12` | position | `A`, `B` | ...): the explicit
    position or range ('2', '1-4', 'none'/'keine') decides the slot of each label."""
    out = {}
    for ln in text.split('\n'):
        m = re.match(r'\|[^|]*\|\s*`(\d{1,2}/\d{1,2})`\s*\|\s*([^|]*?)\s*\|\s*([^|]*)\|', ln)
        if not m:
            continue
        footer, pos, labels = m.group(1), m.group(2), re.findall(r'`([^`]+)`', m.group(3))
        slots = out.setdefault(footer, {})
        if pos in ('none', 'keine'):
            slots.update({})
            continue
        r = re.fullmatch(r'(\d)(?:-(\d))?', pos)
        if not r:
            slots[f'bad position {pos!r}'] = None
            continue
        first, last = int(r.group(1)), int(r.group(2) or r.group(1))
        if last - first + 1 != len(labels):
            slots[f'{pos} names {len(labels)} labels'] = None
            continue
        slots.update({first + i: lab for i, lab in enumerate(labels)})
    return out


def contract_slots():
    return {pg['footer']: {i + 1: k for i, k in enumerate(pg['knobs'])} for pg in C['grind_pages']}


def pdf_heading_problems(flat, md):
    """H2 headings of the Markdown missing from, or out of order in, the PDF *body* (the table of contents is skipped)."""
    intro = next((ln for ln in md.split('\n') if len(ln) > 40 and ln[0].isalpha()), '')
    start = flat.find(re.sub(r'\s+', ' ', intro)[:40])
    if start < 0:
        return ['the first body paragraph is not in the PDF text']
    out, pos = [], start
    for h in (re.sub(r'[`*]', '', x) for x in re.findall(r'^## (.+)$', md, re.M)):
        i = flat.find(re.sub(r'\s+', ' ', h), pos)
        if i < 0:
            out.append(h)
        else:
            pos = i
    return out


def install_guide_problems(text):
    """What a reader needs from the install guide to follow it on any computer, with the exact file, and without a stock backup tool."""
    need = {
        'macOS checksum': r'shasum -a 256',
        'samples backed up separately': r'samples \*\*separately\*\*',
        'no stock backup': r'M-VAVE\'s stock firmware[\s\S]{0,300}no\*\* backup tool',
        'installer tool from a checkout': r'git clone[\s\S]{0,200}pip install mido python-rtmidi',
        'the verified file is installed': r'fm1_install\.py PACKAGE\.fwsc` with that exact',
        'web installer fetches its own package': r'fetches its own\s+package',
        'the CLI is the supported route': r'only that route is the supported one',
        'web installer does not prove the bytes': r'does not prove the bytes',
        'what Back up all does not cover': r'Not\s+covered by Back up all:\*\*[\s\S]{0,120}settings[\s\S]{0,200}GRIND session',
        'session state is named': r'MORPH endpoints, TIMBRE recipes, KEEP and a MOVE other than 100 %',
        'matching project plus session package': r'save the matching project first, then \*\*Save package\*\*',
    }
    return [k for k, rx in need.items() if not re.search(rx, text)]


def contract_knobs():
    return {pg['footer']: pg['knobs'] for pg in C['grind_pages']}


def recovery_claims(text):
    """Lines that promise a recovery or deny a risk without the qualifying words."""
    pat = re.compile(r'cannot brick|can.t be bricked|guarantee[sd]? (a )?recovery|always recoverable|safe but needs|'
                     r'cannot happen there|nothing here needs extra hardware|\(no risk\)|risk.free', re.I)
    ok = re.compile(r'not guaranteed|no recovery path is guaranteed|is not a guarantee|not risk.free', re.I)
    return [(n, ln.strip()) for n, ln in enumerate(text.split('\n'), 1) if pat.search(ln) and not ok.search(ln)]


def has_recovery_disclaimer(text):
    """The install guide must say that no recovery path is guaranteed (searched in the document, not in the test)."""
    return bool(re.search(r'no recovery path is guaranteed', text, re.I)) and \
        bool(re.search(r'no GRIND package has been (tried|installed|measured)', text, re.I))


def git_tree(rev, path, cwd=None):
    """The git tree hash of <path> at <rev>, or None where git cannot resolve it."""
    env = {k: v for k, v in os.environ.items() if not k.startswith('GIT_')}
    r = subprocess.run(['git', 'rev-parse', f'{rev}:{path}'], cwd=cwd or ROOT, capture_output=True, text=True, env=env)
    return r.stdout.strip() if r.returncode == 0 else None


def tag_is_commit(remote, tag, commit_full):
    """True when refs/tags/<tag> of the remote (peeled if annotated) is exactly this commit; raises when the tag is absent."""
    found = preview_guard.tag_commit(remote, tag)
    if found is None:
        raise AssertionError(f'{tag} does not exist on {remote}')
    return found[0] == commit_full


class ContractAgainstSource(unittest.TestCase):
    def test_page_list_matches_pages_c(self):
        rows = grind_rows()
        self.assertEqual(len(rows), len(C['grind_pages']))
        self.assertEqual(len(rows) + C['arp_family']['grids_pages'], C['arp_family']['footer_total'])
        for i, ((graph, knobs), page) in enumerate(zip(rows, C['grind_pages'])):
            self.assertEqual(page['graph'], graph, f"page {i + 1}")
            self.assertEqual(page['n'], i + 1)
            self.assertEqual(page['footer'], f"{i + 1 + C['arp_family']['grids_pages']}/{C['arp_family']['footer_total']}")
            used = [k for k in knobs if k != '0xFF']
            self.assertEqual(len(used), len(page['knobs']), f"{page['name']}: knob count")

    def test_every_page_has_the_firmware_labels_in_firmware_order(self):
        labels = firmware_labels()
        for (graph, knobs), page in zip(grind_rows(), C['grind_pages']):
            used = [k for k in knobs if k != '0xFF']
            self.assertEqual([labels[k] for k in used], page['knobs'], f"{page['name']} ({page['footer']})")

    def test_contract_page_order_is_checked_not_just_its_size(self):
        swapped = [dict(pg) for pg in C['grind_pages']]
        swapped[3]['knobs'] = ['SINK', 'SWELL', 'MOVE', 'CUT']
        labels = firmware_labels()
        fw = [[labels[k] for k in knobs if k != '0xFF'] for _g, knobs in grind_rows()]
        self.assertNotEqual(fw, [pg['knobs'] for pg in swapped])

    def test_live_page_has_move_as_fourth_knob(self):
        self.assertEqual(grind_rows()[3][1][3], 'GU_MOVE')
        self.assertEqual(C['grind_pages'][3]['knobs'][3], 'MOVE')

    def test_editor_protocol_matches_editor_proto_h(self):
        h = read(ROOT / 'firmware/src/editor_proto.h')
        native = h.split('#if GRIND_NATIVE', 1)[1].split('#else', 1)[0]
        self.assertEqual(int(re.search(r'ED_PROTO_MINOR (\d+)u', native).group(1)), C['editor']['protocol_minor'])
        for name, value in C['editor']['capabilities'].items():
            m = re.search(rf'#define {name} (0x[0-9a-fA-F]+)u', h)
            self.assertIsNotNone(m, name)
            self.assertEqual(int(m.group(1), 16), int(value, 16), name)

    def test_contract_preview_identity_has_a_consistent_format(self):
        """A format check only: it cannot know whether the tag exists or where it points (see the next test)."""
        pv = C['preview']
        self.assertRegex(pv['commit_full'], r'^[0-9a-f]{40}$')
        self.assertTrue(pv['commit_full'].startswith(pv['commit']))
        self.assertRegex(pv['tag'], preview_guard.TAG_RE)

    def test_contract_tag_points_at_the_contract_commit(self):
        """The actual check: git ls-remote on the real remote (peeling annotated tags)."""
        remote = os.environ.get('GRIND_TAG_REMOTE', 'origin')
        try:
            ok = tag_is_commit(remote, C['preview']['tag'], C['preview']['commit_full'])
        except preview_guard.GuardError as e:
            self.skipTest(f"SKIPPED, tag not verified: remote {remote!r} is unreachable ({e})")
        self.assertTrue(ok, f"{C['preview']['tag']} on {remote} is not {C['preview']['commit_full']}")

    def test_firmware_tree_is_recorded_in_a_valid_format(self):
        self.assertRegex(C['preview']['firmware_tree'], r'^[0-9a-f]{40}$')

    def test_documented_firmware_tree_is_the_firmware_of_this_checkout(self):
        """The documents describe firmware sources, not a commit: if firmware/ changes, they must be reviewed again."""
        have = git_tree('HEAD', 'firmware')
        if have is None:
            self.skipTest('SKIPPED, firmware tree not verified: git cannot resolve HEAD:firmware here')
        reviewed = {C['preview']['firmware_tree']} | {r['tree'] for r in C['preview'].get('reviewed_firmware_trees', [])}
        self.assertIn(have, reviewed,
                      'firmware/ differs from the documented baseline and from every reviewed tree: re-review the manuals, '
                      'playbooks and contract, then record the tree with its review in reviewed_firmware_trees')

    def test_reviewed_trees_carry_a_change_and_a_review_note(self):
        for r in C['preview'].get('reviewed_firmware_trees', []):
            self.assertRegex(r['tree'], r'^[0-9a-f]{40}$')
            self.assertTrue(r['change'].strip() and r['review'].strip(), r)
            self.assertNotEqual(r['tree'], C['preview']['firmware_tree'])

    def test_baseline_commit_has_the_documented_firmware_tree(self):
        have = git_tree(C['preview']['commit_full'], 'firmware')
        if have is None:
            self.skipTest('SKIPPED, baseline commit is not in this clone (shallow checkout): its firmware tree is not verified')
        self.assertEqual(have, C['preview']['firmware_tree'])

    def test_tree_check_detects_a_firmware_change_in_a_temporary_repository(self):
        with tempfile.TemporaryDirectory() as tmp:
            def git(*a):
                env = {k: v for k, v in os.environ.items() if not k.startswith('GIT_')}
                return subprocess.run(['git', '-C', tmp, '-c', 'user.name=t', '-c', 'user.email=t@t', *a], check=True,
                                      capture_output=True, text=True, env=env).stdout.strip()
            git('init', '-q')
            os.makedirs(os.path.join(tmp, 'firmware'))
            (Path(tmp) / 'firmware' / 'a.c').write_text('int a;\n')
            (Path(tmp) / 'README.md').write_text('docs\n')
            git('add', '-A'); git('commit', '-qm', 'one')
            first = git_tree('HEAD', 'firmware', cwd=tmp)
            (Path(tmp) / 'README.md').write_text('docs changed\n')
            git('commit', '-qam', 'docs only')
            self.assertEqual(git_tree('HEAD', 'firmware', cwd=tmp), first)          # a documentation change keeps it
            (Path(tmp) / 'firmware' / 'a.c').write_text('int b;\n')
            git('commit', '-qam', 'firmware')
            self.assertNotEqual(git_tree('HEAD', 'firmware', cwd=tmp), first)       # a firmware change moves it

    def test_a_remote_that_does_not_answer_is_a_guard_error_not_a_hang(self):
        err = subprocess.TimeoutExpired(cmd='git', timeout=1)
        with mock.patch.object(subprocess, 'run', side_effect=err):
            with self.assertRaises(preview_guard.GuardError):
                preview_guard.tag_commit('origin', 'grind-v0.1.0-preview.21')
        self.assertGreater(preview_guard.REMOTE_TIMEOUT, 0)

    def test_tag_check_detects_a_wrong_commit_and_a_missing_tag(self):
        env = {k: v for k, v in os.environ.items() if not k.startswith('GIT_')}
        with tempfile.TemporaryDirectory() as d:
            def git(*a):
                return subprocess.run(['git', '-C', d, '-c', 'user.name=t', '-c', 'user.email=t@t', *a], check=True,
                                      capture_output=True, text=True, env=env).stdout.strip()
            git('init', '-q')
            git('commit', '-q', '--allow-empty', '-m', 'one')
            one = git('rev-parse', 'HEAD')
            git('commit', '-q', '--allow-empty', '-m', 'two')
            two = git('rev-parse', 'HEAD')
            git('tag', 'light', one)
            git('tag', '-a', 'annot', one, '-m', 'x')
            self.assertTrue(tag_is_commit(d, 'light', one))
            self.assertTrue(tag_is_commit(d, 'annot', one))     # peeled: the tag object is not the commit
            self.assertFalse(tag_is_commit(d, 'light', two))
            self.assertFalse(tag_is_commit(d, 'annot', two))
            with self.assertRaises(AssertionError):
                tag_is_commit(d, 'absent', one)


class DocumentsAgainstContract(unittest.TestCase):
    HISTORICAL = re.compile(r'Preview \.19|Previews \.17|preview\.19|older preview|Older preview|Ältere Previews|ältere|'
                            r'older simulator|ohne MORPH|without MORPH|von `11/11`|from `11/11`|Preview \.19:', re.I)

    def lines(self, path):
        return read(path).split('\n')

    def test_no_stale_page_counts_or_footers(self):
        stale = re.compile(r'nine (native )?GRIND pages|neun (native )?GRIND-Seiten|Nine native GRIND|eleven pages|elf Seiten|'
                           r'(?<![\w/.])(?:[1-9]|10|11)/11(?![\w/])')
        for p in CURRENT:
            for n, ln in enumerate(self.lines(p), 1):
                for m in stale.finditer(ln):     # a historical marker must sit right next to the old figure
                    if not self.HISTORICAL.search(ln[max(0, m.start() - 90):m.end() + 40]):
                        self.fail(f'{p.name}:{n}: stale page count or footer: {ln.strip()[:140]}')

    def test_no_merged_feature_is_called_unreleased(self):
        bad = re.compile(r'not yet in a release|in no release|not in a release|Noch nicht in einem Release|noch in keinem|'
                         r'unveröffentlicht|\(unreleased\)|BE06 branch|not merged and in no|not on main or in a release', re.I)
        for p in CURRENT:
            for n, ln in enumerate(self.lines(p), 1):
                if bad.search(ln) and 'DOCUMENTATION' not in ln:
                    self.fail(f'{p.name}:{n}: {ln.strip()[:140]}')

    def test_current_preview_is_named_where_the_status_is_given(self):
        tag, commit = C['preview']['tag'].replace('grind-v0.1.0-', ''), C['preview']['commit']
        for p in (ROOT / 'README.md', ROOT / 'ROADMAP.md', EN, DE, PLAYBOOK, PLAYDATA):
            text = read(p)
            self.assertIn('preview.21', text, p.name)
            self.assertIn(commit, text, p.name)
        for p in (EN, DE):
            self.assertIn(f"| {'Edition' if p == EN else 'Ausgabe'} | {C['preview']['manual_edition']} ", read(p))
        self.assertEqual(tag, 'preview.21')

    def test_documents_name_the_firmware_baseline_and_say_the_build_identity_is_elsewhere(self):
        tree = C['preview']['firmware_tree'][:7]
        for p in (ROOT / 'README.md', ROOT / 'ROADMAP.md', ROOT / 'docs/GRIND_INSTALL.md', EN, DE, PLAYBOOK,
                  ROOT / 'web/sim/playbook.js'):
            self.assertIn(tree, read(p), f'{p.name} does not name the documented firmware tree {tree}')
        for p, phrase in ((EN, 'does not name the commit that contains it'), (DE, 'nennt nicht den Commit, der sie selbst enthält')):
            self.assertIn(phrase, read(p), p.name)
        for p, phrase in ((EN, 'not in this manual'), (DE, 'nicht dieses Handbuch')):
            self.assertIn(phrase, read(p), p.name)

    def test_no_document_claims_to_be_valid_for_only_the_baseline_preview(self):
        """'Applies to preview .21' would be wrong for a later documentation-only preview: it must say baseline."""
        for p in (EN, DE):
            row = next(ln for ln in self.lines(p) if ln.startswith(('| Applies to', '| Gültig für')))
            self.assertRegex(row, r'(?i)baseline|Firmware-Basis', p.name)

    def test_qualification_status_covers_the_previews_not_only_the_baseline(self):
        for p in (PLAYDATA, PLAYBOOK):
            text = read(p)
            self.assertNotRegex(text, r'Preview \.21 (is|ist) (not qualified|für physische)', p.name)
            self.assertRegex(text, r'previews \(\.21 and later\) are not qualified|GRIND-Previews \(ab \.21', p.name)

    def test_every_page_label_is_in_manuals_and_playbooks(self):
        labels = {k for page in C['grind_pages'] for k in page['knobs']}
        for p in (EN, DE, PLAYDATA, PLAYBOOK, ROOT / 'README.md', ROOT / 'docs/grind/live-pages.md'):
            text = read(p)
            for label in labels:
                self.assertIn(label, text, f'{p.name} lacks {label}')

    def test_footers_follow_the_contract(self):
        for p in (EN, DE, PLAYDATA, PLAYBOOK):
            text = read(p)
            for page in C['grind_pages']:
                if page['name'] in ('generate', 'feel', 'protect', 'live', 'browse', 'locks', 'timbre', 'brutal',
                                    'morph', 'pixel-forge'):
                    self.assertIn(page['footer'], text, f"{p.name}: {page['name']} {page['footer']}")

    def test_editor_capabilities_in_the_docs(self):
        for p in (ROOT / 'README.md', ROOT / 'web/EDITOR_PROTOCOL.md'):
            text = read(p)
            self.assertIn('0x800', text, p.name)
            self.assertRegex(text, r'minor 7', p.name)

    def test_install_documents_name_native0_and_native1(self):
        for p in (ROOT / 'docs/GRIND_INSTALL.md', EN, DE):
            text = read(p)
            self.assertIn('Native0', text, p.name)
            self.assertIn('Native1', text, p.name)
        self.assertIn('GRIND_INSTALL.md', read(ROOT / 'README.md'))

    def test_recovery_is_never_promised(self):
        for p in (ROOT / 'README.md', ROOT / 'docs/GRIND_INSTALL.md', ROOT / 'docs/DEVICE_INSTALL.md', EN, DE,
                  ROOT / 'docs/RECOVERY.md'):
            for n, ln in recovery_claims(read(p)):
                self.fail(f'{p.name}:{n}: unbacked recovery or risk claim: {ln[:140]}')
        install = read(ROOT / 'docs/GRIND_INSTALL.md')
        self.assertTrue(has_recovery_disclaimer(install), 'GRIND_INSTALL.md lost its recovery disclaimer')
        for p in (ROOT / 'docs/GRIND_INSTALL.md', ROOT / 'docs/DEVICE_INSTALL.md'):
            self.assertRegex(read(p), r'(?i)no GRIND package has been (tried|installed)')

    def test_recovery_check_fails_without_the_disclaimer(self):
        install = read(ROOT / 'docs/GRIND_INSTALL.md')
        self.assertTrue(has_recovery_disclaimer(install))
        self.assertFalse(has_recovery_disclaimer(re.sub(r'(?i)no recovery path is guaranteed', 'recovery is fine', install)))
        self.assertFalse(has_recovery_disclaimer(re.sub(r'(?i)no GRIND package has been (tried|installed|measured)',
                                                        'it was tried', install)))

    def test_recovery_claims_are_found_when_added(self):
        for bad in ('The FM-1 cannot brick.', '## 1. Rehearse going back (no risk)', 'This is risk-free.',
                    'We guarantee recovery.'):
            self.assertTrue(recovery_claims(bad), bad)
        self.assertFalse(recovery_claims('Recovery is not guaranteed.'))

    def test_active_install_instructions_route_to_the_grind_guide(self):
        for p in (ROOT / 'README.md', EN, DE):
            text = read(p)
            self.assertIn('GRIND_INSTALL.md', text, p.name)
            self.assertNotIn('DEVICE_INSTALL.md', text.replace('[DEVICE_INSTALL.md]', ''), p.name)
        for p in (EN, DE, ROOT / 'README.md', ROOT / 'ROADMAP.md', PLAYDATA, PLAYBOOK):
            for n, ln in enumerate(read(p).split('\n'), 1):
                if re.search(r'blob/[0-9a-f]{40}/docs/(DEVICE_INSTALL|RECOVERY|grind/compatibility)\.md', ln):
                    self.fail(f'{p.name}:{n}: pinned installation or recovery link')

    def test_pinned_install_link_detector(self):
        pin = 'blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/DEVICE_INSTALL.md'
        self.assertTrue(re.search(r'blob/[0-9a-f]{40}/docs/(DEVICE_INSTALL|RECOVERY|grind/compatibility)\.md', pin))
        self.assertFalse(re.search(r'blob/[0-9a-f]{40}/docs/(DEVICE_INSTALL|RECOVERY|grind/compatibility)\.md',
                                   'blob/main/docs/GRIND_INSTALL.md'))

    def test_install_guide_is_followable(self):
        self.assertEqual(install_guide_problems(read(ROOT / 'docs/GRIND_INSTALL.md')), [])

    def test_install_guide_check_names_each_gap(self):
        g = read(ROOT / 'docs/GRIND_INSTALL.md')
        for old in ('shasum -a 256', 'separately', 'no** backup tool', 'pip install mido python-rtmidi', 'with that exact',
                    'fetches its own', 'only that route is the supported one', 'does not prove the bytes',
                    'device menu settings and MIDI mapping', 'MORPH endpoints, TIMBRE recipes, KEEP and a MOVE other than 100 %',
                    'Save package'):
            self.assertTrue(install_guide_problems(g.replace(old, 'x')), old)

    def test_upstream_chapter_sections_carry_the_caveat_themselves(self):
        text = read(ROOT / 'docs/manual/16-install.md')
        for h in ('Safe start', 'Back to the official firmware', 'Recovery from a Mac'):
            body = re.split(r'^## ', text.split(f'## {h}', 1)[1], flags=re.M)[0] if f'## {h}' in text else ''
            self.assertIn('GRIND_INSTALL.md', body, f'16-install.md: "{h}" lacks the GRIND caveat')

    def test_older_preview_note_keeps_preview_17_out_of_the_eleven_page_range(self):
        for p in (EN, DE):
            note = next(ln for ln in self.lines(p) if ln.startswith('> **') and '3/11' in ln)
            before = note.split('`3/11`')[0]
            self.assertNotRegex(before.split('`12/12`')[-1], r'\.17', p.name)
            self.assertRegex(note, r'\.17 (and|und) \.18')

    def test_pixel_forge_geometry_in_live_pages_comes_from_the_source(self):
        ui = read(ROOT / 'firmware/src/ui.c')
        w, h = (int(re.search(rf'#define PF_CELL_{a} (\d+)', ui).group(1)) for a in 'WH')
        tiles = 16 * 16 // 2
        doc = read(ROOT / 'docs/grind/live-pages.md')
        self.assertIn(f'a {16 * w} x {16 * h} px picture', doc)
        self.assertIn(f'16 x 16 cells of {w} x {h} px', doc)
        self.assertIn(f'{tiles} two-cell tiles', doc)

    def test_historical_documents_are_classified(self):
        text = read(ROOT / 'docs/DOCUMENTATION_MAP.md')
        for name in ('DEVICE_INSTALL.md', 'superpowers/specs', 'superpowers/plans', 'm1-baseline.md', 'bench/',
                     'UPSTREAM_1.0.2.md', 'Preview .20'):
            self.assertIn(name, text)
        for f in ('docs/m1-baseline.md', 'docs/UPSTREAM_1.0.2.md', 'docs/bench/2026-10-08-baseline.md', 'docs/grind/baseline.md'):
            self.assertIn('Historical record', read(ROOT / f), f)
        self.assertIn('Historical upstream guide', read(ROOT / 'docs/DEVICE_INSTALL.md'))


class ManualParity(unittest.TestCase):
    """The English and German manual are the same manual: same structure, same controls, same numbers."""

    def structure(self, p):
        text = read(p)
        heads = re.findall(r'^(#{1,4}) ', text, re.M)
        rows = [ln for ln in text.split('\n') if ln.startswith('|')]
        return {
            'heads': heads,
            'table rows': len(rows),
            'images': sorted(re.findall(r'\(manual-lcd/([^)]+)\)', text)),
            'footers': sorted(set(re.findall(r'`(\d{1,2}/12)`', text))),
            'code blocks': text.count('```'),
        }

    def test_same_structure(self):
        en, de = self.structure(EN), self.structure(DE)
        for key in en:
            self.assertEqual(en[key], de[key], key)

    def test_same_controls_in_the_page_tables(self):
        def table(p):
            out = []
            for ln in read(p).split('\n'):
                m = re.match(r'\| [^|]+ \| `(\d+/12)` \| ([^|]+) \| ([^|]+) \|', ln)
                if m:
                    knob = m.group(2).strip()
                    out.append((m.group(1), '-' if knob in ('none', 'keine') else knob, m.group(3).strip()))
            return out
        en, de = table(EN), table(DE)
        self.assertGreaterEqual(len(en), 15)
        self.assertEqual(en, de)

    def test_same_inline_identifiers_per_section(self):
        def sections(p):
            parts = re.split(r'^## ', read(p), flags=re.M)[1:]
            return [sorted(set(re.findall(r'`([A-Z][A-Z0-9_ ]{2,})`', s))) for s in parts]
        en, de = sections(EN), sections(DE)
        self.assertEqual(len(en), len(de))
        for i, (a, b) in enumerate(zip(en, de)):
            miss = set(a) ^ set(b)
            self.assertLessEqual(len(miss), 4, f'section {i + 1}: only one language names {sorted(miss)}')


class BuildAndVersionDocs(unittest.TestCase):
    """BUILDING.md and docs/VERSIONING.md keep upstream, Native0, Native1 and the GRIND preview process apart."""
    BUILDING = ROOT / 'BUILDING.md'
    VERSIONING = ROOT / 'docs/VERSIONING.md'
    TERMS = ('Upstream', 'Native0', 'Native1', 'GRIND preview')

    @staticmethod
    def problems(building, versioning):
        out = []
        for term in BuildAndVersionDocs.TERMS:
            if term not in building:
                out.append(f'BUILDING.md lacks {term}')
        if 'VERSIONING.md' not in building or 'BUILDING.md' not in versioning:
            out.append('the two documents do not link to each other')
        if 'GRIND_INSTALL.md' not in building:
            out.append('BUILDING.md install section does not route to GRIND_INSTALL.md')
        m = re.search(r'^## Publishing upstream[^\n]*not used by this fork', versioning, re.M)
        if not m:
            out.append('VERSIONING.md: the Hortator publishing section is not marked as upstream-only')
        if 'grind-preview.yml' not in versioning or 'preview_guard.py' not in versioning:
            out.append('VERSIONING.md does not describe the GRIND preview release process')
        if re.search(r'Installing firmware is at your own risk\. If an install fails and the FM-1 no longer\s+starts, recovery needs', building):
            out.append('BUILDING.md promises that a transporter recovers the device')
        return out

    def test_documents_separate_the_four_processes(self):
        self.assertEqual(self.problems(read(self.BUILDING), read(self.VERSIONING)), [])

    def test_each_separation_is_enforced(self):
        b, v = read(self.BUILDING), read(self.VERSIONING)
        self.assertTrue(self.problems(b.replace('Native0', 'N0'), v))
        self.assertTrue(self.problems(b, v.replace('not used by this fork', '')))
        self.assertTrue(self.problems(b.replace('GRIND_INSTALL.md', 'DEVICE_INSTALL.md'), v))
        self.assertTrue(self.problems(b, v.replace('preview_guard.py', 'x')))
        self.assertTrue(self.problems(b, v.replace('BUILDING.md', 'B')))
        self.assertTrue(self.problems(b.replace('recovery may need', 'recovery needs'), v))

    def test_version_numbers_in_the_docs_are_the_real_ones(self):
        v = read(self.VERSIONING)
        self.assertIn(f"`{read(ROOT / 'VERSION.txt').strip()}`", v)
        self.assertIn(C['preview']['tag'].rsplit('.', 1)[0] + '.N', v)


class InstallRoute(unittest.TestCase):
    """The verified file is the canonical install route everywhere; the web installer is never presented as equivalent."""
    PLACES = (ROOT / 'README.md', EN, DE, ROOT / 'docs/GRIND_INSTALL.md')

    @staticmethod
    def problems(text, de=False):
        out = []
        if 'tools/fm1_install.py' not in text:
            out.append('does not name tools/fm1_install.py')
        if not re.search(r'(not equivalent|nicht gleichwertig|not an equivalent|separate package|own package|eigenes Paket|own unqualified package)', text):
            out.append('does not say that the web installer fetches another package')
        for ln in text.split('\n'):
            if re.search(r'(follow|Open the|Öffne den)[^\n]{0,80}web installer', ln) and 'tools/fm1_install.py' not in ln:
                out.append(f'recommends the web installer: {ln.strip()[:100]}')
        return out

    def test_every_install_route_names_the_verified_file_first(self):
        for p in self.PLACES:
            self.assertEqual(self.problems(read(p)), [], p.name)

    def test_the_route_check_catches_a_web_installer_recommendation(self):
        text = read(ROOT / 'README.md')
        self.assertEqual(self.problems(text), [])
        self.assertTrue(self.problems(text.replace('tools/fm1_install.py', 'the tool')))
        self.assertTrue(self.problems(text + '\nOpen the web installer and press Install.\n'))
        weakened = text.replace('separate package', 'package').replace('own unqualified package', 'package')
        self.assertTrue(self.problems(weakened))


class BuildingGuide(unittest.TestCase):
    """The package name and the DRUM_PACKAGE requirement in BUILDING.md come from tools/build.py."""

    @staticmethod
    def package_name():
        src = read(ROOT / 'tools/build.py')
        assert 'name = name.replace(".fwsc", "-UNTESTED.fwsc")' in src and 'DRUM_PACKAGE") != "1"' in src
        return 'felucca-UNTESTED.fwsc'

    @staticmethod
    def problems(building):
        name = BuildingGuide.package_name()
        out = []
        if 'build/felucca.fwsc' in building or '| `felucca.fwsc` |' in building:
            out.append('names the package felucca.fwsc, which the build never writes')
        for needle in (f'build/{name}', 'DRUM_PACKAGE=1'):
            if needle not in building:
                out.append(f'does not mention {needle}')
        for ln in building.split('\n'):
            if re.search(r'(fm1_install\.py|make_site\.py) build/', ln) and f'build/{name}' not in ln:
                out.append(f'example uses another file: {ln.strip()[:80]}')
        return out

    def test_building_md_uses_the_real_package_name(self):
        self.assertEqual(self.problems(read(ROOT / 'BUILDING.md')), [])

    def test_building_check_catches_the_old_name(self):
        b = read(ROOT / 'BUILDING.md')
        self.assertTrue(self.problems(b.replace('build/felucca-UNTESTED.fwsc dev', 'build/felucca.fwsc dev')))
        self.assertTrue(self.problems(b.replace('fm1_install.py build/felucca-UNTESTED.fwsc', 'fm1_install.py build/felucca.fwsc')))
        self.assertTrue(self.problems(b.replace('DRUM_PACKAGE=1', 'X')))


class CompatibilityStatus(unittest.TestCase):
    PATH = ROOT / 'docs/grind/compatibility.md'

    @staticmethod
    def problems(text):
        out = []
        for needle, why in (('## Current status (Preview .21)', 'no current-status section'),
                            ('Verified by CI', 'no verified-by-CI statement'),
                            ('Published, unqualified', 'no published-unqualified statement'),
                            ('hardware-qualified release', 'no hardware gate'),
                            ('## Historical record: P01', 'P01 record not marked historical'),
                            ('Release is blocked until measured hardware evidence', 'the original gate sentence is gone')):
            if needle not in text:
                out.append(why)
        if text.find('## Current status') > text.find('## Historical record') >= 0:
            out.append('the historical record comes before the current status')
        return out

    def test_status_is_separated_from_the_p01_record_and_the_gate_stays(self):
        self.assertEqual(self.problems(read(self.PATH)), [])

    def test_check_catches_each_loss(self):
        t = read(self.PATH)
        for old in ('## Current status (Preview .21)', 'Verified by CI', 'Published, unqualified', 'hardware-qualified release',
                    '## Historical record: P01', 'Release is blocked until measured hardware evidence'):
            self.assertTrue(self.problems(t.replace(old, 'x')), old)


class PdfInputs(unittest.TestCase):
    """The PDF manifest also covers the images, the stylesheet, the print script and the contract's preview fields."""

    def job(self, lang='en'):
        return next(j for j in build_manual_pdf.JOBS if j['lang'] == lang)

    def test_committed_fingerprint_matches_the_inputs(self):
        manifest = json.loads(read(ROOT / 'docs/manual-pdf-sources.json'))
        for job in build_manual_pdf.JOBS:
            fp = build_manual_pdf.inputs_fingerprint(build_manual_pdf.input_files(job), build_manual_pdf.preview_meta())
            self.assertEqual(manifest[job['lang']]['inputs_sha256'], fp,
                             f"{job['src']}: an input of the PDF changed after it was built: run python3 tools/build_manual_pdf.py")

    def test_inputs_include_images_stylesheet_and_script(self):
        names = build_manual_pdf.input_files(self.job())
        self.assertIn('tools/manual_pdf/style.css', names)
        self.assertIn('tools/manual_pdf/print.js', names)
        self.assertTrue(any(n.startswith('docs/manual-lcd/') for n in names))

    def test_fingerprint_reacts_to_every_kind_of_input_and_not_to_line_endings(self):
        files, meta = build_manual_pdf.input_files(self.job()), build_manual_pdf.preview_meta()
        base = build_manual_pdf.inputs_fingerprint(files, meta)
        image = next(n for n in files if n.startswith('docs/manual-lcd/'))
        edits = {
            'edited image': {**files, image: files[image] + b'\0'},
            'edited stylesheet': {**files, 'tools/manual_pdf/style.css': files['tools/manual_pdf/style.css'] + b'\n/* x */'},
            'edited print script': {**files, 'tools/manual_pdf/print.js': files['tools/manual_pdf/print.js'] + b'\n//x'},
            'edited markdown': {**files, self.job()['src']: files[self.job()['src']] + b'\nx'},
        }
        for name, f in edits.items():
            self.assertNotEqual(build_manual_pdf.inputs_fingerprint(f, meta), base, name)
        self.assertNotEqual(build_manual_pdf.inputs_fingerprint(files, {**meta, 'manual_edition': '9.9'}), base)
        self.assertNotEqual(build_manual_pdf.inputs_fingerprint(files, {**meta, 'manual_date': '2030-01-01'}), base)
        crlf = {n: (b.replace(b'\n', b'\r\n') if n.rsplit('.', 1)[-1] in ('md', 'css', 'js', 'py') else b) for n, b in files.items()}
        self.assertEqual(build_manual_pdf.inputs_fingerprint(crlf, meta), base, 'CRLF checkout must not change the fingerprint')


class PageMapping(unittest.TestCase):
    """The page tables and the playbooks name each knob on the right page in the right order (not just somewhere)."""

    def test_manual_page_tables_follow_the_contract(self):
        for p in (EN, DE):
            got = page_slots_by_footer(read(p))
            for footer, slots in contract_slots().items():
                self.assertEqual(got.get(footer), slots, f'{p.name}: {footer} (every footer, also the page without knobs)')

    def test_manual_table_check_catches_each_kind_of_mistake(self):
        text = read(EN)
        self.assertEqual(page_slots_by_footer(text)['6/12'], {1: 'SINK', 2: 'SWELL', 3: 'CUT', 4: 'MOVE'})
        mutants = {
            'swapped labels': text.replace('`SINK`, `SWELL`, `CUT`, `MOVE`', '`SINK`, `SWELL`, `MOVE`, `CUT`'),
            'wrong footer': text.replace('| Ninth (MORPH) | `11/12` |', '| Ninth (MORPH) | `10/12` |'),
            'wrong position': text.replace('| First | `3/12` | 1 | `STYLE` |', '| First | `3/12` | 4 | `STYLE` |'),
            'knob on PIXEL FORGE': text.replace('| Tenth (PIXEL FORGE) | `12/12` | none | — |', '| Tenth (PIXEL FORGE) | `12/12` | 1 | `X` |'),
            'range of the wrong size': text.replace('| 1-4 | `SINK`, `SWELL`, `CUT`, `MOVE` |', '| 1-3 | `SINK`, `SWELL`, `CUT`, `MOVE` |'),
        }
        for name, m in mutants.items():
            self.assertNotEqual(m, text, name)
            self.assertNotEqual(page_slots_by_footer(m), page_slots_by_footer(text) if False else contract_slots(), name)

    @staticmethod
    def oled_knobs(text):
        out = {}
        for m in re.finditer(r"title: 'GRIND (\d+/12)[^']*', knobs: \[([^\]]*)\]", text):
            body = m.group(2)
            names = re.findall(r"k: '([^']+)'", body) if 'k:' in body else re.findall(r"'([^']+)'", body)
            out.setdefault(m.group(1), []).append(names)
        return out

    def test_playbook_screens_follow_the_contract(self):
        for p in (PLAYBOOK, PLAYDATA):
            found = self.oled_knobs(read(p))
            self.assertTrue(found, p.name)
            for footer, variants in found.items():
                for v in variants:
                    self.assertEqual(v, contract_knobs()[footer], f'{p.name}: {footer}')

    def test_arp_summary_lists_every_page_in_order(self):
        summary = next(ln for ln in read(PLAYBOOK).split('\n') if ln.strip().startswith("ARP: 'ARP: Öffnet GRIDS"))
        at = -1
        for pg in C['grind_pages']:
            if pg['knobs']:
                nxt = summary.find('/'.join(pg['knobs']), at + 1)
                self.assertGreater(nxt, at, f"ARP summary: {pg['name']} missing or out of order")
                at = nxt
        self.assertGreater(summary.find('PIXEL FORGE', at), at)

    def test_live_summaries_name_move_everywhere(self):
        for p in (PLAYBOOK, PLAYDATA):
            for n, ln in enumerate(read(p).split('\n'), 1):
                if re.search(r'6/12 LIVE', ln):
                    self.assertIn('MOVE', ln, f'{p.name}:{n}')
        for p in (ROOT / 'README.md', ROOT / 'ROADMAP.md'):
            for n, ln in enumerate(read(p).split('\n'), 1):
                if re.search(r'SINK.{1,12}SWELL.{1,12}CUT', ln) and not re.search(r'P07 LIVE ASSAULT', ln):
                    self.assertIn('MOVE', ln, f'{p.name}:{n}')

    def test_playbook_footer_and_manual_link_are_current_and_localized(self):
        js = read(ROOT / 'web/sim/playbook.js')
        foot = re.search(r"'foot\.text': L\('([^']*)',\s*'([^']*)'\)", js)
        self.assertIsNotNone(foot)
        for lang, text, label in ((0, foot.group(1), 'Firmware-Basis'), (1, foot.group(2), 'Firmware baseline')):
            for needle in (f"{label}: Preview .21 ({C['preview']['commit']}, ", C['preview']['firmware_tree'][:7]):
                self.assertIn(needle, text, f'footer language {lang}')
            self.assertRegex(text, r'(Build-Commit: Release-Notes|build commit: release notes)', f'footer language {lang}')
        self.assertNotRegex(js, r"Stand: Preview \.21|As of Preview \.21")     # a state that would be stale in a later preview
        self.assertNotRegex(js, r"foot\.text[^\n]*Preview \.19")
        m = re.search(r"'foot\.manual\.href': L\('([^']+)', '([^']+)'\)", js)
        self.assertIsNotNone(m)
        self.assertTrue(m.group(1).endswith('Benutzerhandbuch-DE.md'))
        self.assertTrue(m.group(2).endswith('User-Manual-EN.md'))
        self.assertIn("$('pb-manual-link').href = t('foot.manual.href')", js)
        self.assertIn('id="pb-manual-link"', read(ROOT / 'web/sim/playbook.html'))
        for target in (m.group(1), m.group(2)):
            self.assertTrue((ROOT / 'docs' / target.rsplit('/', 1)[1]).exists(), target)


class PlaybookParity(unittest.TestCase):
    def test_live_walkthrough_highlights_all_four_knobs_and_has_no_stale_closing_line(self):
        for p in (PLAYBOOK, PLAYDATA):
            text = read(p)
            m = re.search(r"controls: \[([^\]]*)\][^\n]*\n?[^\n]*title: 'GRIND 6/12", text)
            self.assertIsNotNone(m, p.name)
            self.assertEqual(re.findall(r"'(KNOB\d)'", m.group(1)), ['KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'], p.name)
        self.assertNotRegex(read(PLAYDATA), r'(still shows|zeigt weiter) (the )?(den Stand von )?Preview \.19')

    def test_pdf_builder_keeps_the_callers_path(self):
        src = read(ROOT / 'tools/build_manual_pdf.py')
        self.assertNotIn("'PATH': '/usr", src)
        self.assertIn('**os.environ', src)


    def test_both_playbooks_use_the_same_page_structure(self):
        for page in C['grind_pages']:
            for p in (PLAYBOOK, PLAYDATA):
                self.assertIn(page['footer'], read(p), f"{p.name}: {page['footer']}")
        for p in (PLAYBOOK, PLAYDATA):
            t = read(p)
            self.assertIn('MOVE', t)
            self.assertIn('MORPH', t)
            for n, ln in enumerate(t.split('\n'), 1):
                if re.search(r'(?<![\w/.])(?:[1-9]|10|11)/11(?![\w/])', ln):
                    self.assertRegex(ln, DocumentsAgainstContract.HISTORICAL, f'{p.name}:{n}')


class PdfFreshness(unittest.TestCase):
    """The PDFs are generated: each must come from the Markdown that is committed now (docs/manual-pdf-sources.json)."""
    PAIRS = ((EN, 'docs/GRIND-MACHINE-User-Manual-EN.pdf', 'en'), (DE, 'docs/GRIND-MACHINE-Benutzerhandbuch-DE.pdf', 'de'))

    @staticmethod
    def sha(path):
        return build_manual_pdf.sha256(path)    # text with LF endings, so a CRLF checkout agrees

    def test_manifest_matches_the_committed_sources_and_pdfs(self):
        manifest = json.loads(read(ROOT / 'docs/manual-pdf-sources.json'))
        for md, pdf, lang in self.PAIRS:
            e = manifest[lang]
            self.assertEqual(e['source'], md.relative_to(ROOT).as_posix())
            self.assertEqual(e['pdf'], pdf)
            self.assertEqual(e['source_sha256'], self.sha(md), f'{md.name} changed after its PDF was built: '
                             'run python3 tools/build_manual_pdf.py')
            self.assertEqual(e['pdf_sha256'], self.sha(ROOT / pdf), f'{pdf} is not the PDF that was recorded')

    def test_source_hash_ignores_line_endings_but_not_content(self):
        with tempfile.TemporaryDirectory() as d:
            lf, crlf, edited = Path(d, 'a.md'), Path(d, 'b.md'), Path(d, 'c.md')
            lf.write_bytes(b'# T\n\ntext\n')
            crlf.write_bytes(b'# T\r\n\r\ntext\r\n')
            edited.write_bytes(b'# T\n\ntext!\n')
            self.assertEqual(self.sha(lf), self.sha(crlf))
            self.assertNotEqual(self.sha(lf), self.sha(edited))

    def test_manifest_check_notices_an_edit_to_the_markdown(self):
        manifest = json.loads(read(ROOT / 'docs/manual-pdf-sources.json'))
        edited = hashlib.sha256((read(EN) + '\nextra').encode('utf-8')).hexdigest()
        self.assertNotEqual(manifest['en']['source_sha256'], edited)

    def test_pdf_text_carries_this_edition(self):
        if not shutil.which('pdftotext'):
            self.skipTest('SKIPPED, PDF text not checked: pdftotext is not installed (the manifest test above still ran)')
        for md, pdf, _lang in self.PAIRS:
            out = subprocess.run(['pdftotext', '-layout', str(ROOT / pdf), '-'], capture_output=True, text=True).stdout
            flat = re.sub(r'\s+', ' ', out)
            self.assertIn(C['preview']['manual_edition'], flat, pdf)
            self.assertIn('preview.21', flat, pdf)
            self.assertIn('12/12', flat, pdf)
            for m in re.finditer(r'nine GRIND pages|neun GRIND-Seiten', flat):    # only as the older preview's count
                self.assertRegex(flat[max(0, m.start() - 90):m.end() + 40], DocumentsAgainstContract.HISTORICAL, pdf)
            # every H2 of the Markdown appears in the PDF body, in the same order
            self.assertEqual(pdf_heading_problems(flat, read(md)), [], pdf)

    def test_heading_check_ignores_the_table_of_contents(self):
        md = '# T\n\n| a | b |\n\nIntro paragraph that is long enough to be a marker.\n\n## First\n\n## Second\n'
        ok = 'T Contents First Second Intro paragraph that is long enough to be a marker. First body Second body'
        self.assertEqual(pdf_heading_problems(ok, md), [])
        # "Second" is still in the table of contents, but its body heading is gone: must fail
        self.assertEqual(pdf_heading_problems('T Contents First Second Intro paragraph that is long enough to be a marker. First body', md), ['Second'])
        # reordered in the body
        self.assertTrue(pdf_heading_problems('Contents First Second Intro paragraph that is long enough to be a marker. Second First', md))

    def test_the_committed_pdf_text_check_is_not_silently_skipped_without_a_reason(self):
        with mock.patch.object(shutil, 'which', return_value=None):
            with self.assertRaises(unittest.SkipTest) as cm:
                PdfFreshness('test_pdf_text_carries_this_edition').test_pdf_text_carries_this_edition()
        self.assertIn('PDF text not checked', str(cm.exception))


if __name__ == '__main__':
    unittest.main()
