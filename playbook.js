// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The playbook page (playbook.html): the simulator's panel and screen (the firmware as wasm, worklet.js) beside the
// step-by-step workflows, in German and English. A step can show where to press (a pulsing outline on the real
// controls), print a key legend on the 27 keys, and say what the screen should show. The content is playbook_data.js.
// The panel code follows app.js (pointer, keyboard, encoders, frames); nothing is saved in this browser but the
// checklist, the language and the page's own switches: the firmware here boots from the demos each visit.
import { BTN, ENC, KEYS, B, HeldSet, keyEvent, contextMenuLatches } from './controls.js?v=cf9263d7eb';
import { LAYOUTS, DECO_CLASS } from './layout.js?v=cf9263d7eb';
import { needsResume, playbackSession } from './audio.js?v=cf9263d7eb';
import { esc, rich } from './playbook_text.js?v=cf9263d7eb';
import { parseReel } from './reel.js?v=cf9263d7eb';
import { Fm1Sim } from './engine.js?v=cf9263d7eb';
import { createBootPreview } from './boot-preview.js?v=cf9263d7eb';
import {
  CHAPTERS, WORKFLOW_STEPS, LEGENDS, CONTROL_INFO, GRIND_STYLES, TRACK_ROLES, SOUND_MODELS, SYMPTOMS, GRIND_PARAMS,
  STEP_TOOLS, LOCK_COMPARE, LIVE_CARDS, SLOT_VS_VAR, MEMORY, HW_NOTE, PRACTICE, INTRO, RULES, tr,
} from './playbook_data.js?v=cf9263d7eb';

const $ = id => document.getElementById(id);
const L = (de, en) => ({ de, en });
const store = {
  get(k) { try { return localStorage.getItem(k); } catch { return null; } },
  set(k, v) { try { localStorage.setItem(k, v); } catch { /* storage blocked: the page still works */ } },
};

// ---- the page's own words (the content is in playbook_data.js)
const UI = {
  'nav.sim': L('Simulator', 'Simulator'), 'nav.editor': L('Editor', 'Editor'), 'nav.install': L('Installieren', 'Install'),
  'foot.sim': L('Simulator', 'Simulator'), 'foot.editor': L('USB-Editor', 'USB editor'),
  'foot.manual': L('Handbuch', 'Manual'),
  'foot.manual.href': L('https://github.com/DaFum/grind-machine/blob/main/docs/GRIND-MACHINE-Benutzerhandbuch-DE.md', 'https://github.com/DaFum/grind-machine/blob/main/docs/GRIND-MACHINE-User-Manual-EN.md'), 'foot.source': L('Quellcode (GPL-3.0)', 'Source (GPL-3.0)'),
  'foot.text': L('GRIND MACHINE Playbook für den M-VAVE FM-1 · Firmware-Basis: Preview .21 (ce2b278, Firmware-Tree 92ec554); Build-Commit: Release-Notes · Quellen: Benutzerhandbuch, Quick Start, Sequencer, Playing, Projects, Sounds, Web-Editor, GRIND_INSTALL, RECOVERY.',
    'GRIND MACHINE playbook for the M-VAVE FM-1 · Firmware baseline: Preview .21 (ce2b278, firmware tree 92ec554); build commit: release notes · Sources: user manual, quick start, sequencer, playing, projects, sounds, web editor, GRIND_INSTALL, RECOVERY.'),
  'power.label': L('Einschalten', 'Power'),
  'power.idle': L('Schalter umlegen oder ein Bedienelement drücken, um den FM-1 zu starten.', 'Flip the switch or press a control to start the FM-1.'),
  'power.starting': L('Startet …', 'Starting…'),
  'power.on': L('Läuft: echte Firmware, nichts wird gespeichert.', 'Running: real firmware, nothing is saved.'),
  'power.off': L('Ausgeschaltet.', 'Switched off.'),
  'power.noworklet': L('Dieser Browser hat kein AudioWorklet. Nutze ein aktuelles Chrome, Firefox oder Safari.', 'This browser has no AudioWorklet. Use a current Chrome, Firefox or Safari.'),
  'power.stopped': L('Ton gestoppt. Tippe auf das Panel, um ihn wieder zu starten.', 'Sound stopped. Tap the panel to start it again.'),
  'power.rate': L('Audio läuft hier mit {n} Hz, nicht 44100 Hz: Tonhöhe und Tempo weichen ab.', 'Audio runs at {n} Hz here, not 44100 Hz: pitch and tempo are off.'),
  'power.fail': L('Die Firmware konnte nicht starten: {m}', 'The firmware failed to start: {m}'),
  'bar.kbd': L('Tastatur: {s}', 'Keyboard: {s}'), 'on': L('an', 'on'), 'off': L('aus', 'off'),
  'bar.pin': L('Panel anheften: {s}', 'Pin panel: {s}'), 'bar.release': L('Alles loslassen', 'Release all'),
  'legend.lead': L('Tasten-Legende:', 'Key legend:'), 'legend.off': L('AUS', 'OFF'),
  'inspect.idle': L('Fahre über ein Bedienelement, um zu sehen, was es tut. Umrandete Elemente zeigen, wo du drückst.', 'Point at a control to see what it does. Outlined controls show where to press.'),
  'inspect.key': L('Taste {n}: {l}', 'Key {n}: {l}'), 'inspect.nokey': L('keine Funktion in dieser Legende', 'no function in this legend'),
  'inspect.focus': L('Workflow-Fokus: {s}', 'Workflow focus: {s}'),
  'screen.tag': L('Display zeigt:', 'Screen shows:'),
  'chap.title': L('Workflows (7 Kapitel)', 'Workflows (7 chapters)'),
  'progress.reset': L('Checklisten zurücksetzen', 'Reset checklists'), 'toast.reset': L('Alle Checklisten wurden zurückgesetzt.', 'All checklists were reset.'),
  'step.label': L('SCHRITT', 'STEP'), 'step.show': L('Auf Panel zeigen', 'Show on panel'), 'step.check': L('Schritt abhaken', 'Mark step done'),
  'step.controls': L('Bedienelemente:', 'Controls:'),
  'chapter.kicker': L('KAPITEL', 'CHAPTER'), 'chapter.sources': L('Quellen:', 'Sources:'),
  'chapter.status': L('{d} / {t} Schritte', '{d} / {t} steps'), 'chapter.next': L('Weiter →', 'Next →'),
  'roles.title': L('GRIND Rollen-Kit (T1–T8) & Parameter-Referenz', 'GRIND role kit (T1–T8) & parameter reference'),
  'styles.title': L('Die 22+1 GRIND-Stile (interaktive Übersicht)', 'The 22+1 GRIND styles (interactive overview)'),
  'styles.toast': L('Stil {c} ({n}) am Panel markiert.', 'Style {c} ({n}) marked on the panel.'),
  'styles.screen': L('KNOB 1: STYLE · KNOB 2–4: AGGR / DENS / CHAOS', 'KNOB 1: STYLE · KNOBS 2–4: AGGR / DENS / CHAOS'),
  'lab.title': L('Interaktives Step-Labor: PROB · RATCH · ACCENT · NUDGE', 'Interactive step lab: PROB · RATCH · ACCENT · NUDGE'),
  'lab.sub': L('Klicke einen Step an, verändere die 4 FM-1-Regler und höre den Unterschied direkt im Browser (reine Web-Audio-Synthese).', 'Click a step, change the four FM-1 knobs and hear the difference right in the browser (pure Web Audio synthesis).'),
  'lab.play': L('▶ LAB STARTEN (135 BPM)', '▶ PLAY LAB (135 BPM)'), 'lab.stop': L('■ LAB STOPPEN', '■ STOP LAB'),
  'lab.accon': L('ACCENT AKTIV', 'ACCENT ON'), 'lab.accoff': L('NORMAL', 'NORMAL'), 'lab.noaudio': L('Web Audio wird in diesem Browser nicht unterstützt.', 'Web Audio is not supported in this browser.'),
  'models.title': L('Alle 45 Drum- & Synth-Modelle (MD · MODERN · CLASSIC)', 'All 45 drum & synth models (MD · MODERN · CLASSIC)'),
  'models.sub': L('EDIT → SOUND 1/3 → KNOB 1 (MODEL). Hinweis: Maximal 2 ACID-Spuren pro Projekt.', 'EDIT → SOUND 1/3 → KNOB 1 (MODEL). Note: at most 2 ACID tracks per project.'),
  'models.search': L('Suche (z. B. Snare, FM, 909) …', 'Search (e.g. snare, FM, 909) …'), 'models.none': L('Keine Sound-Modelle für diese Suche gefunden.', 'No sound models match this search.'),
  'tools.title': L('Step-Tools Referenz (SEQ 0,4 s halten)', 'Step tools reference (hold SEQ 0.4 s)'), 'tools.show': L('Legende am Panel zeigen', 'Show legend on the panel'),
  'lock.title': L('P-Locks vs. MOTION vs. KEEP: die Unterschiede', 'P-locks vs. MOTION vs. KEEP: the differences'),
  'live.title': L('Live-Performance Schnellzugriff (Panel-Ansicht mit einem Klick)', 'Live performance quick access (one-click panel view)'),
  'slotvar.title': L('Slot-Wechsel vs. Variations-Wechsel: Was bleibt erhalten?', 'Slot change vs. variation change: what is kept?'),
  'song.title': L('Interaktiver SONG-Chain Planer (bis zu 16 Zeilen)', 'Interactive SONG chain planner (up to 16 rows)'),
  'song.sub': L('Plane deine FM-1 Song-Struktur vorab (Slots A–D, REPS x1–x16, LOOP). Jede Zeile spielt Variation 1 ihres Slots.', 'Plan your FM-1 song structure ahead (slots A–D, REPS x1–x16, LOOP). Each row plays variation 1 of its slot.'),
  'song.row': L('ZEILE', 'ROW'), 'song.add': L('+ ZEILE', '+ ROW'), 'song.chain': L('KETTE:', 'CHAIN:'),
  'song.sum': L('{n}/16 Zeilen · Gesamt: {t} Durchläufe', '{n}/16 rows · total: {t} passes'),
  'song.max': L('Maximal 16 Song-Zeilen am FM-1 möglich!', 'The FM-1 holds at most 16 song rows!'),
  'song.min': L('Mindestens eine Zeile erforderlich (oder CLEAR SONG).', 'At least one row is required (or CLEAR SONG).'),
  'memory.title': L('Speicher-Architektur & Sample-Budgets am FM-1', 'Memory architecture & sample budgets on the FM-1'),
  'diag.title': L('Interaktiver Fehler-Diagnose-Assistent', 'Interactive fault diagnosis assistant'),
  'diag.sub': L('Klicke die Display-Meldung oder das Symptom an, das dein FM-1 gerade zeigt:', 'Click the screen message or symptom your FM-1 is showing:'),
  'sev.danger': L('KRITISCH / RECOVERY', 'CRITICAL / RECOVERY'), 'sev.warn': L('WARNUNG', 'WARNING'), 'sev.info': L('HINWEIS', 'NOTE'),
  'diag.cause': L('Wahrscheinliche Ursache', 'Probable cause'), 'diag.check': L('Prüfung', 'Check'), 'diag.fix': L('Sofort-Abhilfe', 'Immediate remedy'),
};
const SEV_MARK = { danger: '!!', warn: '! ', info: 'i ' };

// ---- state
const KEY = 'grind_machine_playbook_v2';
const wide = window.matchMedia('(min-width: 1000px) and (min-height: 640px)');
const S = {
  lang: 'en', chapter: CHAPTERS[0].id, done: {}, pin: true, kbd: true,
  legend: null, highlight: [], caption: null, inspect: null,
  styleFilter: 'ALL', bank: 'ALL', search: '', symptom: 0,
  song: { rows: [{ slot: 'A', reps: 2 }, { slot: 'B', reps: 1 }, { slot: 'A', reps: 2 }, { slot: 'C', reps: 1 }], loop: true },
  lab: {
    playing: false, bpm: 135, cur: -1, timer: null, sel: 6,
    steps: [[1, 1, 100, 1, 0], [0, 0, 100, 1, 0], [1, 0, 75, 1, 0], [0, 0, 100, 1, 0], [1, 1, 100, 1, 0], [0, 0, 100, 1, 0],
      [1, 0, 100, 3, 15], [0, 0, 100, 1, 0]].map(([on, acc, prob, ratch, nudge]) => ({ on: !!on, acc: !!acc, prob, ratch, nudge })),
  },
};
const t = (key, vars) => {
  let s = tr(UI[key], S.lang);
  if (vars) for (const [k, v] of Object.entries(vars)) s = s.replaceAll(`{${k}}`, v);
  return s;
};
const T = v => tr(v, S.lang);
function loadState() {
  const qs = new URLSearchParams(location.search).get('lang');
  let saved = {};
  try { const v = JSON.parse(store.get(KEY) || '{}'); if (v && typeof v === 'object') saved = v; } catch { /* a damaged save: start fresh */ }
  if (saved.done && typeof saved.done === 'object') S.done = saved.done;
  if (CHAPTERS.some(c => c.id === saved.chapter)) S.chapter = saved.chapter;
  if (typeof saved.pin === 'boolean') S.pin = saved.pin;
  if (typeof saved.kbd === 'boolean') S.kbd = saved.kbd;
  const hash = location.hash.slice(1);
  if (CHAPTERS.some(c => c.id === hash)) S.chapter = hash;
  const nav = (navigator.language || 'en').toLowerCase().startsWith('de') ? 'de' : 'en';
  S.lang = ['de', 'en'].includes(qs) ? qs : ['de', 'en'].includes(saved.lang) ? saved.lang : nav;
}
function keepLangInUrl() {                           // ?lang= wins on load: a copied link keeps the language
  try {
    const u = new URL(location.href);
    u.searchParams.set('lang', S.lang);
    history.replaceState(null, '', u);
  } catch { /* sandboxed: no URL update */ }
}
function saveState() {
  store.set(KEY, JSON.stringify({ lang: S.lang, chapter: S.chapter, done: S.done, pin: S.pin, kbd: S.kbd }));
}

// ---- text (playbook_text.js: the data's inline marks, escaped)
const R = v => rich(T(v));
let toastTimer = 0;
function toast(msg) {
  const box = $('pb-toast');
  const d = document.createElement('div');
  d.textContent = msg;
  box.replaceChildren(d);
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => d.remove(), 2800);
}

// ---- the panel
const device = $('device'), fit = $('fit'), host = $('pb-host'), stage = $('pb-stage');
const note = $('pb-note');
const els = { deco: {}, ctl: {}, enc: {}, lbl: {}, leg: {}, power: $('pb-power') };
const lcd = document.createElement('canvas');
lcd.width = lcd.height = 240;
lcd.className = 'lcd';
lcd.setAttribute('aria-label', 'screen');
const lcdCtx = lcd.getContext('2d');
lcdCtx.fillStyle = '#000';
lcdCtx.fillRect(0, 0, 240, 240);
const WHITE = KEYS.filter(k => !k.black), BLACK = KEYS.filter(k => k.black);

function build() {
  for (const name of Object.keys(DECO_CLASS)) {
    const d = document.createElement('div');
    d.className = DECO_CLASS[name];
    device.append(d);
    els.deco[name] = d;
  }
  device.append(lcd);
  BTN.forEach((b, id) => {
    const el = document.createElement('div');
    el.className = 'btn';
    el.dataset.ctl = `btn:${id}`;
    el.dataset.name = b.label;
    el.tabIndex = 0;                                   // reachable by keyboard: Space or Enter presses, Shift + either holds
    el.setAttribute('role', 'button');
    el.setAttribute('aria-label', b.label);
    el.innerHTML = b.label === 'PLAY' ? '<span class="two">PLAY<br>STOP</span>' : `<span>${b.label}</span>`;
    device.append(el);
    els.ctl[`btn:${id}`] = el;
  });
  KEYS.forEach(k => {
    const el = document.createElement('div');
    el.className = `key${k.black ? ' black' : ''}`;
    el.dataset.ctl = `key:${k.n}`;
    el.dataset.name = k.name;
    el.setAttribute('role', 'button');
    el.setAttribute('aria-label', k.name);
    el.innerHTML = '<span class="stripe"></span><span class="pb-leg"></span>';
    device.append(el);
    els.ctl[`key:${k.n}`] = el;
    els.leg[k.n] = el.querySelector('.pb-leg');
  });
  [...ENC.map((e, i) => [String(i), e.label]), ['master', 'MASTER']].forEach(([id, label]) => {
    const el = document.createElement('div');
    el.className = `enc${id === 'master' ? ' master' : ''}`;
    el.tabIndex = 0;
    el.dataset.name = label;
    el.dataset.enc = id;
    el.setAttribute('role', 'slider');
    el.setAttribute('aria-label', label);
    el.innerHTML = '<span class="skirt"></span><span class="cap"></span>';
    device.append(el);
    els.enc[id] = el;
    const l = document.createElement('div');
    l.className = 'lbl';
    l.textContent = label;
    device.append(l);
    els.lbl[id] = l;
  });
}
const place = (el, [x, y, w, h]) => {
  el.style.left = `${x}px`; el.style.top = `${y}px`; el.style.width = `${w}px`; el.style.height = `${h}px`;
};
let layoutName = '';
function relayout() {
  const phone = window.innerWidth < 700 && window.innerHeight > window.innerWidth;
  const name = phone ? 'portrait' : 'landscape', G = LAYOUTS[name];
  if (name !== layoutName) {
    layoutName = name;
    for (const [n, el] of Object.entries(els.deco)) {
      el.hidden = !G.deco[n];
      if (G.deco[n]) place(el, G.deco[n]);
    }
    place(lcd, G.lcd);
    for (const [ctl, b] of Object.entries(G.ctl)) place(els.ctl[ctl], b);
    for (const [id, b] of Object.entries(G.enc)) {
      place(els.enc[id], b);
      place(els.lbl[id], [b[0] - 30, b[1] - 20, b[2] + 60, 14]);
    }
    device.style.width = `${G.W}px`;
    device.style.height = `${G.H}px`;
  }
  const pinned = isPinned();
  stage.classList.toggle('free', !pinned);
  const maxH = pinned ? window.innerHeight * 0.42 : window.innerHeight * 0.85;
  const scale = Math.max(0.2, Math.min(host.clientWidth / G.W, Math.max(240, maxH) / G.H, 1));
  device.style.setProperty('--scale', scale);
  fit.style.width = `${G.W * scale}px`;
  fit.style.height = `${G.H * scale}px`;
}
const isPinned = () => S.pin && wide.matches;

// ---- where to press, the key legend, what the pointer is on, what the screen should show
function elOf(name) {
  if (name in B) return els.ctl[`btn:${B[name]}`];
  if (name === 'MASTER') return els.enc.master;
  const i = ENC.findIndex(e => e.label === name);
  return i >= 0 ? els.enc[String(i)] : null;
}
function highlight(names) {
  for (const el of device.querySelectorAll('.pb-hl')) el.classList.remove('pb-hl');
  S.highlight = names ?? [];
  for (const n of S.highlight) elOf(n)?.classList.add('pb-hl');
}
const lines = s => esc(s ?? '').split('|').join('<br>');
function setLegend(key) {
  S.legend = LEGENDS[key] ? key : null;
  const g = S.legend && LEGENDS[S.legend];
  device.classList.toggle('pb-legend', !!g);
  WHITE.forEach((k, i) => paintLeg(k.n, g?.white[i], g?.activeWhite.includes(i)));
  BLACK.forEach((k, i) => paintLeg(k.n, g?.black[i], g?.activeBlack.includes(i)));
  renderLegendBar();
  setInspect(g ? () => T(g.desc) : null);
}
function paintLeg(n, label, on) {
  const el = els.leg[n];
  el.innerHTML = lines(label);
  el.classList.toggle('on', !!label && !!on);
  el.classList.toggle('off', !!label && !on);
}
function renderLegendBar() {
  const bar = $('pb-legend-bar');
  bar.replaceChildren();
  const lead = document.createElement('span');
  lead.className = 'lead';
  lead.textContent = t('legend.lead');
  bar.append(lead);
  const mk = (key, label) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'pb-btn sm';
    b.dataset.legend = key;
    b.setAttribute('aria-pressed', String((S.legend ?? '') === key));
    b.textContent = label;
    bar.append(b);
  };
  mk('', t('legend.off'));
  for (const [key, g] of Object.entries(LEGENDS)) mk(key, T(g.label));
}
function setInspect(fn) {
  S.inspect = fn;
  $('pb-inspect').innerHTML = rich(fn ? fn() : t('inspect.idle'));
}
function setCaption(screen) {
  S.caption = screen ?? null;
  const p = $('pb-screen');
  if (!screen) { p.textContent = ''; return; }
  const knobs = (screen.knobs ?? []).filter(k => k.k && k.k !== '—').map(k => (k.v && k.v !== '—' ? `${k.k} ${k.v}` : k.k)).join(' · ');
  p.innerHTML = `<span class="tag">${esc(t('screen.tag'))}</span> <b>${esc(screen.title)}</b> ${esc(T(screen.msg))}`
    + (screen.sub ? ` <span class="tag">— ${esc(T(screen.sub))}</span>` : '') + (knobs ? ` <span class="tag">[${esc(knobs)}]</span>` : '');
}
function describeControl(el) {
  const name = el.dataset.name;
  if (el.classList.contains('key')) {
    const k = KEYS[Number(el.dataset.ctl.split(':')[1])];
    const g = S.legend && LEGENDS[S.legend];
    const idx = k.black ? BLACK.indexOf(k) : WHITE.indexOf(k);
    const label = g ? (k.black ? g.black : g.white)[idx] : '';
    return t('inspect.key', { n: k.name, l: label ? label.split('|').join(' ') : t('inspect.nokey') });
  }
  return T(CONTROL_INFO[name] ?? '') || `**${name}**`;
}
function bindInspector() {
  device.addEventListener('pointerover', e => {
    const el = e.target.closest('[data-name]');
    if (el) setInspect(() => describeControl(el));
  });
  device.addEventListener('pointerleave', () => {
    if (S.legend) { const g = LEGENDS[S.legend]; setInspect(() => T(g.desc)); } else setInspect(null);
  });
  device.addEventListener('focusin', e => {
    const el = e.target.closest?.('[data-name]');
    if (el) setInspect(() => describeControl(el));
  });
}
// a step: the legend and outlines for it, the expected screen, and the panel in view
function showOnPanel(step) {
  setLegend(step.legend);
  highlight(step.controls);
  setCaption(step.screen);
  setInspect(() => t('inspect.focus', { s: T(step.title) }));
  const calm = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  if (!isPinned()) stage.scrollIntoView({ behavior: calm ? 'auto' : 'smooth', block: 'nearest' });
}

// ---- input -> worklet (app.js)
let node = null, ctx = null, powerBusy = false, poweredOff = false, failed = false;
const held = new HeldSet();
const pending = [];
function send(m, wake = true) {
  if (node && pending.length === 0) node.port.postMessage(m);
  else if (node || powerBusy || (!failed && wake)) { pending.push(m); if (wake && !node) powerOn(); }   // during start-up everything queues in order
}
const ctlMsg = (ctl, down) => { const [kind, id] = ctl.split(':'); return { t: kind, id: Number(id), down }; };
function press(ctl, src) {
  if (held.press(ctl, src)) { send(ctlMsg(ctl, true)); els.ctl[ctl]?.classList.add('down'); }
}
function release(ctl, src) {
  if (held.release(ctl, src)) { send(ctlMsg(ctl, false), false); els.ctl[ctl]?.classList.remove('down'); }
  if (src === 'latch') els.ctl[ctl]?.classList.remove('latched');
}
function releaseAll() {
  for (const ctl of held.releaseAll()) {
    send(ctlMsg(ctl, false), false);
    els.ctl[ctl]?.classList.remove('down', 'latched');
  }
  send({ t: 'release' }, false);
}
function toggleLatch(ctl) {
  if (held.holds(ctl, 'latch')) release(ctl, 'latch');
  else { press(ctl, 'latch'); els.ctl[ctl].classList.add('latched'); }
}
let hovered = null, masterValue = 800;
const angle = {};
function turn(id, steps) {
  if (id === 'master') {
    masterValue = Math.max(0, Math.min(1023, masterValue + steps * 32));
    showMaster();
    send({ t: 'master', value: masterValue });
    return;
  }
  spin(id, steps);
  send({ t: 'enc', id: Number(id), steps });
}
function spin(id, steps) {
  angle[id] = (angle[id] ?? 0) + steps * 15;
  els.enc[id].style.setProperty('--turn', `${angle[id]}deg`);
}
const showMaster = () => els.enc.master.style.setProperty('--turn', `${-135 + masterValue / 1023 * 270}deg`);
function bindEncoder(id, el) {
  let acc = 0, lastY = 0;
  el.addEventListener('pointerenter', () => { hovered = id; });
  el.addEventListener('pointerleave', () => { if (hovered === id) hovered = null; });
  el.addEventListener('pointerdown', e => {
    e.preventDefault();
    el.setPointerCapture(e.pointerId);
    lastY = e.clientY;
    acc = 0;
  });
  el.addEventListener('pointermove', e => {
    if (!el.hasPointerCapture(e.pointerId)) return;
    const scale = parseFloat(getComputedStyle(device).getPropertyValue('--scale')) || 1;
    acc += (lastY - e.clientY) / scale;
    lastY = e.clientY;
    const px = id === 'master' ? 4 : 12, steps = Math.trunc(acc / px);
    if (steps) { acc -= steps * px; turn(id, id === 'master' ? steps / 8 : steps); }
  });
  let wheel = 0;
  el.addEventListener('wheel', e => {
    e.preventDefault();
    wheel -= e.deltaY;
    const steps = Math.trunc(wheel / 40);
    if (steps) { wheel -= steps * 40; turn(id, steps); }
  }, { passive: false });
}
const typing = el => !!el?.closest?.('input, textarea, select, [contenteditable]');
function bindControls() {
  let lastPointerType;
  device.addEventListener('contextmenu', e => {
    const el = e.target.closest('[data-ctl]');
    e.preventDefault();
    if (el && el.classList.contains('btn') && contextMenuLatches(lastPointerType)) toggleLatch(el.dataset.ctl);
  });
  device.addEventListener('pointerdown', e => {
    const el = e.target.closest('[data-ctl]');
    lastPointerType = e.pointerType;
    if (!el || e.button !== 0) return;
    const ctl = el.dataset.ctl, src = `p${e.pointerId}`;
    e.preventDefault();
    el.setPointerCapture(e.pointerId);
    if (held.holds(ctl, 'latch')) { release(ctl, 'latch'); return; }
    press(ctl, src);
    if (el.classList.contains('btn') && e.pointerType !== 'mouse') {
      const timer = setTimeout(() => { if (held.holds(ctl, src)) toggleLatch(ctl); }, 600);
      el.addEventListener('pointerup', () => clearTimeout(timer), { once: true });
    }
  });
  const up = e => {
    const el = e.target.closest?.('[data-ctl]');
    if (el) release(el.dataset.ctl, `p${e.pointerId}`);
  };
  device.addEventListener('pointerup', up);
  device.addEventListener('pointercancel', up);
  device.addEventListener('lostpointercapture', up);
  for (const [id, el] of Object.entries(els.enc)) bindEncoder(id, el);
  const activeKeys = new Map();                          // key code -> the panel button its key down pressed
  window.addEventListener('keydown', e => {
    if (typing(e.target)) return;
    const own = e.target.closest?.('.device .btn');       // a focused panel button: Space or Enter presses it, Shift holds it
    if (own && (e.code === 'Space' || e.code === 'Enter')) {
      e.preventDefault();
      if (e.repeat) return;
      if (e.shiftKey) toggleLatch(own.dataset.ctl);
      else { press(own.dataset.ctl, 'focus'); activeKeys.set(e.code, own.dataset.ctl); }
      return;
    }
    if (!S.kbd) return;
    const focused = document.activeElement?.closest?.('.enc')?.dataset.enc;       // the focused knob, else the one under the pointer
    const knob = focused ?? hovered;
    if ((e.code === 'ArrowUp' || e.code === 'ArrowDown') && knob != null) {
      e.preventDefault();
      turn(knob, e.code === 'ArrowUp' ? 1 : -1);
      return;
    }
    const k = keyEvent(e);
    if (!k) return;
    if ((e.code === 'Space' || e.code === 'Enter') && e.target.closest?.('button, a, summary')) return;   // those act on the focus
    e.preventDefault();
    press(k.ctl, 'kbd');
  });
  window.addEventListener('keyup', e => {
    const ctl = activeKeys.get(e.code);                    // released wherever the focus is by now
    if (ctl) {
      activeKeys.delete(e.code);
      e.preventDefault();
      release(ctl, 'focus');
      return;
    }
    const k = keyEvent(e);
    if (k && held.holds(k.ctl, 'kbd')) { e.preventDefault(); release(k.ctl, 'kbd'); }   // only a key that owns a held control
  });
  window.addEventListener('blur', releaseAll);
  document.addEventListener('visibilitychange', () => { if (document.hidden) releaseAll(); else wake(); });
  device.addEventListener('pointerdown', wake, true);
  window.addEventListener('keydown', wake, true);
}

// ---- frames from the worklet, the reel before power
let frame = null, frameOwner = 'reel';             // who made the queued frame: 'reel' | 'boot' | 'live' (the smoke test reads it)
const img = lcdCtx.createImageData(240, 240);
const px = new Uint32Array(img.data.buffer);
function rgb565(fb, out) {
  for (let i = 0; i < fb.length; i++) {
    const c = fb[i];
    const r = (((c >> 11) & 31) * 527 + 23) >> 6, g = (((c >> 5) & 63) * 259 + 33) >> 6, b = ((c & 31) * 527 + 23) >> 6;
    out[i] = 0xff000000 | (b << 16) | (g << 8) | r;
  }
}
function paint(now) {
  const owns = !!(bootPreview && bootPreview.tick(now));
  if (!owns) reelTick(now);
  introTick(now, owns);
  if (frame) {
    const { fb, leds, keyLeds } = frame;
    frame = null;
    document.documentElement.dataset.lcdOwner = frameOwner;
    rgb565(fb, px);
    lcdCtx.putImageData(img, 0, 0);
    for (let b = 0; b < 14; b++) els.ctl[`btn:${b}`].classList.toggle('lit', ((leds >>> b) & 1) === 1);
    for (let n = 0; n < 27; n++) els.ctl[`key:${n}`].classList.toggle('lit', ((keyLeds >>> n) & 1) === 1);
  }
  requestAnimationFrame(paint);
}
let bootPreview = null;

// ---- BLAST IGNITION at power-on: the one-second scene, played at the firmware's own pace (BOOT_SLOW 1: 1000 ms on screen) (boot-preview.js: a scene preview on its own instance, not the
// device's timing) owns the screen first; the live frames wait for it. A build without it starts at once.
let intro = null;
const BOOT_SLOW = 1;
function startIntro(load, still) {
  const bp = createBootPreview(load, fb => { frame = { fb, leds: 0, keyLeds: 0 }; frameOwner = 'boot'; }, BOOT_SLOW);
  intro = { bp, t0: null, start: performance.now() };
  bp.begin(still).then(() => { if (intro && intro.bp === bp && !bp.tick(performance.now())) endIntro(); }, endIntro);
  return bp;
}
function introTick(now, owns) {
  if (!intro) return;
  if (owns && intro.t0 === null) intro.t0 = now;
  if ((intro.t0 !== null && now - intro.t0 >= 1000 * BOOT_SLOW + 50) || (intro.t0 === null && now - intro.start > 3000)) endIntro();
}
function endIntro() {
  if (!intro) return;
  intro.bp.cancel();
  if (bootPreview === intro.bp) bootPreview = null;
  intro = null;
}
let reel = null, reelPos = -1, reelT0 = 0;
const reelFb = new Uint16Array(240 * 240);
if (window.DecompressionStream)
  fetch('reel.bin.gz?v=cf9263d7eb')
    .then(r => r.ok ? new Response(r.body.pipeThrough(new DecompressionStream('gzip'))).arrayBuffer() : Promise.reject())
    .then(b => { reel = parseReel(b); reelT0 = performance.now(); })
    .catch(() => { /* no reel: the screen stays dark until the power is on */ });
function reelTick(now) {
  if (!reel || node) return;
  const target = Math.floor((now - reelT0) / 1000 * reel.fps) % reel.frames;
  if (target === reelPos) return;
  if (target < reelPos) reelPos = -1;
  let f;
  while (reelPos < target) {
    f = reel.apply(++reelPos, reelFb);
    for (let k = 0; k < 7; k++) if (f.enc[k]) spin(String(k), f.enc[k]);
  }
  frame = { fb: reelFb, leds: f.leds, keyLeds: f.keyLeds };
  frameOwner = 'reel';
}

// ---- power
const wasmBytes = fetch('fm1sim.wasm?v=cf9263d7eb').then(r => {
  if (!r.ok) throw new Error(`fm1sim.wasm: HTTP ${r.status}`);
  return r.arrayBuffer();
});
wasmBytes.catch(() => {});
let noteKey = ['power.idle'];
function setNote(key, vars) { noteKey = [key, vars]; note.textContent = t(key, vars); }
function setSwitch(on) {
  els.power.setAttribute('aria-checked', String(on));
  device.classList.toggle('powered-off', !on && !!node);
}
function wake() {
  if (!ctx || poweredOff || !needsResume(ctx.state)) return;
  ctx.resume().catch(() => {});
}
async function powerSwitch() {
  if (!node) return powerOn();
  poweredOff = !poweredOff;
  setSwitch(!poweredOff);
  if (poweredOff) {
    releaseAll();
    endIntro();                                       // BLAST IGNITION must not go on painting while the power is off
    if (frameOwner === 'boot') frame = null;
    setNote('power.off');
    await ctx.suspend();
  }
  else { await ctx.resume(); setNote('power.on'); }
}
async function powerOn() {
  if (node || powerBusy) return;
  powerBusy = true;
  els.power.disabled = true;
  els.power.classList.remove('ready');
  setSwitch(true);
  setNote('power.starting');
  try {
    if (!window.AudioWorkletNode) throw new Error(t('power.noworklet'));
    playbackSession(navigator);
    ctx = new AudioContext({ sampleRate: 44100, latencyHint: 'interactive' });
    const resumed = ctx.resume();
    await ctx.audioWorklet.addModule('worklet.js?v=cf9263d7eb');
    const wasm = await wasmBytes;
    node = new AudioWorkletNode(ctx, 'fm1', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm, sectors: [] } });
    node.port.onmessage = e => {
      const m = e.data;
      if (m.t === 'frame') { if (!intro) { frame = m; frameOwner = 'live'; } }
      else if (m.t === 'error') { setNote('power.fail', { m: m.message }); }
    };
    node.connect(ctx.destination);
    bootPreview = startIntro(async () => Fm1Sim.create(await wasmBytes), window.matchMedia('(prefers-reduced-motion: reduce)').matches);
    await resumed;
    node.port.postMessage({ t: 'master', value: masterValue });
    for (const m of pending.splice(0)) node.port.postMessage(m);
    failed = false;
    setNote('power.on');
    if (ctx.sampleRate !== 44100) setNote('power.rate', { n: ctx.sampleRate });
    ctx.addEventListener('statechange', () => {
      if (needsResume(ctx.state) && !document.hidden && !poweredOff) setNote('power.stopped');
      else if (ctx.state === 'running' && noteKey[0] === 'power.stopped') setNote('power.on');
    });
  } catch (err) {
    failed = true;
    pending.length = 0;
    endIntro();
    if (frameOwner === 'boot') frame = null;
    if (node) { node.disconnect(); node = null; }     // a failed start leaves no audio behind: the next one starts fresh
    if (ctx) { ctx.close().catch(() => {}); ctx = null; }
    setSwitch(false);
    setNote('power.fail', { m: err.message || String(err) });
  } finally {
    powerBusy = false;
    els.power.disabled = false;
  }
}

// ---- the playbook: chapters, steps, progress
const chapter = id => CHAPTERS.find(c => c.id === id) ?? CHAPTERS[0];
const progress = id => {
  const steps = WORKFLOW_STEPS[id] ?? [];
  return { done: steps.filter(s => S.done[s.id]).length, total: steps.length };
};
const DEFAULT_LEGEND = { ch1: 'grind', ch2: 'normal', ch3: 'steps', ch4: 'fxhold', ch5: 'normal', ch6: 'grind', ch7: 'seqhold' };

function renderNav() {
  $('pb-nav-title').textContent = t('chap.title');
  $('pb-chapters').innerHTML = CHAPTERS.map(c => {
    const p = progress(c.id), all = p.total > 0 && p.done === p.total;
    return `<button type="button" class="pb-chap" data-act="chapter" data-ch="${c.id}" aria-current="${S.chapter === c.id}">`
      + `<span><span class="num">${esc(c.num)}</span>${esc(T(c.short))}</span><span class="cnt">${all ? '✓' : `${p.done}/${p.total}`}</span></button>`;
  }).join('');
  let done = 0, total = 0;
  for (const c of CHAPTERS) { const p = progress(c.id); done += p.done; total += p.total; }
  const pct = total ? Math.round(done / total * 100) : 0;
  $('pb-progress-fill').style.width = `${pct}%`;
  $('pb-progress-text').textContent = `${pct}% (${done}/${total})`;
  $('pb-reset-progress').textContent = t('progress.reset');
}
function stepCard(ch, st, i) {
  const done = !!S.done[st.id];
  const chips = (st.controls ?? []).map(n => `<button type="button" class="pb-chip" data-act="chip" data-name="${esc(n)}">${esc(n)}</button>`).join('');
  return `<div class="pb-step${done ? ' done' : ''}" id="card-${st.id}">
    <button type="button" class="pb-check" data-act="check" data-id="${st.id}" aria-pressed="${done}" aria-label="${esc(t('step.check'))}">✓</button>
    <div>
      <div class="row"><h3><span class="n">${t('step.label')} ${i + 1}</span>${esc(T(st.title))}</h3>
        <button type="button" class="pb-btn sm" data-act="show" data-ch="${ch}" data-step="${st.id}">${t('step.show')} ↗</button></div>
      <p>${R(st.detail)}</p>
      ${chips ? `<div class="pb-chips"><span class="lead">${t('step.controls')}</span>${chips}</div>` : ''}
    </div></div>`;
}
function cell(title, body) { return `<div class="pb-cell"><div class="top"><span>${title}</span></div><p>${body}</p></div>`; }
function card(title, inner) { return `<div class="pb-card">${title ? `<h3>${title}</h3>` : ''}${inner}</div>`; }
const list = items => `<ul>${items.map(i => `<li>${R(i)}</li>`).join('')}</ul>`;

const WIDGETS = {
  ch1: () => [
    card(esc(t('roles.title')), `
      <div class="pb-grid c4" style="margin-bottom:16px">${TRACK_ROLES.map(r =>
        `<div class="pb-cell"><div class="top"><span>${esc(r.id)}</span><span class="dim">${esc(r.key)}</span></div><p>${esc(T(r.role))}</p></div>`).join('')}</div>
      <div class="pb-grid c3" style="margin-bottom:16px">${GRIND_PARAMS.cards.map(c =>
        `<div class="pb-cell"><div class="top"><span>${esc(T(c.title))}</span></div><p>${R(c.body)}</p></div>`).join('')}</div>
      ${GRIND_PARAMS.notes.map(n => `<p>${R(n)}</p>`).join('')}`),
    `<div class="pb-card" data-w="styles">${stylesWidget()}</div>`,
  ],
  ch2: () => [
    `<div class="pb-card" data-w="lab">${labWidget()}</div>`,
    `<div class="pb-card" data-w="models">${modelsWidget()}</div>`,
  ],
  ch3: () => [
    card(`${esc(t('tools.title'))} <button type="button" class="pb-btn sm" data-act="legend" data-key="seqhold">${t('tools.show')}</button>`,
      `<div class="pb-table">${STEP_TOOLS.rows.map(([k, n, d]) =>
        `<div class="pb-cell"><span class="k">${esc(k)}</span><div><div style="color:var(--w)">${esc(n)}</div><p>${R(d)}</p></div></div>`).join('')}</div>`),
    card(esc(t('lock.title')), `<div class="pb-grid c3">${LOCK_COMPARE.map(c => cell(esc(T(c.title)), R(c.body))).join('')}</div>`),
  ],
  ch4: () => [
    card(esc(t('live.title')), `<div class="pb-grid c3">${LIVE_CARDS.map(c => `<div class="pb-cell">
      <div class="top"><span>${esc(T(c.title))}</span></div>${list(c.items)}
      <button type="button" class="pb-btn sm" data-act="legend" data-key="${esc(c.legend)}">${esc(T(c.button))}</button></div>`).join('')}</div>`),
    card(esc(t('slotvar.title')), `<div class="pb-grid c2">${SLOT_VS_VAR.cards.map(c => cell(esc(T(c.title)), R(c.body))).join('')}</div>`),
  ],
  ch5: () => [`<div class="pb-card" data-w="song">${songWidget()}</div>`],
  ch6: () => [
    card(esc(t('memory.title')), `
      <div class="pb-grid c3" style="margin-bottom:16px">${MEMORY.sets.map(s => `<div class="pb-cell">
        <div class="top"><span>${esc(T(s.name))}</span><span>${esc(s.size)}</span></div>
        <div class="pb-meter"><div style="width:${Number(s.pct) || 0}%"></div></div><p>${R(s.body)}</p></div>`).join('')}</div>
      <div class="pb-grid c2">
        <div class="pb-cell"><div class="top"><span>${esc(T(MEMORY.stores.title))}</span></div>${list(MEMORY.stores.items)}</div>
        <div class="pb-cell"><div class="top"><span>${esc(T(MEMORY.safety.title))}</span></div>${list(MEMORY.safety.items)}</div>
      </div>`),
  ],
  ch7: () => [
    `<div class="pb-card" data-w="diag">${diagWidget()}</div>`,
    card(esc(T(HW_NOTE.title)), `<p>${R(HW_NOTE.body)}</p>`),
  ],
};

function renderContent() {
  const ch = chapter(S.chapter), idx = CHAPTERS.indexOf(ch), next = CHAPTERS[idx + 1], p = progress(ch.id);
  stopLab();
  $('pb-content').innerHTML = `
    <div class="pb-chhead"><div>
      <p class="src">${t('chapter.kicker')} ${esc(ch.num)} · ${t('chapter.sources')} ${esc(ch.sources)}</p>
      <h2>${esc(T(ch.title))}</h2></div>
      <div class="right"><span id="pb-chapter-status">${t('chapter.status', { d: p.done, t: p.total })}</span>
      ${next ? `<button type="button" class="pb-btn" data-act="chapter" data-ch="${next.id}">${t('chapter.next')} ${esc(next.num)}</button>` : ''}</div></div>
    <div class="pb-steps">${(WORKFLOW_STEPS[ch.id] ?? []).map((st, i) => stepCard(ch.id, st, i)).join('')}</div>
    ${(WIDGETS[ch.id]?.() ?? []).join('')}`;
}
function renderBar() {
  $('pb-kbd').textContent = t('bar.kbd', { s: t(S.kbd ? 'on' : 'off') });
  $('pb-kbd').setAttribute('aria-pressed', String(S.kbd));
  $('pb-pin').textContent = t('bar.pin', { s: t(S.pin ? 'on' : 'off') });
  $('pb-pin').setAttribute('aria-pressed', String(S.pin));
  $('pb-release').textContent = t('bar.release');
}
function renderAll() {
  document.documentElement.lang = S.lang;
  for (const el of document.querySelectorAll('[data-i18n]')) el.textContent = t(el.dataset.i18n);
  for (const b of document.querySelectorAll('[data-lang]')) b.setAttribute('aria-pressed', String(b.dataset.lang === S.lang));
  $('pb-intro-text').innerHTML = R(INTRO.body);
  $('pb-practice-title').textContent = T(PRACTICE.title);
  $('pb-practice-body').innerHTML = R(PRACTICE.body);
  $('pb-rules').innerHTML = `<h3>${esc(T(RULES.title))}</h3>${list(RULES.items)}`;
  $('pb-foot-text').textContent = t('foot.text');
  $('pb-manual-link').href = t('foot.manual.href');
  $('pb-power-label').textContent = t('power.label');
  renderBar();
  note.textContent = t(...noteKey);
  renderLegendBar();
  renderNav();
  renderContent();
  setInspect(S.inspect);
  setCaption(S.caption);
}
function selectChapter(id, quiet) {
  S.chapter = id;
  saveState();
  try { history.replaceState(null, '', `#${id}`); } catch { /* sandboxed: no URL update */ }
  renderNav();
  renderContent();
  setLegend(DEFAULT_LEGEND[id] ?? 'normal');
  highlight([]);
  setCaption(null);
  if (!quiet) {
    const content = $('pb-content');
    content.style.scrollMarginTop = isPinned() ? `${stage.offsetHeight + 8}px` : '0';   // the heading lands below the pinned panel
    content.scrollIntoView({ block: 'start', behavior: 'auto' });
  }
}
function toggleCheck(id) {
  S.done[id] = !S.done[id];
  saveState();
  renderNav();
  const cardEl = $(`card-${id}`);
  if (cardEl) {
    cardEl.classList.toggle('done', !!S.done[id]);
    cardEl.querySelector('.pb-check').setAttribute('aria-pressed', String(!!S.done[id]));
  }
  const p = progress(S.chapter), st = $('pb-chapter-status');
  if (st) st.textContent = t('chapter.status', { d: p.done, t: p.total });
}

// a widget's new HTML in place; the keyboard focus goes back to the same logical control (a deleted row: its neighbour)
const FOCUS_KEYS = ['act', 'i', 'slot', 'd', 'cat', 'bank', 'param'];
function swap(name, html) {
  const w = document.querySelector(`[data-w="${name}"]`);
  if (!w) return;
  const a = document.activeElement;
  const had = a && w.contains(a) ? FOCUS_KEYS.map(k => [k, a.dataset[k]]).filter(([, v]) => v !== undefined) : null;
  w.innerHTML = html;
  if (!had) return;
  const all = [...w.querySelectorAll('button, input')];
  const same = all.find(el => had.every(([k, v]) => el.dataset[k] === v));
  const kind = had.find(([k]) => k === 'act')?.[1];
  (same ?? all.filter(el => el.dataset.act === kind).pop() ?? all[0])?.focus();
}

// ---- widgets: styles explorer (ch1)
function stylesWidget() {
  const cats = ['ALL', 'BLAST', 'PUNK', 'GROOVE', 'ODD'];
  const items = S.styleFilter === 'ALL' ? GRIND_STYLES : GRIND_STYLES.filter(s => s.cat === S.styleFilter);
  return `<h3>${esc(t('styles.title'))}</h3>
    <div class="pb-tools" style="margin-bottom:12px">${cats.map(c =>
      `<button type="button" class="pb-btn sm" data-act="style-filter" data-cat="${c}" aria-pressed="${S.styleFilter === c}">${c}</button>`).join('')}</div>
    <div class="pb-grid c3">${items.map(s => `<button type="button" class="pb-cell" data-act="style" data-code="${esc(s.code)}">
      <div class="top"><span>${esc(s.code)}</span><span class="dim">${esc(s.cat)}</span></div>
      <div>${esc(s.name)}</div><p>${esc(T(s.desc))}</p></button>`).join('')}</div>`;
}
function previewStyle(code) {
  const s = GRIND_STYLES.find(x => x.code === code);
  if (!s) return;
  setLegend('grind');
  highlight(['ARP', 'KNOB1']);
  setCaption({ title: 'GRIND 3/11', msg: `${s.code} · ${s.name.toUpperCase()}`, sub: L(tr(UI['styles.screen'], 'de'), tr(UI['styles.screen'], 'en')), knobs: [{ k: 'STYLE', v: s.code }] });
  if (!isPinned()) stage.scrollIntoView({ block: 'nearest' });
  toast(t('styles.toast', { c: s.code, n: s.name }));
}

// ---- widgets: step lab (ch2), Web Audio only, its own context
let audioCtx = null;
function ensureAudio() {
  if (!audioCtx) { const AC = window.AudioContext || window.webkitAudioContext; if (AC) audioCtx = new AC(); }
  if (audioCtx && audioCtx.state === 'suspended') audioCtx.resume().catch(() => {});
  return audioCtx;
}
function hit(time, accented, kick) {
  const c = ensureAudio();
  if (!c) return;
  const osc = c.createOscillator(), gain = c.createGain();
  osc.connect(gain);
  gain.connect(c.destination);
  if (kick) {
    osc.type = 'sine';
    osc.frequency.setValueAtTime(accented ? 165 : 135, time);
    osc.frequency.exponentialRampToValueAtTime(42, time + 0.085);
    gain.gain.setValueAtTime(accented ? 0.75 : 0.45, time);
    gain.gain.exponentialRampToValueAtTime(0.001, time + 0.16);
    osc.start(time);
    osc.stop(time + 0.17);
    return;
  }
  osc.type = 'triangle';
  osc.frequency.setValueAtTime(accented ? 420 : 320, time);
  osc.frequency.exponentialRampToValueAtTime(140, time + 0.045);
  gain.gain.setValueAtTime(accented ? 0.55 : 0.3, time);
  gain.gain.exponentialRampToValueAtTime(0.001, time + 0.07);
  osc.start(time);
  osc.stop(time + 0.075);
  const len = Math.floor(c.sampleRate * 0.04), buf = c.createBuffer(1, len, c.sampleRate), data = buf.getChannelData(0);
  for (let i = 0; i < len; i++) data[i] = (Math.random() * 2 - 1) * Math.exp(-i / (len * 0.3));
  const noise = c.createBufferSource(), ng = c.createGain();
  noise.buffer = buf;
  ng.gain.setValueAtTime(accented ? 0.4 : 0.2, time);
  ng.gain.exponentialRampToValueAtTime(0.001, time + 0.04);
  noise.connect(ng);
  ng.connect(c.destination);
  noise.start(time);
}
function stopLab() {
  clearInterval(S.lab.timer);
  S.lab.playing = false;
  S.lab.cur = -1;
}
function toggleLab() {
  const c = ensureAudio();
  if (!c) { toast(t('lab.noaudio')); return; }
  if (S.lab.playing) { stopLab(); refreshLab(); return; }
  S.lab.playing = true;
  S.lab.cur = -1;
  const stepSec = 60 / S.lab.bpm / 4;
  let next = c.currentTime + stepSec, i = 0;
  const tick = () => {
    if (c.state !== 'running') return;                // a paused clock waits: the beat resumes where it was
    const st = S.lab.steps[i];
    const now = c.currentTime;                         // hits stay within a step of the audio clock, ahead or behind
    next = Math.min(Math.max(next, now + stepSec * 0.5 + 0.005), now + stepSec * 1.5);
    if (st.on && Math.random() * 100 < st.prob) {
      const nudge = st.nudge / 100 * stepSec, base = next + nudge, gap = (stepSec - Math.max(0, nudge)) / st.ratch;
      for (let r = 0; r < st.ratch; r++) hit(base + r * gap, st.acc && r === 0, i === 0 || i === 4);
    }
    S.lab.cur = i;
    for (const [k, b] of document.querySelectorAll('.pb-lab-step').entries()) b.dataset.playing = String(k === i);
    next += stepSec;
    i = (i + 1) % S.lab.steps.length;
  };
  tick();
  S.lab.timer = setInterval(tick, stepSec * 1000);
  refreshLab();
}
function labWidget() {
  const sel = S.lab.steps[S.lab.sel], n = v => (v > 0 ? `+${v}` : `${v}`);
  return `<h3>${esc(t('lab.title'))}</h3><p>${esc(t('lab.sub'))}</p>
    <div class="pb-tools" style="margin-bottom:12px"><button type="button" class="pb-btn" data-act="lab-play" aria-pressed="${S.lab.playing}">${esc(t(S.lab.playing ? 'lab.stop' : 'lab.play'))}</button></div>
    <div class="pb-lab-steps" id="pb-lab-steps" style="margin-bottom:12px">${S.lab.steps.map((s, i) => `
      <button type="button" class="pb-lab-step${s.on ? ' on' : ''}${S.lab.sel === i ? ' sel' : ''}" data-act="lab-step" data-i="${i}" data-playing="${S.lab.playing && S.lab.cur === i}">
        <span>${i + 1}</span><span>${s.on ? (s.acc ? 'ACC ★' : 'ON ●') : 'OFF'}</span>
        <small>${[s.prob < 100 ? `${s.prob}%` : '', s.ratch > 1 ? `×${s.ratch}` : '', s.nudge ? n(s.nudge) : ''].filter(Boolean).join(' ')}</small></button>`).join('')}</div>
    <div class="pb-lab-params">
      <label><span>KNOB 1 · PROB <output id="pb-lab-prob">${sel.prob}%</output></span><input type="range" min="0" max="100" step="5" value="${sel.prob}" data-param="prob"></label>
      <label><span>KNOB 2 · RATCH <output id="pb-lab-ratch">×${sel.ratch}</output></span><input type="range" min="1" max="4" step="1" value="${sel.ratch}" data-param="ratch"></label>
      <label><span>KNOB 3 · ACCENT <output>${sel.acc ? 'ON' : 'OFF'}</output></span><button type="button" class="pb-btn sm" data-act="lab-acc" aria-pressed="${sel.acc}">${esc(t(sel.acc ? 'lab.accon' : 'lab.accoff'))}</button></label>
      <label><span>KNOB 4 · NUDGE <output id="pb-lab-nudge">${n(sel.nudge)}</output></span><input type="range" min="-50" max="50" step="5" value="${sel.nudge}" data-param="nudge"></label>
    </div>`;
}
function refreshLab() { swap('lab', labWidget()); }

// ---- widgets: model explorer (ch2)
function modelsGrid() {
  const q = S.search.trim().toLowerCase();
  const items = SOUND_MODELS.filter(m => (S.bank === 'ALL' || m.bank === S.bank)
    && (!q || [m.name, m.type, T(m.desc), m.knobs].some(x => x.toLowerCase().includes(q))));
  if (!items.length) return `<div class="pb-cell dim">${esc(t('models.none'))}</div>`;
  return items.map(m => `<div class="pb-cell"><div class="top"><span>${esc(m.name)} <span class="dim">${esc(m.bank)} · ${esc(m.type)}</span></span><span class="dim">${m.voices}V</span></div>
    <p>${esc(T(m.desc))}</p><div class="knobs">KNOBS: ${esc(m.knobs)}</div></div>`).join('');
}
function modelsWidget() {
  return `<h3>${esc(t('models.title'))}</h3><p>${esc(t('models.sub'))}</p>
    <div class="pb-tools" style="margin-bottom:12px">
      <input class="pb-search" id="pb-model-search" type="search" value="${esc(S.search)}" placeholder="${esc(t('models.search'))}" aria-label="${esc(t('models.search'))}">
      ${['ALL', 'MD', 'MODERN', 'CLASSIC'].map(b => `<button type="button" class="pb-btn sm" data-act="bank" data-bank="${b}" aria-pressed="${S.bank === b}">${b}</button>`).join('')}</div>
    <div class="pb-grid c2 pb-scroll" id="pb-models-grid">${modelsGrid()}</div>`;
}

// ---- widgets: song planner (ch5)
function songWidget() {
  const { rows, loop } = S.song, total = rows.reduce((a, r) => a + r.reps, 0);
  return `<h3>${esc(t('song.title'))}</h3><p>${esc(t('song.sub'))}</p>
    <div class="pb-tools" style="margin-bottom:12px">
      <button type="button" class="pb-btn sm" data-act="song-loop" aria-pressed="${loop}">LOOP: ${loop ? 'ON' : 'OFF'}</button>
      <button type="button" class="pb-btn sm" data-act="song-add">${esc(t('song.add'))}</button></div>
    <div class="pb-grid" style="margin-bottom:12px">${rows.map((r, i) => `<div class="pb-song-row">
      <div class="grp"><span class="dim" style="width:72px">${esc(t('song.row'))} ${i + 1}</span>
        ${['A', 'B', 'C', 'D'].map(s => `<button type="button" class="pb-btn sm" data-act="song-slot" data-i="${i}" data-slot="${s}" aria-pressed="${r.slot === s}">${s}</button>`).join('')}</div>
      <div class="grp"><span class="dim">REPS:</span>
        <button type="button" class="pb-btn sm" data-act="song-reps" data-i="${i}" data-d="-1" aria-label="REPS −">−</button>
        <span style="width:40px;text-align:center;color:var(--w)">x${r.reps}</span>
        <button type="button" class="pb-btn sm" data-act="song-reps" data-i="${i}" data-d="1" aria-label="REPS +">+</button>
        <button type="button" class="pb-btn sm" data-act="song-del" data-i="${i}" aria-label="✕">✕</button></div></div>`).join('')}</div>
    <div class="pb-song-sum"><span>${esc(t('song.chain'))} <b>${rows.map(r => `${r.slot}×${r.reps}`).join(' → ')}</b> ${loop ? '↻ LOOP' : '■ STOP'}</span>
      <span class="dim">${esc(t('song.sum', { n: rows.length, t: total }))}</span></div>`;
}
const refreshSong = () => swap('song', songWidget());

// ---- widgets: diagnosis (ch7)
function diagWidget() {
  const s = SYMPTOMS[S.symptom] ?? SYMPTOMS[0];
  return `<h3>${esc(t('diag.title'))}</h3><p>${esc(t('diag.sub'))}</p>
    <div class="pb-diag"><div class="pb-symptoms">${SYMPTOMS.map((x, i) => `<button type="button" class="pb-symptom" data-act="symptom" data-i="${i}" aria-current="${S.symptom === i}">
      <span class="pb-sev" aria-hidden="true">${SEV_MARK[x.severity] ?? 'i '}</span><span>${esc(T(x.msg))}</span></button>`).join('')}</div>
      <div class="pb-detail"><h4>${esc(T(s.msg))}</h4><span class="pb-badge">${esc(t(`sev.${s.severity}`))}</span>
        <div><div class="lab">${esc(t('diag.cause'))}</div><p>${R(s.cause)}</p></div>
        <div><div class="lab">${esc(t('diag.check'))}</div><p>${R(s.check)}</p></div>
        <div class="fix"><div class="lab">${esc(t('diag.fix'))}</div><p>${R(s.fix)}</p></div></div></div>`;
}
function refreshDiag() {
  const w = document.querySelector('[data-w="diag"]');
  if (!w) return;
  const top = w.querySelector('.pb-symptoms')?.scrollTop ?? 0;
  swap('diag', diagWidget());
  w.querySelector('.pb-symptoms').scrollTop = top;                   // the list stays where it was
}

// ---- page events
function bindPage() {
  document.addEventListener('click', e => {
    const lang = e.target.closest('[data-lang]');
    if (lang) { S.lang = lang.dataset.lang; saveState(); keepLangInUrl(); renderAll(); return; }
    const lg = e.target.closest('#pb-legend-bar [data-legend]');
    if (lg) { setLegend(lg.dataset.legend); highlight([]); setCaption(null); return; }
    const b = e.target.closest('[data-act]');
    if (!b) return;
    const d = b.dataset;
    switch (d.act) {
      case 'chapter': selectChapter(d.ch); break;
      case 'check': toggleCheck(d.id); break;
      case 'show': showOnPanel(WORKFLOW_STEPS[d.ch].find(s => s.id === d.step)); break;
      case 'chip': highlight([d.name]); setInspect(() => describeControl(elOf(d.name))); if (!isPinned()) stage.scrollIntoView({ block: 'nearest' }); break;
      case 'legend': setLegend(d.key); highlight(LEGENDS[d.key]?.controls ?? []); setCaption(null); if (!isPinned()) stage.scrollIntoView({ block: 'nearest' }); break;
      case 'style-filter': S.styleFilter = d.cat; swap('styles', stylesWidget()); break;
      case 'style': previewStyle(d.code); break;
      case 'lab-play': toggleLab(); break;
      case 'lab-step': {
        const i = Number(d.i);
        if (S.lab.sel === i) S.lab.steps[i].on = !S.lab.steps[i].on; else S.lab.sel = i;
        refreshLab();
        break;
      }
      case 'lab-acc': S.lab.steps[S.lab.sel].acc = !S.lab.steps[S.lab.sel].acc; refreshLab(); break;
      case 'bank': S.bank = d.bank; swap('models', modelsWidget()); break;
      case 'song-add':
        if (S.song.rows.length >= 16) toast(t('song.max')); else { S.song.rows.push({ slot: 'A', reps: 2 }); refreshSong(); }
        break;
      case 'song-del':
        if (S.song.rows.length <= 1) toast(t('song.min')); else { S.song.rows.splice(Number(d.i), 1); refreshSong(); }
        break;
      case 'song-slot': S.song.rows[Number(d.i)].slot = d.slot; refreshSong(); break;
      case 'song-reps': { const r = S.song.rows[Number(d.i)]; r.reps = Math.min(16, Math.max(1, r.reps + Number(d.d))); refreshSong(); break; }
      case 'song-loop': S.song.loop = !S.song.loop; refreshSong(); break;
      case 'symptom': S.symptom = Number(d.i); refreshDiag(); break;
      default:
    }
  });
  document.addEventListener('input', e => {
    const el = e.target;
    if (el.id === 'pb-model-search') {
      S.search = el.value;
      $('pb-models-grid').innerHTML = modelsGrid();
    } else if (el.dataset?.param) {
      const st = S.lab.steps[S.lab.sel], v = Number(el.value);
      st[el.dataset.param] = v;
      $(`pb-lab-${el.dataset.param}`).textContent = el.dataset.param === 'prob' ? `${v}%` : el.dataset.param === 'ratch' ? `×${v}` : (v > 0 ? `+${v}` : `${v}`);
      const stepEl = document.querySelectorAll('.pb-lab-step')[S.lab.sel];
      if (stepEl) {                                    // the grid without a rebuild: a rebuilt slider loses the drag
        const n = st.nudge > 0 ? `+${st.nudge}` : `${st.nudge}`;
        stepEl.querySelector('small').textContent = [st.prob < 100 ? `${st.prob}%` : '', st.ratch > 1 ? `×${st.ratch}` : '', st.nudge ? n : ''].filter(Boolean).join(' ');
      }
    }
  });
  $('pb-reset-progress').addEventListener('click', () => {
    S.done = {};
    saveState();
    renderNav();
    renderContent();
    toast(t('toast.reset'));
  });
  $('pb-kbd').addEventListener('click', () => { S.kbd = !S.kbd; if (!S.kbd) releaseAll(); saveState(); renderBar(); });
  $('pb-pin').addEventListener('click', () => { S.pin = !S.pin; saveState(); renderBar(); relayout(); });
  $('pb-release').addEventListener('click', releaseAll);
  els.power.addEventListener('click', powerSwitch);
  for (const b of document.querySelectorAll('.pb-btn, .pb-power'))   // a mouse click leaves no focus behind: Space plays
    b.addEventListener('mousedown', e => e.preventDefault());
  window.addEventListener('resize', relayout);
  wide.addEventListener?.('change', relayout);
  window.addEventListener('hashchange', () => {
    const id = location.hash.slice(1);
    if (CHAPTERS.some(c => c.id === id) && id !== S.chapter) selectChapter(id, true);
  });
  document.fonts?.ready.then(relayout);
}

loadState();
build();
bindControls();
bindInspector();
showMaster();
bindPage();
els.power.disabled = false;
els.power.classList.add('ready');
renderAll();
relayout();
setLegend(DEFAULT_LEGEND[S.chapter] ?? 'normal');
requestAnimationFrame(paint);
