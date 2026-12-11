// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
//
// The browser test's gate, without touching the installation: SESSION_PANEL_FAKE_MISSING makes test_session_panel.mjs behave as if
// Playwright or Chromium were absent. A normal run says SKIPPED and exits 0 (existing CI semantics); --require-browser fails (exit 2).
//   node web/editor/test_session_panel_gate.mjs
import { spawnSync } from "node:child_process";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const test = join(dirname(fileURLToPath(import.meta.url)), "test_session_panel.mjs");
let failed = 0, passed = 0;
const ok = (c, w) => { if (c) passed++; else { failed++; console.log(`FAIL panel gate: ${w}`); } };
const run = (missing, ...args) => spawnSync(process.execPath, [test, ...args], { env: { ...process.env, SESSION_PANEL_FAKE_MISSING: missing }, encoding: "utf8", timeout: 60000 });
for (const missing of ["playwright", "chromium"]) {
  const soft = run(missing), strict = run(missing, "--require-browser");
  ok(soft.status === 0 && /SKIPPED/.test(soft.stdout) && /NOT executed/.test(soft.stdout), `${missing} missing, normal run: an explicit SKIPPED, exit 0 (got ${soft.status}: ${soft.stdout.trim()})`);
  ok(soft.stdout.includes(`(no ${missing})`) && strict.stdout.includes(`(no ${missing})`), `${missing} missing: both diagnostics name ${missing} as the missing dependency (got: ${soft.stdout.trim()} | ${strict.stdout.trim()})`);
  ok(strict.status === 2 && /FAILED/.test(strict.stdout) && !/SKIPPED/.test(strict.stdout), `${missing} missing, --require-browser: nonzero and not reported as a skip (got ${strict.status}: ${strict.stdout.trim()})`);
}
console.log(failed ? `SESSION PANEL GATE TESTS FAILED (${failed})` : `session panel gate tests passed (${passed})`);
process.exit(failed ? 1 : 0);
