# FM-1 UI Spec Adoption: PADS View Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Adopt the part of the "Grind Machine FM-1 Firmware UI Design Spec" that the real firmware lacks: a 4x2 PERFORMANCE pad grid with per-pad level meters and a STEP counter, shown on the 240x240 LCD in the existing two-colour MD style.

**Architecture:** One new graph view, `PADS`, drawn in the TRACKS page's graph area (y 61..180) as an alternate view of TRACKS (FAM_MIX). It reads state the mixer already keeps (`trk[].peak` via `mx.meter`, `view_idx`, `view_len`, `song.sel`) and adds about 76 B of static state (`pd` 68 B, `ui.scl_t0` 4 B, `ui.pads`, `ui.scl_env` and `ui.scl_post` 1 B each). It exists only under `GRIND_NATIVE`; with it off the build stays bit-identical.

**Tech Stack:** C99/gnu11, the firmware's textual-include unit (`felucca.c`), host tests `tests/ui_test.c` (built with `-DGRIND_NATIVE=0` and `=1`), `tests/sim_test.c`.

**Spec:** the pasted "FM-1 Firmware UI Design Spec" (screen 4, PERFORMANCE_MODE), mapped to this repo in the gap analysis below. It is not stored in the repo; Task 3 does not add it.

## Gap analysis (what the spec asks vs. what the firmware has)

| Spec item | Status | Action |
|---|---|---|
| DRUM_SEQUENCER: BPM, pattern name, swing, red active steps | Exists: `draw_head` (BPM, T#), HOME strip (name), SEQ page SWG knob, inverted active steps | none |
| SOUND_EDIT: parameter bars with values | Exists: knob rings via `cv_knob` in `draw_column_m`, graph strip per model | none |
| KIT_BROWSER: cursor list, selected row inverted, free space | Exists: `draw_plist` (`ui_preset.c`), `GU_BROWSE`, SAVE slots (`GR_SLOTS`). SIZE and DATE do not exist: flash slots have no timestamp | none |
| PERFORMANCE_MODE: 2x4 / 4x2 pads, level per pad, STEP counter, master meter | Partly: TRACKS has meters and playhead as 8 rows; HOME has `draw_home_lev`. No pad grid, no STEP counter | **this plan** |
| Red accent, glow, scanlines, JetBrains Mono, drop shadows, D-pad/MODE/ENTER | Not usable: 1-bit MD font, two colours per theme, 14-button panel | none (non-goal) |

## Global Constraints

- App RAM is 95,160 of 98,304 B on the native build. New static state must stay under 3 KB (this plan: about 76 B; CI measured 95,696 B of 98,304 B). If CI's `RAM .data+.bss` line goes above 98,304 B, stop and report the measured total.
- Everything new is under `#if GRIND_NATIVE`; `GRIND_NATIVE=0` output stays bit-identical.
- Draw only with the existing primitives: `cv_begin`, `cv_rect`, `cv_frame`, `cv_dither`, `cv_blit`, `md_text`, `md_fit`, `C_BG`, `C_INK`. No third colour.
- Frozen files stay untouched (`tools/check_untouched.py`): `main.c`, `storage.c`, `hal/`, etc.
- A hook added to `ui.c` / `ui_draw.c` / `ui_input.c` needs a definition in both `tests/ui_host.h` and `tests/sim_host.h`.
- The view writes no step or timing parameter, so no `gm_touch()` call is needed. `tests/grind/test_edit_sites.py` must still pass.
- New behaviour needs a test that fails first; record the value before the action and require it to change.

## Review Focus

1. A track whose `P_LEVEL` is 0 or that is silent (`trk_silent`) shows MUTE, not a stale meter.
2. A track with `view_len` 0 or 1 draws without dividing by zero or showing a step past its length.
3. Switching view while the song plays does not leave pixels of the other view (a full redraw via `ui.force`).
4. The HOME screen, a project load (`proj_load`) and power-on reset the view to MIX. (A first ruling kept the view across loads on the claim that cue switches use `proj_load`; they do not, so it was reverted.)
5. `GRIND_NATIVE=0` build: pressing the toggle key does nothing new.

> **Note:** the test snippets below are the first sketches. The committed tests are in `tests/ui_test.c` (`test_pads_*`); they follow the final design (SCL held 0.7 s, popup-aware drawing, a separate meter-bar region) and add the gesture cases found in review.

## File Structure

- Modify `firmware/src/ui.c`: field `uint8_t pads` in the `ui` struct (under `GRIND_NATIVE`).
- Modify `firmware/src/ui_input.c`: toggle on SCL in TRACKS.
- Modify `firmware/src/ui_draw.c`: `draw_pads()` and a dispatch in `draw_graph()` next to `GR_MIX` (line ~2441).
- Modify `tests/ui_test.c`: the new test block. Harness files change only if a new hook needs it.
- Create `docs/manual/` entry only if the manual already lists TRACKS (Task 3).

## Open decision (confirm before Task 1)

The toggle key. Recommended: **SCL held 0.7 s on the TRACKS page** (ruling, 2026-11-29, revised after the review: OCT+ and OCT- are the bank keys on TRACKS and HOME and SELECT are taken. A plain SCL press was first used, but SCL on TRACKS also arms KEYS (the quick start documents it). A KEYS change deferred to the release was tried and rejected: it lost a tap buffered between two polls, cancelled a step edit begun with SCL down, and let a gesture carry across HOME. Final design: the press is KEYS on the press edge exactly as everywhere; a press handled on TRACKS starts a 0.7 s timer; the hold, if the page is still TRACKS and KEYS / STEPS are still as the press left them (`ui.scl_post`; an ENV tap under the held SCL voids the gesture), undoes that KEYS change by flipping `ui.keys` directly (`keys_toggle()` would drop pending step presses) and gives STEPS back, and toggles the view).

---

### Task 1: View state and toggle

**Files:**
- Modify: `firmware/src/ui.c` (the `ui` struct near line 121)
- Modify: `firmware/src/ui_input.c` (the `B_SCL` case of the button switch)
- Test: `tests/ui_test.c`

**Interfaces:**
- Produces: `ui.pads` (`uint8_t`, 0 = MIX rows, 1 = PADS), valid only on the TRACKS page; reset to 0 by `ui_init` and by `home_screen()`.
- (A `pads_view()` helper was dropped as YAGNI: `draw_graph` tests `ui.pads` on the GR_MIX page directly.)

- [x] **Step 1: Check the toggle key is free on TRACKS** (done: OCT+ was not free, see the ruling; SCL is)

- [ ] **Step 2: Write the failing test** in `tests/ui_test.c`, inside `#if GRIND_NATIVE`:

```c
static void test_pads_toggle(void)
{
    uint32_t before;
    ui_host_init();
    ui.home = 0; ui.hmode = 0; ui.page = (uint8_t)page_first(FAM_MIX); page_entered();
    ui_frame();
    before = ui.pads;
    hold(B_SCL);
    assert(before == 0u && ui.pads == 1u);          /* the value changed */
    hold(B_SCL);
    assert(ui.pads == 0u);                          /* and back */
    press(B_HOME); ui_frame(); release_all(); ui_frame();   /* HOME screen resets the view */
    assert(ui.pads == 0u);
}
```

- [ ] **Step 3: Run it to see it fail**

Run: `python tools/build.py --gen-only && $CC -std=gnu11 -O1 -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -fno-sanitize=shift-base -UNDEBUG -DGRIND_NATIVE=1 -Ibuild/gen -Ifirmware/src -Itests -Ifirmware/src/grind tests/ui_test.c -o build/ui_test_n1 -lm && build/ui_test_n1`
Expected: compile error, `ui.pads` undeclared.

- [ ] **Step 4: Implement** the fields (`ui.pads`, `ui.scl_t0`, `ui.scl_env`), `tracks_scl()`, the SCL hold on TRACKS (0.7 s, started by a press handled on TRACKS; a tap stays KEYS), and the reset in `home_screen()`; set `ui.force = 1` on toggle.

- [ ] **Step 5: Run the test to see it pass**

Run: the command from step 3, plus the same with `-DGRIND_NATIVE=0`.
Expected: both exit 0. In the NATIVE=0 build the test block is excluded and nothing references `ui.pads`.

- [ ] **Step 6: Commit** `feat(ui): PADS view toggle on TRACKS (GRIND_NATIVE)`

---

### Task 2: Draw the pad grid and STEP counter

**Files:**
- Modify: `firmware/src/ui_draw.c` (new `draw_pads` after `draw_mix`, dispatch in `draw_graph` at the `GR_MIX` branch)
- Test: `tests/ui_test.c`

**Interfaces:**
- Consumes: `ui.pads` (Task 1); `mx.meter[]`, `meter_px()` (`ui_draw.c` ~1299..1321).
- Produces: `static void draw_pads(void)`; geometry macros `PD_W 56`, `PD_H 44`, `PD_GAP 4`, `PD_X(k) (2 + ((k) % 4u) * (PD_W + PD_GAP))`, `PD_Y(k) (Y_GRAPH + 4 + ((k) / 4u) * (PD_H + PD_GAP))`, `PD_CNT_Y (Y_GRAPH + 4 + 2 * PD_H + PD_GAP + 4)`.
- Produces: `static struct { uint32_t sig[NTRK]; uint32_t cnt; } pd;`, redraw only a pad whose signature changed (selected, mute, model, meter px quantised to 52, playing).

Pad content (K = track index, 0..7): top-left `T<K+1>`, the model name via `md_fit(N_MODEL[model % NMODELS], .., PD_W - 8)`, a bottom bar in its own region, `PD_BAR_W = PD_W - 6` wide (frame) filled to `mx.meter[k] * (PD_BAR_W - 2) / MX_LW`. The selected track's pad is inverted (INK fill, BG text), a muted pad shows `MUTE` instead of the bar. Below the grid: `STEP nn/LL` of the selected track (`view_idx(t) % len + 1`, `len = view_len(t)`; stopped: `00`), and the master level as the existing HOME level code does if it can be called without new state (else omit; YAGNI).

- [ ] **Step 1: Write the failing tests**

```c
static uint32_t fb_ink(int x, int y, int w, int h)
{
    uint32_t n = 0; int i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) n += fb[j * 240 + i] == C_INK;
    return n;
}
static void test_pads_draw(void)
{
    uint32_t mix_px, pad_px, meter_before, meter_after;
    ui_host_init();
    ui.home = 0; ui.page = (uint8_t)page_first(FAM_MIX); page_entered();
    ui_frame();
    mix_px = fb_ink(0, Y_GRAPH, 240, 120);
    hold(B_SCL);
    pad_px = fb_ink(0, Y_GRAPH, 240, 120);
    assert(pad_px != mix_px);                                    /* the view changed */
    assert(fb[(PD_Y(song.sel)) * 240 + PD_X(song.sel) + 5] == C_INK);   /* selected pad inverted */
    meter_before = fb_ink(PD_X(0) + 2, PD_Y(0) + PD_H - 8, PD_W - 4, 6);
    trk[0].peak = 20000; ui_frame();                             /* a hit on track 1 */
    meter_after = fb_ink(PD_X(0) + 2, PD_Y(0) + PD_H - 8, PD_W - 4, 6);
    assert(meter_after > meter_before);
    trk[0].p[P_LEVEL] = 0; trk[0].peak = 20000; ui_frame();      /* Review Focus 1: muted shows no bar */
    assert(fb_ink(PD_X(0) + 2, PD_Y(0) + PD_H - 8, PD_W - 4, 6) <= meter_before);
}
static void test_pads_step_len_one(void)                         /* Review Focus 2 */
{
    ui_host_init();
    ui.home = 0; ui.page = (uint8_t)page_first(FAM_MIX); page_entered();
    ui.pads = 1; ui.force = 1;
    trk[song.sel].p[P_SLEN] = 1;
    ui_frame();                                                  /* must not crash or divide by zero */
    assert(ui.pads == 1u);
}
```

- [ ] **Step 2: Run to see them fail**

Run: the Task 1 build command.
Expected: compile error, `PD_X` undeclared.

- [ ] **Step 3: Implement `draw_pads()`** per the interface above and dispatch it from `draw_graph()` before the `GR_MIX` branch when `ui.pads`; `ui.force` repaints every pad and the counter.

- [ ] **Step 4: Run to see them pass**, then write a screenshot with `shot("build/ui_shots/pads.ppm")` in the test (create the folder named in `tests/run_drum_tests.sh` first) and look at it once.

Run: build and run with `-DGRIND_NATIVE=1` and `=0`.
Expected: exit 0 for both.

- [ ] **Step 5: Negative gate.** Revert the dispatch line in `draw_graph()`, rerun; `test_pads_draw` must fail; restore.

- [ ] **Step 6: Commit** `feat(ui): PADS view drawing (GRIND_NATIVE)`

---

### Task 3: Whole-repo checks, simulator, docs

**Files:**
- Modify: `tests/ui_host.h` / `tests/sim_host.h` only if a hook was added.
- Modify: the manual (`docs/manual/`) if it describes the TRACKS page.

- [ ] **Step 1: Run every existing check from `AGENTS.md`**

Run: `sh tests/run_grind_tests.sh all`; the six upstream runs (`ui_test`, `boot_test`, `editor_pattern_test`, each with `-DGRIND_NATIVE=0` and `1`); `python tools/check_untouched.py`; `python tests/grind/test_edit_sites.py`.
Expected: all exit 0 (`golden` may fail only on CRLF checkouts).

- [ ] **Step 2: Bit-identity.** Build `ui_test` with `-DGRIND_NATIVE=0` before and after (compare against `git stash`-free method: build the base commit in a scratch worktree) and diff the produced `build/ui_shots` PPMs.
Expected: identical.

- [ ] **Step 3: Simulator host test.** `tests/sim_test.c` builds with `-DSIGALRM=14 '-Dalarm(x)=0'`; expected exit 0. The WASM build and the RAM line run in CI; push and read CI's `RAM .data+.bss` line, expected at most 98,304 B.

- [ ] **Step 4: Docs.** One line in the manual: "SCL held 0.7 s on TRACKS switches between the mixer rows and the pad view."

- [ ] **Step 5: Commit** `docs: PADS view` and push to `claude/practical-darwin-wrrsn5`.

---

## Self-review

- **Spec coverage:** pad grid, per-pad level, STEP counter: Tasks 1..2. Master dB readout: reused from HOME or omitted (YAGNI, stated in Task 2). Everything else in the spec is already present or a non-goal, per the gap table.
- **Type consistency:** `ui.pads`, `tracks_scl()`, `PD_*`, `draw_pads` are used under the same names in all tasks.
- **Not covered:** the real 240x240 pixel layout was sized from the constants I read (`Y_GRAPH` 61, `H_GRAPH` 120, canvas 240x124); Task 2 step 4's screenshot is the check that it fits. The toggle key is the one open decision above.
