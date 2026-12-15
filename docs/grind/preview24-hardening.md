# Preview.24 hardening (R01–R07)

Source: the preview.24 implementation plan (baseline `1bb8132a`, preview `grind-v0.1.0-preview.24`). One branch, one commit per item.
Status of this document: HOST-TESTED and local-browser-checked only. No independent review, no Performance measurement, no target
RAM / flash / stack / cost figure, no device. Nothing here is a published preview yet.

**Native0.** The firmware items (R01, R04) are gated by `GRIND_NATIVE`; R06 lives in `firmware/src/grind/`, which only Native1 builds. The
shared-code decision (re-pinning the Native0 reference) was not taken: Native0 keeps the old behaviour of R01 and R04 until the owner decides.
Check: the assembler (`-O1 -S`, `.file/.loc/.ident` filtered) of the `ui_test`, `boot_test`, `editor_pattern_test` and (with its old test file)
`editor_test` units compiled with `GRIND_NATIVE=0` has 0 differing lines against `main`'s.

| Item | Change | Test that failed first |
|---|---|---|
| R01 UI02 `firmware/src/ui_input.c` | a REC hold that fires while a confirmation question is up is consumed and ignored (Native1) | `tests/ui_test.c` "R01": REC crossing 0.7 s with OCT+ on that poll, and one poll later, over the MOTION question. Red before: the hold replaced the MOTION question by CLEAR TRACK and YES cleared the steps. |
| R04 EF01 `firmware/src/editor.c` | the reply cache is expired against the retry's own time before it is consulted (Native1); the strict `>` boundary is kept | `tests/editor_test.c` "R04": the same write 2999 / 3000 ms later replays, 3001 ms executes again, with no service pass in between. Red before at 3001. |
| R06 G07 `firmware/src/grind/ui.c` | one `gm_pv_blocked()` for both producers; a blocked live path marks a non-live cache BUSY and keeps an existing live picture | `tests/grind/test_ui.c`: a browser grid cached, APPLY while playing stages a request, the live page must not show the grid. Red before. |
| R05 SIM01 `web/sim/controls.js` + both pages | one `bindPointerGestures`: one record and timer per pointer id, HOME is never auto-latched, up / cancel / lost capture end the gesture, `cancelAll` on reset and blur | `tests/sim_pointer.mjs` (5 cases, fake device and timers), and a Chromium touch check on the playbook (`tests/grind/browser_smoke.mjs`). Red before on the playbook page: a touched HOME latched after 600 ms (reproduced locally in Chromium). |
| R02 WEB01 `web/index_pkg.html` | one verified selection (variant, version, product, image); the choice is locked while loading and while the permission prompt is open; a late response of an older choice is dropped; install, resume and the count use the selection captured at the click | `tests/installer_page.mjs` (6 cases on a fake DOM, downloads, permission and updater): 4 of 6 red against the old page. Review follow-up (TALON-80-03): one `installing` flag spans the click, the permission prompt and the write, so a variant change that slips through cannot start a download whose completion unlocks the page; the 7th case was red before. `tests/sim_site.mjs`'s explicit history allowance was updated; its comparison against the upstream installer is kept. |
| R03 ED01 `web/editor/attempt.mjs`, `session.mjs`, `app.mjs` | a Connect click is one revocable attempt; takeover and page hiding revoke it; `connect(access, { signal })` closes its provisional session and stops asking | `web/editor/test_page.mjs` "R03": permission paused, INFO paused, WATCH paused, loss and immediate reacquisition, a stale attempt next to a newer session, a revoked signal. 3 of the cases red against the old `session.mjs`. Review follow-up (TALON-80-01/-02): `pagehide` now closes an established session before releasing the editor (`hidePage`), and an attempt exists before the claim is awaited, so hiding the page during the claim revokes it and a late claim is released; both cases (Web Locks and BroadcastChannel-only) red against the previous order. |

## Editor ownership (R03 follow-ups, owner re-review at `5720318`)

- TALON-80-05: `SingleTab.cancel()` (called by `hidePage`) moves a page epoch on and aborts a pending "Use here" wait. A claim or lock grant that
  arrives afterwards is handed straight back, a cancelled takeover neither steals nor holds, and the page's startup, restore and Use-here
  handlers do no UI update after a hide. Tests: delayed grant after pagehide, pending takeover across pagehide.
- TALON-80-06: `claim()` is shared by startup, restore and Connect (one acquisition); test with a deferred first grant: one request, no false
  "taken" notice, a usable connection.
- A cancelled attempt leaves no "Looking for…" message (cleared on pagehide), and a restore claim clears the ownership notice.
- TALON-80-07 (open, pre-existing, not changed here): the BroadcastChannel-only fallback is best effort; two tabs that start inside the same
  150 ms window can both claim. Web Locks, the normal path, has no such window. No fixture was added: it would pin the defect.

## R07 BLE scan ordering: deferred

The plan's own first step is to stop if the scan table's lifetime cannot be proven or the stack headroom is insufficient. Both are open:

- The scan table is written by `cbk_packet_handler` (`firmware/src/ble/ble_central.c`, `ble_scan_report`), registered with the SDK's
  `hci_event_callback_set`. Whether the vendor stack calls it from the main loop or from its own context cannot be read from this source,
  so "no mutation between index preparation and access" is not proven. `ble_scan_expire` runs in the main loop's `ble_host` pass.
- No stack baseline, sort-call count through the real bridge or BLE-enabled image report exists: the JieLi toolchain is not available in this
  environment, and the static analysis in `docs/grind/baseline.md` predates this code.
- Inferred from source only (not measured): the active two-pass ADD rebuild with 12 entries calls `ble_scan_sorted` 25 times (once for the
  count and once per `ble_ui_dev` access, over two passes).

No BLE source or test was changed. Re-open it with: the callback's execution context from the SDK or a target trace, then a stack baseline
of a BLE-enabled image, then the first slice (caller-local ordered indices in `bt_page_add_list`). CI's native lane builds with
`FELUCCA_BLE=0` (`docs/grind/baseline.md`), so its RAM and stack figures say nothing about headroom on the BLE scan path: the baseline needs a
`FELUCCA_BLE=1` build (the Docker toolchain with the SDK mounted, `tools/build.py`) or a device trace. Until one exists, R07 stays blocked.

## Not measured

Performance lane cost, target RAM, flash, stack and pool for this change, audio-ISR time, the browser smoke run on the assembled preview site
(needs Docker/Emscripten, so it first runs in CI), and `python tests/make_site_test.py` (needs a built package).
