// SPDX-License-Identifier: GPL-3.0-only
// Prints one HTML file to an A4 PDF with Chromium (Playwright). Called by tools/build_manual_pdf.py:
//   node print.js IN.html OUT.pdf "left footer" "right header"
const { chromium } = require('playwright');
const path = require('path');
const [html, out, foot, hdr] = process.argv.slice(2);
const tpl = (l, r) => `<div style="font:7pt DejaVu Sans;width:100%;padding:0 16mm;color:#0b4f5c;display:flex;justify-content:space-between"><span>${l}</span><span>${r}</span></div>`;
(async () => {
  const b = await chromium.launch(process.env.GRIND_CHROMIUM ? { executablePath: process.env.GRIND_CHROMIUM } : {});
  const pg = await b.newPage();
  await pg.goto('file://' + path.resolve(html));
  await pg.waitForLoadState('load');
  await pg.pdf({ path: out, format: 'A4', printBackground: true, displayHeaderFooter: true,
    headerTemplate: tpl('GRIND MACHINE', hdr),
    footerTemplate: tpl(foot, '<span class="pageNumber"></span> / <span class="totalPages"></span>'),
    margin: { top: '18mm', bottom: '18mm', left: '16mm', right: '16mm' } });
  await b.close();
})();
