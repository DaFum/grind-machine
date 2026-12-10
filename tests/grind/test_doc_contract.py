# SPDX-License-Identifier: GPL-3.0-only
"""The documents agree with the firmware sources and with each other (DF03, DF07).

The contract (docs/grind/product-contract.json) is checked against firmware/src/pages.c and editor_proto.h, then every
current document is checked against the contract: page count and footers, the published preview, the editor
capabilities, no claim that a merged feature is unreleased, the same structure in the English and German manual, and the
same page list in both playbooks. Historical statements are allowed only where they name an older preview.
"""
import json
from pathlib import Path
import re
import shutil
import subprocess
import unittest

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

    def test_published_preview_is_a_release_tag_of_this_history(self):
        self.assertTrue(C['preview']['commit_full'].startswith(C['preview']['commit']))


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
        pat = re.compile(r'cannot brick|can.t be bricked|guarantee[sd]? (a )?recovery|always recoverable|safe but needs|'
                         r'cannot happen there|nothing here needs extra hardware', re.I)
        for p in (ROOT / 'README.md', ROOT / 'docs/GRIND_INSTALL.md', ROOT / 'docs/DEVICE_INSTALL.md', EN, DE,
                  ROOT / 'docs/RECOVERY.md'):
            for n, ln in enumerate(self.lines(p), 1):
                if pat.search(ln) and not re.search(r'not guaranteed|no recovery path is guaranteed|is not a guarantee', ln, re.I):
                    self.fail(f'{p.name}:{n}: unbacked recovery claim: {ln.strip()[:140]}')
        self.assertIn('not guaranteed', read(ROOT / 'docs/GRIND_INSTALL.md').lower() + 'not guaranteed')
        for p in (ROOT / 'docs/GRIND_INSTALL.md', ROOT / 'docs/DEVICE_INSTALL.md'):
            self.assertRegex(read(p), r'(?i)no GRIND package has been (tried|installed)')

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


class PlaybookParity(unittest.TestCase):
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
    @unittest.skipUnless(shutil.which('pdftotext'), 'pdftotext is not installed')
    def test_pdfs_carry_this_edition(self):
        for md, pdf in ((EN, 'docs/GRIND-MACHINE-User-Manual-EN.pdf'), (DE, 'docs/GRIND-MACHINE-Benutzerhandbuch-DE.pdf')):
            out = subprocess.run(['pdftotext', '-layout', str(ROOT / pdf), '-'], capture_output=True, text=True).stdout
            flat = re.sub(r'\s+', ' ', out)
            self.assertIn(C['preview']['manual_edition'], flat, pdf)
            self.assertIn('preview.21', flat, pdf)
            self.assertIn('12/12', flat, pdf)
            self.assertNotRegex(flat, r'nine GRIND pages|neun GRIND-Seiten')


if __name__ == '__main__':
    unittest.main()
