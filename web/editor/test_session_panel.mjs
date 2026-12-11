// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// The real GRIND tab in a real browser against the native mock (?mock=auto): the SESSION fieldset mounts because the native mock
// advertises GRIND and the session transfer together. Skipped (exit 0) where Playwright or Chromium is missing.
//   node web/editor/test_session_panel.mjs [--require-browser]
// --require-browser: a missing Playwright or Chromium is a failure (exit 2), not a skip. SESSION_PANEL_FAKE_MISSING=playwright|chromium
// simulates the missing dependency for web/editor/test_session_panel_gate.mjs (no real installation is touched).
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { dirname, extname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { readFile as readF } from "node:fs/promises";
import { decodeSession, encodeSession } from "./be_session.mjs";
import { crc32 } from "./proto.mjs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const STRICT = process.argv.includes("--require-browser");
const FAKE = process.env.SESSION_PANEL_FAKE_MISSING;
const skip = (what) => { console.log(`session panel test ${STRICT ? "FAILED" : "SKIPPED"} (no ${what}): the browser mount was NOT executed`); process.exit(STRICT ? 2 : 0); };
let chromium;
try { if (FAKE === "playwright") throw 0; ({ chromium } = createRequire(import.meta.url)("playwright")); } catch { if (FAKE !== "chromium") skip("playwright"); }   // (FAKE=chromium reaches the Chromium branch below even where Playwright is absent)
const types = { ".html": "text/html", ".mjs": "text/javascript", ".js": "text/javascript", ".json": "application/json", ".ttf": "font/ttf" };
const srv = createServer(async (req, res) => {
  try {
    const p = join(ROOT, decodeURIComponent(new URL(req.url, "http://x").pathname));
    if (!p.startsWith(ROOT)) throw 0;
    const body = await readFile(p);
    res.writeHead(200, { "content-type": types[extname(p)] || "application/octet-stream" });
    res.end(body);
  } catch { res.writeHead(404); res.end(); }
}).listen(0);
const port = srv.address().port;
let browser, failed = 0, passed = 0;
const ok = (c, w) => { if (c) passed++; else { failed++; console.log(`FAIL session panel: ${w}`); } };
try {
  try { if (FAKE === "chromium") throw 0; browser = await chromium.launch(); } catch { skip("chromium"); }
  const page = await browser.newPage();
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  await page.goto(`http://localhost:${port}/editor.html?mock=auto`);
  await page.waitForFunction(() => [...document.querySelectorAll("[role=tab], .tabs button, nav button")].some((b) => /grind/i.test(b.textContent)), null, { timeout: 15000 });
  await page.evaluate(() => [...document.querySelectorAll("[role=tab], .tabs button, nav button")].find((b) => /grind/i.test(b.textContent)).click());
  await page.waitForSelector("[data-session]", { state: "attached", timeout: 10000 });
  ok(await page.evaluate(() => !document.querySelector("[data-session]").hidden), "the SESSION fieldset is visible on the native mock");
  ok(await page.evaluate(() => !!document.querySelector("[data-sx-read]") && !!document.querySelector("[data-sx-apply]") && document.querySelector("[data-sx-apply]").disabled), "Read and Apply exist; Apply waits for a file");
  await page.click("[data-sx-read]");
  await page.waitForFunction(() => /consistent/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 10000 });
  ok(await page.evaluate(() => !document.querySelector("[data-sx-save]").disabled && !document.querySelector("[data-sx-save-record]").disabled), "after a read both save buttons are enabled");
  // a file that is not a session: error shown, Apply stays off; a package saved from the read loads and enables Apply
  await page.setInputFiles("[data-sx-file]", { name: "bad.bev1", mimeType: "application/octet-stream", buffer: Buffer.from([1, 2, 3]) });
  await page.waitForFunction(() => /Not a session file|576/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 5000 });
  ok(await page.evaluate(() => document.querySelector("[data-sx-apply]").disabled), "a rejected file leaves Apply disabled");
  // a bare record with MOVE 150: Apply names the global MOVE; cancelling sends nothing; an intervening read does not change what is asked
  const [dl] = await Promise.all([page.waitForEvent("download"), page.click("[data-sx-save-record]")]);
  const rec = new Uint8Array(await readF(await dl.path()));
  const ses = decodeSession(rec); ses.move = 150;
  await page.setInputFiles("[data-sx-file]", { name: "move150.bev1", mimeType: "application/octet-stream", buffer: Buffer.from(encodeSession(ses)) });
  await page.waitForFunction(() => /MOVE 150%/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 5000 });
  ok(await page.evaluate(() => !document.querySelector("[data-sx-apply]").disabled), "a MOVE 150 record on a MOVE-capable mock enables Apply");
  const asked = [];
  let dialogMode = "dismiss";   // "accept" for the scenarios that confirm Apply
  page.on("dialog", async (d) => { asked.push(d.message()); if (dialogMode === "accept") await d.accept(); else await d.dismiss(); });
  await page.click("[data-sx-apply]");
  await page.waitForTimeout(300);
  ok(asked.length === 1 && /MOVE is set to 150%/.test(asked[0]) && /all eight tracks/.test(asked[0]) && /drops UNDO/.test(asked[0]), "the confirmation names MOVE 150% for all eight tracks and the UNDO rule");
  ok(await page.evaluate(() => !/Applied|Sending/.test(document.querySelector("[data-sx-status]").textContent)), "cancelling sent nothing: no apply status");
  await page.click("[data-sx-read]");   // an intervening read: the status line changes, the selected file stays
  await page.waitForFunction(() => /consistent/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 10000 });
  await page.click("[data-sx-apply]");
  await page.waitForTimeout(300);
  ok(asked.length === 2 && /MOVE is set to 150%/.test(asked[1]), "after an intervening read the confirmation still names MOVE 150%");
  // the rendered Apply button follows the firmware's MOVE capability across a reconnect, in the "loaded" and the "held" state, both directions
  const caps = async (on) => { await page.evaluate((on) => {
    const s = globalThis.hortatorMock.session, B = 0x800;
    s.info = { ...s.info, caps: on ? (s.info.caps | B) : (s.info.caps & ~B) };   // what a reconnect does: a new INFO
    s.emit("resync");
  }, on); await page.waitForTimeout(400); };   // (resync refreshes the page, which draws the panel again)
  const applyOff = () => page.evaluate(() => document.querySelector("[data-sx-apply]").disabled);
  const status = () => page.evaluate(() => document.querySelector("[data-sx-status]").textContent);
  await page.click("[data-sx-file]", { trial: true }).catch(() => {});
  await page.setInputFiles("[data-sx-file]", { name: "move150.bev1", mimeType: "application/octet-stream", buffer: Buffer.from(encodeSession(ses)) });
  await page.waitForFunction(() => /MOVE 150%/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 5000 });
  ok(!(await applyOff()), "loaded MOVE 150 file, MOVE-capable firmware: Apply enabled");
  await caps(false);
  ok(await applyOff() && /cannot apply MOVE/.test(await status()), "loaded, then a reconnect to a T14 firmware: Apply disabled and the warning shown");
  await page.click("[data-sx-read]");   // held: the file is kept, the read result is the status
  await page.waitForFunction(() => /consistent/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 10000 });
  const readMsg = await status();
  ok(await applyOff(), "held, still a T14 firmware: Apply stays disabled");
  await caps(true);
  ok(!(await applyOff()) && (await status()) === readMsg, "held, then a reconnect to a MOVE-capable firmware: Apply enabled, the read message untouched");
  await caps(false);
  ok(await applyOff() && (await status()) === readMsg, "held, then back to a T14 firmware: Apply disabled again, the read message untouched");

  // ---- EH01.4: the verified round trip and its refusals, in the real panel against the mock; every claim is read from the device ----
  await caps(true);
  await page.evaluate(async () => {   // the seam: every BE_SET frame the panel sends, and an optional hook run just before the device sees it
    const P = await import("/editor/proto.mjs"), m = globalThis.hortatorMock.device, feed = m.feed.bind(m);
    globalThis.__sx = { ops: [], hook: null, any: null };
    m.feed = (f) => { globalThis.__sx.any?.(f, P, m); if (f[4] === P.CMD.BE_SET) { const op = P.decodeRequest(f).args.op; globalThis.__sx.ops.push(op); globalThis.__sx.hook?.(op, P, m); } return feed(f); };
  });
  const sets = () => page.evaluate(() => globalThis.__sx.ops.length);
  const dev = () => page.evaluate(() => { const m = globalThis.hortatorMock.device; return { move: m.be.rec[10], rev: m.be.rev, rec: Array.from(m.be.rec) }; });
  const readBack = () => page.evaluate(async () => { const B = await import("/editor/be_session.mjs"); const r = await B.readExport(globalThis.hortatorMock.session, { base: false }); return { move: r.session.move, rev: r.status.rev }; });
  const state = () => page.evaluate(() => document.querySelector("[data-session]").dataset.state);
  const readRecord = async () => {   // read the FM-1, save the bare record the panel offers
    await page.click("[data-sx-read]");
    await page.waitForFunction(() => /consistent/.test(document.querySelector("[data-sx-status]").textContent), null, { timeout: 10000 });
    const [d] = await Promise.all([page.waitForEvent("download"), page.click("[data-sx-save-record]")]);
    return new Uint8Array(await readF(await d.path()));
  };
  const load = async (bytes, name = "s.bev1", want = new RegExp(`Bare record read \\(MOVE ${decodeSession(bytes).move}%`)) => {   // `want`: the message THIS file must produce: by default its own MOVE in the summary, which the status before it never shows (an earlier file's message cannot satisfy it)
    await page.setInputFiles("[data-sx-file]", { name, mimeType: "application/octet-stream", buffer: Buffer.from(bytes) });
    await page.waitForFunction((src) => new RegExp(src).test(document.querySelector("[data-sx-status]").textContent), want.source, { timeout: 5000 });
  };
  const reseal = (b) => { const z = Uint8Array.from(b); z.fill(0, 12, 16); const c = crc32(z); z.set([c & 255, (c >>> 8) & 255, (c >>> 16) & 255, c >>> 24], 12); return z; };
  const withMove = (rec, move) => { const x = decodeSession(rec); x.move = move; return encodeSession(x); };
  const waitState = async (re) => {   // a state that never comes is a reported failure (with the state it was stuck in), not an uncaught timeout
    try { await page.waitForFunction((src) => new RegExp(src).test(document.querySelector("[data-session]").dataset.state), re.source, { timeout: 8000 }); return true; }
    catch { ok(false, `the panel never reached state ${re} (it is in ${await state()}: ${await status()})`); return false; }
  };
  const apply = async (mode) => { dialogMode = mode; await page.click("[data-sx-apply]"); await page.waitForTimeout(250); dialogMode = "dismiss"; };

  // SX-EH01-01: a real change (MOVE -> 137, a value no other test uses) is applied, verified by the panel and read back independently
  const base = await readRecord();
  const before = await dev();
  ok(before.move !== 137, "SX-01 start: the device is not at MOVE 137 yet (the round trip cannot pass on a no-op)");
  await load(withMove(base, 137));
  const n01 = await sets();
  await apply("accept");
  await waitState(/^done$/);
  const after = await dev(), rb = await readBack();
  ok(/Applied and verified/.test(await status()) && after.move === 137 && rb.move === 137 && after.rev === before.rev + 1 && (await sets()) > n01, "SX-01: the change is applied, the panel says verified, the device and an independent read-back both hold MOVE 137, one revision more");

  // SX-EH01-02: the record the device already holds changes nothing: no revision, the unchanged message
  const same = await readRecord();
  const rev2 = (await dev()).rev;
  await load(same);
  await apply("accept");
  await waitState(/^done$/);
  ok(/nothing changed/.test(await status()) && (await dev()).rev === rev2 && JSON.stringify((await dev()).rec) === JSON.stringify(Array.from(same)), "SX-02: an identical import says nothing changed, keeps the revision and every byte");

  // SX-EH01-03: cancelling the confirmation sends no BE_SET at all
  await load(withMove(same, 61));
  const n03 = await sets(), d03 = await dev();
  await apply("dismiss");
  ok((await sets()) === n03 && (await dev()).move === d03.move && (await dev()).rev === d03.rev && /Bare record read/.test(await status()), "SX-03: a cancelled Apply sent zero BE_SET frames and changed nothing; the file is still loaded");

  // SX-EH01-04: capability. A MOVE 100 file stays applicable on a T14 (minor 6) firmware; a non-neutral one is refused and sends nothing
  await caps(false);
  await load(withMove(same, 100));
  ok(!(await applyOff()), "SX-04: MOVE 100 file on a firmware without MOVE: Apply stays enabled");
  await load(withMove(same, 90));
  const n04 = await sets();
  ok(await applyOff() && /cannot apply MOVE/.test(await status()), "SX-04: a non-neutral MOVE on a firmware without MOVE: Apply disabled, the reason shown");
  await page.click("[data-sx-apply]", { force: true, timeout: 1000 }).catch(() => {});
  ok((await sets()) === n04, "SX-04: forcing the disabled Apply sends no BE_SET");
  await caps(true);
  ok(!(await applyOff()), "SX-04: after a reconnect to a MOVE-capable firmware Apply is enabled again");

  // SX-EH01-05: a writer moves the session between the data and the COMMIT: refused, the device keeps its state
  await load(withMove(same, 83));
  const d05 = await dev();
  await page.evaluate(() => { globalThis.__sx.hook = (op, P, m) => { if (op === P.BE.SET.COMMIT) { globalThis.__sx.hook = null; m.editStep(5, 1, { flags: P.STEP.ON }); } }; });
  await apply("accept");
  await waitState(/^(stale|error)$/);
  const d05b = await dev();
  ok(d05b.move === d05.move && !/Applied and verified/.test(await status()) && (await state()) === "stale", "SX-05: a change between DATA and COMMIT is refused as stale: the old MOVE stands, no verified claim");

  // SX-EH01-06: COMMIT acknowledged, the read-back fails: applied but unverified, never "verified"
  await load(withMove(same, 77));
  await page.evaluate(() => { globalThis.__sx.hook = (op, P, m) => { if (op === P.BE.SET.COMMIT) { globalThis.__sx.hook = null; m.faults.refuse[P.CMD.BE_GET] = { rc: P.RC.REFUSED, detail: 0, msg: "NO" }; } }; });
  await apply("accept");
  await waitState(/^unverified$/);
  await page.evaluate(() => { const m = globalThis.hortatorMock.device; for (const k of Object.keys(m.faults.refuse)) delete m.faults.refuse[k]; });
  ok((await dev()).move === 77 && /read-back failed/.test(await status()) && !/Applied and verified/.test(await status()), "SX-06: the device holds MOVE 77, the panel says applied-but-unverified, not verified");

  // SX-EH01-06b: COMMIT acknowledged, the read-back returns ANOTHER session: also never "verified"
  await load(withMove(same, 79));
  await page.evaluate(() => { globalThis.__sx.hook = (op, P) => { if (op === P.BE.SET.COMMIT) { globalThis.__sx.hook = null; globalThis.__sx.any = (f, P2, m) => { if (f[4] === P2.CMD.BE_GET) { globalThis.__sx.any = null; m.be.rec = Uint8Array.from(m.be.rec); m.be.rec[10] = 33; m.be.rec.set([0, 0, 0, 0], 12); const z = P2.crc32(m.be.rec); m.be.rec.set([z & 255, (z >>> 8) & 255, (z >>> 16) & 255, z >>> 24], 12); m.be.sig = m.beSig(); } }; } }; });   // (the device now holds another MOVE; no writer moved the token)
  await apply("accept");
  await waitState(/^unverified$/);
  await page.evaluate(() => { globalThis.__sx.any = null; });
  ok(/reads back another session/.test(await status()) && !/Applied and verified/.test(await status()), `SX-06b: a read-back that differs from what was sent is reported as another session, not verified (status: ${await status()})`);

  // SX-EH01-07: corrupted input: no frame is sent and Apply stays off. Each file must produce ITS OWN message (the previous file's error stays on screen until the next one is read)
  const n07 = await sets();
  const crc = Uint8Array.from(same); crc[crc.length - 1] ^= 0xff;
  const moveBad = reseal(Uint8Array.from(same).fill(201, 10, 11));   // sealed: the CRC is valid, so only the MOVE range can refuse it
  ok(decodeSession(withMove(same, 200)).move === 200, "SX-07 fixture: MOVE 200 is still accepted by the decoder (the boundary the 201 file crosses)");
  for (const [name, bytes, label, want] of [["len.bev1", same.subarray(0, 100), "a wrong length", /Not a session file: a bare 576-byte record/], ["crc.bev1", crc, "a flipped checksum byte", /CRC/], ["move.bev1", moveBad, "MOVE 201 (sealed)", /MOVE 201 out of range \(0\.\.200\)/]]) {
    await load(bytes, name, want);
    ok(await applyOff() && (await state()) === "error" && want.test(await status()), `SX-07: ${label}: Apply disabled, state error, the specific reason shown (${await status()})`);
  }
  ok((await sets()) === n07, "SX-07: no BE_SET frame was sent for any corrupted file");

  // SX-EH01-08: a reconnect in the middle of an import: the mock's connection transition (epoch + import ownership) runs during the first DATA
  await load(withMove(same, 71));
  const d08 = await dev();
  const n08 = await sets();
  await page.evaluate(() => { globalThis.__sx.epoch = null; globalThis.__sx.hook = (op, P, m) => { if (op === P.BE.SET.DATA) { globalThis.__sx.hook = null; globalThis.__sx.epoch = [m.be.epoch]; m.beConn(); globalThis.__sx.epoch.push(m.be.epoch); } }; });
  await apply("accept");
  await page.waitForFunction(() => !["applying"].includes(document.querySelector("[data-session]").dataset.state), null, { timeout: 8000 });
  const ep = await page.evaluate(() => ({ epoch: globalThis.__sx.epoch, imp: globalThis.hortatorMock.device.be.imp }));
  const s08 = await state(), a08 = await dev();
  ok(ep.epoch && ep.epoch[1] === ep.epoch[0] + 1, `SX-08: the connection epoch really changed during the transfer (${ep.epoch})`);
  ok(["stale", "error"].includes(s08) && !/Applied and verified|nothing changed/.test(await status()), `SX-08: the old transfer is refused, never reported as done (state ${s08}: ${await status()})`);
  ok(a08.move === d08.move && a08.rev === d08.rev && JSON.stringify(a08.rec) === JSON.stringify(d08.rec), "SX-08: the live record, its MOVE and its revision are unchanged by the refused transfer");
  ok(ep.imp === null && (await sets()) > n08 && !(await page.evaluate(() => document.querySelector("[data-sx-read]").disabled)), "SX-08: the import ownership is released and Read is not left disabled");
  await page.evaluate(() => { globalThis.__sx.hook = null; });
  const again = await readRecord();
  await load(withMove(again, 64));
  await apply("accept");
  await waitState(/^done$/);
  ok((await dev()).move === 64 && /Applied and verified/.test(await status()), "SX-08: afterwards a fresh read and a new import succeed (MOVE 64, verified)");
  ok(!errors.length, `no page errors (${errors.join("; ")})`);
} finally { await browser?.close(); srv.close(); }
console.log(failed ? `SESSION PANEL TESTS FAILED (${failed})` : `session panel tests passed (${passed})`);
process.exit(failed ? 1 : 0);
