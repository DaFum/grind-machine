// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The installer page's selection logic (web/index_pkg.html) on a fake DOM, downloads, MIDI permission and updater (WEB01/R02):
//   node tests/installer_page.mjs   (INSTALLER_HTML=path to check another copy)
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const HTML = readFileSync(process.env.INSTALLER_HTML || 'web/index_pkg.html', 'utf8');
const SCRIPT = HTML.match(/<script type="module">([\s\S]*?)<\/script>/)[1];
const META = { version: '1.0', product: 'FM-1_900', pkg: 'std.fwsc',
  variants: [{ id: 'std', version: '1.0', pkg: 'std.fwsc' }, { id: 'ble', version: '1.0+ble', pkg: 'ble.fwsc' }] };

function rig({ checked = 'std', productOfBytes = () => 'FM-1_900' } = {}) {
  const downloads = [];                                  // { url, resolve, reject }
  const installs = [], counts = [], midiAsks = [];
  const el = (extra = {}) => ({ disabled: false, hidden: false, textContent: '', value: 0, dataset: {}, listeners: {}, addEventListener(t, f) { (this.listeners[t] ??= []).push(f); }, ...extra });
  const els = { status: el(), log: el(), go: el({ disabled: true }), bar: el(), variants: el(), counted: el() };
  const radios = ['std', 'ble'].map((id) => el({ value: id, checked: id === checked }));
  const document = {
    documentElement: {}, getElementById: (id) => els[id],
    querySelectorAll: (q) => q === 'input[name="variant"]' ? radios : [],
    querySelector: (q) => q.includes(':checked') ? radios.find((r) => r.checked) ?? null : null,
  };
  let permission;
  const sandbox = {
    document, console, Uint8Array, Promise,
    window: { addEventListener() {} },
    navigator: { requestMIDIAccess: (o) => { midiAsks.push(o); return new Promise((res, rej) => { permission = { res, rej }; }); } },
    fetch: (url) => new Promise((resolve, reject) => downloads.push({ url, resolve, reject })),
    t: undefined,
  };
  // the library the build inlines (/*LIB*/), reduced to what the page logic touches
  const LIB = `
    const productOf = (pkg) => globalThis.__productOf(pkg);
    const logicalImage = (pkg) => ({ image: Array.from(pkg) });
    class Updater { constructor(midi, log) { this.midi = midi; }
      async find() { return null; }
      async install(image, product, step) { globalThis.__installs.push({ image, product }); step('done'); }
      async resume(image, step, product) { globalThis.__installs.push({ image, product, resumed: true }); return true; } }
    const countInstall = (v) => globalThis.__counts.push(v);
    const loadPageCounter = () => {}; const counterOn = () => false;`;
  sandbox.__productOf = productOfBytes; sandbox.__installs = installs; sandbox.__counts = counts;
  const ctx = vm.createContext(sandbox);
  vm.runInContext(SCRIPT.replace('/*LIB*/', LIB).replace('/*META*/', JSON.stringify(META)), ctx);
  const body = (n) => ({ ok: true, status: 200, arrayBuffer: async () => new Uint8Array([n]).buffer });
  const flush = async () => { for (let i = 0; i < 20; i++) await Promise.resolve(); };
  return {
    els, radios, downloads, installs, counts, midiAsks, flush,
    finish: async (i, n) => { downloads[i].resolve(body(n)); await flush(); },
    choose: (id) => { radios.forEach((r) => { r.checked = r.value === id; }); const r = radios.find((x) => x.value === id); for (const f of r.listeners.change ?? []) f({}); },
    click: async () => { for (const f of els.go.listeners.click ?? []) f({}); await flush(); },
    allow: async () => { permission.res({}); await flush(); },
    deny: async () => { permission.rej(new Error('no')); await flush(); },
  };
}

test('startup: the page loads the variant it shows, locks the choice while it loads and enables Install only on a verified image', async () => {
  const r = rig({ checked: 'ble' });
  assert.equal(r.downloads[0].url, 'ble.fwsc', 'the shown variant is the one fetched');
  assert.ok(r.els.go.disabled && r.radios.every((x) => x.disabled), 'locked while loading');
  await r.finish(0, 7);
  assert.ok(!r.els.go.disabled && r.radios.every((x) => !x.disabled));
  await r.click(); await r.allow();
  assert.deepEqual(r.installs.map((i) => [i.image.image[0], i.product]), [[7, 'FM-1_900']]);
  assert.deepEqual(r.counts, ['1.0+ble'], 'the count carries the installed variant');
});

test('a variant change while loading cannot publish the wrong image: a late response of the old choice is ignored', async () => {
  const r = rig();
  // the controls are locked at startup, but a change event may still arrive (assistive input, a restored form): the newest choice wins
  r.choose('ble');
  assert.equal(r.downloads.length, 2);
  await r.finish(1, 22);                                 // the newer choice completes first
  await r.finish(0, 11);                                 // the older one arrives late
  assert.ok(!r.els.go.disabled);
  await r.click(); await r.allow();
  assert.deepEqual(r.installs.map((i) => i.image.image[0]), [22], 'the late std response did not overwrite the ble choice');
  assert.deepEqual(r.counts, ['1.0+ble']);
});

test('the permission prompt keeps its selection: a change meanwhile cannot swap the bytes, and controls are locked at once', async () => {
  const r = rig();
  await r.finish(0, 5);
  await r.click();                                       // the prompt is open
  assert.ok(r.els.go.disabled && r.radios.every((x) => x.disabled), 'locked synchronously, before the prompt resolves');
  assert.equal(r.midiAsks.length, 1);
  r.choose('ble');                                       // an input that slipped through the disabled radios
  await r.allow();
  assert.deepEqual(r.installs.map((i) => i.image.image[0]), [5], 'the bytes are the verified std image the user saw');
  assert.deepEqual(r.counts, ['1.0']);
});

test('permission denied: Install can be retried; a second click while the prompt is open starts nothing', async () => {
  const r = rig();
  await r.finish(0, 5);
  await r.click(); await r.click();
  assert.equal(r.midiAsks.length, 1, 'one prompt');
  await r.deny();
  assert.ok(!r.els.go.disabled && r.radios.every((x) => !x.disabled), 'retry possible');
  await r.click(); await r.allow();
  assert.equal(r.installs.length, 1);
});

test('failed verification disables Install and keeps the choice open; a later good choice installs', async () => {
  let bad = true;
  const r = rig({ productOfBytes: () => bad ? 'FM-1_901' : 'FM-1_900' });
  await r.finish(0, 1);
  assert.ok(r.els.go.disabled, 'a package of another product is not installable');
  assert.ok(r.radios.every((x) => !x.disabled), 'the choice stays available');
  bad = false;
  r.choose('ble');
  await r.finish(1, 9);
  assert.ok(!r.els.go.disabled);
  await r.click(); await r.allow();
  assert.deepEqual(r.installs.map((i) => i.image.image[0]), [9]);
});

test('a failed download leaves no ready selection (Install off) and the old image is not reused', async () => {
  const r = rig();
  await r.finish(0, 3);
  r.choose('ble');
  assert.ok(r.els.go.disabled, 'the old selection is void as soon as a new one is requested');
  r.downloads[1].reject(new Error('offline'));
  await r.flush();
  assert.ok(r.els.go.disabled && r.radios.every((x) => !x.disabled));
  assert.match(r.els.status.textContent, /Could not load the firmware: offline/);
});

test('TALON-80-03: a competing download completing while the permission prompt is open cannot unlock Install or start a second install', async () => {
  const r = rig();
  await r.finish(0, 5);
  await r.click();                                       // the permission prompt is open
  r.choose('ble');                                       // a change slips through the disabled radios and starts a download ...
  assert.equal(r.downloads.length, 1, 'no second download starts while the install operation is pending');
  await r.flush();
  assert.ok(r.els.go.disabled && r.radios.every((x) => x.disabled), 'controls stay locked');
  await r.click();                                       // ... and Install cannot be clicked again
  assert.equal(r.midiAsks.length, 1, 'no second permission request');
  assert.ok(r.radios.find((x) => x.value === 'std').checked, 'the displayed choice is still the installing one');
  await r.allow();
  assert.deepEqual(r.installs.map((i) => i.image.image[0]), [5], 'exactly one updater ran, with the verified image');
  assert.deepEqual(r.counts, ['1.0']);
  assert.ok(!r.els.go.disabled && r.radios.every((x) => !x.disabled), 'unlocked only when the operation is over');
});
