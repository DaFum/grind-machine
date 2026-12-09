// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// The BRUTAL EVOLUTION session transfer (be_session.mjs, BE_GET / BE_SET) against the mock device: node, no browser.
//   node web/editor/test_be_session.mjs          (also run by node web/test_web.mjs)
// - the BEV1 codec against bytes the C encoder (firmware/src/grind/be_session.c) wrote: an independent oracle, not a self-loop
// - the frame schemas; export: coherent under the token, STALE when a writer moves it, refusals; import: all or nothing,
//   matched base, read-back, duplicate retry, ABORT; the model's states

import { pathToFileURL } from "node:url";
import * as P from "./proto.mjs";
import { BEV1, BeError, SessionModel, applyConfirmText, baseDigest, canonBase, decodeSession, encodeSession, readBase, readExport, readStatus, writeImport } from "./be_session.mjs";
import { clockGuard } from "./session.mjs";
import { createMockDevice, loadDeviceData } from "./mock_device.mjs";
import { connect } from "./session.mjs";

const { BE, CMD, DETAIL, RC, STEP } = P;
// written by the C encoder (firmware/src/grind/be_session.c be_session_encode) for the session below; CRC-32 of the whole record f2eae0fb
const GOLDEN_HEX = "424556310108000040026400f375e80057083326fd633022a4249479000010000000000080dfd126f4199605c9c346b305281000024d0201f4bd85db158d97e189d55630000010000000000036eabbeea6df23852d9eb9600000100000000000785b13fad99540d339da588300001000000000002074bf8d60e818d441f498cf00001000000000007e72a2dfda32e2c85233ffad00001000000000006bfc47bf5f9bf38b8626bd08000010000000000018000a0014000200280032003c00460003010901e8ff0b0064000200290033003d00470003010901000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000003201000000000000000064000000000000000005000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000080";
const GOLDEN_CRC = 0xf2eae0fb;
const FAST = { timeout: 25, longTimeout: 60, tries: 3, silence: 60, backoff: 25, backoffMax: 100, giveUp: 100000, keepAlive: 100000 };
const hex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
const unhex = (h) => Uint8Array.from(h.match(/../g), (x) => parseInt(x, 16));

export async function runBeTests(log = console.log) {
  let passed = 0, failed = 0;
  const ok = (cond, what) => { if (cond) passed++; else { failed++; log(`FAIL be_session: ${what}`); } };
  const data = await loadDeviceData({ native: true });   // the BE fixtures are of the native firmware (its tables: GRIND + the session transfer)
  const legacy = await loadDeviceData();                 // Native0's tables: the older fixture, no SESSION
  const code = async (p) => { try { await p; return "none"; } catch (e) { return e instanceof BeError ? e.code : `other:${e.message}`; } };

  /* ---- the record: bytes of the C encoder */
  const gold = unhex(GOLDEN_HEX);
  ok(gold.length === 576 && P.crc32(gold) === GOLDEN_CRC, "the golden record is 576 bytes, its CRC-32 the C one");
  const g = decodeSession(gold);
  ok(g.move === 100 && g.recipes[1].curve === 5 && g.recipes[1].amount === 40 && g.recipes[1].span === 16 && g.recipes[1].locks === 2
    && g.recipes[1].flags === 1 && g.recipes[1].mode === 2 && g.recipes[1].brutal === 77, "decoded: the recipe fields (curve PULSE, amount 40, span 16, TIME locked, GROWL, BRUT 77)");
  ok(g.endpoints[0][0].p[2] === 20 && g.endpoints[0][1].p[2] === 100 && g.endpoints[0][0].p[0] === 24 && g.endpoints[0][1].p[0] === -24
    && g.endpoints[0][0].model === 3 && g.endpoints[0][0].flags === 1 && g.endpoints[1][0].flags === 0 && g.endpoints[1][0].p.every((x) => x === 0),
  "decoded: the morph example A INDEX 20 / B INDEX 100, signed TUNE, an uncaptured endpoint all zero");
  ok(g.on[0] === 1 && g.pos[0] === 50 && g.pos[5] === 100 && g.on[5] === 0 && g.keep[3] === 5 && g.keep[63] === 0x80 && g.keep[0] === 0, "decoded: POS / ON and KEEP bits");
  ok(hex(encodeSession(g)) === GOLDEN_HEX, "re-encoded: byte for byte the C record");
  ok(hex(gold.subarray(0, 12)) === "424556310108000040026400", "header: BEV1, version 1, 8 tracks, flags 0, length 576, MOVE 100, reserved 0");
  const bad = (f) => { const b = Uint8Array.from(gold); f(b); return b; };
  const reseal = (b) => { const z = Uint8Array.from(b); z.fill(0, 12, 16); const c = P.crc32(z); b.set([c & 255, (c >>> 8) & 255, (c >>> 16) & 255, c >>> 24], 12); return b; };
  const rej = (b) => { try { decodeSession(b); return null; } catch (e) { if (e instanceof BeError && e.code === "invalid") return e.message; throw e; } };   // anything but a BeError "invalid" (a RangeError ...) fails the test run loudly
  ok(rej(gold.subarray(0, 575)) && rej(bad((b) => { b[0] = 0x58; })) && rej(bad((b) => { b[4] = 2; })) && rej(bad((b) => { b[300] ^= 1; })),
    "rejected: a short record, magic, version, a flipped byte (CRC)");
  // BE06: MOVE 0..200 is taken. MOVE150_HEAD: the golden header with byte 10 = 150 (0x96) and its embedded CRC, both computed by
  // hand / Python zlib.crc32 over the record with bytes 12..15 zero (0xE11FA894), not by this code; transfer CRC 0xE4E2397C
  const MOVE150_HEAD = "42455631010800004002960094a81fe1", MOVE150_XFER = 0xe4e2397c;
  const m150 = Uint8Array.from(gold); m150[10] = 0x96; m150.set([0x94, 0xa8, 0x1f, 0xe1], 12);
  ok(hex(m150.subarray(0, 16)) === MOVE150_HEAD && P.crc32(m150) === MOVE150_XFER && !rej(m150) && decodeSession(m150).move === 150
    && hex(encodeSession(decodeSession(m150))) === hex(m150), "MOVE 150: the hand-sealed record decodes (move 150) and re-encodes byte for byte, its CRC the zlib one");
  ok(decodeSession(reseal(bad((b) => { b[10] = 0; }))).move === 0 && decodeSession(reseal(bad((b) => { b[10] = 200; }))).move === 200,
    "MOVE 0 and 200 (sealed) are taken");
  ok(/MOVE 201 out of range/.test(rej(reseal(bad((b) => { b[10] = 201; })))) && /MOVE 255 out/.test(rej(reseal(bad((b) => { b[10] = 255; })))),
    "rejected: a MOVE above 200 (sealed)");
  ok(/recipe 3/.test(rej(reseal(bad((b) => { b[BEV1.REC + 40 + 12] = 99; })))) && /recipe 1/.test(rej(reseal(bad((b) => { b[BEV1.REC + 14] = 0; })))),
    "rejected: a recipe curve outside its range, a span of 0 (sealed)");
  ok(/endpoint 1A/.test(rej(reseal(bad((b) => { b[BEV1.EP + 4] = 200; })))) && /endpoint 2A/.test(rej(reseal(bad((b) => { b[BEV1.EP + 40 + 3] = 1; })))),
    "rejected: an endpoint value out of its domain; an uncaptured endpoint that is not all zero (sealed)");
  ok(/position 1/.test(rej(reseal(bad((b) => { b[BEV1.PO] = 101; })))) && /compatible/.test(rej(reseal(bad((b) => { b[BEV1.PO + 11] = 1; })))) &&
    /compatible/.test(rej(reseal(bad((b) => { b[BEV1.EP + 20 + 6] = 4; })))), "rejected: POS above 100; ON without endpoints; ON with different RATIO (sealed)");

  /* ---- the frames */
  {
    const t = { epoch: 4000000000, rev: 3 };
    const f = P.encodeRequest(CMD.BE_GET, 9, { op: BE.GET.READ_BASE, ...t, section: 2, track: 5, offset: 130, count: 100 });
    const q = P.decodeRequest(f);
    ok(q.cmd === 32 && q.args.op === 2 && q.args.epoch === t.epoch && q.args.rev === 3 && q.args.section === 2 && q.args.track === 5 && q.args.offset === 130 && q.args.count === 100,
      "BE_GET READ_BASE: request frame round trip (a u35 above 2^31)");
    const d = Uint8Array.from({ length: 256 }, (_, i) => (i * 7 + 3) & 255);
    const r = P.decodeFrame(P.encodeReply(CMD.BE_GET, 9, RC.OK, { op: BE.GET.READ_META, ...t, offset: 0, count: 256, data: d }));
    ok(r.op === 1 && r.epoch === t.epoch && r.count === 256 && r.data.every((x, i) => x === d[i]), "BE_GET READ_META: a 256-byte reply round trip");
    ok(P.encodeReply(CMD.BE_GET, 9, RC.OK, { op: BE.GET.READ_META, ...t, offset: 0, count: 256, data: d }).length <= P.LIMITS.reply, "a 256-byte piece fits the reply limit");
    ok(P.encodeRequest(CMD.BE_SET, 3, { op: BE.SET.DATA, ...t, offset: 0, count: 256, data: d }).length - 2 <= P.LIMITS.req && P.WRITES.has(CMD.BE_SET) && !P.WRITES.has(CMD.BE_GET)
      && P.CMD_CAP[CMD.BE_GET] === 0x400 && P.CMD_CAP[CMD.BE_SET] === 0x400, "BE_SET DATA fits the request limit; BE_SET is a write (duplicate rule), BE_GET is not; both need cap 0x400");
  }

  /* ---- against the mock: imports must be native-valid (an enabled morph needs an FM voice and FM endpoints), so the golden record
   * (a codec fixture: S909 endpoints) is used with its endpoints of the FM model */
  const FMID = data.models.findIndex((x) => x.name === "FM");
  const gimp = (() => { const g2 = decodeSession(gold); g2.endpoints[0][0].model = g2.endpoints[0][1].model = FMID; return encodeSession(g2); })();
  const GIMP_HEX = hex(gimp);
  const start = async (o = {}) => {
    const m = createMockDevice(o.be === false ? legacy : data, { be: true, ...o }), r = await connect(m.access, { timing: FAST });
    if (o.be !== false) m.tracks[0].p[m.P.MODEL] = data.models.findIndex((x) => x.name === "FM");   // an enabled morph needs an FM voice (as the firmware's COMMIT)
    return { m, s: r.session };
  };
  const calls = (m, from, cmd) => m.received.slice(from).map((f) => { try { return P.decodeRequest(f); } catch { return null; } }).filter((x) => x && x.cmd === cmd);
  {
    const { m, s } = await start();
    ok(s.info.minor === 7 && (s.info.caps & P.CAP.BE) && (s.info.caps & 0x800) && P.CAP.BE_MOVE === 0x800 && s.has(CMD.BE_GET) && s.has(CMD.BE_SET),
      "INFO: minor 7, capabilities 0x400 and 0x800 (MOVE)");
    const st = await readStatus(s);
    ok(st.len === 576 && st.busy === 0 && st.epoch === 1 && st.rev === 0 && st.crc === P.crc32(m.be.rec), "STATUS: token, length, the record's CRC");
    const ex = await readExport(s);
    ok(ex.record.length === 576 && P.crc32(ex.record) === st.crc && ex.session.move === 100 && ex.token.rev === 0, "export: the record under the token, CRC as STATUS said");
    ok(ex.base.global.values.length === data.G.length && ex.base.params.length === 8 && ex.base.params[0].values.length === data.tp.length
      && ex.base.steps.every((x) => x.steps.length === 64) && ex.base.automation.events.length === m.img().locks.length, "export: every base section, sized from the device");
    ok(ex.base.params[3].values.every((v, i) => v === (m.tracks[3].p[i] << 16 >> 16)) && ex.base.steps[1].steps.every((c, i) => c.flags === ((m.tracks[1].steps[i] || P.emptyStep()).flags & 255)),
      "export: the base is what the mock holds (knobs, steps)");
    const n0 = m.received.length;
    await readExport(s, { base: false });
    ok(calls(m, n0, CMD.BE_GET).map((x) => x.args.op).join() === "0,1,1,1,3" && calls(m, n0, CMD.BE_GET).every((x) => x.args.op === 0 || (x.args.epoch === 1 && x.args.rev === 0)),
      "export: STATUS, three record pieces, END; every request carries the token");
    s.close();
  }
  {
    /* a writer moves the session between pieces: stale, never a mix */
    const { m, s } = await start();
    let n = 0;
    const feed = m.feed.bind(m);
    m.feed = (f) => { if (f[4] === CMD.BE_GET && P.decodeRequest(f).args.op === BE.GET.READ_BASE && ++n === 5) m.editStep(2, 7, { flags: STEP.ON, note: 61 }); return feed(f); };
    ok(await code(readExport(s)) === "stale", "export: a step edited between pieces is STALE (rc 5), not a mixed record");
    m.feed = feed;
    const ex = await readExport(s);
    ok(ex.token.rev === 1 && ex.base.steps[2].steps[7].flags === STEP.ON && ex.base.steps[2].steps[7].note === 61, "export again: the new token, the new step");
    m.be.rev += 1; // the writer lands after the last piece, before END
    let seen = 0;
    m.feed = (f) => { if (f[4] === CMD.BE_GET && P.decodeRequest(f).args.op === BE.GET.END && !seen++) m.be.rev++; return feed(f); };
    ok(await code(readExport(s, { base: false })) === "stale", "export: a change after the last piece is caught by END");
    m.feed = feed;
    s.close();
  }
  {
    const { m, s } = await start();
    const reasons = [[BE.BUSY.CHAIN, () => { m.setSong(true); }, () => m.setSong(false)], [BE.BUSY.EXTCLK, () => { m.g[m.G.CLOCK] = 1; }, () => { m.g[m.G.CLOCK] = 0; }],
      [BE.BUSY.UPLOAD, () => { m.be.busy = BE.BUSY.UPLOAD; }, () => { m.be.busy = 0; }]];
    for (const [reason, on, off] of reasons) {
      on();
      const st = await readStatus(s), e = await readExport(s).catch((x) => x);
      ok(st.busy === reason && st.crc === 0 && e instanceof BeError && e.code === "busy" && e.reason === reason && e.message.length > 10, `busy ${reason}: STATUS names it, the export is refused with words`);
      off();
    }
    ok((await readExport(s)).token.rev >= 0, "ready again once the reason is gone");
    s.close();
  }

  /* ---- BE06 MOVE: applied with CAP.BE_MOVE, refused before any BE_SET without it */
  {
    const m150imp = (() => { const x = decodeSession(gimp); x.move = 150; return encodeSession(x); })();
    ok(m150imp[10] === 150 && hex(m150imp.subarray(16)) === GIMP_HEX.slice(32), "the MOVE fixture differs from the import fixture in MOVE (and its CRC) only");
    const { m, s } = await start();
    await writeImport(s, gimp);
    const r0 = m.be.rev;
    let n0 = m.received.length;
    const r1 = await writeImport(s, m150imp);
    ok(r1.changed && r1.verified && r1.readBack === "ok" && m.be.rec[10] === 150 && m.be.rev === r0 + 1 && calls(m, n0, CMD.BE_SET).map((x) => x.args.op).join() === "0,1,1,1,2",
      "MOVE-only difference: applied once, one revision, the read-back (which covers MOVE) verified");
    ok((await readExport(s, { base: false })).session.move === 150, "export after the import: MOVE 150");
    const r2 = await writeImport(s, m150imp);
    ok(!r2.changed && r2.verified && m.be.rev === r0 + 1, "the identical import again: no change, no revision");
    // the read-back compares MOVE: a device that keeps the old MOVE is reported, not called verified
    const commit = m.beSet.bind(m);
    m.beSet = (a) => { const out = commit(a); if (a.op === BE.SET.COMMIT && out.changed) { m.be.rec = Uint8Array.from(m.be.rec); m.be.rec[10] = 100; m.be.rec.set([0, 0, 0, 0], 12); const z = P.crc32(m.be.rec); m.be.rec.set([z & 255, (z >>> 8) & 255, (z >>> 16) & 255, z >>> 24], 12); m.be.sig = m.beSig(); } return out; };
    const r3 = await writeImport(s, (() => { const x = decodeSession(gimp); x.move = 30; return encodeSession(x); })());
    ok(r3.changed && !r3.verified && r3.readBack === "differs", "a device that drops MOVE: the read-back differs (MOVE is verified)");
    m.beSet = commit;
    s.close();
  }
  {
    const { m, s } = await start({ beMove: false });   // a T14 firmware: 0x400, minor 6, MOVE 100 only
    ok(s.info.minor === 6 && (s.info.caps & P.CAP.BE) && !(s.info.caps & P.CAP.BE_MOVE), "a T14 firmware: minor 6, 0x400 without 0x800");
    const m150imp = (() => { const x = decodeSession(gimp); x.move = 150; return encodeSession(x); })();
    const rec0 = hex(m.be.rec), n0 = m.received.length;
    const e = await writeImport(s, m150imp).catch((x) => x);
    ok(e instanceof BeError && e.code === "unsupported" && /cannot apply MOVE/.test(e.message) && /update/.test(e.message) && /minor 7/.test(e.message)
      && calls(m, n0, CMD.BE_SET).length === 0 && calls(m, n0, CMD.BE_GET).length === 0 && hex(m.be.rec) === rec0,
    "T14 firmware: a MOVE 150 file is refused before any request, with words (update), nothing changed");
    const ok100 = await writeImport(s, gimp);
    ok(ok100.changed && ok100.verified, "T14 firmware: a MOVE 100 file still imports");
    // the mock's T14 COMMIT refuses MOVE != 100 as the firmware would (the page never gets there; this pins the mock's parity)
    const st = await readStatus(s), t = { epoch: st.epoch, rev: st.rev };
    await s.request(CMD.BE_SET, { op: BE.SET.BEGIN, ...t, total: 576, crc: P.crc32(m150imp) });
    for (let o = 0; o < 576; o += 256) await s.request(CMD.BE_SET, { op: BE.SET.DATA, ...t, offset: o, count: Math.min(256, 576 - o), data: m150imp.subarray(o, Math.min(576, o + 256)) });
    const c = await s.request(CMD.BE_SET, { op: BE.SET.COMMIT, ...t }).catch((x) => x);
    ok(c?.rc === RC.REFUSED && c?.detail === DETAIL.INVALID && m.be.rec[10] === 100, "mock T14 COMMIT: MOVE 150 refused (rc 2 detail 26), MOVE stays 100");
    // the model: the summary shows MOVE, Apply is refused before any BE_SET
    const mo = new SessionModel(s);
    ok(mo.loadFile(m150imp) && mo.state === "loaded" && /MOVE 150%/.test(mo.message) && /cannot apply MOVE/.test(mo.message) && !mo.canApplyFile,
      "model on a T14 firmware: the loaded file shows MOVE 150% and says it cannot be applied");
    ok(!mo.canApplyFile && /cannot apply MOVE/.test(mo.message), "model on a T14 firmware: drawing again without a reconnect keeps the refusal");
    s.info = { ...s.info, caps: s.info.caps | P.CAP.BE_MOVE };   // a reconnect to a firmware with 0x800: the INFO is replaced
    ok(mo.canApplyFile && !/cannot apply|Apply is refused/.test(mo.message) && /MOVE 150%/.test(mo.message),
      "model after a reconnect to a firmware with 0x800: the loaded file is applicable and the warning is gone");
    s.info = { ...s.info, caps: s.info.caps & ~P.CAP.BE_MOVE };   // and back to a T14 firmware
    ok(!mo.canApplyFile && /cannot apply MOVE/.test(mo.message), "model after a reconnect to a T14 firmware: refused again");
    // the Apply confirmation names the global MOVE and qualifies UNDO, for a package and a bare record, from the file (not the status line)
    {
      const ctx = applyConfirmText(mo.file);
      ok(/MOVE is set to 150%/.test(ctx) && /all eight tracks/.test(ctx) && /changed session drops UNDO/.test(ctx) && /identical/.test(ctx) && !/Its UNDO is dropped/.test(ctx),
        "the confirmation of the loaded MOVE 150 file names 150%, all eight tracks, and a changed session dropping UNDO");
      const rec = applyConfirmText({ kind: "record", record: m150imp });
      ok(/no basis/.test(rec) && /MOVE is set to 150%/.test(rec) && /all eight tracks/.test(rec), "the bare-record confirmation names MOVE 150% too");
      const neutral = applyConfirmText({ kind: "package", record: gimp });
      ok(/MOVE is set to 100% \(neutral\)/.test(neutral), "a neutral file says MOVE is set to 100%");
      mo.message = "unrelated read result";   // a later status update cannot change what the confirmation says
      ok(applyConfirmText(mo.file) === ctx, "the confirmation does not depend on the status line");
    }
    // the file is kept while the device session is read (state "held"): eligibility still follows the INFO, the read result stays
    await mo.exportNow();
    const heldMsg = mo.message;
    ok(mo.state === "held" && mo.file && !mo.canApplyFile, "load on a T14 firmware, then read the device session: the file is kept, not applicable");
    s.info = { ...s.info, caps: s.info.caps | P.CAP.BE_MOVE };
    ok(mo.state === "held" && mo.canApplyFile && mo.message === heldMsg, "held, then a reconnect to 0x800: applicable, the read message is not overwritten");
    s.info = { ...s.info, caps: s.info.caps & ~P.CAP.BE_MOVE };
    ok(mo.state === "held" && !mo.canApplyFile && mo.message === heldMsg, "held, then back to a T14 firmware: not applicable again, message untouched");
    // a cancelled guard keeps its own message while the capabilities change under it (the file notice is only derived while it is the message)
    {
      const mc = new SessionModel(s);
      mc.loadFile(m150imp);
      s.info = { ...s.info, caps: s.info.caps | P.CAP.BE_MOVE };
      mc.guard = async () => false;
      const sentBefore = m.received.length;
      ok(await mc.apply({ metadataOnly: true }) === null && mc.state === "loaded" && /^Cancelled: the import was not started/.test(mc.message) && m.received.length === sentBefore,
        "a cancelled guard: its message stays and nothing is sent");
      s.info = { ...s.info, caps: s.info.caps & ~P.CAP.BE_MOVE };
      ok(/^Cancelled/.test(mc.message) && !mc.canApplyFile, "(a later capability change neither rewrites the message nor leaves the file applicable)");
    }
    const n1 = m.received.length;
    ok(await mo.apply({ metadataOnly: true }) === null && mo.state === "error" && /update the FM-1/.test(mo.message) && calls(m, n1, CMD.BE_SET).length === 0,
      "model on a T14 firmware: Apply refused with words, no BE_SET");
    s.close();
  }
  {
    const { m, s } = await start();
    const mo = new SessionModel(s);
    const m150imp = (() => { const x = decodeSession(gimp); x.move = 150; return encodeSession(x); })();
    ok(mo.loadFile(m150imp) && /MOVE 150%/.test(mo.message) && !/cannot apply/.test(mo.message) && mo.canApplyFile, "model with 0x800: the summary shows MOVE 150%, no warning");
    const r = await mo.apply({ metadataOnly: true });
    ok(r && mo.state === "done" && m.be.rec[10] === 150, "model with 0x800: Apply sets MOVE 150, verified");
    s.close();
  }

  /* ---- import */
    {
    const { m, s } = await start();
    const ex = await readExport(s);
    const rec = gimp;
    let n0 = m.received.length;
    const r = await writeImport(s, rec, { expectBase: ex.base });
    ok(r.changed && r.verified && r.token.rev === 1 && hex(m.be.rec) === GIMP_HEX && !m.be.imp, "import: the record is live, read back equal, one revision, the owner released");
    ok(calls(m, n0, CMD.BE_SET).map((x) => x.args.op).join() === "0,1,1,1,2", "import: BEGIN, three DATA pieces (256 256 64), COMMIT");
    n0 = m.received.length;
    const again = await writeImport(s, rec);
    ok(!again.changed && again.token.rev === 1, "import of the identical record: changed 0, the revision stays");
    const back = await readExport(s, { base: false });
    ok(hex(back.record) === GIMP_HEX && back.session.endpoints[0][0].p[2] === 20 && back.session.endpoints[0][1].p[2] === 100 && back.session.on[0] === 1,
      "export after import: the same bytes; INDEX A 20 / B 100, ON");
    s.close();
  }
  {
    const { m, s } = await start();
    const ex = await readExport(s);
    m.editStep(3, 2, { flags: STEP.ON, note: 64 }); // the device's patterns changed since the export
    const n0 = m.received.length;
    ok(await code(writeImport(s, gimp, { expectBase: ex.base })) === "mismatch" && calls(m, n0, CMD.BE_SET).length === 0 && m.be.rec[0] === 0x42 && m.be.rev === 1,
      "import: a device whose base moved since the export is a mismatch, nothing sent, nothing changed");
    const n1 = m.received.length;
    ok(await code(writeImport(s, bad((b) => { b[20] ^= 1; }))) === "invalid" && m.received.length === n1, "import: an invalid file is refused before any frame is sent");
    // a writer between DATA and COMMIT
    let hit = false;
    const feed = m.feed.bind(m);
    m.feed = (f) => { if (f[4] === CMD.BE_SET && !hit && P.decodeRequest(f).args.op === BE.SET.COMMIT) { hit = true; m.editStep(5, 1, { flags: STEP.ON }); } return feed(f); };
    const before = hex(m.be.rec);
    ok(await code(writeImport(s, gimp)) === "stale" && hex(m.be.rec) === before && !m.be.imp, "import: a change between DATA and COMMIT is STALE, nothing applied, the owner released");
    m.feed = feed;
    // PLAY during the import
    m.playing = true;
    ok(await code(writeImport(s, gimp)) === "busy" && !m.be.imp && hex(m.be.rec) === before, "import: refused while the FM-1 plays");
    m.playing = false;
    s.close();
  }
  {
    /* a reply lost: the page retries with the same seq, the device does not apply twice */
    const { m, s } = await start();
    const feed = m.feed.bind(m);
    let dropped = 0;
    m.feed = (f) => { const out = feed(f); if (f[4] === CMD.BE_SET && P.decodeRequest(f).args.op === BE.SET.COMMIT && dropped < 1 && ++dropped) return []; return out; };
    const r = await writeImport(s, gimp);
    ok(dropped === 1 && r.changed && m.be.rev === 1 && hex(m.be.rec) === GIMP_HEX, "import: a lost COMMIT reply is retried (same seq): replayed, applied once, one revision");
    s.close();
  }
  {
    /* a bad CRC and a sealed-but-refused record go through the device's own checks */
    const { m, s } = await start();
    const st = await readStatus(s), t = { epoch: st.epoch, rev: st.rev };
    await s.request(CMD.BE_SET, { op: BE.SET.BEGIN, ...t, total: 576, crc: (P.crc32(gimp) ^ 1) >>> 0 });
    for (let o = 0; o < 576; o += 256) await s.request(CMD.BE_SET, { op: BE.SET.DATA, ...t, offset: o, count: Math.min(256, 576 - o), data: gimp.subarray(o, o + 256) });
    const e = await s.request(CMD.BE_SET, { op: BE.SET.COMMIT, ...t }).catch((x) => x);
    ok(e.rc === RC.REFUSED && e.detail === DETAIL.CRC && hex(m.be.rec) !== GIMP_HEX && !m.be.imp, "device: a CRC other than the record's is refused (rc 2), nothing applied");
    await s.request(CMD.BE_SET, { op: BE.SET.BEGIN, ...t, total: 576, crc: P.crc32(gimp) });
    await s.request(CMD.BE_SET, { op: BE.SET.DATA, ...t, offset: 100, count: 10, data: gimp.subarray(100, 110) }).then(() => ok(false, "out of order accepted"), (x) => ok(x.rc === RC.STALE && x.detail === DETAIL.ORDER, "device: DATA out of order is ORDER (rc 5)"));
    await s.request(CMD.BE_SET, { op: BE.SET.ABORT });
    await s.request(CMD.BE_SET, { op: BE.SET.BEGIN, ...t, total: 576, crc: P.crc32(gimp) });   // a fresh import, independent of the cases above
    ok(!!m.be.imp, "device: a fresh import is active before the clock moves");
    m.advance(BE.IDLE_MS + 1);
    ok(!m.be.imp, "device: an import left idle is dropped");
    s.close();
  }

  /* ---- the model */
  {
    const { m, s } = await start();
    const mo = new SessionModel(s);
    ok(mo.available && mo.state === "idle", "model: available with the capability, idle");
    ok(!mo.loadFile(gimp.subarray(0, 100)) && mo.state === "error" && /576/.test(mo.message), "model: a short file is an error with words, nothing waits");
    ok(await mo.apply() === null && mo.state === "error" && /No session file/.test(mo.message), "model: Apply without a file does nothing");
    ok((await mo.exportNow()) && mo.state === "held" && mo.recordOf().bytes.length === 576 && mo.recordOf().name === "session.bev1" && mo.fileOf().name.endsWith(".json"), "model: export held, a package and a bare record offered");
    // a bare record has no basis: Apply needs the explicit metadata-only confirmation, and the held export is never its basis
    ok(mo.loadFile(gimp) && mo.state === "loaded" && mo.file.kind === "record" && /no basis/.test(mo.message), "model: a bare record waits for Apply and says it has no basis");
    ok(m.be.rev === 0 && hex(m.be.rec) !== GIMP_HEX, "model: loading wrote nothing");
    const sent = m.received.length;
    ok(await mo.apply() === null && mo.state === "error" && /confirm/.test(mo.message) && m.received.length === sent, "model: a bare record is not applied without the confirmation (nothing sent)");
    m.editStep(1, 1, { flags: STEP.ON });
    const r = await mo.apply({ metadataOnly: true });
    ok(r && mo.state === "done" && /verified/.test(mo.message) && hex(m.be.rec) === GIMP_HEX, "model: confirmed metadata-only Apply: done, verified (the moved pattern was not compared)");
    // a package: save, a fresh model, load, compare the basis; the file's OWN basis decides
    const mp = new SessionModel(s);
    ok(await mp.exportNow(), "model: second export");
    const pkg = mp.fileOf();
    const fresh = new SessionModel(s);
    ok(fresh.loadFile(pkg.bytes) && fresh.file.kind === "package" && baseDigest(fresh.file.base) === baseDigest(mp.held.base) && hex(fresh.file.record) === hex(mp.held.record),
      "model: package save -> new model -> load: the record and the exact basis come back");
    const other = new SessionModel(s);
    await other.exportNow(); // a different held export must not matter
    m.editStep(2, 3, { flags: STEP.ON });
    const n0 = m.received.length;
    ok(await fresh.apply() === null && fresh.state === "mismatch" && !m.received.slice(n0).some((f) => f[4] === CMD.BE_SET),
      "model: a package whose basis the FM-1 no longer has: mismatch, no BE_SET sent");
    ok(!fresh.loadFile(new Uint8Array([1, 2, 3])) && fresh.file === null && fresh.state === "error", "model: a failed load leaves no file to apply");
    ok(await fresh.apply() === null && /No session file/.test(fresh.message), "model: nothing to apply after a failed load");
    ok(!fresh.loadFile(new TextEncoder().encode(JSON.stringify({ format: "grind-be-session", version: 2, record: hex(gimp), base: mp.held.base }))) && /version 2/.test(fresh.message), "package: another version is refused");
    ok(!fresh.loadFile(new TextEncoder().encode(JSON.stringify({ format: "grind-be-session", version: 1, record: hex(gimp), base: { ...mp.held.base, steps: mp.held.base.steps.slice(1) } }))) && /basis/.test(fresh.message), "package: a damaged basis is refused");
    ok(!fresh.loadFile(new TextEncoder().encode(JSON.stringify({ format: "grind-be-session", version: 1, record: hex(gimp).slice(2), base: mp.held.base }))) && fresh.file === null, "package: a short record is refused");
    // COMMIT acknowledged, read-back lost: the import stands (unverified), no ABORT follows
    {
      const { m: m2, s: s2 } = await start();
      const feed = m2.feed.bind(m2);
      let committed = false, metaAfter = 0;
      m2.feed = (f) => {
        const q = P.decodeRequest(f);
        if (q.cmd === CMD.BE_SET && q.args.op === BE.SET.COMMIT) committed = true;
        if (committed && q.cmd === CMD.BE_GET && q.args.op === BE.GET.READ_META) { metaAfter++; return []; }
        return feed(f);
      };
      const mu = new SessionModel(s2);
      mu.loadFile(gimp);
      const n = m2.received.length;
      const ru = await mu.apply({ metadataOnly: true });
      ok(metaAfter > 0 && ru && ru.verified === false && ru.readBack === "failed" && mu.state === "unverified" && /acknowledged/.test(mu.message) && hex(m2.be.rec) === GIMP_HEX &&
        !calls(m2, n, CMD.BE_SET).some((c) => c.args.op === BE.SET.ABORT), "model: COMMIT acknowledged but the read-back failed: applied-but-unverified, no ABORT");
      s2.close();
    }
    // automation PLAY mask: the base carries the lock bank's mask, and a change of it moves the token
    {
      const { m: m3, s: s3 } = await start();
      const e0 = await readExport(s3);
      ok(e0.base.automation.play === (m3.img().lockOn & 255), "mock parity: the AUTOMATION base carries the PLAY mask");
      m3.img().lockOn ^= 0x10;
      const e1 = await readExport(s3);
      ok(e1.token.rev > e0.token.rev && e1.base.automation.play === (m3.img().lockOn & 255) && e1.base.automation.play !== e0.base.automation.play, "mock parity: a PLAY mask change moves the token and shows in the base");
      s3.close();
    }
    // F-06: the clock guard asks before a session transfer (playing, SYNC out on); Cancel sends nothing, Continue goes, Stop waits
    {
      const { m: mc, s: sc } = await start();
      const sync = data.G.indexOf("SYNC"), asked = [], answers = [];
      const mo2 = new SessionModel(sc);
      mo2.guard = () => clockGuard(sc, async (msg, opts) => { asked.push(opts.join()); return answers.shift(); }, () => {}, 400);
      mc.g[sync] = 3;
      mc.play();
      for (let i = 0; i < 100 && !sc.state.playing; i++) await new Promise((r) => setTimeout(r, 5));
      let n = mc.received.length;
      answers.push("Cancel");
      ok(await mo2.exportNow() === null && asked.length === 1 && mo2.state === "idle" && /Cancelled/.test(mo2.message) &&
        !calls(mc, n, CMD.BE_GET).length, "clock guard: Cancel starts no BE_GET export sequence");
      n = mc.received.length; answers.push("Continue");
      ok((await mo2.exportNow()) && calls(mc, n, CMD.BE_GET).length > 0 && asked.length === 2, "clock guard: Continue exports while playing");
      n = mc.received.length; answers.push("Stop");
      const pending = mo2.exportNow();
      await new Promise((r) => setTimeout(r, 50));
      ok(!calls(mc, n, CMD.BE_GET).length, "clock guard: Stop waits for the FM-1 to stop before any BE_GET");
      mc.stop();
      ok((await pending) && calls(mc, n, CMD.BE_GET).length > 0, "clock guard: ... and the export runs once it stopped");
      sc.close();
    }
    // F-08 + shared KEEP: a context replacement resets the session-owned bytes (layer locks stay), moves the epoch, drops an import
    {
      const { m: mk, s: sk } = await start();
      const e0 = await readExport(sk);
      await writeImport(sk, gimp, { expectBase: e0.base });
      const imp = decodeSession(mk.be.rec);
      ok(imp.keep[3] === 5 && mk.grind.kept[0][24] === 1 && mk.grind.kept[0][26] === 1 && mk.grind.kept[0][25] === 0, "shared KEEP: an import lands in the GRIND KEEP state");
      mk.grind.kept[2][5] = 1;
      const e1 = await readExport(sk);
      ok((decodeSession(e1.record).keep[(2 * 64 + 5) >> 3] >> 5 & 1) === 1 && e1.token.rev > e0.token.rev, "shared KEEP: a KEEP step set through GRIND shows in the record and moves the token");
      const st0 = await readStatus(sk);
      await sk.request(CMD.BE_SET, { op: BE.SET.BEGIN, epoch: st0.epoch, rev: st0.rev, total: 576, crc: P.crc32(gimp) });
      mk.switchTo(1, 0);
      const e2 = await readExport(sk), sw = decodeSession(e2.record);
      ok(e2.token.epoch > st0.epoch && !mk.be.imp && sw.on.every((x) => !x) && sw.pos.every((x) => !x) && sw.keep.every((x) => !x) &&
        sw.endpoints.every((pair) => pair.every((x) => !x.flags && x.p.every((v) => !v))) && sw.recipes[1].locks === 2 && sw.recipes[1].amount === 0 && mk.grind.kept.every((r) => r.every((v) => !v)),
      "context replaced (slot switch): endpoints, POS, ON, recipes and KEEP are neutral, the layer locks stay, the import is gone, the epoch moved");
      ok(await code(sk.request(CMD.BE_GET, { op: BE.GET.END, epoch: st0.epoch, rev: st0.rev }).catch((x) => { throw new BeError("stale", x.message); })) === "stale", "context replaced: the old token is stale");
      sk.close();
    }
    // F-07: the native mock has the capability and GRIND together; the older fixtures stay
    {
      const nb = createMockDevice(data, { be: true }), ng = createMockDevice(data, { grind: true }), n0 = createMockDevice(data, {});
      ok((nb.o.caps & 0x400) && (nb.o.caps & P.CAP.GRIND), "native BE mock: SESSION (0x400) and GRIND are advertised together");
      ok(!(ng.o.caps & 0x400) && (ng.o.caps & P.CAP.GRIND) && !(n0.o.caps & 0x400) && !(n0.o.caps & P.CAP.GRIND), "older fixtures: native without BE, and Native0, have no SESSION");
    }
    // R-02: the parameter map is enforced, the references are labelled unverified
    {
      const { m: mr, s: sr } = await start();
      const held = await readExport(sr), enc = (o) => new TextEncoder().encode(JSON.stringify(o));
      const holder = new SessionModel(sr);
      holder.held = held;
      const pkg = JSON.parse(new TextDecoder().decode(holder.fileOf().bytes));
      ok(pkg.refs === "unverified" && pkg.counts.global === sr.info.gcount && pkg.counts.params === sr.info.pcount, "package: stores its parameter counts and marks the references unverified");
      const mr1 = new SessionModel(sr);
      ok(mr1.loadFile(enc(pkg)) && /References \(samples, presets\) are not verified/.test(mr1.message) && mr1.file.refs === "unverified", "package: the loaded file says its references are not verified");
      const other = JSON.parse(JSON.stringify(pkg)); other.base.global.values.push(0); other.counts.global++;
      const mr2 = new SessionModel(sr), n = mr.received.length;
      ok(mr2.loadFile(enc(other)) && await mr2.apply() === null && mr2.state === "mismatch" && /parameter map/.test(mr2.message) && !mr.received.slice(n).some((f) => f[4] === CMD.BE_SET),
        "package of another parameter map: refused before any BE_SET");
      const bad = JSON.parse(JSON.stringify(pkg)); bad.counts.params++;
      ok(!new SessionModel(sr).loadFile(enc(bad)), "package: counts that disagree with its own basis are refused");
      const wrong = { info: { gcount: sr.info.gcount + 1, pcount: sr.info.pcount }, request: sr.request.bind(sr) };
      ok(await code(readBase(wrong, held.token)) === "invalid", "base read: another global count than the negotiated one is invalid");
      sr.close();
    }
    // CodeRabbit: the mock enforces the native FM check; a changed import clears the GRIND undo (a no-change one keeps it); INFO / WATCH 0 stale the token
    {
      const { m: mf, s: sf } = await start();
      const nonfm = decodeSession(gimp);
      mf.tracks[0].p[mf.P.MODEL] = 24;   // BDTRX: not the FM voice
      const before = hex(mf.be.rec);
      ok(await code(writeImport(sf, gimp)) === "refused" && hex(mf.be.rec) === before && !mf.be.imp, "mock: a morph ON on a track that is not FM is refused like the firmware, nothing replaced");
      mf.tracks[0].p[mf.P.MODEL] = FMID;
      mf.grind.undo = 1;
      const same = hex(mf.be.rec);
      await writeImport(sf, gimp);
      ok(mf.grind.undo === 0 && hex(mf.be.rec) === GIMP_HEX, "mock: a changed import clears the GRIND undo");
      mf.grind.undo = 1;
      const r2 = await writeImport(sf, gimp);
      ok(r2.changed === false && mf.grind.undo === 1, "mock: an import that changes nothing keeps the undo");
      const st = await readStatus(sf);
      await sf.request(CMD.BE_SET, { op: BE.SET.BEGIN, epoch: st.epoch, rev: st.rev, total: 576, crc: P.crc32(gimp) });
      await sf.request(CMD.INFO, {}, { raw: true, quiet: true });
      ok(!mf.be.imp && (await readStatus(sf)).epoch > st.epoch, "mock: a valid INFO ends an import and stales the token");
      const st2 = await readStatus(sf);
      await sf.request(CMD.BE_SET, { op: BE.SET.BEGIN, epoch: st2.epoch, rev: st2.rev, total: 576, crc: P.crc32(gimp) });
      await sf.request(CMD.WATCH, { on: 0 });
      ok(!mf.be.imp && (await readStatus(sf)).epoch > st2.epoch, "mock: WATCH 0 (pushes off or on) ends an import and stales the token");
      sf.close();
    }
    // a package whose JSON keys are in another order is the same basis
    {
      const { s: sk2 } = await start();
      const held2 = await readExport(sk2);
      const shuffled = (o) => Array.isArray(o) ? o.map(shuffled) : o && typeof o === "object" ? Object.fromEntries(Object.keys(o).reverse().map((k) => [k, shuffled(o[k])])) : o;
      const pkg2 = shuffled({ format: "grind-be-session", version: 1, record: hex(held2.record), base: held2.base, counts: { global: held2.base.global.values.length, params: held2.base.params[0].values.length }, refs: "unverified" });
      const mm = new SessionModel(sk2);
      ok(mm.loadFile(new TextEncoder().encode(JSON.stringify(pkg2))) && baseDigest(mm.file.base) === baseDigest(held2.base) && JSON.stringify(mm.file.base) === JSON.stringify(canonBase(held2.base)),
        "package: a basis with its keys in another order is normalized and compares equal");
      const rr = await mm.apply();
      ok(rr && mm.state === "done", "package: ... and Apply is not refused as a mismatch");
      sk2.close();
    }
    // strict base headers: a reply for another section/track/range is refused
    {
      let reqs = 0;
      const tok = { epoch: 1, rev: 1 }, mk = (over) => ({ request: async (cmd, a) => (reqs++, { ...tok, section: a.section, track: a.track, offset: a.offset, count: a.count,
        data: Uint8Array.from({ length: a.count }, (_, i) => (i === 0 ? BE.SCHEMA : i === 1 && a.section !== BE.SEC.GLOBAL ? (a.track === 0x7f ? 0 : a.track) : a.section === BE.SEC.STEPS && i === 2 ? 64 : 0)), ...over }) });
      const bad = async (over) => { reqs = 0; try { await readBase(mk(over), tok); return null; } catch (e) { return e instanceof BeError && reqs <= 2 ? e.code : "late"; } };
      ok(await bad({ section: BE.SEC.PARAMS }) === "invalid", "base: a reply for another section is invalid");
      ok(await bad({ offset: 2 }) === "invalid" && await bad({ track: 3 }) === "invalid", "base: another offset or track is invalid");
      ok(await bad({ data: Uint8Array.from([9, 0, 0]) }) === "invalid", "base: a header with another schema is invalid");
    }
    m.setSong(true);
    await mo.refresh();
    ok(mo.state === "busy" && /chain/.test(mo.message), "model: busy shown with the reason");
    m.setSong(false);
    await mo.refresh();
    ok(mo.state !== "busy", "model: busy cleared when the reason is gone");
    s.close();
    const o = await start({ be: false });
    ok(!new SessionModel(o.s).available && o.s.info.minor === 4, "model: a firmware without the capability: not available");
    o.s.close();
  }
  return { passed, failed };
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const { passed, failed } = await runBeTests();
  console.log(failed ? `BE SESSION TESTS FAILED (${failed} of ${passed + failed})` : `be session tests passed (${passed})`);
  process.exit(failed ? 1 : 0);
}
