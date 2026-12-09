// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// The real GRIND tab in a real browser against the native mock (?mock=auto): the SESSION fieldset mounts because the native mock
// advertises GRIND and the session transfer together. Skipped (exit 0) where Playwright or Chromium is missing.
//   node web/editor/test_session_panel.mjs
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { dirname, extname, join } from "node:path";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { readFile as readF } from "node:fs/promises";
import { decodeSession, encodeSession } from "./be_session.mjs";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
let chromium;
try { ({ chromium } = createRequire(import.meta.url)("playwright")); } catch { console.log("session panel test SKIPPED (no playwright): the browser mount was NOT executed"); process.exit(0); }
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
  try { browser = await chromium.launch(); } catch { console.log("session panel test SKIPPED (no chromium): the browser mount was NOT executed"); process.exit(0); }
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
  page.on("dialog", async (d) => { asked.push(d.message()); await d.dismiss(); });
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
  ok(!errors.length, `no page errors (${errors.join("; ")})`);
} finally { await browser?.close(); srv.close(); }
console.log(failed ? `SESSION PANEL TESTS FAILED (${failed})` : `session panel tests passed (${passed})`);
process.exit(failed ? 1 : 0);
