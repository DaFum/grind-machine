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

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
let chromium;
try { ({ chromium } = createRequire(import.meta.url)("playwright")); } catch { console.log("session panel test skipped (no playwright)"); process.exit(0); }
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
  try { browser = await chromium.launch(); } catch { console.log("session panel test skipped (no chromium)"); process.exit(0); }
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
  ok(!errors.length, `no page errors (${errors.join("; ")})`);
} finally { await browser?.close(); srv.close(); }
console.log(failed ? `SESSION PANEL TESTS FAILED (${failed})` : `session panel tests passed (${passed})`);
process.exit(failed ? 1 : 0);
