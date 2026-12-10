// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The playbook page (web/sim/playbook.*): its bilingual content, the controls it points at, the ids and files the
// page needs, its text escaping, and its colours. Run from the repo root: node tests/sim_playbook.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import * as data from '../web/sim/playbook_data.js';
import { esc, rich } from '../web/sim/playbook_text.js';
import { BTN, ENC, KEYS } from '../web/sim/controls.js';

const read = f => readFileSync(`web/sim/${f}`, 'utf8');
const JS = read('playbook.js'), HTML = read('playbook.html'), CSS = read('playbook.css');
const { CHAPTERS, WORKFLOW_STEPS, LEGENDS, CONTROL_INFO, tr } = data;
const CONTROLS = new Set([...BTN.map(b => b.label), ...ENC.map(e => e.label), 'MASTER']);

// every string in the module, with where it is; { de, en } objects counted as one text each
function walk(v, path, out) {
  if (typeof v === 'string') out.push({ path, text: v });
  else if (Array.isArray(v)) v.forEach((x, i) => walk(x, `${path}[${i}]`, out));
  else if (v && typeof v === 'object') {
    const keys = Object.keys(v);
    if (keys.length === 2 && keys.includes('de') && keys.includes('en')) { out.push({ path, pair: v }); return out; }
    for (const k of keys) walk(v[k], `${path}.${k}`, out);
  }
  return out;
}
const ALL = Object.entries(data).filter(([, v]) => typeof v !== 'function').flatMap(([k, v]) => walk(v, k, []));

test('every localised text has both languages, and long prose is translated', () => {
  const pairs = ALL.filter(x => x.pair);
  assert.ok(pairs.length > 300, `only ${pairs.length} texts`);
  for (const { path, pair } of pairs) assert.ok(pair.de.trim() && pair.en.trim(), `${path}: an empty language`);
  const prose = t => t.replace(/\*\*[^*]*\*\*|`[^`]*`/g, '').match(/[a-zäöüß]{4,}/g);   // words outside the firmware's marked names
  const same = pairs.filter(({ pair }) => pair.de === pair.en && pair.de.length > 40 && prose(pair.de)).map(x => x.path);
  assert.deepEqual(same, [], 'long texts that were not translated');
});

test('no markup but the three marks: no HTML tags, no entities, balanced marks, links only to https', () => {
  const texts = ALL.flatMap(x => (x.pair ? [{ path: x.path, text: x.pair.de }, { path: x.path, text: x.pair.en }] : [x]));
  for (const { path, text } of texts) {
    assert.doesNotMatch(text, /<\/?[a-z][^>]*>/i, `${path}: HTML in ${text}`);
    assert.doesNotMatch(text, /&(amp|lt|gt|quot|#\d+);/, `${path}: an entity in ${text}`);
    assert.equal((text.match(/\*\*/g) || []).length % 2, 0, `${path}: unbalanced ** in ${text}`);
    assert.equal((text.match(/`/g) || []).length % 2, 0, `${path}: unbalanced backtick in ${text}`);
    for (const m of text.matchAll(/\]\(([^)]*)\)/g)) assert.match(m[1], /^https:\/\/\S+$/, `${path}: link ${m[1]}`);
  }
});

test('the content is complete: chapters, steps, models, styles, symptoms, controls', () => {
  assert.equal(CHAPTERS.length, 7);
  assert.deepEqual(CHAPTERS.map(c => (WORKFLOW_STEPS[c.id] ?? []).length), [5, 6, 5, 7, 4, 4, 4]);
  assert.equal(data.SOUND_MODELS.length, 45);
  assert.equal(data.GRIND_STYLES.length, 23);
  assert.equal(data.TRACK_ROLES.length, 8);
  assert.equal(data.SYMPTOMS.length, 15);
  assert.equal(Object.keys(CONTROL_INFO).length, 22);
  const ids = Object.values(WORKFLOW_STEPS).flat().map(s => s.id);
  assert.equal(new Set(ids).size, ids.length, 'step ids are unique (progress is stored by id)');
  const banks = {};
  for (const m of data.SOUND_MODELS) banks[m.bank] = (banks[m.bank] ?? 0) + 1;
  assert.deepEqual(banks, { MD: 21, MODERN: 10, CLASSIC: 14 });
});

test('every control the playbook points at is on the panel, and each has an explanation', () => {
  for (const st of Object.values(WORKFLOW_STEPS).flat())
    for (const c of st.controls) assert.ok(CONTROLS.has(c), `${st.id}: ${c}`);
  for (const [k, g] of Object.entries(LEGENDS)) for (const c of g.controls) assert.ok(CONTROLS.has(c), `${k}: ${c}`);
  for (const c of CONTROLS) assert.ok(CONTROL_INFO[c], `no explanation for ${c}`);
  for (const k of Object.keys(CONTROL_INFO)) assert.ok(CONTROLS.has(k), `${k} is not a control`);
});

test('key legends fit the key caps: 16 white + 11 black keys, two lines of five characters at most', () => {
  assert.equal(KEYS.filter(k => !k.black).length, 16);
  assert.equal(KEYS.filter(k => k.black).length, 11);
  for (const [name, g] of Object.entries(LEGENDS)) {
    assert.equal(g.white.length, 16, `${name} white`);
    assert.equal(g.black.length, 11, `${name} black`);
    for (const label of [...g.white, ...g.black]) {
      const lines = label.split('|');
      assert.ok(lines.length <= 2 && lines.every(l => l.length <= 5), `${name}: "${label}"`);
    }
    for (const i of g.activeWhite) assert.ok(Number.isInteger(i) && i >= 0 && i < 16 && g.white[i], `${name}: white ${i} is lit but empty`);
    for (const i of g.activeBlack) assert.ok(Number.isInteger(i) && i >= 0 && i < 11 && g.black[i], `${name}: black ${i} is lit but empty`);
  }
  const sig = Object.values(LEGENDS).map(g => [...g.white, ...g.black].join('/'));
  assert.equal(new Set(sig).size, sig.length, 'a layer that prints the same caps as another is a copy');
});

test('legend names used by steps, cards and the page exist', () => {
  const used = new Set([...Object.values(WORKFLOW_STEPS).flat().map(s => s.legend), ...data.LIVE_CARDS.map(c => c.legend)]);
  for (const m of JS.match(/DEFAULT_LEGEND = \{([^}]*)\}/)[1].matchAll(/'([a-z]+)'/g)) used.add(m[1]);
  for (const k of ['seqhold', 'grind']) used.add(k);                  // the step tools button and the styles explorer
  for (const k of used) assert.ok(LEGENDS[k], `no legend ${k}`);
});

test('tr picks the language, falls back to English, and leaves plain strings alone', () => {
  assert.equal(tr({ de: 'a', en: 'b' }, 'de'), 'a');
  assert.equal(tr({ de: 'a', en: 'b' }, 'en'), 'b');
  assert.equal(tr({ de: 'a', en: 'b' }, 'fr'), 'b');
  assert.equal(tr('KICK', 'de'), 'KICK');
});

test('text is escaped before the marks apply: a string cannot add markup, a link is https only', () => {
  assert.equal(esc('<a href="x">&\''), '&lt;a href=&quot;x&quot;&gt;&amp;&#39;');
  assert.equal(rich('**a** `b` [c](https://d.e/f?g=1&h=2)'),
    '<b>a</b> <code>b</code> <a href="https://d.e/f?g=1&amp;h=2" target="_blank" rel="noopener">c</a>');
  assert.doesNotMatch(rich('<img src=x onerror=alert(1)>'), /<img/);
  assert.doesNotMatch(rich('[x](javascript:alert(1))'), /<a /);
  assert.doesNotMatch(rich('[x](http://insecure.example)'), /<a /);
  assert.equal(rich('a\nb'), 'a<br>b');
  assert.equal(rich('git checkout x && y'), 'git checkout x &amp;&amp; y');
});

test('the page: every id the script reads is in the HTML, every text key and file exists', () => {
  const ids = new Set([...HTML.matchAll(/\bid="([^"]+)"/g), ...JS.matchAll(/\bid="([\w-]+)"/g)].map(m => m[1]));   // (the script makes a few)
  for (const m of JS.matchAll(/\$\('([^']+)'\)/g)) assert.ok(ids.has(m[1]), `playbook.js reads #${m[1]}, playbook.html has none`);
  const table = JS.slice(JS.indexOf('const UI = {'), JS.indexOf('const SEV_MARK'));
  const keys = new Set([...table.matchAll(/(?:^\s*|, )'([\w.]+)': L\(/gm)].map(m => m[1]));
  assert.equal(keys.size, (table.match(/': L\(/g) || []).length, 'every entry of the text table was read');
  for (const m of HTML.matchAll(/data-i18n="([^"]+)"/g)) assert.ok(keys.has(m[1]), `no text for ${m[1]}`);
  for (const m of JS.matchAll(/\bt\('([\w.]+)'/g)) assert.ok(keys.has(m[1]), `playbook.js says t('${m[1]}'), the table has no such text`);
  for (const m of JS.matchAll(/setNote\('([\w.]+)'/g)) assert.ok(keys.has(m[1]), `setNote('${m[1]}')`);
  const files = [...JS.matchAll(/from '\.\/([\w.]+)'/g), ...HTML.matchAll(/(?:href|src)="([\w.]+\.(?:css|js))"/g)];
  assert.ok(files.length >= 8);
  for (const [, f] of files) assert.ok(existsSync(`web/sim/${f}`), `missing ${f}`);
  assert.match(HTML, /<link rel="stylesheet" href="sim\.css">\s*<link rel="stylesheet" href="playbook\.css">/);
  assert.match(HTML, /<script type="module" src="playbook\.js"><\/script>/);
});

test('the panel is the real firmware: a worklet from the same wasm, and no saved flash', () => {
  assert.match(JS, /addModule\('worklet\.js'\)/);
  assert.match(JS, /fetch\('fm1sim\.wasm'\)/);
  assert.match(JS, /processorOptions: \{ wasm, sectors: \[\] \}/, 'the playbook never reads or writes the simulator\'s saves');
  assert.doesNotMatch(JS, /indexedDB|FlashStore|store\.js/, 'no flash storage here');
});

test('the pages link each other, and the editor link becomes the bundled one when the site is made', () => {
  assert.match(read('index.html'), /<a href="playbook\.html">Playbook<\/a>/);
  assert.match(HTML, /href="index\.html"/);
  assert.match(HTML, /href="https:\/\/dafum\.github\.io\/grind-machine\/webapp\/editor\/"/);
  assert.match(readFileSync('web/make_site.py', 'utf8'), /for name in \("index\.html", "playbook\.html"\)/);
});

test('the playbook is the screen\'s monochrome: every colour in playbook.css is a grey', () => {
  const css = CSS.replace(/\/\*[\s\S]*?\*\//g, '');
  const hues = [];
  for (const [m, h] of css.matchAll(/#([0-9a-f]{3}|[0-9a-f]{6})\b/gi)) {
    const v = h.length === 3 ? [...h].map(c => c + c) : h.match(/../g);
    if (new Set(v.map(x => x.toLowerCase())).size > 1) hues.push(m);
  }
  for (const [m, r, g, b] of css.matchAll(/rgba?\((\d+),\s*(\d+),\s*(\d+)/g)) if (r !== g || g !== b) hues.push(m);
  assert.deepEqual(hues, []);
  assert.equal((css.match(/\{/g) || []).length, (css.match(/\}/g) || []).length, 'braces balance');
});

test('a release during start-up is queued with its press; Escape ends the power-on scene at once', () => {
  assert.match(JS, /if \(node && pending\.length === 0\) node\.port\.postMessage\(m\);\n\s*else if \(node \|\| powerBusy \|\| \(!failed && wake\)\)/, 'input queues in order behind the start-up queue');
  const app = readFileSync('web/sim/app.js', 'utf8');
  assert.match(app, /bootPreview\.cancel\(\);\s*intro = null;/, 'cancelBoot clears the intro, or the live frames stay held');
});

test('the fault remedy for a missing GRIND tab keeps the hardware warning and the install guide', () => {
  const fix = data.SYMPTOMS.find(s => /GRIND/.test(tr(s.msg, 'en')) && /editor/i.test(tr(s.msg, 'en'))).fix;
  for (const lang of ['de', 'en']) {
    assert.match(fix[lang], /not qualified|nicht qualifiziert/);
    assert.match(fix[lang], /\.21/);
    assert.match(fix[lang], /GRIND_INSTALL\.md\)/);
  }
});

test('review fixes: link destinations are opaque, card titles are localised, state and focus are guarded', () => {
  assert.equal(rich('[x](https://example.com/a**b**)'), '<a href="https://example.com/a**b**" target="_blank" rel="noopener">x</a>');
  assert.equal(rich('[**b** `c`](https://d.e/f)'), '<a href="https://d.e/f" target="_blank" rel="noopener"><b>b</b> <code>c</code></a>');
  for (const card of [...data.LIVE_CARDS, ...data.LOCK_COMPARE, ...data.SLOT_VS_VAR.cards, ...data.GRIND_PARAMS.cards]) {
    if (typeof card.title !== 'string') continue;
    assert.doesNotMatch(card.title, /\b(halten|und|der|die|das|Schritt)\b/, `${card.title}: German in a plain string`);
  }
  assert.doesNotMatch(JS, /esc\(c\.title\)/, 'a title may be a { de, en } pair');
  assert.match(JS, /if \(v && typeof v === 'object'\) saved = v;/, 'a saved null must not stop the page');
  assert.doesNotMatch(JS, /addEventListener\('focus', \(\) => \{ hovered/, 'keyboard focus is not pointer hover');
  assert.match(JS, /function swap\(name, html\)/);
  assert.doesNotMatch(JS, /pb-(kbd|pin)'\)\.addEventListener\('click'.*renderAll/, 'pin and keyboard keep the step lab running');
  assert.match(JS, /if \(c\.state !== 'running'\) return;/, 'the step lab waits while its clock is paused');
});

test("the step count in the docs is the content's", () => {
  const total = Object.values(WORKFLOW_STEPS).flat().length;
  assert.equal(total, 35);
  assert.match(readFileSync('docs/SIMULATOR.md', 'utf8'), new RegExp(`seven chapters, ${total} steps`));
  assert.match(readFileSync('docs/GRIND-MACHINE-User-Manual-EN.md', 'utf8'), new RegExp(`seven chapters with ${total} steps`));
  assert.match(readFileSync('docs/GRIND-MACHINE-Benutzerhandbuch-DE.md', 'utf8'), new RegExp(`sieben Kapiteln mit ${total} Bedienschritten`));
});

test('keyboard: panel buttons are focusable and hold, Space on a page button stays native, power-off stops the scene', () => {
  assert.match(JS, /el\.tabIndex = 0;\s*\/\/ reachable by keyboard/);
  assert.match(JS, /activeKeys\.get\(e\.code\)/, 'a key up releases what its key down pressed, wherever the focus is now');
  assert.match(JS, /press\(own\.dataset\.ctl, 'focus'\)/);
  assert.match(JS, /if \(e\.shiftKey\) toggleLatch\(own\.dataset\.ctl\)/);
  assert.match(JS, /if \(k && held\.holds\(k\.ctl, 'kbd'\)\) \{ e\.preventDefault\(\)/, 'keyup only claims a key that owns a control');
  assert.match(readFileSync('web/sim/app.js', 'utf8'), /if \(poweredOff\) \{ releaseAll\(\); cancelBoot\(\);/);
});

// the shared scene lasts 1,000 ms (GM_BOOT_DURATION_MS): both pages play it at the firmware's pace, end it 50 ms after it was held,
// and the 3 s fallback only covers a load that never finished, not a scene that is already on screen
test('the playbook and the simulator end the boot scene alike: 1,000 ms, the fallback only before the scene owns the screen', () => {
  for (const [name, src] of [['playbook.js', JS], ['app.js', read('app.js')]]) {
    assert.match(src, /const BOOT_SLOW = 1;/, `${name}: the scene is played at the firmware's pace`);
    const tick = src.match(/function introTick\(now, owns\) \{[\s\S]*?\n\}/)[0];
    assert.match(tick, /now - intro\.t0 >= 1000 \* BOOT_SLOW \+ 50/, `${name}: the end is the scene's one second`);
    assert.match(tick, /intro\.t0 === null && now - intro\.start > 3000/, `${name}: the fallback does not cut a scene that has started`);
  }
});
