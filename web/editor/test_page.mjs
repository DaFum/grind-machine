// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// The editor page's logic against the mock device: node, no browser, no hardware. From the repo root:
//   node web/editor/test_page.mjs          (also run by node web/test_web.mjs)
// - connect / refuse: Hortator, Felucca, stock FM-1 and other gear, an older Hortator, another major, another magic
// - the outgoing whitelist: nothing to a port that is not a Hortator, only INFO until it identifies, every frame
//   from encodeRequest (F0 7D 48 54)
// - the request queue: one in flight, seq, timeout and retries with the same seq, coalescing, wrap-around
// - the Sound tab follows the device: pages from PAGES (SRR, INSERT, DLY MODE), the device's texts, pushes, selection,
//   model changes both ways, refusals; the header; the update silence and the resync after it, the back-off and
//   Reconnect
// - one editor per browser (instance.mjs): a second tab finds it open, "Use here" takes it over and the first tab
//   disconnects (Web Locks, or a BroadcastChannel alone), two sessions on one mock FM-1

import { readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";
import { pathToFileURL } from "node:url";
import * as proto from "./proto.mjs";
import * as mockDevice from "./mock_device.mjs";
import * as linkMod from "./link.mjs";
import * as sessionMod from "./session.mjs";
import * as tabSound from "./tab_sound.mjs";
import * as headerMod from "./header.mjs";
import * as instanceMod from "./instance.mjs";
import * as attemptMod from "./attempt.mjs";

/** a LockManager in memory (navigator.locks: exclusive locks, ifAvailable, steal, signal), shared by the "tabs" */
export function fakeLocks({ defer = false } = {}) {
  const held = new Map(), queue = new Map(), reserved = new Set(), parked = []; let requests = 0; // name -> { rej } ; name -> [{ grant, rej }]
  const abortError = () => Object.assign(new Error("aborted"), { name: "AbortError" });
  const next = (name) => { const q = queue.get(name) || []; const w = q.shift(); if (w) w.grant(); };
  return {
    request(name, opt, cb) {
      requests++;
      return new Promise((res, rej) => {
        const grant = () => {
          reserved.delete(name);
          const me = { rej };
          held.set(name, me);
          Promise.resolve(cb({ name, mode: "exclusive" })).then((v) => {
            if (held.get(name) !== me) return; // stolen meanwhile: already rejected
            held.delete(name);
            res(v);
            next(name);
          });
        };
        const cur = held.get(name) || (reserved.has(name) ? { rej } : null);   // (a grant parked by `defer` is already the next holder)
        if (!cur && defer) { reserved.add(name); parked.push(grant); return; }
        if (!cur) { grant(); return; }
        if (opt.steal) { held.delete(name); cur.rej(abortError()); grant(); return; }
        if (opt.ifAvailable) { Promise.resolve(cb(null)).then(res); return; }
        const w = { grant, rej };
        if (!queue.has(name)) queue.set(name, []);
        queue.get(name).push(w);
        opt.signal?.addEventListener("abort", () => { const q = queue.get(name); const i = q.indexOf(w); if (i >= 0) { q.splice(i, 1); rej(abortError()); } });
      });
    },
    held: (name) => held.has(name),
    requests: () => requests,
    flush: () => { while (parked.length) parked.shift()(); },   // the parked grants happen now
  };
}

const HERE = new URL(".", import.meta.url).pathname;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
async function until(cond, ms = 3000) {
  for (const t0 = Date.now(); Date.now() - t0 < ms; await sleep(2)) if (cond()) return true;
  return cond();
}
const FAST = { timeout: 25, longTimeout: 60, tries: 3, silence: 60, backoff: 25, backoffMax: 100, giveUp: 100000, keepAlive: 100000 };

/** mods: the modules to test by file name (the inlined page's: web/test_web.mjs); default: these sources */
export async function runPageTests(log = console.log, mods = {}) {
  const M = { "proto.mjs": proto, "mock_device.mjs": mockDevice, "link.mjs": linkMod, "session.mjs": sessionMod,
    "tab_sound.mjs": tabSound, "header.mjs": headerMod, "instance.mjs": instanceMod, "attempt.mjs": attemptMod, ...mods };
  const { SingleTab } = M["instance.mjs"], { Attempts, attemptConnect, hidePage } = M["attempt.mjs"];
  const P = M["proto.mjs"], { createMockDevice, loadDeviceData } = M["mock_device.mjs"];
  const { DeviceError, INFO_ONLY, Link, TimeoutError } = M["link.mjs"], { BUSY_MSG, Session, connect, listPorts } = M["session.mjs"];
  const { ID, SoundModel } = M["tab_sound.mjs"], { headerModel } = M["header.mjs"];
  const { CMD, PUSH, SCOPE, NONE, SF } = P;
  let passed = 0, failed = 0;
  const ok = (cond, what) => { if (cond) passed++; else { failed++; log(`FAIL page: ${what}`); } };
  const data = await loadDeviceData();
  const dev = (o) => createMockDevice(data, o);
  /** one access holding the ports of several mocks (and plain ports that record what they get) */
  const access = (...devs) => {
    const a = Object.assign(new EventTarget(), { inputs: new Map(), outputs: new Map(), sysexEnabled: true });
    devs.forEach((d, n) => {
      for (const p of d.access.inputs.values()) a.inputs.set(`${n}-in`, p);
      for (const p of d.access.outputs.values()) a.outputs.set(`${n}-out`, p);
    });
    return a;
  };
  const isInfo = (f) => { try { return P.decodeRequest(f).cmd === CMD.INFO; } catch { return false; } };
  const editorFrame = (f) => f[0] === 0xf0 && f[1] === 0x7d && f[2] === 0x48 && f[3] === 0x54 && f[f.length - 1] === 0xf7;

  {
    const a = access(dev()), port = a.outputs.values().next().value, send = port.send;
    port.send = (frame) => {
      if (P.decodeRequest(frame).cmd !== CMD.WATCH) return send(frame);
      setTimeout(() => {
        port.state = "disconnected";
        const event = Object.assign(new Event("statechange"), { port });
        a.onstatechange?.(event);
        a.dispatchEvent(event);
      });
    };
    const r = await connect(a, { timing: FAST });
    ok(!r.ok, "a disconnect during WATCH cannot complete the connection");
    r.session?.close();
  }
  {
    const a = access(dev()), input = a.inputs.values().next().value;
    const listeners = new Set();
    a.addEventListener = (ev, listener) => {
      listeners.add(listener);
      EventTarget.prototype.addEventListener.call(a, ev, listener);
    };
    a.removeEventListener = (ev, listener) => {
      listeners.delete(listener);
      EventTarget.prototype.removeEventListener.call(a, ev, listener);
    };
    const old = await connect(a, { timing: FAST });
    old.session.close();
    const active = await connect(a, { timing: FAST }), receive = input.onmidimessage;
    old.session.close();
    ok(active.ok && input.onmidimessage === receive && typeof receive === "function", "closing an old session leaves the current input handler in place");
    ok(listeners.size === 1, "only the active session is subscribed to state changes");
    active.session.close();
    ok(!listeners.size, "closing the session removes the state change listener");
  }

  /* ------------------------------------------------------------- connect / refuse --- */
  {
    const m = dev();
    const r = await connect(access(m), { timing: FAST });
    ok(r.ok && r.session.info.firmware === "1.0.0" && r.session.info.major === 1 && r.port === "Hortator"
      && r.session.state && isInfo(m.received[0]), "a Hortator connects; INFO first");
    r.session?.close();
  }
  {
    // macOS keeps the name it first saw for a device (CoreMIDI): a Hortator FM-1 that once ran Felucca shows up as "Felucca"
    const cached = dev({ name: "Felucca" }), r = await connect(access(cached), { timing: FAST });
    ok(r.ok && r.port === "Felucca" && isInfo(cached.received[0]), "a Hortator under an old port name (Felucca): INFO answers, connected");
    r.session?.close();
  }
  {
    const fel = dev({ name: "Felucca", editor: false }), stock = dev({ name: "FM-1", editor: false });
    const r = await connect(access(fel, stock), { timing: FAST });
    ok(!r.ok && r.why === "noeditor" && /Felucca/.test(r.message) && r.links.some((l) => /installer/.test(l.href))
      && fel.received.length === FAST.tries && stock.received.length === FAST.tries
      && [...fel.received, ...stock.received].every(isInfo), "upstream Felucca / stock FM-1: only INFO asked, no answer, installer link");
  }
  {
    const iac = dev({ name: "IAC Driver Bus 1" }), r = await connect(access(iac), { timing: FAST });
    ok(!r.ok && r.why === "none" && /No compatible FM-1/.test(r.message) && r.search && iac.received.length === 0,
      "other gear: nothing sent unasked; the page offers to search the other ports");
    const r2 = await connect(access(iac), { timing: FAST, all: true });
    ok(r2.ok && r2.port === "IAC Driver Bus 1" && isInfo(iac.received[0]), "search other ports (the user's click): a Hortator under any name connects");
    r2.session?.close();
  }
  {
    const upd = dev({ name: "Felucca Update" }), r = await connect(access(upd), { timing: FAST, all: true });
    ok(!r.ok && r.why === "update" && /update/i.test(r.message) && upd.received.length === 0, "an FM-1 in update mode: never asked, even when searching");
  }
  {
    const old = dev({ editor: false }), r = await connect(access(old), { timing: FAST });
    const seqs = new Set(old.received.map((f) => f[5]));
    ok(!r.ok && r.why === "noeditor" && /Install an editor-compatible firmware/.test(r.message) && old.received.length === FAST.tries
      && old.received.every(isInfo) && seqs.size === 1, "an older Hortator (no editor): INFO x3 (one seq), nothing else, update message");
  }
  {
    const nw = dev({ major: 2 }), r = await connect(access(nw), { timing: FAST });
    ok(!r.ok && r.why === "newer" && /newer Hortator/.test(r.message) && r.links.some((l) => /releases/.test(l.href))
      && nw.received.length === 1 && isInfo(nw.received[0]), "a newer major: refused after INFO alone, release link");
    const ol = dev({ major: 0 }), r2 = await connect(access(ol), { timing: FAST });
    ok(!r2.ok && r2.why === "older" && ol.received.every(isInfo), "an older major: refused, update message");
    const mg = dev({ magic: "FELUCCA" }), r3 = await connect(access(mg), { timing: FAST });
    ok(!r3.ok && r3.why === "magic" && mg.received.every(isInfo), "another magic: refused");
    const mn = dev({ minor: 9 }), r4 = await connect(access(mn), { timing: FAST });
    ok(r4.ok, "the same major with a newer minor: connected");
    r4.session?.close();
  }
  {
    const fel = dev({ name: "Felucca", editor: false }), stock = dev({ name: "M-VAVE FM-1", editor: false }), h = dev({ name: "Hortator 8ch MIDI 1" });
    const r = await connect(access(fel, stock, h), { timing: FAST });
    ok(r.ok && r.port === "Hortator 8ch MIDI 1" && fel.received.length === FAST.tries && stock.received.length === FAST.tries
      && [...fel.received, ...stock.received].every(isInfo), "Felucca + stock + Hortator: the Hortator connects, the others got INFO only");
    r.session?.close();
    const off = dev();
    for (const p of [...off.access.inputs.values(), ...off.access.outputs.values()]) p.state = "disconnected";
    ok(!listPorts(access(off)).fm1.length, "a disconnected port is not asked");
  }
  {
    const m = dev({ caps: P.CAP.LIVE }), r = await connect(access(m), { timing: FAST });
    const n = m.received.length;
    const e = await r.session.request(CMD.STEPS_GET, { slot: NONE, var: 0, track: 0 }).catch((x) => x);
    ok(r.ok && !r.session.has(CMD.BACKUP_LIST) && r.session.has(CMD.SET) && /Not in this firmware/.test(e.message)
      && m.received.length === n, "a missing capability: hidden, nothing sent");
    r.session.close();
  }

  /* ------------------------------------------------------------- whitelist --- */
  {
    const sent = [], l = new Link((f) => sent.push(f), { allow: INFO_ONLY, timeout: 20 });
    const e1 = await l.request(CMD.SET, { scope: 0, track: NONE, id: 1, value: 3 }).catch((x) => x);
    l.allow = null;
    const e2 = await l.request(0, {}).catch((x) => x), e3 = await l.request(0x7f, {}).catch((x) => x);
    const e4 = await l.request(CMD.SET, { scope: 0, track: NONE, id: 1, value: 99999 }).catch((x) => x);
    ok(/not allowed/.test(e1.message) && e2 instanceof P.ProtoError && e3 instanceof P.ProtoError && e4 instanceof P.ProtoError
      && sent.length === 0, "before identifying only INFO; unknown commands and bad values never leave");
    l.close();
  }
  {
    const fel = dev({ name: "Felucca", editor: false }), other = dev({ name: "Launchpad X" }), m = dev();
    const r = await connect(access(fel, other, m), { timing: { ...FAST, timeout: 300 } });
    const s = r.session, snd = new SoundModel(s);
    await snd.load();
    await snd.set(SCOPE.TRACK, ID.MODEL, 3);
    await snd.set(SCOPE.GLOBAL, 0, 100);
    await s.select(4);
    await until(() => !snd.loading);
    m.turn(4, m.P.E0, 5);
    await until(() => !snd.loading && s.link.idle);
    const all = m.received;
    const firstReply = 1; // INFO's reply came before anything else went out
    ok(all.length > 50 && all.every((f) => editorFrame(f) && P.SCHEMA[P.decodeRequest(f).cmd] && f[5] < 0x7f)
      && isInfo(all[0]) && all.slice(firstReply).every((f) => P.decodeRequest(f).cmd !== CMD.INFO || f === all[0]),
      `a whole session: ${all.length} frames, every one F0 7D 48 54 from the table, INFO first`);
    ok(fel.received.length > 0 && fel.received.every(isInfo) && other.received.length === 0, "the Felucca port got INFO only, other gear nothing");
    s.close();
    snd.destroy();
    const src = ["app.mjs", "session.mjs", "link.mjs", "header.mjs", "ui.mjs", ...readdirSync(HERE).filter((f) => /^tab_.*\.mjs$/.test(f))]
      .map((f) => [f, readFileSync(join(HERE, f), "utf8")]);
    const senders = src.filter(([, t]) => /\.send\(/.test(t)).map(([f]) => f);
    const encoders = src.filter(([, t]) => /encodeRequest\(/.test(t)).map(([f]) => f);
    ok(senders.join() === "session.mjs" && encoders.join() === "link.mjs" && !src.some(([, t]) => /0xf0\s*,\s*0x(00|22)/i.test(t)),
      "one sender (session.mjs -> Link), one encoder (link.mjs -> encodeRequest), no raw update / key frames");
  }

  /* ------------------------------------------------------------- the queue --- */
  {
    const sent = [], pushes = [], timeouts = [];
    const l = new Link((f) => sent.push(P.decodeRequest(f)), { timeout: 20, tries: 3, onPush: (p) => pushes.push(p),
      onTimeout: (c) => timeouts.push(c) });
    const reply = (q, body) => l.receive(P.encodeReply(q.cmd, q.seq, 0, body));
    const a = l.request(CMD.WATCH, { on: 1 }), b = l.request(CMD.SELECT, { track: 2 }), c = l.request(CMD.SELECT, { track: 3 });
    ok(sent.length === 1 && sent[0].cmd === CMD.WATCH && sent[0].seq === 0, "one request in flight");
    l.receive(P.encodeReply(CMD.WATCH, 5, 0, { on: 1 })); // another seq: not its reply
    l.receive(P.encodePush(PUSH.STEPS_CHANGED, { slot: 0, var: 0, track: 1 }));
    l.receive([0xf8]); // clock
    ok(sent.length === 1 && pushes.length === 1 && pushes[0].cmd === PUSH.STEPS_CHANGED, "a wrong seq is ignored; a push between is delivered");
    reply(sent[0], { on: 1 });
    ok((await a).on === 1 && sent.length === 2 && sent[1].seq === 1 && sent[1].cmd === CMD.SELECT, "the reply frees the queue: next seq");
    const t0 = Date.now();
    const eb = await b.catch((x) => x);
    ok(eb instanceof TimeoutError && sent.length === 5 && sent.slice(1, 4).every((x) => x.seq === 1 && x.args.track === 2)
      && timeouts.length === 1 && Date.now() - t0 >= 55, "no reply: 3 tries of the same frame (same seq), then a timeout");
    reply(sent[4], { track: 3 });
    ok((await c).track === 3 && sent[4].seq === 2, "the next request takes the next seq");
    l.seq = 125;
    const d = l.request(CMD.SELECT, { track: 1 });
    reply(sent[5], { track: 1 });
    await d;
    const e = l.request(CMD.SELECT, { track: 1 });
    ok(sent[5].seq === 126 && sent[6].seq === 0, "seq wraps 126 -> 0 (7F is the push mark)");
    const k1 = l.request(CMD.SET, { scope: 0, track: NONE, id: 2, value: 10 }, { key: "k" });
    const k2 = l.request(CMD.SET, { scope: 0, track: NONE, id: 2, value: 20 }, { key: "k" });
    reply(sent[6], { track: 1 });
    await e;
    ok(sent.length === 8 && sent[7].args.value === 20 && k1 === k2, "queued SETs of one knob coalesce: the latest value goes");
    l.receive(P.encodeReply(CMD.SET, sent[7].seq, 2, { detail: 18, msg: "ACID ON 2 TRACKS" }));
    const ek = await k1.catch((x) => x);
    ok(ek instanceof DeviceError && ek.rc === 2 && ek.detail === 18 && ek.message === "ACID ON 2 TRACKS", "rc != 0: the device's message");
    l.request(CMD.SAVE, { slot: NONE }).catch(() => {});
    await sleep(30);
    ok(sent.length === 9, "SAVE waits its long timeout");
    const piece = P.encodeReply(CMD.SAVE, sent[8].seq, 0, { slot: 0, state: { playing: 0, slot: 0, var: 0, qslot: 127, qvar: 127,
      sel: 0, flags: 0, used: 1, dirty: 0, vmask: [1, 1, 1, 1] } });
    l.receive(piece.slice(0, 10)); // a SysEx in two pieces
    l.receive(piece.slice(10));
    ok(!l.cur, "a reply in pieces is joined");
    l.close();
  }
  {
    const m = dev(), r = await connect(access(m), { timing: { ...FAST, timeout: 200 } }), s = r.session;
    m.faults.noReply = 2;
    const n = m.received.length, got = await s.request(CMD.SELECT, { track: 6 });
    const tries = m.received.slice(n);
    ok(got.track === 6 && tries.length === 3 && new Set(tries.map((f) => f[5])).size === 1 && m.sel === 6 && !s.busy,
      "two lost frames: the third try (same seq) is answered");
    s.close();
  }

  /* ------------------------------------------------------------- the Sound tab --- */
  {
    const m = dev(), r = await connect(access(m), { timing: { ...FAST, timeout: 300 } }), s = r.session;
    const snd = new SoundModel(s), errors = [];
    snd.on("error", (x) => errors.push(x));
    await snd.load();
    const titles = snd.groups.map((g) => g.title), byTitle = (t) => snd.groups.find((g) => g.title === t);
    const labelOf = (scope, id) => snd.descOf(scope, id)?.label;
    const valuesMatch = () => m.tracks[m.sel].p.every((v, id) => snd.value(SCOPE.TRACK, id)?.value === v)
      && m.g.every((v, id) => snd.value(SCOPE.GLOBAL, id)?.value === v);
    ok(["SOUND", "LAYER", "FILTER", "FX", "INSERT", "SLICER", "RESON", "LFO 1", "LFO 2", "DEST 1", "DLY", "GLOBAL"].every((t) => titles.includes(t))
      && !titles.includes("SONG") && byTitle("SOUND").ids.length > 8, `pages from PAGES, merged by title (${titles.length}: ${titles.join(" ")})`);
    ok(byTitle("INSERT").ids.includes(m.P.SRR) && labelOf(SCOPE.TRACK, m.P.SRR) === "SRR" && byTitle("INSERT").ids.includes(m.P.ITYPE)
      && byTitle("DLY").scope === SCOPE.GLOBAL && byTitle("DLY").ids.includes(m.G.DMODE)
      && snd.descOf(SCOPE.GLOBAL, m.G.DMODE).names.join() === "NORM,PING", "SRR, INSERT and DLY MODE appear by themselves");
    const lfo = (n) => byTitle(`LFO ${n}`).ids, lfoNames = (n) => lfo(n).map((id) => data.P[id]).join();
    ok(!titles.includes("LFO") && lfoNames(1) === "LFO1_WAVE,LFO1_RATE,LFO1_MORPH,LFO1_PHASE,LFO1_TRIG,LFO1_MODE"
      && lfoNames(2) === lfoNames(1).replaceAll("LFO1", "LFO2") && P.GR.LFO === data.gr.LFO
      && new Set(lfo(1).map((id) => labelOf(SCOPE.TRACK, id))).size === 6, "LFO: two groups, LFO 1 and LFO 2, each knob once");
    ok(ID.MODEL === m.P.MODEL && ID.RMODEL === m.P.RMODEL && ID.ITYPE === m.P.ITYPE && ID.GMODE === m.G.GMODE,
      "the ids the page names = core.h (device_data.json)");
    const md = snd.descOf(SCOPE.TRACK, ID.MODEL);
    ok(md.names.length === data.models.length && md.order && md.order.length === data.models.length
      && snd.value(SCOPE.TRACK, ID.MODEL).text === data.models[m.tracks[m.sel].p[0]].name, "MODEL: every name, the device's order");
    ok(snd.track === m.sel && valuesMatch() && snd.value(SCOPE.TRACK, m.P.E0).text !== "" && snd.value(SCOPE.GLOBAL, m.G.BPM).unit === "BPM",
      "values = the device's, with its texts");

    /* the device -> the page */
    m.turn(m.sel, m.P.E0 + 1, 99);
    await until(() => snd.value(SCOPE.TRACK, m.P.E0 + 1).value === 99);
    ok(snd.value(SCOPE.TRACK, m.P.E0 + 1).value === 99 && snd.value(SCOPE.TRACK, m.P.E0 + 1).text === "99", "a knob turned on the FM-1 moves here (CHANGED)");
    m.turnGlobal(m.G.BPM, 133);
    await until(() => snd.value(SCOPE.GLOBAL, m.G.BPM).value === 133);
    ok(snd.value(SCOPE.GLOBAL, m.G.BPM).text === "133", "a global turned on the FM-1 moves here");
    m.select(3);
    await until(() => snd.track === 3 && !snd.loading);
    ok(snd.track === 3 && s.state.sel === 3 && valuesMatch() && headerModel(s).sel === 3, "a track selected on the FM-1: the page follows (STATE)");
    const other = data.models.findIndex((x) => x.name === "K909");
    m.turn(3, m.P.MODEL, other);
    await until(() => !snd.loading && snd.value(SCOPE.TRACK, 0).value === other);
    await until(() => !snd.loading && labelOf(SCOPE.TRACK, m.P.E0 + 1) === data.models[other].edit[1].label);
    ok(snd.value(SCOPE.TRACK, 0).text === "K909" && [0, 1, 2, 3].every((k) => labelOf(SCOPE.TRACK, m.P.E0 + k) === data.models[other].edit[k].label)
      && valuesMatch(), "the MODEL changed on the FM-1: SOUND knobs described again");

    /* the page -> the device */
    const sv = await snd.set(SCOPE.TRACK, m.P.E0 + 2, 50);
    ok(m.tracks[3].p[m.P.E0 + 2] === 50 && sv.text === snd.value(SCOPE.TRACK, m.P.E0 + 2).text && snd.edited === 1, "SET: the device's value and text");
    await snd.set(SCOPE.TRACK, m.P.E0 + 2, 9999);
    ok(snd.value(SCOPE.TRACK, m.P.E0 + 2).value === m.tracks[3].p[m.P.E0 + 2] && m.tracks[3].p[m.P.E0 + 2] <= 127, "SET out of range: shows what the device kept");
    await s.select(5);
    await until(() => snd.track === 5 && !snd.loading);
    ok(m.sel === 5 && snd.track === 5 && valuesMatch() && headerModel(s).sel === 5, "a track chosen here is selected on the FM-1");
    const acid = data.consts.ACID;
    await snd.set(SCOPE.TRACK, ID.MODEL, acid);
    await until(() => !snd.loading);
    ok(m.tracks[5].p[0] === acid && snd.value(SCOPE.TRACK, 0).text === "ACID" && labelOf(SCOPE.TRACK, m.P.E0) === data.models[acid].edit[0].label
      && valuesMatch() && snd.preset === data.presets.findIndex((x) => x.model === acid) && snd.edited === 0,
    "the MODEL changed here: the model's first factory preset, the track and its SOUND page follow");
    m.g[m.G.CLOCK] = 1;
    const bpm = m.g[m.G.BPM], rb = await snd.set(SCOPE.GLOBAL, m.G.BPM, bpm + 7);
    m.g[m.G.CLOCK] = 0;
    ok(rb.rc === 0 && snd.value(SCOPE.GLOBAL, m.G.BPM).value === bpm && m.g[m.G.BPM] === bpm,
      "SET BPM while following a clock: rc 0, the page shows the value the device kept");
    m.tracks[6].p[0] = acid;
    await s.select(7);
    await until(() => snd.track === 7 && !snd.loading);
    const before = snd.value(SCOPE.TRACK, 0).value;
    const ra = await snd.set(SCOPE.TRACK, ID.MODEL, acid);
    ok(ra === null && errors.includes("ACID ON 2 TRACKS") && snd.value(SCOPE.TRACK, 0).value === before && m.tracks[7].p[0] === before,
      "a refusal: the device's message, the value as the device kept it");
    m.turnGlobal(m.G.GMODE, 1);
    await until(() => !snd.loading && byTitle("GRIDS")?.ids.includes(m.G.GLEN1));
    ok(byTitle("GRIDS").ids.includes(m.G.GLEN1), "G_GMODE changed: PAGES read again (GRIDS shows LEN)");
    const pid = snd.preset === 5 ? 6 : 5;
    m.tracks[7].pre = pid; // what PRESET_LOAD changes and no push carries (the preset id)
    m.tracks[6].pre = 0;
    s.reloaded({ track: 6 });
    await sleep(5);
    const not6 = !snd.loading && snd.preset !== pid;
    s.reloaded({ track: 7 });
    await until(() => !snd.loading && snd.preset === pid);
    ok(not6 && snd.preset === pid && valuesMatch(), "reload { track }: the Sound tab reads its track again (another track: nothing)");

    /* the header */
    m.play();
    await until(() => headerModel(s).playing);
    const hm = headerModel(s);
    ok(hm.play === "PLAY" && hm.slot === "A*" && hm.variation === "VAR 1" && hm.slots[0].dirty && hm.slots[3].used === false
      && hm.firmware === "1.0.0" && hm.status === "", "header: PLAY, A* (unsaved), VAR 1, D empty");
    m.stop();
    const fake = (flags, busy) => headerModel({ busy, info: { firmware: "1.0.0" }, state: { ...s.state, flags } });
    const other09 = dev({ firmware: "0.9.9" }), r09 = await connect(access(other09), { timing: FAST });
    ok(headerModel(r09.session).firmware === "0.9.9" && headerModel(r09.session).port === "Hortator",
      "header: the firmware version is INFO's (not written in the page), then the port's name");
    r09.session.close();
    ok(fake(SF.RESTORING, false).status === "RESTORING" && fake(0, true).status === BUSY_MSG && fake(SF.SONG, false).status === "SONG",
      "header: RESTORING, FM-1 busy (update?), SONG");

    /* the update silence */
    const busy = [], resync = [];
    s.on("busy", (x) => busy.push(x));
    s.on("resync", () => resync.push(1));
    await until(() => s.link.idle && !snd.loading);
    m.updateFrame(); // update traffic: the device is silent 10 s
    const n = m.received.length;
    const lost = await snd.set(SCOPE.TRACK, m.P.E0, 1);
    ok(lost === null && s.busy && busy[0] === true && headerModel(s).status === BUSY_MSG, "update traffic: no answer -> FM-1 busy (update?)");
    const rej = await s.request(CMD.GET, { scope: 0, track: NONE, id: 0, count: 1 }).catch((x) => x);
    await until(() => m.received.length >= n + FAST.tries + 2); // INFO, INFO ... (300 ms each here, 25 ms apart)
    ok(rej.message === BUSY_MSG && m.received.slice(n, n + FAST.tries).every((f) => f[4] === CMD.SET)
      && m.received.slice(n + FAST.tries).every(isInfo) && m.received.length >= n + FAST.tries + 2,
      "busy: nothing but INFO goes out, after the silence");
    m.advance(P.TIMING.silence);
    await until(() => !s.busy && resync.length && !snd.loading, 2000);
    m.turn(m.sel, m.P.E0 + 3, 7);
    await until(() => snd.value(SCOPE.TRACK, m.P.E0 + 3).value === 7);
    ok(!s.busy && busy.join() === "true,false" && resync.length === 1 && valuesMatch(), "the FM-1 answers again: resync, WATCH, values read again");
    s.close();
    snd.destroy();
  }

  /* big transfers while playing with SYNC out on (EDITOR_PROTOCOL.md §4 rule 8): Stop / Continue / Cancel */
  {
    const { G_SYNC, JITTER_MSG, JITTER_CHOICES, clockGuard } = M["session.mjs"];
    const m = dev(), r = await connect(access(m), { timing: FAST }), s = r.session, asked = [], notes = [];
    const answer = (a) => async (msg, opts) => { asked.push([msg, opts.join()]); return a; };
    ok(G_SYNC === data.G.indexOf("SYNC") && JITTER_MSG === "Clock out may jitter during the transfer — stop first?"
      && JITTER_CHOICES.join() === "Stop,Continue,Cancel", "SYNC is core.h's G_SYNC; the question and its three answers");
    m.g[G_SYNC] = 1;
    ok(await clockGuard(s, answer("Cancel")) && !asked.length, "stopped (SYNC on): no question, the transfer goes");
    m.play();
    m.g[G_SYNC] = 0;
    await until(() => s.state.playing);
    ok(await clockGuard(s, answer("Cancel")) && !asked.length, "playing, SYNC off: no question");
    m.g[G_SYNC] = 3;
    ok(!(await clockGuard(s, answer("Cancel"))) && asked.length === 1 && asked[0][0] === JITTER_MSG && asked[0][1] === "Stop,Continue,Cancel",
      "playing, SYNC out on: asked; Cancel drops the transfer");
    ok(await clockGuard(s, answer("Continue")), "Continue: the transfer goes while playing");
    const n = m.received.length, g = clockGuard(s, answer("Stop"), (t) => notes.push(t), 2000);
    await until(() => notes.length);
    const sent = m.received.slice(n).map((f) => P.decodeRequest(f).cmd);
    ok(/Press STOP on the FM-1/.test(notes[0]) && sent.every((c) => c === CMD.GET || c === CMD.WATCH), "Stop: the player is told to press STOP on the FM-1 (protocol 1 has no stop command): nothing else sent");
    m.stop();
    ok(await g && !s.state.playing, "... the transfer starts once the FM-1 stopped (STATE)");
    m.play();
    await until(() => s.state.playing);
    ok(!(await clockGuard(s, answer("Stop"), (t) => notes.push(t), 80)) && /kept playing/.test(notes.at(-1)), "Stop, but it keeps playing: dropped after the wait");
    m.stop();
    s.close();
    const src = (f) => readFileSync(join(HERE, f), "utf8");
    const pr = src("tab_presets.mjs"), pj = src("tab_projects.mjs"), pt = src("tab_patterns.mjs");
    const guarded = (t, re) => re.test(t);
    ok(guarded(pr, /read: async[\s\S]{0,300}clockOk\(\)[\s\S]{0,80}readDevice/) && guarded(pr, /write: async[\s\S]{0,400}clockOk\(\)[\s\S]{0,400}m\.write\(/)
      && ["backupProject", "backupAll", "restoreProjectFile", "restoreAll", "copySlot"].every((f) => new RegExp(`clockOk\\(\\)\\)?\\)? ?(return; const r = )?(await )?m\\.${f}\\(`).test(pj))
      && /clockGuard\(s, chooser\(ctx\)[^\n]*\n[^\n]*\n\s*await m\.copy\(/.test(pt),
    "the tabs ask before their big transfers: Presets Read / Write, Projects Back up / Back up all / Restore / Restore all / Copy, Patterns Copy");
  }

  /* one editor per browser: two tabs, one FM-1 ------------------------------------------------------------------ */
  for (const mode of ["locks", "channel"]) {
    const locks = mode === "locks" ? fakeLocks() : null, name = `hortator-editor-test-${mode}`, m = dev();
    const tab = (id) => { // what app.mjs does with a SingleTab: connect while it holds it, disconnect when it is taken
      const t = { id, session: null, notices: [], sent: 0 };
      t.single = new SingleTab({ locks, name, id, onLost: () => { t.session?.close("taken"); t.session = null; t.notices.push("taken"); } });
      t.connect = async () => { const r = await connect(access(m), { timing: { ...FAST, keepAlive: 20 }, onSend: () => t.sent++ }); t.session = r.session; return r; };
      return t;
    };
    const one = tab("one"), two = tab("two");
    ok(await one.single.claim() && (await one.connect()).ok && one.single.mode === mode, `${mode}: the first tab takes the editor and connects`);
    ok(!(await two.single.claim()) && !two.single.held, `${mode}: a second tab finds it open in another tab (it shows "Use here")`);
    await sleep(30);
    ok(one.sent > 2 && one.session.connected, `${mode}: (the first tab's WATCH keep-alive runs)`);
    ok(await two.single.takeOver(500) && two.single.held && !one.single.held && one.notices.join() === "taken" && !one.session,
      `${mode}: "Use here": the first tab disconnects and lets go, the second has it`);
    const n = m.received.length, r2 = await two.connect();
    const later = m.received.slice(n).map((f) => P.decodeRequest(f));
    ok(r2.ok && later[0].cmd === CMD.INFO && two.session.connected, `${mode}: the second tab connects (INFO first): one session on the FM-1`);
    const s1 = one.sent;
    await sleep(60);
    ok(one.sent === s1 && two.sent > 2, `${mode}: the first tab sends nothing more; the second's keep-alive runs`);
    ok(!(await one.single.claim()) && await one.single.takeOver(500) && !two.session && two.notices.join() === "taken",
      `${mode}: and back: the first tab's "Use here" takes it again`);
    one.single.close();
    two.single.close();
  }
  { // a holder that does not answer (frozen): after the wait its lock is taken anyway (steal), and it learns it
    const locks = fakeLocks(), lost = [];
    const a = new SingleTab({ locks, name: "frozen", id: "a", Channel: null, onLost: () => lost.push("a") });
    const b = new SingleTab({ locks, name: "frozen", id: "b", Channel: null });
    ok(await a.claim() && !(await b.claim()), "a frozen holder: the second tab finds it held");
    const t0 = Date.now();
    ok(await b.takeOver(60) && b.held && Date.now() - t0 >= 55, "... Use here waits, then takes the lock");
    await sleep(5);
    ok(lost.join() === "a" && !a.held, "... and the frozen tab, when it runs again, disconnects");
    const none = new SingleTab({ locks: null, Channel: null });
    ok(await none.claim() && none.mode === "none", "no Web Locks, no BroadcastChannel: every tab may connect (as before)");
  }

  /* busy for long (an update session: the FM-1 holds one SysEx frame, a probe could cost the update a retry): the page
   * waits the device's silence, then backs off, then stops asking until Reconnect */
  {
    const T = { ...FAST, silence: 120, backoff: 40, backoffMax: 160, giveUp: 600 };
    const sends = [], m = dev(), r = await connect(access(m), { timing: T, onSend: (f) => sends.push([Date.now(), f]) });
    const s = r.session, asleep = [];
    s.on("asleep", (x) => asleep.push(x));
    await until(() => s.link.idle);
    m.updateFrame(); // silent from now (mock time stands still: it never answers by itself)
    const n0 = sends.length;
    await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
    const t0 = Date.now();
    ok(s.busy && !s.asleep, "an update: busy");
    await until(() => s.asleep, 3000);
    const probes = sends.slice(n0 + FAST.tries).map(([t, f]) => [t - t0, f]);
    const gaps = probes.map(([t], i) => t - (i ? probes[i - 1][0] : 0));
    const want = [120, 40, 80, 160, 160, 40]; // the silence, then 40 80 160 160 (the cap), the last at 600 ms (giveUp)
    ok(s.asleep && asleep.join() === "true" && probes.every(([, f]) => isInfo(f)) && probes.length === want.length
      && gaps.every((g, i) => g >= want[i] - 2 && g <= want[i] + T.timeout + 60),
    `busy: nothing for the silence, then one INFO at a time backing off (gaps ${gaps.join(" ")} ms), then asleep`);
    ok(headerModel(s).status === sessionMod.ASLEEP_MSG && headerModel(s).asleep, "asleep: the header says Reconnect");
    const n1 = sends.length;
    await sleep(400);
    ok(sends.length === n1, "asleep: nothing more goes out, however long");
    m.advance(P.TIMING.silence); // the update ended, the FM-1 answers again
    s.reconnect();
    await until(() => !s.busy && s.link.idle, 2000);
    ok(!s.busy && !s.asleep && asleep.join() === "true,false" && isInfo(sends[n1][1]) && sends[n1][0] - Date.now() < 50,
      "Reconnect: INFO at once, answered: connected again");
    s.close();
  }

  /* S50-F01: one connection phase; a transition is published after the state changed, so a synchronous listener sees it */
  {
    const T = { ...FAST, silence: 60, backoff: 30, backoffMax: 60, giveUp: 200 };
    const m = dev(), r = await connect(access(m), { timing: T });
    const s = r.session, seen = [];
    await until(() => s.link.idle);
    m.updateFrame();
    await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
    await until(() => s.asleep, 3000);
    s.on("asleep", (x) => seen.push({ x, asleep: s.asleep, busy: s.busy, status: headerModel(s).status }));
    s.reconnect(); // the FM-1 is still silent
    ok(seen.length === 1 && seen[0].x === false && seen[0].asleep === false && seen[0].busy === true && seen[0].status === BUSY_MSG,
      "reconnect: a synchronous asleep listener already sees asleep false, still busy, and the header's busy words");
    await until(() => s.asleep, 3000);
    ok(seen.length === 2 && seen[1].x === true && seen[1].asleep === true && seen[1].busy === true && seen[1].status === sessionMod.ASLEEP_MSG,
      "... the next probe fails: asleep again, a listener sees asleep true");
    s.close();
    ok(!s.connected && !s.busy && !s.asleep, "closed while asleep: not connected, and no recoverable busy phase");
  }
  {
    const T = { ...FAST, silence: 300, backoff: 40, backoffMax: 80, giveUp: 900 };
    const m = dev(), r = await connect(access(m), { timing: T });
    const s = r.session;
    await until(() => s.link.idle);
    m.updateFrame();
    await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
    ok(s.busy && !s.asleep && s.connected, "waiting for the silence: busy");
    s.close();
    ok(!s.connected && !s.busy && !s.asleep && headerModel(s).status !== BUSY_MSG,
      "closed while waiting (backoff): not connected, not busy, not asleep");
    await sleep(80);
    ok(!s.busy && !s.connected, "... and nothing revives it (the pending probe is gone)");
  }
  { // a busy listener closes the session when the silence is announced: it stays closed, no probe follows
    const T = { ...FAST, silence: 40, backoff: 30, backoffMax: 60, giveUp: 600 };
    const sends = [], m = dev(), r = await connect(access(m), { timing: T, onSend: (f) => sends.push(f) });
    const s = r.session;
    await until(() => s.link.idle);
    s.on("busy", (x) => { if (x) s.close(); });
    m.updateFrame();
    await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
    await until(() => !s.connected, 3000);
    const n = sends.length;
    await sleep(150);
    ok(!s.connected && !s.busy && !s.asleep && sends.length === n,
      "a busy listener closes the session: it stays closed (not restored to backoff), and no probe goes out");
  }
  { // the FM-1 answers the probe, the session closes while WATCH is out: no resync, no ready, no busy false for a closed session
    const T = { ...FAST, silence: 60, backoff: 30, backoffMax: 60, giveUp: 600 };
    let armed = false, sref = null;
    const m = dev(), r = await connect(access(m), { timing: T, onSend: (f) => { if (armed && f[4] === CMD.WATCH) { armed = false; sref.close(); } } });
    const s = sref = r.session, ev = [];
    await until(() => s.link.idle);
    m.updateFrame();
    await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
    s.on("resync", () => ev.push("resync"));
    s.on("busy", (x) => ev.push("busy " + x));
    armed = true;
    m.advance(P.TIMING.silence); // the update ended: the next probe is answered
    await until(() => !armed, 3000);
    await sleep(60);
    ok(!s.connected && !s.busy && !ev.includes("resync"), `closed while WATCH is out after the probe: no resync (${ev.join(",")})`);
  }
  /* ED01/R03: a provisional connection belongs to one revocable attempt ------------------------------------------------ */
  {
    /** a tab as app.mjs wires it: a SingleTab whose loss revokes the attempt (and closes an established session) */
    const mkTab = (locks, name, id, m, hold = {}) => {
      const t = { id, attempts: new Attempts(), log: [], session: null, sent: [], releases: [] };
      t.single = new SingleTab({ locks, name, id, onLost: () => { t.attempts.revoke(); t.session?.close("taken"); t.session = null; t.log.push("lost"); } });
      const a = access(m), out = a.outputs.values().next().value, send = out.send.bind(out);
      out.send = (f) => {
        const cmd = P.decodeRequest(f).cmd;
        t.sent.push(cmd);
        if (hold.cmd === cmd && !hold.open) { hold.seen = (hold.seen || 0) + 1; return undefined; }   // the request goes nowhere: no answer (paused)
        return send(f);
      };
      t.hide = () => hidePage({ attempts: t.attempts, single: t.single, getSession: () => t.session });
      t.access = a;
      t.permission = null;
      t.getAccess = () => new Promise((res) => { t.permission = () => res(a); if (hold.noPrompt) res(a); });
      t.go = (opts = {}) => attemptConnect({ attempts: t.attempts, single: t.single, getAccess: t.getAccess,
        connect: (acc, o) => connect(acc, { ...o, timing: { ...FAST, timeout: 600, longTimeout: 600 } }), opts, ui: {
          taken: () => t.log.push("taken"), busy: (on) => t.log.push(`busy ${on}`), start: () => t.log.push("start"),
          say: (r) => t.log.push(`say ${r ? r.message || "msg" : "null"}`), started: (s) => { t.session = s; t.log.push("started"); } } });
      return t;
    };
    const quiet = (t, n0) => t.sent.length === n0;
    const published = (t) => t.log.some((x) => x === "started" || x.startsWith("say") || x === "busy false");

    { // permission prompt open when another tab takes the editor: its answer arrives late and is discarded
      const locks = fakeLocks(), m = dev(), name = "r03-perm";
      const A = mkTab(locks, name, "A", m), B = mkTab(locks, name, "B", dev());
      ok(await A.single.claim(), "R03: tab A holds the editor");
      const run = A.go();
      await sleep(5);
      await B.single.takeOver(200);
      ok(B.single.held && A.log.includes("lost"), "R03: tab B took the editor; A's loss revoked its attempt");
      const n0 = A.sent.length;
      A.permission();                                    // the prompt resolves after the revocation
      await run;
      await sleep(40);
      ok(quiet(A, n0) && !A.session && !published(A), `R03: a late permission answer starts no MIDI request and publishes nothing (${A.log.join("|")})`);
    }
    for (const cmdName of ["INFO", "WATCH"]) { // INFO / WATCH paused when the editor is taken: the provisional port is closed, nothing goes out afterwards
      const locks = fakeLocks(), name = `r03-${cmdName}`, m = dev(), hold = { cmd: CMD[cmdName] };
      const A = mkTab(locks, name, "A", m, { ...hold, noPrompt: true }), B = mkTab(locks, name, "B", dev());
      const input = A.access.inputs.values().next().value;
      ok(await A.single.claim(), `R03 ${cmdName}: A holds the editor`);
      const run = A.go();
      await until(() => A.sent.includes(CMD[cmdName]), 2000);
      ok(A.sent.includes(CMD[cmdName]), `R03 ${cmdName}: the attempt is waiting on ${cmdName}`);
      await B.single.takeOver(200);
      const n0 = A.sent.length;
      await run;
      await sleep(4 * FAST.timeout);                     // (long after the abort: a live retry would have gone out by now)
      ok(quiet(A, n0) && !A.session && !published(A), `R03 ${cmdName}: revoked while ${cmdName} is out: no retry, no session, no message (${A.log.join("|")})`);
      ok(input.onmidimessage === null || input.onmidimessage === undefined, `R03 ${cmdName}: the provisional session's MIDI handler is detached`);
    }
    { // loss followed by immediate reacquisition by the original tab: the old attempt stays dead, a new one connects
      const locks = fakeLocks(), name = "r03-reacquire", m = dev(), hold = { cmd: CMD.INFO, noPrompt: true };
      const A = mkTab(locks, name, "A", m, hold), B = mkTab(locks, name, "B", dev());
      await A.single.claim();
      const old = A.go();
      await until(() => A.sent.includes(CMD.INFO), 2000);
      await B.single.takeOver(200);                      // A loses it ...
      B.single.release();
      ok(await A.single.takeOver(200) && A.single.held, "R03: A took the editor back at once");
      await old;
      await sleep(4 * FAST.timeout);
      ok(!A.session && !published(A), `R03: the old attempt does not publish although A holds the editor again (${A.log.join("|")})`);
      hold.open = true;
      const A2 = A.log.length;
      await A.go();
      ok(A.session?.connected && A.log.slice(A2).includes("started"), "R03: a new attempt connects normally");
      A.session?.close();
    }
    { // a stale attempt's cleanup never closes a newer session
      const locks = fakeLocks(), name = "r03-newer", m = dev(), hold = { cmd: CMD.INFO, noPrompt: true };
      const A = mkTab(locks, name, "A", m, hold);
      await A.single.claim();
      const stale = A.go();
      await until(() => A.sent.includes(CMD.INFO), 2000);
      A.attempts.revoke();
      hold.open = true;
      await A.go();
      const mine = A.session;
      await stale;
      await sleep(4 * FAST.timeout);
      ok(mine && mine.connected && A.session === mine, "R03: the revoked attempt's cleanup left the newer session connected");
      mine?.close();
    }
    { // pagehide with an established session: the session is closed before the editor is let go, so a restored page sends nothing
      const locks = fakeLocks(), name = "r03-pagehide", m = dev();
      const A = mkTab(locks, name, "A", m, { noPrompt: true }), B = mkTab(locks, name, "B", dev());
      ok(await A.single.claim(), "R03 pagehide: A holds the editor");
      await A.go();
      const s = A.session;
      ok(s?.connected, "R03 pagehide: A has an established session");
      A.hide();
      ok(!s.connected && !A.single.held, "R03 pagehide: the session is closed and the editor let go together");
      await sleep(5);                                    // (a Web Lock is free a tick after release)
      ok(await B.single.claim() && B.single.held, "R03 pagehide: another tab takes the editor");
      const n0 = A.sent.length;
      await sleep(60);
      await s.request(CMD.SELECT, { track: 1 }).catch(() => {});
      ok(quiet(A, n0), "R03 pagehide: the restored page's old session sends no further request");
    }
    for (const mode of ["locks", "channel"]) { // pagehide while the claim is still pending: the attempt is revoked and a late claim is not kept
      const locks = mode === "locks" ? fakeLocks() : null, name = `r03-claim-${mode}`, m = dev();
      const A = mkTab(locks, name, "A", m, { noPrompt: true });
      const run = A.go();                                // (the claim is pending: no await yet)
      A.hide();
      await run;
      await sleep(250);                                  // (past the channel fallback's 150 ms ask window)
      ok(!A.session && !published(A) && !A.single.held && (!locks || !locks.held(name)),
        `R03 claim ${mode}: hiding the page during the claim: no attempt starts, no session, the editor is not kept (${A.log.join("|")})`);
      ok(A.sent.length === 0, `R03 claim ${mode}: nothing was sent`);
    }
    { // TALON-80-06: Connect while the startup claim of the same page is still pending: one acquisition, no false "taken", a usable connection
      const locks = fakeLocks({ defer: true }), name = "r03-coalesce", m = dev();
      const A = mkTab(locks, name, "A", m, { noPrompt: true });
      const startup = A.single.claim();                  // the page's own claim, grant still pending
      const run = A.go();                                // Connect clicked meanwhile
      await sleep(5);
      locks.flush();
      await startup; await run;
      ok(locks.requests() === 1, `R03 coalesce: one lock acquisition for the page (${locks.requests()})`);
      ok(!A.log.includes("taken") && A.session?.connected, `R03 coalesce: no false Taken notice and a usable connection (${A.log.join("|")})`);
      A.session?.close();
    }
    for (const kind of ["claim", "takeover"]) { // TALON-80-05: page-level ownership work is cancelled on pagehide
      if (kind === "claim") { // a delayed grant arrives after the page was hidden: not kept, not a lock held by a hidden page
        const locks = fakeLocks({ defer: true }), name = "r03-late-grant";
        const A = mkTab(locks, name, "A", dev(), { noPrompt: true }), B = mkTab(locks, name, "B", dev());
        const ep = A.single.epoch, p = A.single.claim();
        A.hide();
        locks.flush();
        ok(!(await p) && !A.single.held && A.single.epoch !== ep, "R03 late grant: the claim fails after pagehide, the epoch moved on (no stale UI update)");
        await sleep(5);
        const pb = B.single.claim();
        locks.flush();                                   // (the fake parks free grants: B's comes now)
        ok(await pb && B.single.held && !A.single.held, "R03 late grant: no lock retained by the hidden page; a newer owner takes it and is not released by it");
      } else { // a pending Use here on a frozen holder: cancelled, it falls through neither to a steal nor to a hold
        const locks = fakeLocks(), name = "r03-takeover-hide", lost = [];
        const holder = new SingleTab({ locks, name, id: "h", Channel: null, onLost: () => lost.push("h") });
        const B = mkTab(locks, name, "B", dev());
        ok(await holder.claim(), "R03 takeover: a frozen holder has the editor");
        const to = B.single.takeOver(150);
        await sleep(20);
        B.hide();                                        // the page goes away while "Use here" waits
        const got = await to;
        await sleep(200);                                // (past the timeout that would have stolen the lock)
        ok(got === false && !B.single.held && holder.held && lost.length === 0 && locks.held(name),
          `R03 takeover: cancelled Use here neither steals nor holds (got ${got}, lost ${lost.join()})`);
      }
    }
    { // connect() itself: an aborted signal before start, between ports, and a signal that fires after success hands the session over
      const ctl = new AbortController();
      ctl.abort();
      const m = dev(), a = access(m), out = a.outputs.values().next().value, send = out.send.bind(out);
      let n = 0;
      out.send = (f) => { n++; return send(f); };
      const r = await connect(a, { timing: FAST, signal: ctl.signal });
      ok(!r.ok && r.cancelled && n === 0, "R03: connect() with a revoked signal sends nothing and reports cancelled");
    }
  }
  return { passed, failed };
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const { passed, failed } = await runPageTests();
  console.log(failed ? `PAGE TESTS FAILED (${failed} of ${passed + failed})` : `page tests passed (${passed})`);
  process.exit(failed ? 1 : 0);
}
