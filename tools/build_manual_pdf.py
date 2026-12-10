#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build the GRIND manuals' PDFs from their Markdown, reproducibly.

  python3 tools/build_manual_pdf.py            # write docs/GRIND-MACHINE-User-Manual-EN.pdf and ...-DE.pdf
  python3 tools/build_manual_pdf.py --check    # build to a temp dir and compare with the committed PDFs (exit 1 if they differ)

Needs pandoc, Node with `playwright` and a Chromium (set GRIND_CHROMIUM=/path/to/chromium to choose one) and the
DejaVu fonts. The only varying bytes of Chromium's output are the creation and modification dates; they are set to the
manual date in docs/grind/product-contract.json, so the same Markdown, fonts and Chromium give the same bytes. A
different Chromium or font build can still change the layout: `--check` is a local tool, not a CI gate. After a build,
look at the pages (`pdftoppm -r 60 -png`), as the manuals are documents for people.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
HERE = Path(__file__).resolve().parent / 'manual_pdf'
CONTRACT = json.loads((ROOT / 'docs/grind/product-contract.json').read_text(encoding='utf-8'))
MANIFEST = ROOT / 'docs/manual-pdf-sources.json'
EDITION = CONTRACT['preview']['manual_edition']
PREVIEW = 'Preview .' + CONTRACT['preview']['tag'].rsplit('.', 1)[1]
JOBS = [
    dict(src='docs/GRIND-MACHINE-User-Manual-EN.md', out='docs/GRIND-MACHINE-User-Manual-EN.pdf',
         title='GRIND MACHINE — User Manual', lang='en', foot=f'User Manual | Edition {EDITION}',
         hdr=f'FM-1 / {PREVIEW}', toc='Contents'),
    dict(src='docs/GRIND-MACHINE-Benutzerhandbuch-DE.md', out='docs/GRIND-MACHINE-Benutzerhandbuch-DE.pdf',
         title='GRIND MACHINE — Benutzerhandbuch', lang='de', foot=f'Benutzerhandbuch | Ausgabe {EDITION}',
         hdr=f'FM-1 / {PREVIEW}', toc='Inhalt'),
]


def pdf_date():
    d = CONTRACT['preview'].get('manual_date', '2026-12-10').replace('-', '')
    return f"D:{d}000000+00'00'".encode()


def build(job, outdir):
    work = Path(tempfile.mkdtemp(prefix='manual-pdf-'))
    try:
        html = work / 'manual.html'
        shutil.copy(HERE / 'style.css', work / 'style.css')
        src = ROOT / job['src']
        subprocess.run(['pandoc', str(src), '-f', 'gfm', '-t', 'html5', '-s', '--toc', '--toc-depth=2', '-c', 'style.css',
                        '-M', 'pagetitle=' + job['title'], '--metadata', 'lang=' + job['lang'],
                        '--resource-path', str(src.parent), '-o', str(html)], check=True,
                       env={**os.environ, 'LANG': 'C.UTF-8', 'LC_ALL': 'C.UTF-8'})
        text = html.read_text(encoding='utf-8')
        nav = re.search(r'<nav id="TOC"[\s\S]*?</nav>', text)
        if nav:     # the table of contents goes below the title table, not above it
            text = text.replace(nav.group(0), '')
            i = text.index('</table>') + len('</table>')
            text = text[:i] + f'\n<h2 style="break-before:avoid">{job["toc"]}</h2>' + nav.group(0) + text[i:]
        html.write_text(text, encoding='utf-8')
        # images are referenced relative to docs/ (manual-lcd/...): serve them next to the page
        for img in set(re.findall(r'src="(manual-lcd/[^"]+)"', text)):
            (work / img).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(src.parent / img, work / img)
        out = Path(outdir) / Path(job['out']).name
        subprocess.run(['node', str(HERE / 'print.js'), str(html), str(out), job['foot'], job['hdr']], check=True,
                       cwd=str(HERE), env=_node_env())
        data = out.read_bytes()
        data = re.sub(rb"/(CreationDate|ModDate) \(D:[^)]*\)", lambda m: b'/' + m.group(1) + b' (' + pdf_date() + b')', data)
        out.write_bytes(data)
        return out
    finally:
        shutil.rmtree(work, ignore_errors=True)


def _node_env():
    env = dict(os.environ)
    root = subprocess.run(['npm', 'root', '-g'], capture_output=True, text=True).stdout.strip()
    if root:
        env['NODE_PATH'] = root + (':' + env['NODE_PATH'] if env.get('NODE_PATH') else '')
    return env


TEXT_SUFFIXES = {'.md', '.css', '.js', '.py', '.json'}


def digest(data, name=''):
    """SHA-256; text files are hashed with LF line endings so a CRLF checkout (core.autocrlf) gives the same value."""
    if Path(name).suffix in TEXT_SUFFIXES:
        data = data.replace(b'\r\n', b'\n')
    return hashlib.sha256(data).hexdigest()


def sha256(path):
    return digest(Path(path).read_bytes(), str(path))


def input_files(job):
    """Every file the build reads for this job, by path: the Markdown, the images it shows, the print stylesheet and script,
    and this builder."""
    src = ROOT / job['src']
    names = [job['src'], 'tools/manual_pdf/style.css', 'tools/manual_pdf/print.js', 'tools/build_manual_pdf.py']
    names += sorted({'docs/manual-lcd/' + m for m in re.findall(r'\(manual-lcd/([^)\s]+)\)', src.read_text(encoding='utf-8'))})
    return {n: (ROOT / n).read_bytes() for n in names}


def preview_meta(contract=None):
    """What the contract puts on the PDF itself (header, footer, dates)."""
    pv = (contract or CONTRACT)['preview']
    return {k: pv.get(k) for k in ('tag', 'commit', 'manual_edition', 'manual_date')}


def inputs_fingerprint(files, meta):
    """One digest over the named input files (line-ending independent for text) and the contract's preview metadata."""
    h = hashlib.sha256()
    for name in sorted(files):
        h.update(f'{name}\0{digest(files[name], name)}\n'.encode())
    h.update(json.dumps(meta, sort_keys=True).encode())
    return h.hexdigest()


def manifest_entry(job, pdf):
    """Which inputs a PDF was built from: tests/grind/test_doc_contract.py fails when the inputs or the PDF change alone."""
    return {'source': job['src'], 'source_sha256': sha256(ROOT / job['src']),
            'inputs_sha256': inputs_fingerprint(input_files(job), preview_meta()),
            'pdf': job['out'], 'pdf_sha256': sha256(pdf)}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--check', action='store_true', help='compare with the committed PDFs instead of writing them')
    a = ap.parse_args()
    bad = 0
    entries = {}
    with tempfile.TemporaryDirectory(prefix='manual-out-') as tmp:
        for job in JOBS:
            target = tmp if a.check else str(ROOT / 'docs')
            out = build(job, target)
            entries[job['lang']] = manifest_entry(job, out)
            if a.check:
                same = out.read_bytes() == (ROOT / job['out']).read_bytes()
                print(('IDENTICAL: ' if same else 'DIFFERS:   ') + job['out'])
                bad += not same
            else:
                print('wrote', job['out'], out.stat().st_size, 'bytes')
    text = json.dumps(entries, indent=2, sort_keys=True) + '\n'
    if a.check:
        same = MANIFEST.exists() and MANIFEST.read_text(encoding='utf-8') == text
        print(('IDENTICAL: ' if same else 'DIFFERS:   ') + 'docs/manual-pdf-sources.json')
        bad += not same
    else:
        MANIFEST.write_text(text, encoding='utf-8')
        print('wrote docs/manual-pdf-sources.json')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
