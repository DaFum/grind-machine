# GRIND Ressourcenoptimierung und PIXEL FORGE Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Each RO/PF package with code changes is a focused PR against current `main`; no merge, release or device write without explicit authorization.

**Goal:** Zuerst Ressourcenoptimierung RO00-RO06 mit belegtem Ergebnis abschließen; anschließend PIXEL FORGE als rein visuelles, prozedurales und adaptiv begrenztes System auf dem FM-1 implementieren: vollautomatischer Visualizer, alle relevanten UI-Animationen und unterbrechbare 1-Sekunden-BLAST-IGNITION-Präsentation.

**Planrevision:** v1.1 | 30. November 2026 | eigener Optimierungsabschnitt vor PF00; PF-, T-, Q- und AC-IDs erhalten.

**Architecture:** Die Vorphase optimiert ausschließlich belegte interne Zustände und Arbeit unter Erhalt der bestehenden Verhaltensverträge. Ein portabler C99-Kern erzeugt Form-/Palettenindizes aus einem kleinen, revisionssicheren Snapshot. Ein natives UI-Modul verwendet vorhandene Canvas-, Teilfenster-, Seiten- und Menüpfade; ein begrenzter Scheduler koordiniert optionale Zeichenarbeit. Bestehende Musik-, Timing-, Commit-, Undo-, Recovery- und Persistenzpfade bleiben maßgeblich; keine zweite Grafik- oder Audio-Engine.

**Tech Stack:** C99 / gnu11-Amalgamation, Integer-/Fixed-Point-Arithmetik, JieLi PI32v2, RGB565 240x240 LCD, bestehende FM-1 Host-Fixtures, Emscripten/WASM, Node, Chromium/Playwright Core in existierender Foundation CI; keine zusätzlichen Bibliotheken.

---

## 0. Ausführungsstatus und Referenzen

Dies ist ein **genehmigtes Design mit Implementierungsplan, keine Implementierung**. Alle Checkboxen sind absichtlich offen. C-Blöcke sind konkrete zukünftige Schnittstellen, Testentwürfe und Implementierungsregeln; sie werden erst bei beauftragter Implementierung in den jeweiligen RO-/PF-Branches umgesetzt. RO-Prüfschritte entscheiden anhand des aktuellen Codes über den tragfähigen Umfang; dieser Plan behauptet keine bereits gemessene Einsparung. Kein Code wurde kompiliert oder auf Hardware ausgeführt, keine neue Ressourcenaussage wird als gemessen dargestellt.

- Design: [`2026-11-30-grind-pixel-forge-design.md`](../specs/2026-11-30-grind-pixel-forge-design.md), einschließlich Q1-Q35 und AC01-AC13.
- Repository-Baseline: [`1c5ab570c88fbf9d39d86390710abcd3af20f2bd`](https://github.com/DaFum/grind-machine/commit/1c5ab570c88fbf9d39d86390710abcd3af20f2bd), PR #47. Bei Ausführung jeden RO-/PF-Branch vom dann aktuellen `main` starten, Abhängigkeiten verifizieren und Zeilenanker anhand der benannten Symbole aktualisieren. PF00 setzt den bestätigten RO06-Stand voraus; veränderte Upstream-Basis verlangt erneute Prüfung der betroffenen Nachweise.
- [AGENTS.md](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/AGENTS.md) ist bindend. Vorangegangene [BE-Spezifikation/Plan](2026-11-28-brutal-evolution-implementation-v2.md) und [PADS-Plan](2026-11-29-fm1-ui-spec-adoption.md) sind Referenzen, keine stillen Aufträge zur Implementation ihrer offenen Features.
- `be_runtime.c` besitzt bereits `be_cfg_known`, `be_undo_known`, `be_commit_hook`, `be_post_commit`, `be_undo_hook`; `controller.h` besitzt Revisionen und `active_config`. TMBR-only ist noch nicht verfügbar; kein synthetischer Erfolg für TMBR und keine Umsetzung von BE02/DNA als Voraussetzung.
- Keine Änderung von globalen Foundation-/Alpha-/Release-Gates. Hardwarebefunde separat vom statischen CI-Befund dokumentieren. Native Geräteinstallationen nur nach expliziter separater Erlaubnis, nie durch diesen Plan selbst.

### 0.1 PR-Schnitt und Abhängigkeiten

Reihenfolge: **RO00-RO06 -> PF00 -> PF01 -> PF02 -> PF03 -> PF04 -> PF05**. RO ist ein eigener Abschnitt mit eigenem Vorher-/Nachher-Nachweis; PF05 kalibriert später nur noch die zusätzlichen PF-Kosten. Prüfpakete ohne Codeänderung können als Dokumentationscommits abgeschlossen werden.

| PR | Tasks | Abhängigkeit | Testbares Ergebnis |
|---|---|---|---|
| RO00 | RO00.1-RO00.5 | aktuelle Baseline | Ausgangsstand B0, Kosten-/Besitzkarte, Referenzartefakte |
| RO01 | RO01.1-RO01.5 | RO00 | Geprüfte Layer-/Vorschau-Kompaktierung oder begründeter Verzicht |
| RO02 | RO02.1-RO02.5 | RO01 | Geprüfte Scratch-/Cache-Optimierung bei voller Semantik |
| RO03 | RO03.1-RO03.5 | RO02 | Geprüfte DSP-/LCD-Entlastung |
| RO04 | RO04.1-RO04.5 | RO03 | Dokumentierte Produktoptionen; Standardumfang ohne ausdrückliche andere Wahl |
| RO05 | RO05.1-RO05.5 | ausgewählter Umfang RO01-RO04 | Gesamtregression und gemessene Ressourcenbilanz |
| RO06 | RO06.1-RO06.5 | RO05 | Ergebnisstand B1 und dokumentierter Übergang zu PF00 |
| PF00 | T01-T03 | RO06; bestätigter B1-Stand | Baseline nach Optimierung, Messvorgaben, PF-Integrationsaudit |
| PF01 | T04-T07 | PF00 | Pure Form-/Paletten-/Motion-/Budget-Funktionen mit Host/WASM-Tests, noch keine neue sichtbare UI |
| PF02 | T08-T12 | PF01 | Visualizer 9/9, Read-only-Snapshot, korrekte Input-Semantik, Session-Profile, beschränkter Renderer |
| PF03 | T13-T17 | PF02 | Eine gemeinsame UI-Integration für alle 15 Ansichten/Integrationsbereiche, Mutation-Feedback |
| PF04 | T18-T20 | PF01-PF03 | Generatives BLAST IGNITION ca. 1.000 ms, unveränderter Cancel-/Recovery-Vertrag |
| PF05 | T21-T24 | PF00-PF04 | Native/Host/WASM-Vergleich, Regression, Dokumentation, Evidenzstand |

PF03 bleibt ein gemeinsames Entwicklungs- und Integrationspaket im Sinn von Q35=C. Interne Commits sind testbar und klein; keine Aufspaltung in optionale SOUND/FX/SONG-Folge-PRs.

### 0.2 Globale Regeln bei der späteren Ausführung

Diese Regeln gelten für **RO und PF**. Die Planung der Optimierung ist keine Auswahl konkreter Funktionsstreichungen. Musikalische Kapazität, Klang/Tails, Persistenz und Recovery sind auch bei Speicher- oder CPU-Refactorings unveränderte Verträge.

- Vor jeder Arbeit sauberen Git-Status prüfen; isolierten Worktree nach `using-git-worktrees` verwenden, wenn lokal verfügbar. Keine Benutzeränderungen stagen. Nicht gegen einen unerwarteten Feature-Branch mergen.
- `GRIND_NATIVE=0` ist Default und muss bit-identisch bleiben. Style-IDs, gespeicherte Bytes, Golden-Patterns, Parameter-IDs und Projekt-/USB-Protokolle nicht neu nummerieren.
- Native `.c`-Dateien werden textuell eingebunden. Nicht einzeln kompilieren, wenn sie Teil der Firmware-Amalgamation sind. Neue portable Units separat in `tests/run_grind_tests.sh`, in native Unit genau einmal einbinden.
- `GRIND_NATIVE`-Hooks für `ui.c`, `ui_input.c`, `ui_draw.c` in beiden Host-Harnesses verfügbar machen: `tests/ui_host.h` und `tests/sim_host.h`. Auch `tests/drum_host.h`, soweit Runtime-/Seq-Hooks betroffen sind. OTA-unabhängige Komponenten nicht in `FELUCCA_OTA`-Block verschieben.
- Verboten: Heap/zusätzlicher Vollbild-Framebuffer, neue Pattern-Vollkopie, neue persistierte Felder, Visual RNG im Musik-RNG, Pixelberechnung/Rendering im Audio-ISR, neue Audio-Engine oder Herabsetzen der Voice-Cap/Pool-Floor.
- `tools/check_untouched.py` respektieren; Frozen-Pfade nicht ändern, auch nicht um einen Audit zu umgehen. `gm_touch()` / `gm_touch_isr()` bleiben erforderlich für musikalische Edit-Pfade. PIXEL FORGE schreibt keine Steps/Timingwerte.
- Jede neue Verhaltensänderung: erst beobachtbaren Red-Test, minimalen Green-Code, dann Refactor; keine Erfolgsaussage bei selbstvergleichenden Assertions. Einzelne Red-/Green-Protokolle festhalten. Keine generierten Binärdateien, Screenshots oder private Build-Logs unbesehen committen.

## 1. Konkrete Datei- und Schnittstellenkarte

Diese Karte beschreibt PIXEL FORGE. Die getrennte RO-Dateikarte steht im Optimierungsabschnitt vor PF00; beide Abschnitte verwenden dieselben bestehenden Schutz- und Testregeln.

| Datei | Aktion | Verantwortung | PR |
|---|---|---|---|
| `docs/grind/pixel-forge-baseline.md` | neu | Gemessene und dokumentierte Ausgangswerte, Messstatus und konkrete Budgets | PF00 |
| `firmware/src/grind/pixel.h` | neu | Portable Typen, Enum und Funktionssignaturen | PF01 |
| `firmware/src/grind/pixel_core.c` | neu | Pure Zell-/Formberechnung, visueller Hash, Style-Mapping | PF01 |
| `firmware/src/grind/pixel_palette.c` | neu | RGB565-Paletten und sichere Indizes | PF01 |
| `firmware/src/grind/pixel_motion.c` | neu | Pure, zeitbasierte Phase / Energy / Scene-Derivation | PF01 |
| `firmware/src/grind/pixel_budget.c` | neu | Pure Profile-/Budget-Logik, Hysterese | PF01 |
| `firmware/src/grind/pixel_ui.c` | neu | Native Snapshot-, Profil-, Visualizer- und Rendering-Hooks | PF02 |
| `firmware/src/pages.c` | ändern | `GR_PIXEL` unter GRIND, zusätzliche Seite mit leeren Knob-IDs | PF02 |
| `firmware/src/core.h` | gezielt ändern, nicht Boot-Guard-Tail | Nur notwendige GRIND-native gemeinsame Deklarationen/Panel-Modus | PF02/PF03 |
| `firmware/src/ui.c` | ändern | `pf_visualizer_active`, Input-Ownership, Page-Lifecycle | PF02 |
| `firmware/src/ui_input.c` | ändern | Eingaben/Modals, kein versteckter Edit; Input-Cancel der Effekte | PF02/PF03 |
| `firmware/src/seq.c` | minimal ändern | Physische Pad-Audition ohne Record im Visualizer; keine Grafik/Animation im ISR | PF02 |
| `firmware/src/ui_menu.c` | ändern | Temporäre MOTION-Zeile, Cursor-/Viewport, kein Persistenzfeld | PF02 |
| `firmware/src/ui_draw.c` | ändern | Bestehende `rg_*`- und `cv_*`-Primitiven; Peaks, Fenster, Status-/Popup-Regeln | PF02/PF03 |
| `firmware/src/grind/runtime.c`, `be_runtime.c` | minimal ändern, nur falls erforderlich | Kleine Commit-Metadaten an bestehender Publikationsgrenze; keine neue Pattern-/Audioarbeit | PF03 |
| `firmware/src/felucca.c` | ändern | Native Include-Reihenfolge, außerhalb OTA-Block | PF02/PF04 |
| `firmware/src/grind/boot_anim.h`, `boot_anim.c`, `boot_draw.c`, `boot_ui.c` | ändern | Generative Boot-Phasen, 1.000-ms-Lifecycle, existierender Cancel-Pfad | PF04 |
| `tests/grind/test_pixel_core.c`, `test_pixel_motion.c`, `test_pixel_budget.c` | neu | Portable deterministische Tests | PF01 |
| `tests/grind/test_pixel_ui.c`, `test_pixel_feedback.c` | neu | Native UI/Render-/Commit-Fixtures (UI-Harness) | PF02/PF03 |
| `tests/run_grind_tests.sh` | ändern | Neue Suite-Namen in `case` und `all`, portable/Host-Lanes | PF01-PF03 |
| `tests/ui_host.h`, `tests/sim_host.h`, `tests/drum_host.h` | gezielt ändern | Gemeinsame Includes / Mess-Hooks / Cold-Reset | PF02/PF03 |
| `tests/ui_test.c`, `tests/sim_test.c` | ändern | Legacy-/Navigation-/Simulator-Regression | PF02/PF03/PF05 |
| `tests/grind/test_be_runtime.c`, `test_be_ui.c` | ergänzen | Commit-/Undo-/BE-Feedback-Race-Fälle | PF03 |
| `tests/grind/test_boot_anim.c`, `test_boot_draw.c`, `test_boot_ui.c` | ändern | Neue Zeit-/Pixel-Orakel bei Erhalt alter Sicherheitsinvarianten | PF04 |
| `tests/boot_test.c`, `tests/editor_backup_test.c`, `tests/sim_boot_preview.mjs`, `tests/grind/browser_smoke.mjs` | prüfen / gezielt ändern | Echte Boot-/Restore-/Browserpfade, alte 400-ms-Annahmen ersetzen, wo relevant | PF04/PF05 |
| `docs/grind/live-pages.md`, `docs/grind/acceptance.md`, `docs/manual/03-panel.md`, `docs/manual/13-settings.md`, `docs/SIMULATOR.md`, `README.md`, `CHANGELOG.md` | ändern | Tatsächlicher Funktionsstand, Anleitung und Limitierungen | PF02-PF05 |
| `docs/grind/pixel-forge-acceptance.md` | neu | Commitbezogene Nachweise, Vergleich gegen PF00, offene Hardwarebefunde | PF05 |

`audio.c`, `storage.c`, `main.c`, Loader/HAL, Editor-Protokoll und Projektformate müssen für PIXEL FORGE nicht geändert werden. Native CPU-Daten existieren bereits. Sollte ein echtes zusätzliches Audit-Problem auftreten, erst Ursache analysieren; keine pauschale Scope-Erweiterung.

### 1.1 Portable API (in PF01 verbindlich anlegen)

Proposed public C99 header, no native headers. All names below are **new** PIXEL-FORGE names, not claims about existing symbols. Keep public contracts stable across PF tasks or revise this plan in the same commit with a justified compatibility note.

```c
#ifndef GRIND_PIXEL_H
#define GRIND_PIXEL_H
#include <stdint.h>

#define PF_ROLES 8u
#define PF_LEVEL_MAX 100u
#define PF_GRID 16u
#define PF_PALETTE_LEVELS 6u /* 0 is background; 1..5 are color */
#define PF_TILE 16u
#define PF_FULL_PIXELS 1024u /* initial, calibrate from PF00 */
#define PF_REDUCED_PIXELS 256u
#define PF_FULL_MS 67u
#define PF_REDUCED_MS 150u

typedef enum { PF_OFF=0, PF_REDUCED=1, PF_FULL=2 } pf_profile;
typedef enum { PF_BLAST, PF_FRACTURE, PF_CHAOTIC, PF_VOID_RINGS,
    PF_MATH, PF_GLITCH, PF_DOOM, PF_SCAN, PF_FORM_COUNT } pf_form;
typedef enum { PF_INFERNO, PF_BLOOD, PF_TOXIC, PF_IMPACT,
    PF_CIRCUIT, PF_VOID, PF_GLITCH_PAL, PF_NEUTRAL, PF_PAL_COUNT } pf_palette;

typedef struct {
    uint32_t now_ms, origin_seed, mutation, native_revision, commits;
    uint16_t bpm, cpu_q8;
    uint32_t sheds;
    uint8_t origin_known, algorithm, grid_num, grid_den;
    uint8_t playing, aggression, density, chaos;
    uint8_t peak[PF_ROLES], step[PF_ROLES], length[PF_ROLES];
    uint32_t step_count[PF_ROLES];
} pf_snapshot;

typedef struct {
    uint32_t visual_seed;
    uint8_t form, palette, phase, energy, density, chaos, quality;
    uint8_t accent_role; /* 0..7; 0xff = no dominant role */
} pf_scene;

typedef struct {
    uint32_t last_ms, last_step_count;
    uint8_t phase, envelope, initialized;
} pf_motion;

typedef struct {
    uint32_t last_sheds, low_since_ms, last_overload_ms;
    uint32_t window_ms;
    uint16_t pixels_left;
    uint8_t requested, effective, low_valid, initialized, due;
} pf_budget;

uint32_t pf_visual_hash(uint32_t x);
uint16_t pf_rgb565(uint8_t r, uint8_t g, uint8_t b);
uint16_t pf_palette_color(uint8_t palette, uint8_t index, uint16_t bg);
void pf_style_map(uint8_t known, uint8_t algorithm, uint8_t num,
                  uint8_t den, uint8_t *form, uint8_t *palette);
uint8_t pf_cell(const pf_scene *scene, uint8_t x, uint8_t y);
void pf_motion_reset(pf_motion *m);
void pf_scene_sample(pf_motion *m, const pf_snapshot *s, uint32_t session_seed,
                     uint8_t effective, pf_scene *out);
void pf_budget_reset(pf_budget *b, uint32_t now, uint32_t sheds);
void pf_budget_request(pf_budget *b, uint8_t requested);
void pf_budget_tick(pf_budget *b, uint32_t now, uint16_t cpu_q8,
                    uint32_t sheds, uint8_t blocked);
int pf_budget_take(pf_budget *b, uint16_t pixels);
#endif
```

Contract notes:

- `pf_cell` returns 0 for OFF, null scene, invalid form/quality enum or out-of-range x/y; for valid forms returns 0..5. Intensity/density/chaos are clamped to 0..100, phase to 0..15, style lookup is normalized; no math function that needs floating point or unbounded recursion. Null pointers accepted only where specifically tested; other APIs require valid output pointers. Do not mix `pf_scene`/`pf_snapshot` with binary storage structures.
- `pf_motion_reset` clears state; `pf_scene_sample` called once per UI tick, not once per dirty window. `session_seed` is visual-only. `pf_budget_reset` sets requested/effective FULL, no persistence. `pf_budget_request` clamps invalid values safely to OFF, can lower immediately, does not bypass overload recovery; `pf_budget_tick` samples once per UI tick. Pixel budget is for optional transfers, not for mandatory UI repairs. `pf_budget_take` succeeds only within the current due window, fails without changing state otherwise.
- `pf_snapshot` uses no dynamic pointers, no full Pattern. Native main-loop snapshot values are normalized and copied under a short guard, then processed outside the guard. Portable test input can be synthetic. Pixel scene fields initialized explicitly; tests compare fields/cell output, not struct padding.
- `pf_scene` can also be constructed deterministically from the candidate in STYLE BROWSER or from a fixed boot seed without using or modifying the active motion state. Candidate isolation is mandatory.

### 1.2 Native ownership and includes

Use a small native adapter boundary. Names below are proposed private symbols, not a second API exposed to MIDI/editor:

```c
/* GRIND_NATIVE only; declared before consumers where needed. */
static int pf_visualizer_active(void);      /* UI ownership, not a musical mode */
static void pf_ui_reset(void);              /* true cold init/test only */
static void pf_ui_tick(uint32_t now_ms);    /* one snapshot; no rendering */
static void pf_ui_invalidate(void);         /* discard old visual sweep */
static uint8_t pf_ui_requested(void);
static uint8_t pf_ui_effective(void);
static void pf_ui_request(uint8_t profile);
```

`felucca.c` currently includes `seq.c`, then `grind/amalgam.c`, `seq_adapter.c`, `runtime.c`, `grind/ui.c`, then `audio.c`, `pages.c`, `ui.c`, `ui_draw.c`, `ui_menu.c`, `ui_input.c`; `boot_ui.c` comes after relevant project/editor definitions. Place portable definitions once in the `GRIND_NATIVE` section (e.g. `pixel_core.c`, `pixel_palette.c`, `pixel_motion.c`, `pixel_budget.c` in `grind/amalgam.c` if all harnesses already include it; verify actual order). Place native adapter implementation at a verified anchor after `ui.c` (knows `ui`, `PAGES`, audio/track fields) and before consumers that require definitions, or use static forward declarations if drawing helpers are defined later. Do not include an adapter that needs `rg_*`/`cv_*` before those definitions without forward declarations; a renderer-specific function may live in `ui_draw.c` instead. `boot_ui.c` reuses the already included Core and must not re-include it. Match anchors in `tests/ui_host.h`, `tests/sim_host.h`; core/runtime fixtures need only the portable parts. If `tests/drum_host.h` compiles `seq.c`, the small panel-mode constant must be visible there independently of the UI.

## 2. Test-/Build-Befehle (existing infrastructure)

Run from the root of a clean worktree. Commands use POSIX shell and the existing runner. On Windows use Git Bash and optionally `CC="python -m ziglang cc -Wno-date-time"`; golden-vectors with CRLF are a documented checkout problem, not permission to change fixtures. Native target linking requires pinned JieLi/SDK and Linux runner. If missing, mark the lane BLOCKED and use existing CI; never claim it passed.

### 2.1 Fast focused commands

```sh
python tools/build.py --gen-only
sh tests/run_grind_tests.sh pixel_core
sh tests/run_grind_tests.sh pixel_motion
sh tests/run_grind_tests.sh pixel_budget
sh tests/run_grind_tests.sh pixel_ui
sh tests/run_grind_tests.sh pixel_feedback
```

The `pixel_*` suites do not exist yet; each is added in its named task. Before that use existing suites only. New portable suites enter `run_test` both under named `case` and `all`. New UI fixture suites use `run_boot_native` if it provides both build variants + LCD bounds checks, or an equivalent named helper with the same flags and behavior. Do not put native UI fixture suites on the portable WASM runner; its existing helper prints host-only skip. The full firmware simulator exercises them separately in WASM.

```sh
sh tests/run_grind_tests.sh controller
sh tests/run_grind_tests.sh cue
sh tests/run_grind_tests.sh be_runtime
sh tests/run_grind_tests.sh be_ui
sh tests/run_grind_tests.sh ui
sh tests/run_grind_tests.sh menu
sh tests/run_grind_tests.sh persist
sh tests/run_grind_tests.sh editor
sh tests/run_grind_tests.sh boot_anim
sh tests/run_grind_tests.sh boot_draw
sh tests/run_grind_tests.sh boot_ui
sh tests/run_grind_tests.sh boot_recovery
sh tests/run_grind_tests.sh boot_restore
sh tests/run_grind_tests.sh all
python tests/grind/test_edit_sites.py
python tools/check_untouched.py --available-reference
```

Expected: all applicable suites exit 0. Native CI also runs historical Frozen comparison via `tools/grind/run_ci.sh native`. Use actual CI result, not a hand-waved historical reference.

### 2.2 Both-build UI and upstream harness

```sh
python tools/build.py --gen-only
mkdir -p build/pixel-forge-test
# Create exactly the screenshot directories from the existing runner.
sed -n 's/^ *\(mkdir -p build\/ui_shots.*\)$/\1/p' tests/run_drum_tests.sh | sh
for native in 0 1; do
  for src in boot_test ui_test editor_pattern_test; do
    ${CC:-cc} -std=gnu11 -O1 -Wno-unused-function \
      -Wno-int-to-pointer-cast -Wno-macro-redefined \
      -fno-sanitize=shift-base -UNDEBUG -DGRIND_NATIVE="$native" \
      -Ibuild/gen -Ifirmware/src -Itests -Ifirmware/src/grind \
      "tests/$src.c" -o "build/pixel-forge-test/${src}_${native}" -lm || exit 1
    "build/pixel-forge-test/${src}_${native}" || exit 1
  done
done
```

When `CC` is a multi-word wrapper, leave it word-expanded as in existing runners. Use `sh tests/run_drum_tests.sh` for the whole upstream suite (and inspect diagnostic/performance SKIP statuses). For native audio/step tests with mocked `chain.running=1`, do not advance frames while faked, per AGENTS.

### 2.3 Existing CI lanes, WASM and native resources

```sh
bash tools/grind/run_ci.sh host-core
bash tools/grind/run_ci.sh host-upstream
bash tools/grind/run_ci.sh performance
# In the CI-supported environment with Docker, Emscripten and pinned browser:
bash tools/grind/run_ci.sh wasm
# With pinned GRIND_JIELI_ARCHIVE, AC79_SDK, Python venv and vendor inputs:
GRIND_NATIVE=1 FELUCCA_BLE=0 bash tools/grind/run_ci.sh native
```

Existing `.github/workflows/grind.yml` uses the pinned Emscripten image `emscripten/emsdk:6.0.11`, invokes `tools/build_sim.sh --preview` for native 1 and 0, and calls `node tests/grind/browser_smoke.mjs` immediately after each successful build. Do not add a different browser stack. Native lane writes `build/grind-evidence/native-build.log`, `resources.json`, `native-sha256.txt` and T03 facts. Use those exact artifacts; no new global gates. The native lane measures the current commit's app, pool, flash, RAMTEXT, stack/ISR. For host/CI comparison, use same vendor/tool versions and flags and explicitly label differences.

---

## RO - Eigenständige Ressourcenoptimierung vor PIXEL FORGE

**Ziel:** Vor neuen visuellen Funktionen eine belastbare Ressourcenbasis schaffen und nachgewiesene Verschwendung beseitigen. Dieser Abschnitt ist unabhängig lieferbar. Er verändert die genehmigten PF-Funktionen und ihre Reihenfolge nicht.

**Auswahlregel:** RO00 wird zuerst durchgeführt. RO01-RO03 enthalten gezielte Prüfungen und übernehmen nur nachgewiesen vorteilhafte, verhaltensgleiche Änderungen. Ein ungeeigneter Kandidat wird begründet verworfen. RO04 bewertet zusätzliche Produktoptionen; es verpflichtet nicht zu einer Funktionsstreichung. RO05 und RO06 schließen den tatsächlich gewählten Umfang ab. Vor RO06 beginnt keine PF-Implementierung.

**Evidenzregel:** Deklarationsgröße, 32-Bit-Layoutableitung, Host-Test, statische Zielanalyse und Gerätemessung sind verschiedene Nachweise. Für jede Zahl stehen Commit, Buildflags und Herkunft im Bericht. App-RAM, Pool, andere Speicherregionen und Laufzeitkosten werden nicht miteinander verrechnet. Neue Layouts oder Optimierungspfade müssen den unveränderten `GRIND_NATIVE=0`-Pfad erhalten; Plain-/BLE-Unterschiede ausdrücklich behandeln.

### RO-Dateikarte

Die Berichte unten entstehen erst bei späterer Ausführung. In dieser Planrevision werden nur Spezifikation und Plan geändert.

| Datei | Geplante Aufgabe | Paket |
|---|---|---|
| `docs/grind/resource-optimization-baseline.md` | B0: Commit, Buildflags, Ressourcen, Symbolgrößen, Besitz-/Lebensdauertabelle, Referenzartefakte | RO00 |
| `docs/grind/resource-optimization-results.md` | Kandidatenentscheidungen, gemessene Deltas, Regressionen, Ergebnis B1, Übergang zu PF00 | RO01-RO06 |
| `firmware/src/core.h`, `dm_state.h`, `dm_sample.c`, `drum_core.c` | Nur belegte interne Layer-/Voice-Kompaktierung; kein Boot-Guard-Tail | RO01 |
| `firmware/src/dm_dsp.c`, `dm_metal.c`, `dm_memb.c`, `ui_draw.c` | Nur belegte Kompaktierung des privaten Offline-Vorschaukontexts | RO01 |
| `firmware/src/project.c`, `varpack.c`, `lockbank.c`, `motion.c`, `song.c`, `editor_backup.c` | Scratch- und Cache-Lebensdauern, sichere Besitzerwechsel, unveränderte Persistenz | RO02 |
| `firmware/src/fx.c`, `reson.c`, `insert.c`, `slicer.c`, `perform.c`, `ui_draw.c`, `gfx.c` | Nur einzeln begründete DSP-/LCD-Optimierungen | RO03 |
| `firmware/src/usb_app8.c`, `fx.c`, `ui_menu.c`, `felucca.c` | Ausschließlich bei später ausdrücklich gewähltem USB-Profil; Frozen-Dateien bleiben unverändert | RO04 optional |
| `tests/drum_test.c`, `slot_test.c`, `sampenv_test.c`, `phys_test.c`, `ui_test.c` | Layer-/Decoder-/Vorschau-Regression in bestehenden Harnesses | RO01/RO05 |
| `tests/var_test.c`, `cue_test.c`, `song_test.c`, `motion_test.c`, `lock_test.c`, `boot_test.c`, `editor_backup_test.c`, `xbuild_test.c` | Lebensdauer, Kapazität, ungespeicherte Arbeit, Migration und Wiederherstellung | RO02/RO05 |
| `tests/delay_test.c`, `reverb_test.c`, `insert_test.c`, `perform_test.c`, `audio_isr_test.c`, `gfx_test.c`, `redraw_test.c` | Klangfahnen, Reaktivierung, begrenzte Audioarbeit und identische Bildinhalte | RO03/RO05 |
| `tests/usb_audio_test.c`, `usb8_test.c`, `usbmode_test.c`; `tools/check_usb_fork.py` | Stereo-/Multitrack-Regression und Erhalt des USB-Fork-Vertrags bei gewählter Option | RO04/RO05 |

Nicht jede gelistete Datei muss geändert werden. Vor jedem Codeeingriff den konkreten betroffenen Pfad und fehlenden Testfall benennen; bestehende Tests nutzen und nur echte Deckungslücken ergänzen. Die Vorphase rechtfertigt keine pauschale Neuorganisation der Firmware.

### RO00 - Aktuellen Ausgangsstand B0 und Kosten erfassen

**Ergebnis:** Reproduzierbare Ausgangsbasis, gegen die jede Optimierung gemessen wird. **Datei:** `docs/grind/resource-optimization-baseline.md`.

- [x] **1. Referenz festhalten.** Im sauberen Arbeitsstand die folgenden Befehle ausführen; SHA, Toolchain-/SDK-Versionen, Buildflags und CI-Run-ID notieren. Der Design-Referenzcommit ist historischer Ausgangspunkt, nicht automatisch das dann aktuelle `main`.

~~~sh
git status --short
git rev-parse HEAD
git log -1 --format='%H %s'
gh run list --workflow grind.yml --commit "$(git rev-parse HEAD)" --limit 5
~~~

- [x] **2. Native Evidenz zu genau B0 beschaffen.** Den passenden Run und seine Artefakte wie in T01 Step 2 verifizieren. Alternativ die vorhandene native Lane mit gepinnten Eingaben ausführen. `native-build.log`, `resources.json`, Image-Hashes, vorhandene Symbol-/Disassembly-Daten und deren Commit zusammenhalten. Fehlt die Zieltoolchain und existiert kein passendes Artefakt, native Größen als BLOCKED erfassen; historische Werte oder Host-`sizeof` ersetzen diesen Nachweis nicht.

~~~sh
GRIND_NATIVE=1 FELUCCA_BLE=0 bash tools/grind/run_ci.sh native
~~~

- [x] **3. Ressourcen- und Besitzkarte anlegen.** Aus Zielartefakt und Quellcode für jedes große Objekt Symbol, Abschnitt, Größe, Leser/Schreiber, Main-/ISR-Nutzung, Lebensdauer, Reset und Parallelität erfassen. App-Limit 98.304 B, Pool 344.064 B mit mindestens 8.192 B Reserve; `.noinit`, `.ram_bss`, Flash, RAMTEXT und Stack getrennt. Insbesondere aktive, geparkte und für Restore verwendete Daten nicht als unbenutzte Kopien einstufen.

~~~sh
rg -n 'var_buf|var_who|lk_slot|proj_old|proj_slot|var_room|var_leave|chain_prepare' firmware/src/project.c
rg -n 'dvoice_t|dm_state_t|lv\[|vg_trk|vg_hit|vg_render|smp_edge_at' firmware/src/core.h firmware/src/dm_state.h firmware/src/dm_dsp.c firmware/src/drum_core.c firmware/src/dm_sample.c
rg -n 'section|USB10_BUILD|ua8_ring|rs_buf|SL_LEN|CV_MAX|fx_buses' firmware/src/fx.c firmware/src/usb_app8.c firmware/src/reson.c firmware/src/slicer.c firmware/src/gfx.c
~~~

Erwartung: zuordenbare echte Symbole und Aufrufpfade; Suchtreffer beweisen noch keine Einsparung. Vorhandene native Symbolwerkzeuge verwenden, keinen willkürlichen Host-Compiler als Ziel-ABI behandeln.
- [x] **4. Verhaltensreferenzen sichern.** Vorhandene Host-/Audio-/UI-Suites aus Abschnitt 2 für B0 ausführen. Reproduzierbare Audio-/Pattern-/UI-Referenzen und Native0-Image-Hashes aufbewahren. Die Native0-Referenz wird später weder durch B1 noch durch PF00 ersetzt. Historische BENCH-Zahlen separat kennzeichnen; reale Gerätetests nur bei bestehender Autorisierung, sonst NOT MEASURED.
- [x] **5. Kandidaten auswählen.** Pro Kandidat erwartete Ressource, mögliche Nebenwirkung, fehlenden Nachweis und Rückfall auf die bestehende Implementierung notieren. Zuerst kompakte Layer-/Vorschauzustände und exklusiven Scratch prüfen; Cache-Umbauten nur bei tragfähigem Lebensdauernachweis. Baseline-Bericht als eigene Dokumentationsänderung sichern.

**Abschluss RO00:** B0 ist eindeutig bezeichnet; verfügbare und fehlende Nachweise sind sichtbar. Native Evidenz kann die weitere Untersuchung blockieren, darf aber nicht als gemessener Erfolg ausgegeben werden.

### RO01 - Layer-Voices und Klangvorschau kompakter darstellen

**Quellanker:** `track_t.v` / `track_t.lv`, `dvoice_t.ms`, `dv_alloc` / `dv_cut` / `dv_oldest`, `smp_render` / `smp_edge_at`, `vg_trk` / `vg_hit` / `vg_render`. **Tests:** `tests/drum_test.c`, `tests/slot_test.c`, `tests/sampenv_test.c`, `tests/phys_test.c`, `tests/ui_test.c`.

- [x] **1. Tatsächlich benötigte Felder ermitteln.** Alle Layer-Initialisierungen, Reads, Resets und Pointervergleiche bis zum Sample-Ende verfolgen. Layer verwenden heute vollständige Voices, aber der gemeinsame Decoder liest auch `ms.sl.mode`. Eine strukturelle Kürzung ohne Anpassung dieses Pfads ist ungültig. Zielgrößen und Ausrichtung von `dvoice_t`, `dm_state_t`, `track_t` und den dominierenden Union-Mitgliedern ausweisen.
- [x] **2. Verhalten vor dem Umbau festhalten.** In den bestehenden Tests feste Sample-Daten und Inputfolgen sichern: Layer solo und mit Synth, Velocity/Level/Tune/Decay, Randbereiche und Sample-Ende, beide Layer-Slots pro Track, Stealing, Cut/Declick, Retrigger, Mute sowie Laden/Reset. Vorherige Samplefolge und Endzustand sind das Orakel; nicht zwei Aufrufe derselben neuen Funktion miteinander vergleichen. Bestehende grüne Referenztests bleiben erhalten; einen tatsächlich fehlenden Grenzfall zuerst als reproduzierbaren Fehlernachweis ergänzen.
- [x] **3. Nur den tragfähigen Layer-Entwurf umsetzen.** Separate interne Repräsentation mit explizitem Decoder-/Allocator-Zugriff erwägen; keine Casts zwischen unterschiedlich großen Voice-Typen und keine Annahme unveränderter Pointerbereiche. Voice-Cap, parallele Stimmen und Verhalten bleiben gleich. Alle Modellzustände für normale Synth- und SAMPLE-Voices erhalten. GRIND-native Layoutänderung so begrenzen, dass Native0 unverändert bleibt.
- [x] **4. Vorschau getrennt optimieren.** `vg_trk` liegt im Pool. Nur für die Offline-Wiedergabe unbenutzte Zustände einsparen; private Metal-/SKIN-Zustände und Unterbrechbarkeit durch Audio erhalten. Gleiche Modellparameter müssen dieselbe Vorschau ergeben. Live-Voice- oder Audio-Scratch nicht ohne Exklusivitätsnachweis teilen. App- und Pool-Gewinn getrennt messen; eine bereits verkleinerte `track_t`-Größe nicht nochmals als unabhängige Einsparung verbuchen.
- [x] **5. Auswahl belegen.** Betroffene Tests und beide Buildvarianten ausführen, dann natives Delta gegen B0 beziehungsweise den direkten Vorgänger messen. Neue Hilfszustände, Flashkosten und Stack berücksichtigen. Keine Nettoersparnis oder Regression: Kandidat verwerfen und Grund dokumentieren. Übernommene Änderung als eigenen überprüfbaren Commit/PR mit Test- und Ressourcenbefund abschließen.

**Ausschluss:** Das Entfernen von SAMPLE-PING-PONG ist keine Ersatzmaßnahme. Nach gewöhnlichem 32-Bit-Layout ist `hh_t` mit etwa 268 B größer als `smpl_loop_t` mit etwa 264 B; diese Ableitung muss am Ziel geprüft werden und begründet keine Einsparzusage.

### RO02 - Scratch und Cache-Lebensdauern prüfen

**Quellanker:** `project.c`: `proj_old`, `proj_slot`, `var_buf`, `var_who`, `lk_slot`, `cue_stage`, `cue_poll`, `project_save_go`, `chain_prepare`; `motion.c`: `mo.b`. **Tests:** `tests/var_test.c`, `cue_test.c`, `song_test.c`, `motion_test.c`, `lock_test.c`, `boot_test.c`, `editor_backup_test.c` und `xbuild_test.c`.

- [x] **1. Exklusiven Scratch zuerst untersuchen.** Für `proj_old` sämtliche Altformat-Load-/Restore-/Boot-Aufrufe und verschachtelten Nutzer erfassen. Ein gemeinsam genutzter Arbeitspuffer ist nur zulässig, wenn alle belegten Lebensdauern disjunkt sind, Ausrichtung/Größe passen und kein ISR-Nutzer parallel darauf zugreift. Alle unterstützten Altformate und Fehlerfälle erhalten. Keine ungeprüfte Verlagerung der 3.840 B auf den Stack und kein Weglassen der Migration.
- [x] **2. Cache-Zustandswechsel vollständig beschreiben.** Variationen: aktive Bank, Parkbank, ungespeicherte Slots, Cue-Staging und Copy/Paste. Lockbanken: aktive `mo.b`, gespeicherte Slotbanken, Write-back und `chain.src[i].m`-Referenzen. Festhalten, welche Daten während eines quantisierten Wechsels gleichzeitig leben müssen. `lk_slot` wird in `project.c` deklariert, sein Typ in `lockbank.c`.
- [x] **3. Grenzfälle als unveränderte Anforderungen absichern.** Ungespeicherte Änderungen in aktiver und geparkter Bank; dritter Slot mit bestehendem Schutzdialog; Cue-Warteschlange und Abbruch; Copy/Paste mit belegten Banken; Song-Wechsel mit Automation/Parameter-Locks; volle Variations-/Lockkapazität; Flash nicht verfügbar; unterstützte Altformate; Restore-Abbruch und unterbrochenes Speichern mit zusammengehörigen Projekt-/Lock-/Variationsdaten. Inhalt vor und nach jedem Übergang unabhängig vergleichen.
- [x] **4. Nur eine nachgewiesene Verbesserung übernehmen.** Keine pauschale Reduktion von zwei Variationsbanken auf eine oder vier Lockbanken auf eine. XIP-Lesen, Kompression oder ein anderer Cache benötigen nachgewiesene Kapazität, stabile Referenzen und begrenzte Latenz für alle Fälle aus Schritt 3. Kein spontanes Flash-Schreiben beim Wechsel, keine Dekompression kompletter Banken im Audio-ISR, keine längeren unbeschränkten IRQ-Sperren. Ist gleiches Verhalten nicht erreichbar, bestehenden Cache behalten und nur belegte Scratch-Verbesserungen liefern.
- [x] **5. Netto- und Regionseffekt berichten.** 7.168 B für `var_buf[2]` und 12.832 B für `lk_slot[4]` sind Ausgangsobjekte, keine versprochenen Einsparungen. `proj_slot[4]` liegt in `.noinit`; aktive `mo.b` nur innerhalb ihres tatsächlichen Symbols zählen. Nach RO01 alle Größen erneut aus dem Zielartefakt lesen, Migrationstests und betroffene Upstream-/GRIND-Tests ausführen, Ergebnis eigenständig dokumentieren.

### RO03 - DSP-Arbeit und LCD-Transfers reduzieren

**Quellanker:** `fx_buses`, RESON-Koeffizienten, INSERT/SLICER/PERFORM-Zustände, `rg_plan` / `rg_add` / `graph_signature` / `cv_begin_win` / `cv_blit`. **Tests:** `tests/delay_test.c`, `reverb_test.c`, `insert_test.c`, `perform_test.c`, `phys_test.c`, `audio_isr_test.c`, `gfx_test.c`, `redraw_test.c` und `ui_test.c`.

- [ ] **1. Kosten derselben Fälle vergleichen.** Idle, Einzelhit mit ausklingenden Effekten, dichte Sequenz, Parameterautomation, Modell-/Moduswechsel und schnelle Navigation getrennt betrachten. Historische CPU-Prozente dienen nur zur Kandidatenauswahl; tatsächliche Zielkosten stammen aus zum Commit passenden Nachweisen. Zusätzliche RAM-Kosten einer Optimierung mitbilanzieren.
- [ ] **2. Wiederholte Berechnungen begrenzen.** Unveränderte Koeffizienten nur dann wiederverwenden, wenn alle Parameter-, Modulations-, Timing-, Reset- und Load-Abhängigkeiten erfasst sind. Bei Änderungen exakt denselben Rechenweg ausführen. Kein Auslassen von Phase-/RNG-Fortschritt, der spätere Samples beeinflusst.
- [ ] **3. Idle-Abkürzungen streng absichern.** Send=0 oder keine gerade aktive Voice beweist keine stille Effektkette. Delay, Reverb, Filter und Feedback können weiter klingen. Nur einen nachweislich wirkungslosen Zustand überspringen, dessen spätere Ausgabe und Reaktivierung gleich bleiben; Phasen und zeitabhängige Zustände korrekt fortführen. Keine hörbare oder quantisierte Tail-Kürzung als Optimierung verbuchen. Keine vollständigen Puffer-Scans pro Audioblock als vermeintlich günstige Idle-Erkennung einführen.
- [ ] **4. LCD-Damage verbessern.** Bei gleicher sichtbarer Ausgabe unnötige Graph-/Fensterübertragungen und redundante Arbeit vermeiden. Vorher/Nachher dieselben Framebuffer-Inhalte, Popup-Reparaturen, Menü-/Seitenwechsel und Pflichtanzeigen verlangen. Pixel-/Fensterzähler aus bestehenden Tests verwenden. Den Canvas nicht durch bloßes Verkleinern von `CV_MAX` beschneiden; Metadatenkosten einer Damage-Optimierung mitmessen.
- [ ] **5. Gewinn getrennt belegen.** Deterministische Audiofolgen einschließlich Ausklang und erstem Hit nach langer Pause vergleichen; Parameteränderungen während Idle und Modellwechsel einschließen. Host-Zähler zeigen eingesparte Operationen, keine Geräte-Mikrosekunden. Hardwaredaten getrennt kennzeichnen. Nur messbar sinnvolle, regressionsfreie Änderungen übernehmen; keine Voice-Cap, Shed-Schwelle oder Audioqualität ändern.

### RO04 - Optionale Funktionsreduktionen als Produktentscheidung bewerten

**Standardausgang:** Funktionen bleiben erhalten. Dieses Paket ist ein dokumentierter Auswahlpunkt, kein Auftrag zu einer pauschalen Lite-Firmware. Wenn RO01-RO03 und die gemessene Restreserve ausreichen, endet es ohne Funktionsentfall.

| Option | Möglicher Nutzen | Konkreter Verlust / notwendiger Nachweis |
|---|---|---|
| Stereo-only statt USB 10 CH | 10.240 B Pool-Ausgangspuffer plus separate App-Puffer am Referenzstand | Einzelspuren über USB entfallen. Aktuelles Netto-Delta bauen; Stereo, MIDI, CDC, Umschalten, Safe Start und Update-Pfade prüfen. |
| Ausgewählte ACID-/RESON-Modi optional auslassen | Flash und gegebenenfalls Rechenzeit bei tatsächlicher Nutzung | Klangumfang und Verhalten alter Projekte betroffen; IDs nicht neu nummerieren. Weniger Modi verkleinern gemeinsam genutzte Puffer/Unions nicht automatisch. |
| Klangvorschau vereinfachen | Pool und Mainloop-Arbeit | Genauigkeit oder Funktionsumfang der SOUND-Vorschau ändern sich. Erst RO01 ohne Funktionsverlust ausschöpfen; Anzeige nicht als echte Klangvorschau ausgeben, wenn sie das nicht mehr ist. |
| SONG oder ursprüngliche GRIDS reduzieren | Vor allem Code/Flash; RAM nur anhand tatsächlich entfallender Objekte | Arrangement beziehungsweise Generator entfällt. Gemeinsame Caches und Clock bleiben gegebenenfalls weiterhin nötig. |
| SAMPLE PING-PONG entfernen | Nicht als App-RAM-Maßnahme priorisieren | Loop-Funktion entfällt; Union kann unverändert groß bleiben. |

- [ ] **1. Restbedarf feststellen.** Pro knapper Ressource gemessenen Ist-Stand, PF-Planungsbedarf und verbleibende Reserve nennen. Keine pauschale Wunschzahl von 12-16 KiB zum Anlass für Funktionsabbau machen.
- [ ] **2. Nur relevante Optionen konkretisieren.** Für jede Option im Ergebnisbericht: erhaltene/entfallende Bedienfunktionen, betroffene Projekte, tatsächlich gemessene Speicherregionen, CPU-Nutzen im passenden Szenario, Wartungsaufwand und Rückweg. Ganze geteilte Puffer nicht mehrfach anrechnen; SLICER-STUT und gepufferte PERFORM-Effekte nutzen beispielsweise denselben Bereich.
- [ ] **3. Produktwahl dokumentieren, falls notwendig.** Funktionsabbau erst nach ausdrücklicher Auswahl des konkreten Umfangs umsetzen. Vor einer solchen Frage die Option mit Messbefunden und Folgen reviewbar ausarbeiten. Berührt die Auswahl genehmigte Q-/AC-Verträge, Schutzregeln oder PF03-Ansichten, vor Umsetzung eine ausdrückliche Designrevision mit angepassten Folgeaufgaben und Abnahmekriterien festhalten. Beispielsweise darf die Option SONG nicht stillschweigend die weiterhin genehmigte SONG-Integration in PF03 streichen. Bis zu einer solchen Revision gelten der vollständige Standardumfang und alle bestehenden Verträge; verhaltensgleiche, bereits beauftragte Optimierung braucht keine zusätzliche Produktentscheidung.
- [ ] **4. Bei gewähltem USB-Profil den vorhandenen Fork erhalten.** `USB10_BUILD` ist am Referenzstand kein frei durchgereichter Buildschalter. `FELUCCA_UAC`, `FELUCCA_CDC` und die bestehenden Guards in `fx.c` / `usb_app8.c` prüfen, statt nur ein `-D` zu ergänzen. Ausschließlich erlaubte USB8-Erweiterungsblöcke ändern; `usb_app.c`, `usb.c`, Loader und OTA bleiben frozen. Vorhandenen `check_usb_fork.py`-Nachweis und USB-Tests über die existierenden Runner verwenden. Stereo-/MIDI-/Recovery-Pfade vollständig erhalten.
- [ ] **5. Auswahl schließen.** Ergebnis ist entweder „Standardumfang beibehalten“, eine ausdrücklich gewählte und überprüfte Variante oder ein konkret belegter offener Bedarf. Keine stillen Fallbacks durch weniger Stimmen, kürzere Tails, weniger Projektplätze, fehlendes Undo oder entfernte Recovery. Falls eine notwendige Entscheidung offen ist, nicht behaupten, der Ressourcenbedarf sei gelöst.

### RO05 - Regression und Vorher-/Nachher-Nachweis

**Datei:** `docs/grind/resource-optimization-results.md`. Jede übernommene Änderung erhält ihren eigenen Ressourcenvergleich; dieses Paket prüft zusätzlich ihr Zusammenspiel.

- [x] **1. Tatsächlichen Ergebniscommit und Artefakte verknüpfen.** Gleiche Toolchain, Flags, Vendor-Eingaben und reproduzierbare Metadaten wie B0 verwenden. Den Gesamtstand nativ bauen, Ressourcenbericht und Hashes zu genau diesem Commit sichern. Zwischenstände getrennt aufbewahren, um Doppelzählung und gegenläufige Effekte sichtbar zu machen.
- [x] **2. Relevante Nachweismatrix ausführen.** Bereits belegte, unveränderte Fälle nicht durch redundante Tests duplizieren; Lücken nur bei konkretem Risiko schließen.

| Vertragsbereich | Verpflichtender Nachweis bei betroffenem Pfad |
|---|---|
| Audio / Voices | Gleiche Samples für identische Eingaben; Layer, Stealing, Declick, Sample-Ende, Modellwechsel und Ausklang. |
| Vorschau / ISR | Gleiches Vorschauergebnis, getrennte private Zustände, keine Beeinflussung von Live-Audio/RNG. |
| Variationen / Locks | Kapazität, ungespeicherte aktive/geparkte Daten, Cue/Cancel/Paste, Song-Referenzen, Automation und Parameter-Locks. |
| Persistenz / Recovery | Alte Projektformate, Save-/Restore-Abbruch, zusammengehörige Datenstände, Flash-Ausfall, SAFE START und Boot. |
| Timing / Eingabe | Externe Clock, Play/Stop, manuelle Hits, Parameterautomation und schnelle Navigation ohne geänderte Semantik. |
| UI | Identische Pflichtanzeigen/Framebuffer nach Reparatur; weniger oder gleich viele notwendige Transfers im geprüften Fall. |
| Native0 / BLE | Native0-Vergleich weiter gegen B0, vorhandene Cross-Build-/BLE-Verträge; keine stillen Änderungen von Layout oder Ausgabe. |
| Ressourcen | App, Pool-Floor, Flash, RAMTEXT, statische Stack-/ISR-Befunde nach bestehenden Prüfungen; Gerätemessung separat. |

- [x] **3. Bestehende Runner verwenden.** Für betroffene Firmware-Harnesses zusätzlich `GRIND_NATIVE=1` prüfen: der Upstream-Runner allein belegt nicht automatisch beide Varianten. Die Compile-/Run-Regel und Screenshot-Verzeichnisse aus Abschnitt 2.2 verwenden, konkrete Tests aus der RO-Dateikarte einbeziehen. Jede tatsächlich neue Verhaltenskorrektur erhält ihren beobachtbaren Red-/Green-Nachweis.

~~~sh
python tools/build.py --gen-only
sh tests/run_grind_tests.sh all
sh tests/run_drum_tests.sh
python tests/grind/test_edit_sites.py
python tools/check_untouched.py --available-reference
bash tools/grind/run_ci.sh host-core
bash tools/grind/run_ci.sh host-upstream
bash tools/grind/run_ci.sh performance
bash tools/grind/run_ci.sh wasm
GRIND_NATIVE=1 FELUCCA_BLE=0 bash tools/grind/run_ci.sh native
~~~

Nur in den jeweils unterstützten Umgebungen ausführen; fehlende Toolchains/Browser als BLOCKED, diagnostische SKIPs als solche erfassen. Die native Lane enthält die maßgeblichen bestehenden Ressourcen- und Frozen-Prüfungen. Kein neuer globaler Required-Job.
- [ ] **4. Geräteaussagen absichern.** Normalen PLAY-Betrieb mit demselben Kit, Pattern, Tempo, Clock-Modus, Effekten, Eingaben und Messintervall vergleichen. CPU-/Halbblockzeit, Late-Halves, Sheds und Bedienreaktion protokollieren, sofern das autorisierte Gerät verfügbar ist. BENCH kann Audio stummschalten und den Ablauf verändern; keine Ausführung oder Installation durch diesen Plan. Ohne Gerät keine Behauptung über gemessene Echtzeitverbesserung. **Status: device lines NOT MEASURED.**
- [x] **5. Nettoergebnis dokumentieren.** Für B0 und Ergebniscommit jeweils verwendete/freie Bytes pro Bereich; zusätzlich `Ergebnis minus B0` ausweisen, negativ bedeutet weniger Belegung. Umverteilung, neue Metadaten, Stackrisiko und Flashmehrbedarf ausdrücklich nennen. Fehler oder verlorenes Verhalten beheben beziehungsweise den verantwortlichen Kandidaten zurücknehmen, bevor RO06 abgeschlossen wird.

### RO06 - Optimierungsabschluss B1 und Übergang zu PF00

**Datei:** `docs/grind/resource-optimization-results.md`, Abschnitt „Übergang zu PIXEL FORGE“. Dies ist die lokale Abschlussprüfung des beauftragten Optimierungsabschnitts, keine Änderung der Release-Politik.

- [x] **1. Umfang schließen.** Jede geprüfte Maßnahme als übernommen, verworfen oder nicht ausgewählt begründen. Ausstehende notwendige Produktentscheidungen und Regressionen sind keine abgeschlossenen Maßnahmen. Ein Ergebnis ohne Funktionsentfall ist ausdrücklich zulässig.
- [x] **2. B1 bestätigen.** Exakten Commit, passende native Artefakte, beobachtete Testergebnisse und getrennte Ressourcenbilanz festhalten. App <=98.304 B, Pool-Floor >=8.192 B und alle übrigen bestehenden Prüfungen erfüllen. Fehlende native Evidenz erfüllt diesen Punkt nicht. Gerätemessungen dürfen separat NOT MEASURED bleiben; daraus folgt keine Hardwarefreigabe.
- [x] **3. PF-Budget aus dem Ergebnis ableiten.** Verbleibende statische App-Reserve, Pool-Reserve, Flash-/Stack-/ISR-Befunde und bekannte UI-/Audio-Kosten dokumentieren. Das <=512-B-Ziel für PF bleibt ein Planungswert; es ist weder garantierter Bedarf noch neue harte Grenze. Freier Pool darf einen App-Engpass nicht verdecken. Ist kein sicherer Gewinn erzielbar, dies dokumentieren; PF darf nur auf einer belegten tragfähigen Basis weitergehen.
- [x] **4. Vergleichskette festlegen.** B0 -> B1 misst Optimierung. B1 beziehungsweise der nach Upstream-Änderungen erneut geprüfte PF00-Start -> PF-Endstand misst PIXEL-FORGE-Zuwachs. Gesamtdelta separat berechnen. Native0 zusätzlich durchgehend gegen B0 prüfen, damit PF00 keine RO-Regression zum neuen Normalzustand erklärt.
- [x] **5. PF00 starten lassen.** T01 übernimmt die dokumentierte B1-Referenz und prüft, dass der tatsächliche PF00-Start sie enthält. Bei relevanten neuen `main`-Änderungen die betroffenen Nachweise aktualisieren. Erst danach folgen Core, Visualizer, gemeinsame UI-Motion und Boot. Kein automatischer Merge, Release oder Geräteschreibzugriff.

**Abschluss RO06:** Dokumentierter, unabhängig überprüfbarer Optimierungsstand und klare Ressourcenbasis für PIXEL FORGE. Kein fest zugesagter KiB-Gewinn, kein Funktionsabbau ohne Auswahl und keine Umdeutung fehlender Messungen zu PASS.

---

## PF00 - Baseline nach Optimierung und PF-Integrationsaudit

**Voraussetzung:** RO06 ist dokumentiert abgeschlossen. T01-T03 übernehmen B1 und ergänzen die UI-/Runtime-spezifischen PF-Nachweise; sie ersetzen den Optimierungsabschnitt nicht.

### T01 - Pin and record actual baseline (documentation only)

**Files:** Create `docs/grind/pixel-forge-baseline.md`. Read `AGENTS.md`, `.github/workflows/grind.yml`, `tools/grind/run_ci.sh`, `tools/grind/resource_report.py`, `BUILDING.md`, `docs/PERFORMANCE.md`. No firmware changes.

- [x] **Step 1: Identify base and working state.**

```sh
git status --short
git rev-parse HEAD
git log -1 --format='%H %s'
gh run list --workflow grind.yml --commit "$(git rev-parse HEAD)" --limit 5
```

Expected: exact PF00 baseline SHA recorded, clean or user changes explicitly excluded; CI run matching that SHA selected. Verify that this commit contains the RO06 result B1 and link both RO reports plus B0. If upstream changes affect resources or behavior, repeat the affected RO evidence before adopting the new PF baseline. The spec's initial SHA is `1c5ab570c88fbf9d39d86390710abcd3af20f2bd`, not a promise that HEAD remains unchanged.

- [x] **Step 2: Retrieve actual evidence.** Use `gh run view <matching-run-id> --json headSha,status,conclusion,jobs`; download the matching native and host artifacts with `gh run download <matching-run-id> --pattern 'grind-native-evidence-attempt-*' --dir build/pf-baseline-native`. Replace the run ID with the actual ID from Step 1, and verify `headSha` before using it. If no accessible artifact exists, run the existing native CI lane on that exact commit with its pinned inputs, or label native measurements unavailable. Do not import older measurements as current.
- [x] **Step 3: Fill a baseline table from the native evidence.** Report SHA, compiler/SDK hashes or IDs, `GRIND_NATIVE`, `FELUCCA_BLE`, App `.data+.bss` used / 98.304 B, free bytes, pool usage / 344.064 B and required 8.192 B free, flash, RAMTEXT, NOINIT, static stack paths, ISR check status and native artifact SHA. Preserve B0 and B1 values alongside the actual PF00 start; do not overwrite the optimization history. Preserve a clear distinction between independently retrieved evidence and historical reference. Do not add separate memory regions to app free bytes.
- [x] **Step 4: Carry forward the legacy reference from RO00 and verify PF00 against it.** In an isolated clean checkout of the baseline, run the existing upstream/audio/host suites for `GRIND_NATIVE=0`; save known audio-output hashes and UI fixture snapshots where generated. If target tools are available, build `GRIND_NATIVE=0 FELUCCA_BLE=0` with the same pinned toolchain/SDK using the documented `build.sh` invocation, record `sha256sum build/felucca.bin build/loader/ota.bin`. Save comparison artifacts outside the committed tree. For byte comparisons use reproducible build timestamps/metadata if supported by the build; if not, report the exact binary comparison limitation, not PASS.
- [x] **Step 5: Record historical hardware evidence separately.** `docs/PERFORMANCE.md` BENCH from 08.10.2026 and old AGENTS 95.160 B are labeled historical. No claim of measured resource reserve for the current HEAD without matching report.
- [x] **Step 6: Commit documentation.** `git add docs/grind/pixel-forge-baseline.md && git diff --cached --check && git commit -m "docs(grind): record PIXEL FORGE resource baseline"`.

### T02 - Audit UI ownership, native dependencies and available peak sources

**Files:** Update `docs/grind/pixel-forge-baseline.md` only. Read `firmware/src/{pages,ui,ui_input,ui_draw,ui_menu,seq,audio,felucca}.c`, `firmware/src/grind/{runtime,be_runtime,ui}.c`, `tests/{ui_host,sim_host,drum_host}.h`.

- [x] **Step 1: Record call/ownership map.**

```sh
git grep -n -E 'seq_mode_now|song\.seq_mode|keyboard_block|input_hit\(|rec_hit\(|keys_tie\(' -- firmware/src tests
git grep -n -E 'peak = 0|mx\.meter|rg_plan\(|gx_mask\(|graph_signature\(' -- firmware/src
git grep -n -E 'be_cfg_known|be_undo_hook|be_post_commit|gm_runtime_commits|undo_id|native_revision' -- firmware/src/grind tests/grind
```

Record every actual consumer of `song.seq_mode`, physical-recording route, `trk[].peak` and the commit/undo fields. The verified initial source has `seq_mode_now()` selecting 0/1/2/3, `keyboard_block()` calling `input_hit()` (records if armed), and `draw_mix`/`draw_pads` resetting peaks. This map decides where to add one auditive-only mode, not a blanket change to all recordings.
- [x] **Step 2: Inventory actual page numbers and available layout region.** Record `PAGES`, `GR_*`, `SC_GRIND`, `0xFF` empty columns, current `Y_GRAPH`, `H_GRAPH`, available pad/graph subregions, `rg.*` popup exclusion, menu row geometry (currently 12 rows with `MENU_DY=13`, hints at y196). Confirm `GRIND_NATIVE=0` page count. Use source constants, not mockup pixel positions.
- [x] **Step 3: Record test hooks and include order.** List `felucca.c`, both UI/Sim host anchors, `drum_host.h` and any other fixture including `seq.c` directly. Confirm `fm1_ticks`, `fm1_ms`, `song.cpu_q8`, `song.sheds`, LCD host-window counters, and which hardware-specific diagnostics are absent in host. Avoid adding hard dependency on `felucca_dbg` in portable/native UI code.
- [x] **Step 4: Write a short danger matrix.** Cover hidden REC and preset turns; candidate vs active config; stale undo diff after manual edit; duplicate peak clearing; full-graph repaint from `graph_signature`; popup redraw and quality switch; 13th menu row overlap; `400u` boot deadlines and web scene sampler. Link relevant paths/symbols. Record any newly found blockers rather than ignoring them.
- [x] **Step 5: Commit** `docs(grind): map PIXEL FORGE UI and runtime ownership`.

### T03 - Define measured budget procedure (no new gate)

**Files:** Update baseline report only. Read `tests/ui_host.h`, `docs/PERFORMANCE.md`, `tools/fm1_bench.py`, `tests/grind/test_boot_draw.c` and existing renderer timing comment.

- [x] **Step 1: Record baseline host evidence.** Run the existing suites (`all`, both-build UI, `host-upstream`, applicable `performance`). Record exit codes and SKIP reasons. Where host LCD counters exist (`host_fill_px`, `host_wins`, blit counterparts), use the existing tests' counters, not a mocked wall clock, for pixel/window counts. Record baseline playhead/boot/pad draw cases and frame counts from the fixtures.
- [x] **Step 2: Define a like-for-like device workload matrix without flashing.** If the exact baseline is already on an explicitly authorized test device, record normal PLAY dense blast/high tempo, 7/4, heavy synth/FX, rapid page/encoder changes, STOP/manual hits, popup/restore paths. Measure `song.cpu_q8`, `song.sheds`, `felucca_dbg.late`/`last_us` where supported, update time and pixels/windows. Compare equivalent same-tempo/same-kit runs with PIXEL FORGE OFF, REDUCED, FULL; include playback with external clock. BENCH mutes output and disables shedding: it is not a substitute for normal live playback. Do not run BENCH or write a device without the user's hardware instruction; if unavailable note BLOCKED / not measured.
- [x] **Step 3: Establish initial optional budgets.** Use specification defaults `PF_TILE=16`, 1.024/256 pixels per update, nominal 67/150 ms scheduling, FULL->REDUCED ~70 % Q8, OFF temporary on sheds/85 %, recovery below 60 % for 2 s. Explicitly label these *starting values*; amend after measured costs. A 128x80 artistic area is an envelope, not a required whole-frame redraw at 15 Hz. A full 40-tile sweep at 4 tiles/update takes 10 updates, so prioritize smaller moving ROI/sparse dirty regions instead of claiming 15 full-image fps. Keep the active visual composition legible on a smaller ROI.
- [x] **Step 4: Set RAM accounting.** Planning target <=512 B incremental static state across all PF packages relative to the verified RO06/PF00 baseline; not a new hard limit. Report RO savings separately from PF growth, never as one unexplained net figure. Record actual available bytes and per-package measured deltas, flash/stack/ISR costs. If app RAM would exceed 98.304 B, stop per AGENTS and report measured total; no reduction of voice cap or pool floor. If 512 B estimate is exceeded but existing limits pass, explain the trade-off and optimize state before adding features.
- [x] **Step 5: Commit** `docs(grind): define comparative renderer and audio measurements`.

**PF00 completion:** RO06 is completed and its B0/B1 comparison remains linked; evidence report contains exact commit identifiers, available/missing measurements, initial assumptions and future comparison workloads. It may be partially hardware-unmeasured; do not make a new global release gate or declare the firmware hardware-qualified.

---

## PF01 - Portable PIXEL FORGE Core

### T04 - Pure style mapping, visual hash and RGB565 palette tables

**Files:** Create `firmware/src/grind/pixel.h`, `pixel_core.c`, `pixel_palette.c`, `tests/grind/test_pixel_core.c`. Modify `tests/run_grind_tests.sh`.

- [x] **Step 1: Add interface from section 1.1; write failing mapping and palette tests.**

```c
#include <assert.h>
#include "pixel.h"
static void mapping_and_colors(void) {
    uint8_t form, pal;
    pf_style_map(1, 1, 4, 4, &form, &pal);
    assert(form == PF_BLAST && pal == PF_INFERNO);
    pf_style_map(1, 9, 7, 4, &form, &pal);
    assert(form == PF_MATH && pal == PF_CIRCUIT);
    pf_style_map(1, 10, 4, 4, &form, &pal);
    assert(form == PF_FRACTURE && pal == PF_BLOOD);
    pf_style_map(0, 10, 4, 4, &form, &pal);
    assert(form == PF_VOID_RINGS && pal == PF_NEUTRAL);
    pf_style_map(1, 255, 4, 4, &form, &pal);
    assert(pal == PF_NEUTRAL);
    assert(pf_rgb565(255,0,0) == 0xf800u);
    assert(pf_rgb565(0,255,0) == 0x07e0u);
    assert(pf_rgb565(0,0,255) == 0x001fu);
    assert(pf_palette_color(PF_INFERNO,0,0xabcd) == 0xabcdu);
    assert(pf_palette_color(255,255,0xabcd) == 0xabcdu);
    assert(pf_visual_hash(0u) == UINT32_C(0x00000000));
    assert(pf_visual_hash(1u) == UINT32_C(0x688990c0));
    assert(pf_visual_hash(UINT32_MAX) == UINT32_C(0x6768824a));
    assert(pf_visual_hash(123u) == UINT32_C(0xc6e68978));
    assert(pf_visual_hash(124u) == UINT32_C(0x48398c44));
}
```

Extend the mapping test with this independent explicit expected table (do not reference the implementation table in the expected values):

```c
static const uint8_t expected[22][2] = {
    {PF_BLAST,PF_INFERNO},{PF_BLAST,PF_INFERNO},
    {PF_FRACTURE,PF_INFERNO},{PF_BLAST,PF_INFERNO},
    {PF_CHAOTIC,PF_TOXIC},{PF_SCAN,PF_TOXIC},{PF_CHAOTIC,PF_TOXIC},
    {PF_BLAST,PF_BLOOD},{PF_MATH,PF_CIRCUIT},{PF_FRACTURE,PF_BLOOD},
    {PF_VOID_RINGS,PF_IMPACT},{PF_FRACTURE,PF_IMPACT},
    {PF_SCAN,PF_IMPACT},{PF_FRACTURE,PF_IMPACT},{PF_SCAN,PF_IMPACT},
    {PF_VOID_RINGS,PF_IMPACT},{PF_GLITCH,PF_GLITCH_PAL},
    {PF_SCAN,PF_GLITCH_PAL},{PF_MATH,PF_GLITCH_PAL},
    {PF_DOOM,PF_VOID},{PF_VOID_RINGS,PF_VOID},{PF_DOOM,PF_VOID}
};
static void every_style(void) {
    unsigned id;
    for (id=1; id<=22; id++) {
        uint8_t f,p;
        pf_style_map(1,(uint8_t)id,4,4,&f,&p);
        assert(f==expected[id-1][0] && p==expected[id-1][1]);
        pf_style_map(0,(uint8_t)id,4,4,&f,&p);
        assert(f==PF_VOID_RINGS && p==PF_NEUTRAL);
    }
}
```

Include the explicit TECH/7-4 check above. Check each RGB565 palette entry against its explicit sRGB source conversion, at least endpoint colors and all valid bounds. The hash vectors above are fixed reference values for the proposed unsigned mixer; keep them stable across platforms.
- [x] **Step 2: Add runner case and `all`.**

```sh
# in case:
# pixel_core) run_test pixel_core "$CORE/pixel_core.c" "$CORE/pixel_palette.c" ;;
# in all:
# run_test pixel_core "$CORE/pixel_core.c" "$CORE/pixel_palette.c"
sh tests/run_grind_tests.sh pixel_core
```

Expected: FAIL due to missing definitions or files. Then implement stubs returning neutral/0 and confirm at least one actual assertion fails before adding functionality.
- [x] **Step 3: Implement only mapping, RGB565 and visual hash.** Use unsigned math and distinct constants, not musical `gm_random` or mutable RNG. Reference implementation contract:

```c
uint32_t pf_visual_hash(uint32_t x) {
    x ^= x >> 16; x *= UINT32_C(0x7feb352d);
    x ^= x >> 15; x *= UINT32_C(0x846ca68b);
    return x ^ (x >> 16);
}
uint16_t pf_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((uint16_t)(r >> 3) << 11) |
        ((uint16_t)(g >> 2) << 5) | (uint16_t)(b >> 3));
}
```

Use a `static const` compact table of 22 `{form,palette}` pairs, one-based range check before indexing. Style 9 on 7/4 remains PF_MATH/CIRCUIT and native label handled separately. Palettes are `static const uint16_t [PF_PAL_COUNT][5]` RGB565; index 0 returns provided `bg`; invalid palette/index safely returns background (adapter selects NEUTRAL for unknown origin). Do not allocate an RGB888 table at runtime. Add compile-time array-size checks. Use design's complete palette and mapping tables exactly as initial reference.
- [x] **Step 4: Run** `sh tests/run_grind_tests.sh pixel_core`; expected PASS. Run `GRIND_SAN_FLAGS='-fsanitize=address,undefined -fno-sanitize-recover=all' sh tests/run_grind_tests.sh pixel_core` in a supported compiler environment. Verify no firmware headers/heap/float.
- [x] **Step 5: Commit** `feat(grind): add independent pixel palette and style mapping` (only named files and test runner).

### T05 - Bounded procedural cell algorithms and deterministic fixture

**Files:** `pixel_core.c`, `pixel.h`, `tests/grind/test_pixel_core.c`.

- [x] **Step 1: Write behavior-first failing tests.**

```c
static uint32_t image_sig(const pf_scene *s) {
    uint32_t h=UINT32_C(2166136261);
    unsigned x,y;
    for (y=0;y<PF_GRID;y++) for (x=0;x<PF_GRID;x++) {
        uint8_t v=pf_cell(s,(uint8_t)x,(uint8_t)y);
        assert(v<PF_PALETTE_LEVELS); h=(h^v)*UINT32_C(16777619);
    }
    return h;
}
static void shapes(void) {
    pf_scene s={.visual_seed=123u,.form=PF_BLAST,.palette=PF_INFERNO,
        .phase=4,.energy=80,.density=65,.chaos=35,.quality=PF_FULL,
        .accent_role=0};
    uint32_t a=image_sig(&s), b;
    assert(a==image_sig(&s));
    s.phase=7; assert(a!=image_sig(&s));
    s.form=PF_CHAOTIC; b=image_sig(&s);
    s.visual_seed=321u; assert(b!=image_sig(&s));
    s.quality=PF_OFF; assert(pf_cell(&s,7,7)==0);
    s.quality=PF_FULL; assert(pf_cell(&s,PF_GRID,0)==0);
    s.form=255; assert(pf_cell(&s,3,3)==0);
}
```

Add a bounded exhaustive test over every form, both active profiles, phases 0..15, energy/density/chaos corners `{0,1,50,99,100,255}`, valid x/y and invalid x/y; assertions always 0..5 and OFF entirely 0. Use a smaller sampled combination matrix if exhaustive runtime exceeds reasonable local suite duration; retain all boundary values and every form. Assert at least two distinct non-empty image signatures per family at representative energies, and REDUCED differs at least in geometry/density. Test repeated in shuffled/reverse coordinates. Store one fixed expected image signature per form for an independent integer reference (review expected pattern, not just record implementation output).
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh pixel_core`; expected FAIL with the missing/neutral `pf_cell` behavior.
- [x] **Step 3: Implement all 8 bounded forms.** Use a fixed integer grid. Example of common safe terms:

```c
/* inside pf_cell after range/profile validation */
unsigned xx = scene->quality == PF_REDUCED ? x & ~1u : x;
unsigned yy = scene->quality == PF_REDUCED ? y & ~1u : y;
int dx = (int)(2u * xx) - 15, dy = (int)(2u * yy) - 15;
unsigned ax = (unsigned)(dx < 0 ? -dx : dx);
unsigned ay = (unsigned)(dy < 0 ? -dy : dy);
unsigned energy = scene->energy > 100u ? 100u : scene->energy;
unsigned density = scene->density > 100u ? 100u : scene->density;
unsigned chaos = scene->chaos > 100u ? 100u : scene->chaos;
unsigned p = scene->phase & 15u;
unsigned r2 = ax*ax + ay*ay; /* <=450 */
uint32_t h = pf_visual_hash(scene->visual_seed ^ (xx*257u+yy*65537u)
                           ^ (p*UINT32_C(0x9e3779b9)));
```

Use the following reference formulas for active-cell predicates; all divisions/modulos use constants or bounded nonzero values, all radius math fits unsigned 32-bit. Keep some low-intensity center/contour in STOP, no large abrupt full-field color reversal. `r=(p+2)`, `m=max(ax,ay)`, `d=ax+ay`, `r2=ax*ax+ay*ay`, `delta=abs((int)r2-(int)(r*r))`.

| Form | Reference predicate / geometry |
|---|---|
| PF_BLAST | `delta <= 3+energy/4` or small central diamond (`d <= 1+energy/20`). |
| PF_FRACTURE | `((xx + 2*yy + p + (h & 1)) % 9) < 1+density/35`, gate outer segments with `h % 100 < 25+chaos/2`. |
| PF_CHAOTIC | `h % 100 < 5+density/2` and coarse cluster hash gate, deterministic from `xx/4`, `yy/4`, seed/phase. |
| PF_VOID_RINGS | `((m/2 + p/2) % 4) == 0`, energy may add a second narrow ring at high level. |
| PF_MATH | `((3*xx+2*yy+p)%11)<1+energy/40` or a second diagonally phased line; MATH grouping comes from adapter phase. |
| PF_GLITCH | coarse block hash (`xx/4`, `yy/2`, seed/phase) activates selected blocks; no more than `10+chaos/2` percent hash threshold. |
| PF_DOOM | `abs((int)m-(int)(1+p)) <= 1+energy/50`, slow phase from Motion. |
| PF_SCAN | `((yy+p/2+xx/4)%8) < 1+energy/50`, directional gate from accent role. |

Map active cell to `1 + bounded_index` using `h`, `energy` and phase. Explicitly bound to 1..5; for low energy restrict max index (e.g. `max_level = 1 + energy/25`, cap 5; `1+h%max_level`), for REDUCED cap to 3 and coarsen sampling. If high-frequency full-field noise makes a palette unsafe, reduce temporal color changes, not state correctness. Keep style distinct without adding another scene engine.
- [x] **Step 4: Green** `sh tests/run_grind_tests.sh pixel_core`; expected PASS including independent fixed signatures and bounds. Check Host and WASM matching signatures in PF05 and if toolchain already available now. No `float`, `sqrt`, heap or recursive calls in portable renderer.
- [x] **Step 5: Commit** `feat(grind): generate eight bounded procedural pixel forms`.

### T06 - Musical motion sampler and independent visual seed

**Files:** Create `pixel_motion.c`, `tests/grind/test_pixel_motion.c`; runner case and `all` entry linking `pixel_motion.c`, `pixel_core.c`, `pixel_palette.c`.

- [x] **Step 1: Write failing tests for playback, idle, skipped frames, same inputs, seed isolation.**

```c
#include <assert.h>
#include "pixel.h"
static void motion_contract(void) {
    pf_motion a,b;
    pf_snapshot s={.now_ms=100,.origin_known=1,.algorithm=1,
        .grid_num=4,.grid_den=4,.origin_seed=42,.bpm=180,
        .aggression=75,.density=65,.chaos=20,.playing=1};
    pf_scene x,y;
    pf_motion_reset(&a); pf_motion_reset(&b);
    s.length[0]=16; s.step_count[0]=5; s.step[0]=5; s.peak[0]=80;
    pf_scene_sample(&a,&s,17,PF_FULL,&x);
    pf_scene_sample(&b,&s,17,PF_FULL,&y);
    assert(x.visual_seed==y.visual_seed && x.phase==y.phase);
    assert(x.palette==PF_INFERNO && x.energy==y.energy);
    s.step_count[0]++; s.step[0]++; s.now_ms+=80;
    pf_scene_sample(&a,&s,17,PF_FULL,&y);
    assert(y.phase!=x.phase);
    s.playing=0; s.peak[0]=0; s.now_ms+=500;
    pf_scene_sample(&a,&s,17,PF_FULL,&x);
    s.peak[1]=100; s.now_ms+=50;
    pf_scene_sample(&a,&s,17,PF_FULL,&y);
    assert(y.energy>x.energy && y.accent_role==1);
    s.origin_known=0;
    pf_scene_sample(&a,&s,17,PF_FULL,&y);
    assert(y.palette==PF_NEUTRAL);
}
```

Add `length=0`, polymetric counters, external transport STOP with frozen counters, `now` wrap, energy bounds, `PF_OFF`/REDUCED, unknown origin defaults, and equal input sequence/different session seed (scene seed changes, musical inputs unchanged). Use independent expected values for phase and decay. Use a copied/field-compared input snapshot, assert it is unchanged. Include sampling of a candidate without mutating active `pf_motion` state.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh pixel_motion`; missing link or behavior assertions fail.
- [x] **Step 3: Implement sampler.** Suggested exact starting contract: `visual_seed = pf_visual_hash(session_seed ^ UINT32_C(0x50464f52) ^ origin_seed_if_known ^ (mutation_if_known*UINT32_C(0x9e3779b9)))`. For playing, choose track 0's actual step counter (fallback to first nonzero length; if none phase 0), normalize via a 16-phase mapping; for 7/4 use the actual counter/group position rather than assuming four beats. For DOOM, use slower counter divisions. Use `now-last_ms` unsigned, cap elapsed for envelope decay, no per-millisecond loops. At STOP, advance a quiet `now_ms/250` phase (or unsigned elapsed state so wrap is smooth), bound idle energy, and use max actual peak. Suggested envelope recurrence: decay previous envelope by `min(100,elapsed_ms/12)`, then max with normalized peak; active energy max of envelope and restrained AGGR contribution only during PLAY. Dominant role is strongest nonzero peak (stable lower-index tie-break); default 0xff. Density/chaos derive from known active config, neutral defaults e.g. 50/20 otherwise. When OFF, compute status/phase only, no optional visual motion. One sample per UI tick, no generation of musical patterns, no `gm_random` dependency. Core remains independent of `grind.h`.
- [x] **Step 4: Green** `sh tests/run_grind_tests.sh pixel_motion`; `sh tests/run_grind_tests.sh pixel_core`. Expected PASS. Confirm tests cover stop/manual hits, idle wrap and deterministic replay. Verify same seed+snapshot+state gives same scene cells in portable WASM lane.
- [x] **Step 5: Commit** `feat(grind): derive visual phase and energy from musical snapshots`.

### T07 - Pure adaptive budget and scheduler contract

**Files:** Create `pixel_budget.c`, `tests/grind/test_pixel_budget.c`; modify `pixel.h` only if a proven layout/API adjustment is necessary; register `pixel_budget` in named case and `all`.

- [x] **Step 1: Write failing tests.**

```c
#include <assert.h>
#include "pixel.h"
static void budget_contract(void) {
    pf_budget b;
    pf_budget_reset(&b, 100u, 0u);
    assert(b.requested==PF_FULL && b.effective==PF_FULL);
    pf_budget_tick(&b, 100u, 100u, 0u, 0);
    assert(pf_budget_take(&b,256u));
    assert(pf_budget_take(&b,768u));
    assert(!pf_budget_take(&b,1u));
    pf_budget_tick(&b, 101u, 100u, 0u, 0);
    assert(!pf_budget_take(&b,1u)); /* same window: no refill */
    pf_budget_tick(&b, 200u, 180u, 0u, 0); /* >=70% Q8 */
    assert(b.effective==PF_REDUCED);
    pf_budget_tick(&b, 201u, 100u, 1u, 0); /* actual shed */
    assert(b.effective==PF_OFF);
    assert(!pf_budget_take(&b,1u));
    pf_budget_tick(&b, 2201u, 100u, 1u, 0);
    assert(b.effective!=PF_FULL); /* only one recovery step */
    pf_budget_request(&b,PF_OFF);
    pf_budget_tick(&b, 5000u, 0u, 1u, 0);
    assert(b.effective==PF_OFF && !pf_budget_take(&b,1u));
    pf_budget_request(&b,PF_FULL);
    pf_budget_tick(&b, 5001u, 100u, 1u, 1);
    assert(!pf_budget_take(&b,256u)); /* modal priority */
}
```

Add tests for CPU values 179/180 and 217/218 (starting thresholds), counter wrap, blocked/unblocked, quality change during exhausted window, invalid request, zero/oversized take, recovery below 60% uninterrupted, interruption above 65%, no reset refill within one interval, time wrap and huge elapsed gap (at most one budget window, no accumulation). Ensure requested REDUCED never upgrades to FULL. Hysteresis tests use exact values derived from measured baseline constants once adjusted.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh pixel_budget`; expected FAIL.
- [x] **Step 3: Implement minimal budget logic.** `cpu_q8` uses `256=100%`; starting thresholds `ceil(0.70*256)=180`, `ceil(0.85*256)=218`, recovery `<154`, abort recovery `>=167`. Use ordered policy: explicit OFF -> OFF; blocked -> suppress optional budget without changing stored request; observed new shed or >=218 -> OFF + reset recovery timer; >=180 -> at most REDUCED; lower recovery after 2.000 ms stable, one step, not beyond requested. A transition to a lower quality clears stale optional allocation; a frame window refills only once at the configured interval, including first eligible tick. `take` refuses 0, oversize or not-due, subtracts exact pixels only on success. Use unsigned time deltas, no waiting, no heap. All initial values in one documented constant set. Rendering-duration/window-cost feedback in PF02 may further reduce grants using the same controller; no extra adaptive layer that fights this one.
- [x] **Step 4: Green** `sh tests/run_grind_tests.sh pixel_budget`; also `pixel_core`, `pixel_motion`, existing `rng` and `golden`. Check that pure pixel objects don't reference musical random or audio symbols (source/compile inspection). Verify no new persistent data.
- [x] **Step 5: Commit** `feat(grind): add bounded adaptive pixel budget with hysteresis`.

**PF01 completion:** Pure core passes host/sanitizer and applicable WASM. No visible feature promised yet. Record actual target size once linked in PF02. No firmware API/protocol change and no music RNG linkage.

---

## PF02 - Native GRIND Visualizer, safe input and adaptive profile

### T08 - Bind snapshot and rendering inputs to real native state

**Files:** Create `firmware/src/grind/pixel_ui.c`, `tests/grind/test_pixel_ui.c`; modify `felucca.c`, `grind/amalgam.c` (if not included yet), `ui.c`, `ui_draw.c`, `tests/ui_host.h`, `tests/sim_host.h`, `tests/drum_host.h` if required, `tests/run_grind_tests.sh`. Do not modify audio engine/ISR for snapshot sampling.

- [x] **Step 1: Register portable includes exactly once and UI fixture.** Inspect actual `grind/amalgam.c` / host anchors. Add guarded includes as described in 1.2. In runner use `pixel_ui) run_boot_native pixel_ui ;;` plus `run_boot_native pixel_ui` in `all` (or equivalent dedicated helper if boot asserts are inappropriate). New UI fixture should compile with both `GRIND_NATIVE=0` and `=1`; guard PF symbols and test unchanged legacy path in off branch.
- [x] **Step 2: Write failing native snapshot tests using `tests/ui_host.h`.** Proposed private `pf_ui_snapshot(pf_snapshot *out, uint32_t now_ms)` reads non-peak scalar fields; a separate per-frame `pf_ui_sample_peaks(...)` is the only peak consumer when selected. A test must read native state and verify its actual change:

```c
#if GRIND_NATIVE
static void snapshot_origin(void) {
    pf_snapshot s;
    gm_config c;
    uint32_t before, i;
    ui_host_init();
    gm_runtime_reset();
    pf_ui_snapshot(&s, 100u);
    assert(!s.origin_known && s.algorithm==0u);
    assert(gm_factory_config(10,&c)==GM_OK);
    before=gm_runtime_commits();
    assert(gm_runtime_submit(&c,GM_BOUNDARY_PATTERN,GM_REQUEST_STYLE)==GM_OK);
    for(i=0;i<4;i++) gm_runtime_poll(); /* existing BE fixture settle pattern */
    assert(gm_runtime_commits()==before+1u && be_cfg_known);
    pf_ui_snapshot(&s, 150u);
    assert(s.origin_known && s.algorithm==10u);
    assert(gm_runtime_undo()==1);
    pf_ui_snapshot(&s, 200u);
    assert(!s.origin_known && s.algorithm==0u);
}
#endif
```

The code above uses the real submit signature and four-poll settle pattern verified in `tests/grind/test_be_runtime.c`; ensure a valid native base in the fixture (use its `gm_factory_pattern`/`gm_native_publish` setup if the default UI fixture lacks one). Queue MATH or DOOM with transport playing and existing WHEN boundary test helper, assert snapshot remains BRUT until commit; cancel -> BRUT. On actual successful boundary snapshot becomes new config. Use existing fixture functions rather than inventing a second commit implementation. Add unknown boot default, project/cue context reset, UNDO/REDO, TECH vs MATH, manual edit after known origin and invalid length. No test should artificially mark `be_cfg_known` to prove the real lifecycle.
- [x] **Step 3: Write failing peak tests.** In fixture set `trk[k].peak` before frame; known audible track gives `peak[k]>0`, muted/level=0 gives 0, next frame without new audio decays. Verify DRAW twice in same UI tick does not consume different samples, PADS/TRACKS use the same normalized source and do not clear it before Pixel Forge. Snapshot and scene changes must leave musical `gmrt.ctl.native_revision`, steps, settings and RNG unchanged. Clear stale sample on context/page transition before a new display pulse.
- [x] **Step 4: Red** `sh tests/run_grind_tests.sh pixel_ui` (missing adapter or assertion failure expected). Preserve a native-0 branch asserting no new behavior.
- [x] **Step 5: Implement snapshot.** In existing short `fm1_irq_off/on` guard copy scalar source values `gmrt.ctl.active_config` (or used fields), `be_cfg_known`, revisions, `song.playing`, `song.g[G_BPM]`, `trk[k].seq_idx/seq_cnt`, `view_len`-compatible lengths, `song.cpu_q8` and `song.sheds`. Use direct bounded fields in guard; call nontrivial UI helpers outside guard. Normalize to `pf_snapshot` outside guard. Never choose current panel `gm_v[GU_STYLE]` as active origin. Distinguish MATH by algorithm 9 and grid 7/4. Use role activity from real track peaks; mark only visible/eligible source sampling. Add a single peak-latch step where `draw_mix`/`draw_pads` currently consume `t->peak` or just before visible render; refactor both so they use the same latched sample (only under `GRIND_NATIVE=1`; legacy code identical). Guard only bounded read/clear if needed to avoid concurrent overwrite. The pure `pf_ui_tick` calls `pf_scene_sample` once, no LCD work. Test fixture resets PF cold state explicitly. Keep state compact and avoid redundant copies of snapshot/scene per view.
- [x] **Step 6: Green** `sh tests/run_grind_tests.sh pixel_ui`, `be_runtime`, `ui`, `cue`; both-build upstream tests. Inspect host state and ensure sampler does not create music-side writes. Commit `feat(grind): bind pixel motion to committed musical snapshots`.

### T09 - Add the ninth ARP/GRIND page and read-only input ownership

**Files:** `pages.c`, `ui.c`, `ui_input.c`, `core.h` (non-frozen area), `seq.c`, `pixel_ui.c`, `tests/grind/test_pixel_ui.c`, `tests/ui_test.c`, `tests/sim_test.c`.

- [x] **Step 1: Write failing navigation/UI tests.** Open ARP family with existing `press(B_ARP); ui_frame(); release_all(); ui_frame();` or existing page navigation helpers, advance to ninth page, assert graph ID and `PAGES` count; SELECT backward/forward and ARP wrap; HOME tap on release exits. `GRIND_NATIVE=0` retains existing two GRIDS pages; no new row/page/label. Check `page_desc` for all 4 slots returns no parameter. Use page ID and actual framebuffer label/pixel probes; don't just assert the same `ui.page` value.
- [x] **Step 2: Write failing input safety tests.** Capture a known track step array and relevant parameter/lock/revision values **before** actions. Arm a track using the real REC path, start PLAY, enter visualizer, physically tap its drum key. Require the existing audio path to create a hit (track peak/voice or host event observable), and `memcmp` of unchanged initialized step data or semantic field comparison, plus unchanged native revision and lock state. Test release sends note-off (gated/sample), pre-held KEYS recording does not keep writing ties, and existing REC arm mask is preserved. Turn K1..4 and PRESETS; confirm no change. Hold ENV, OCT+, long step, SCL, REC, simultaneous notes/page exit; ensure no hidden KEEP/LOCK/ACCENT or record mutation. On exiting, old KEYS/ENV selection and normal edit/REC behavior still work. Explicit FX/GLO performance/mute ownership and PLAY/navigation must still work. Test armed external MIDI recording remains intentionally routed as before (panel route only suppressed), editor restore refusal unchanged. Do not advance fake `chain.running=1` frames.
- [x] **Step 3: Red** `sh tests/run_grind_tests.sh pixel_ui`; expected fail for missing page, unsafe edit cases on ordinary page or stub. Record behavioral failure after making new symbol compile.
- [x] **Step 4: Add page descriptor and predicate.** Under `GRIND_NATIVE` append graph enum `GR_PIXEL` after existing `GR_GLOCK` without changing off-build enum/PAGES. Add to ARP family after LOCKS:

```c
#if GRIND_NATIVE
    {"PIXEL FORGE", FAM_GRIDS, SC_GRIND, GR_PIXEL,
        {0xFF,0xFF,0xFF,0xFF}},
#endif
```

Verify display title fits existing font and breadcrumb. `pf_visualizer_active` checks actual page, `!ui.home`, `!ui.menu` and applicable overriding UI states. Distinguish pure visualizer ownership from modal/held contexts. Use `page_entered()` and existing family navigation; no new global gesture. Make `step_keys()`/`env_steps()`/`keys_mode()` and lock paths respect the visualizer predicate without destroying previous mode state. Consume ordinary `EN_K1..4` and `EN_PRESET` turns on that page before generic `step_edit`, `lock_knob`, `edit_param`, `preset_popup_turn`, `motion_capture`, MIDI LEARN paths. Block ordinary REC tap/hold arming on the visualizer, allow explicitly opened contexts. Do not drop navigation/PLAY or note releases. `ALGORITHM` may select track only; no musical parameter edit.
- [x] **Step 5: Explicit panel-audition routing.** Use reserved distinct internal sequence-mode value (e.g. 4, `PF_SEQ_AUDITION`) under `GRIND_NATIVE`, visible before `seq.c`. T02 must confirm all readers of `song.seq_mode`; no persisted or wire meaning changes. Return that mode from `seq_mode_now` only for the pure visualizer, after higher-priority explicit contexts. `keyboard_block()` continues FX/GLO ownership and releases before interpreting ordinary hits. For physical pad hit only, use the existing non-recording `drum_hit()` path instead of `input_hit()` in audition mode; retain sample hold and MIDI-out behavior. Under same mode stop `kz.rec` from continuing a previously held KEYS phrase, without forcibly silencing an existing key or losing its release. Native old code remains identical when disabled. Example narrow branch:

```c
#if GRIND_NATIVE
        if (song.seq_mode == PF_SEQ_AUDITION) {
            drum_hit(&trk[i], 100u); /* audition, never rec_hit */
        } else
#endif
        input_hit(&trk[i], 100u);
```

This is routing-only; no pixel work in `keyboard_block()`. Preserve `song.rec` and MIDI recording. Ensure mode publication and guard ordering is the same as existing `song.seq_mode` handoff; avoid a frame between page entry and mode update that permits hidden panel recording. On exit, `page_entered()`/normal update restores original ownership; test held notes across the edge. For asynchronous input races use existing guard patterns rather than a new IRQ regime.
- [x] **Step 6: Green** `pixel_ui`, `ui`, `be_ui`, `cue`, `persist`, `editor` and both-build upstream tests. Negative probe: temporarily remove audition branch in local fixture, confirm armed-pad test fails, restore. Confirm no writes to steps by PIXEL FORGE; `python tests/grind/test_edit_sites.py`. Commit `feat(grind): add read-only GRIND visualizer page and safe pad audition`.

### T10 - Temporary OFF/REDUCED/FULL profile in the system menu

**Files:** `ui_menu.c`, `pixel_ui.c`, `ui.c` (cold reset hook only), `tests/grind/test_pixel_ui.c`, `tests/ui_test.c`, `tests/grind/test_menu.c` if applicable. Existing settings format untouched.

- [x] **Step 1: Write failing menu/persistence tests.** After cold `ui_host_init`, profile FULL. Open menu using HOME hold; `SELECT` navigation reaches MOTION, KNOB 1 steps within 0..2, OCT+ wraps; OFF disables optional effects immediately after exiting. Verify visible cursor/row/hints at bottom of 240x240, no overlap with ABOUT/BACK. Test both BLE/non-BLE compile/layout where existing builds support them, and no new row in `GRIND_NATIVE=0`. Before changing profile capture packed settings/actual saved settings representation, project bytes and `song.rec` as applicable; assert same after menu exit. Normal project load / TOOLS INIT keeps requested profile; RESET TO DEFAULT explicitly returns FULL; cold reset always FULL. Test that selecting profile does not call musical setting mutation or create a new persisted dirty value.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh pixel_ui`; expected FAIL missing menu row or state.
- [x] **Step 3: Add GRIND-only row.** In both applicable `MI_*` enum/name variants insert `MI_MOTION` before ABOUT with preprocessor guards. There are 12 visible rows now; a 13th at current y would collide with hints. Keep existing 13-pixel pitch and 12-row viewport. Derive first visible index from selected row (`first=ui.menu_sel >= 12u ? ui.menu_sel-11u : 0u` in GRIND list), draw at `MENU_Y0+(i-first)*MENU_DY` for max 12 rows. Avoid new persistent scroll state; optional up/down indicator within existing popup margins. Do not alter legacy layout or ABOUT scroll path. Include requested profile in menu signature so value changes trigger redraw. Display `MOTION OFF/REDUCED/FULL` via static names; use existing KNOB1 clamped / OCT+ wrapped menu semantics, consume input once. Reset only session profile when user confirms device defaults. Keep existing `settings_save()` for other menu settings; no profile field packed, no extra flash writes solely because profile changes.
- [x] **Step 4: Green** `pixel_ui`, `menu`, `persist`, both-build upstream UI. Visual pixel bounds/row spacing test at last row, SELECT wrap, OCT- back, HOME hold close, ABOUT. Check no persisted `PF_` field via diff on settings packing/project files. Commit `feat(grind): add transient motion profile to the system menu`.

### T11 - Render Visualizer through bounded existing LCD windows

**Files:** `pixel_ui.c`, `ui_draw.c`, `tests/grind/test_pixel_ui.c`, `tests/ui_host.h` only if counters need a GRIND-only test hook.

- [x] **Step 1: Write red renderer tests using `fb`/host LCD counters.** Enter page, capture baseline framebuffer, advance real snapshot phase/peak, redraw; require changed pixels strictly in reserved effect region, header/status text stable for same musical state. Test FULL vs REDUCED vs OFF, every style palette, neutral unknown, manual hit at STOP, phase skip, popup overlapping art, switch to unrelated page, switch theme, return from menu, resize/effective-profile change. Use existing `host_fill_px`, `host_blit_px`, `host_wins`, `host_graph_blits` from `tests/ui_host.h`; extend test-only counters only if necessary. For example, before/after optional update when no mandatory dirty region exists:

```c
/* In a host fixture after two stable draws and fixed fake clock. */
uint32_t before = host_fill_px + host_blit_px;
uint32_t sig_before = pf_test_region_hash(); /* hash reserved ROI from fb[] */
/* advance fake time/snapshot via existing ui frame helper */
/* invoke one eligible optional update */
assert(host_fill_px + host_blit_px - before <= PF_FULL_PIXELS);
assert(pf_test_region_hash()!=sig_before); /* choose a known changing tile */
```

Implement these test helpers locally in fixture using real LCD host counts and `fb[(y*240)+x]`; do not assert counters in product firmware. Use independent complete-render oracle for same scene and tile ordering: after all eligible tiles transferred compare ROI pixel equality to reference drawn without budget. Test skipped tile is not marked done; if budget exhausted, next due update resumes correct tile. Test OFF transition clears previously visible art, doesn't erase required status or exceed ordinary UI region bounds. Test `GRIND_BOOT_LCD_ASSERT` or equivalent existing bounds checks with both build variants.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh pixel_ui`; expected FAIL for missing render or over-budget/no-change assertions.
- [x] **Step 3: Implement static renderer and optional tile renderer.** Reuse `cv_begin_at`, `cv_rect`, `cv_blit`, `rg_region`, `rg_add`, `rg_win`, `rg_plan` at proper boundaries; do not write raw LCD or create a second framebuffer. Use existing `Y_GRAPH/H_GRAPH` and clip every ROI/transfer. Keep header/tempo/CPU/REC status, style label, effective profile, track meter indicators and footer in native layout; KNOB columns visibly inactive. Reserve optional art rectangle within graph, start with a small effective region within design's max 128x80 envelope. At 16x16 physical tiles, max 256 transferred px per optional window. Draw integer cell colors from `pf_cell`/`pf_palette_color` via `cv_rect` (native color order); no blending allocation. Actual shape may use 2x/4x/8x logical pixels depending ROI. FULL: up to 4 eligible tile windows per due update; REDUCED: one, smaller/coarser composition; OFF static.
- [x] **Step 4: Implement sweep/dirty contract.** Capture `pf_scene` at sweep start; bound tile index, no queue or array of full pixels. Candidate render uses own scene. Skip stable tiles when cheap signatures prove unchanged; charge actual transferred area including clipped popup-damage fragments/window overhead as measured. Static/mandatory UI uses its normal signatures first. Never update optional tile signature before transfer or mutate `rg` in a nested active region loop. If dirty window is skipped, leave sweep pending; no budget accumulation. On quality/page/theme/modal change invalidate/discard pending scene and clear old ROI via normal damage/force redraw. Block art while modal is active; when modal closes re-render from current scene. Existing `graph_signature` must not be changed by every `now_ms`/frame for a whole graph; use optional tile signature/phase only in reserved area. Ensure OFF leaves a functioning static visualizer. For deterministic oracle, compare complete finished sweep, not an intentionally partial intermediate frame.
- [ ] **Step 5: Green** `pixel_ui`, `ui`, both native UI builds. Inspect screenshots in `build/ui_shots` (keep actual 240x240, text legible, no masks over status). Run simulator host fixture once. Commit `feat(grind): render pixel visualizer with bounded LCD tiles`. **Status: tests green; screenshots NOT taken (pixel comparison used instead, see docs/grind/pixel-forge-acceptance.md).**

### T12 - Wire adaptive quality to existing audio and UI timing

**Files:** `pixel_ui.c`, `ui_draw.c`, `ui_input.c` if input event hook required; `tests/grind/test_pixel_ui.c`, `tests/grind/test_pixel_budget.c` if measured defaults adjusted; `docs/grind/pixel-forge-baseline.md`, `docs/grind/live-pages.md`.

- [x] **Step 1: Write red integration tests.** Use real host-visible `song.cpu_q8` and `song.sheds` fields and fake UI time. FULL under low load changes pixels within allowance; high CPU -> REDUCED, changed sheds -> OFF before next optional transfer, no new optional LCD transfers while modal blocked; required playhead/status/CPU warning remains. Hold high load, then low for recovery interval, assert no immediate FULL jump and no upgrade over requested REDUCED. Set quality OFF manually mid-sweep -> clear old art, no hidden writes, PLAY still works. Test input arriving during active scene causes immediate normal action; optional phase drops stale frames. Verify budget unaffected by repeatedly calling `ui_draw` in same tick and elapsed wrap. Inject measured draw overrun via a host test hook for UI timing, not by faking a native CPU pass.
- [x] **Step 2: Red** `pixel_ui`; expected fail if profile stays FULL under sheds or renderer draws during blocked/over-budget states.
- [x] **Step 3: Implement native policy wiring.** Call `pf_budget_tick` once per ordinary main/UI update using snapshot `cpu_q8`, `sheds`, actual modal state; no extra ISR timing. Use existing `fm1_ticks`/`fm1_ms` to measure optional draw duration on main loop, unsigned wrap-safe. If an optional window exceeds the calibrated draw budget or input pending, stop optional work for that tick; reduce next effective budget/quality using same resource controller (record measured defaults; prefer smaller ROI/tiles over more complex policy). If timing source unsupported in host use deterministic injected fixture, not wall-clock asserts. Keep audio shed threshold unchanged. Enforce max `requested` and no backlog. Connect menu quality and UI invalidation hooks. Essential UI drawing and input routing remain unthrottled.
- [x] **Step 4: Green / evidence.** `pixel_core`, `pixel_motion`, `pixel_budget`, `pixel_ui`, `ui`, `menu`, `persist`, `all`; `python tests/grind/test_edit_sites.py`. Compare actual native CI resource report with PF00; if limit exceeded stop as instructed. Record actual delta, theoretical vs measured pixel costs, tests and hardware-not-measured status. Update page docs with current new page and profile (only after feature works). Commit `feat(grind): adapt optional pixel rendering to audio and UI headroom` and docs.

**PF02 completion:** A working visualizer page with safe physical controls and session-only quality selection, bounded optional renderer, no audio/transport/setting regression. Existing native CI and applicable host/WASM pass; hardware measurements if unavailable remain explicit, not treated as qualification.

---

## PF03 - Unified UI Motion (all relevant screens in one PR)

### T13 - Commit feedback and revisions: no false mutation animation

**Files:** `firmware/src/grind/runtime.c`, `be_runtime.c` only if existing data is not stable enough, `core.h` non-frozen area only for necessary small shared declarations, `pixel_ui.c`, `ui_draw.c`, `tests/grind/test_pixel_feedback.c`, `tests/grind/test_be_runtime.c`, `tests/run_grind_tests.sh`, host anchors as needed.

- [x] **Step 1: Add native feedback fixture to runner.** `pixel_feedback) run_boot_native pixel_feedback ;;` plus equivalent `all` entry. If only runtime fixture needs no UI, use `run_native` and actual drum harness; if framebuffer needed use UI harness and both native variants. Establish initial fixture helpers: real `gm_runtime_submit/poll/commit`, existing cue-boundary helpers, existing `gm_runtime_undo`, actual `be_submit_cfg` used by `test_be_runtime.c`. Do not write a second test-side publisher.
- [x] **Step 2: Write red state tests for commit acknowledgement.** Before request record actual commit counter and pixel feedback event id. Queue mutation during PLAY, assert no pulse before commit; cancel with STOP, reject via KEEP conflict, invalidate via real `gm_touch`/edit, supersede with newer request -> no false pulse. For successful whole-pattern mutate record commit counter and actual before/after pattern; after publication one pulse, then no duplicate on subsequent frames. Queue another and commit two times before UI samples: latest valid notification only; no stale event replay. For BE RHY/TIME use fixtures from `test_be_runtime.c`: actual changed layer, locked/no-change layer, TMBR-only unsupported, mixed requested layers with at least one no-op. Verify only effective layers animate. Undo/redo, load/cue context reset and manual edit after commit should invalidate pending highlight and use actual active style. Test `native_revision` and `undo_id` wrap by equality comparison (not ordered comparison). Add regression where stale metadata has last BE flag but no fresh commit.
- [x] **Step 3: Red** `sh tests/run_grind_tests.sh pixel_feedback`; expected FAIL missing feedback or false/stale pulse.
- [x] **Step 4: Implement compact notification, reusing existing state.** Inspect whether `stage_req`/`be_stage` are retired/overwritten before UI observes them. If so, add only a minimal GRIND-native `pf_commit_note` (RAM-only):

```c
/* Proposed compact metadata, no full pattern or recipe copy. */
typedef struct {
    uint32_t commit_count, native_revision, undo_id;
    uint8_t request_kind, track, layers, valid;
} pf_commit_note;
```

Populate at successful end of `gm_runtime_commit()` after `gm_ctl_commit()` and `be_post_commit()`, still within existing commit guard, using already valid stage request and BE patch. Do not add loop/compare/render to ISR. `layers` is the committed patch's requested/effective candidate mask; final displayed effective bits are determined by real diff/recipe change in UI outside IRQ guard. `valid=0` or stale `native_revision`/`undo_id` must prevent feedback; on whole reset/context reset clear the notice or invalidate by current identity. No stale re-use after undo, no event on `gm_ctl_consume` failure. Keep the note local to visual adapter if data can be observed consistently without new state. In tests count exactly one accepted event per observed new commit; skipped visual events intentionally coalesce to latest valid one.
- [x] **Step 5: Reuse existing Undo for bounded changed-step diff.** Build at most one visible 16-step bank's bitmask per track (e.g. 8 x uint16_t = 16 B; if needed only current track, smaller). In main loop: verify note's `native_revision`, `undo_id`, `gmrt.undo_ok` under guard; copy a small before/after span from `gmrt.undo.st` and live `trk[k].step` into bounded scratch (choose 1-4 cells or <=16 after target guard measurement); release guard; compare semantic fields using existing `seq_adapter` representation if suitable (`on/acc/rat/cond/nt/micro` plus actual tracked step fields, don't compare padding). RHY and TIME classification separately, timing fields `len/div/swing/src` compared separately. For layer recipe feedback, compare relevant existing `be_act[k].key[]`/recipe fields against `be_undo[k]` while locks excluded from mutation effect; only show TMBR if actually supported/changed. Recheck identity before publishing masks. If identity changes, discard partial mask; do not invent changed steps. KEEP remains separate status and is never overwritten by highlight. No second 512-cell buffer and no heavy IRQ-disabled full scan. If no changed cell but genuine timing/timbre change, show track-level pulse with actual scope instead of a false Step marker.
- [x] **Step 6: Green** `pixel_feedback`, `be_runtime`, `be_ui`, `cue`, `ui`, `controller`. Negative regression: force notice before real commit in fixture and test must fail; remove probe. Ensure successful layer commit preserves active style and known bit. `python tests/grind/test_edit_sites.py`. Commit `feat(grind): publish revision-bound pixel mutation feedback`.

### T14 - Shared motion integration and unified Bayer dissolve

**Files:** `ui_draw.c`, `pixel_ui.c`, `ui.c`, `ui_input.c`, `tests/grind/test_pixel_ui.c`, `tests/ui_test.c`.

- [x] **Step 1: Write failing page/quality tests.** Existing GRIND dissolve uses `gx_page`, `gx_trans`, `gx_mask` and graph signature. Assert OFF disables optional dissolve and still immediately shows final functional graph. REDUCED fewer optional reveal steps than FULL. Actual input, popup or new page while transition active ends/replaces transition without stale pixels or lost actions. In a stable mandatory UI state, optional transition stays within pixel budget; no whole graph sent on every `gx_trans` tick. Check `fb` against full static render after completion, cancellation and repeated HOME->GRIND. Test menu/restore/SAFE START overlays never masked. Legacy native0 page captures unchanged.
- [x] **Step 2: Red** `pixel_ui` plus existing `ui`; expected FAIL under OFF if old dissolve still runs or over-budget transfers.
- [x] **Step 3: Refactor existing `gx_tick/gx_mask` path, not add another transition effect.** Use same 4x4 Bayer matrix and progress ordering, one optional reveal mechanism. Required graph elements/labels render immediately; mask only reserved decorative art regions, not controls, warning/status/KEEP/LOCK. For FULL advance bounded reveal levels (up to existing 7); REDUCED shorten (e.g. 2 levels), OFF skip. UI time-based (not BPM), sample monotonic elapsed and skip missed levels rather than forcing backlog. Integrate `pf_ui_invalidate()` on actual page/theme/modal changes or input cancellation. Remove transition-only contribution from full-graph `graph_signature` if it causes graph redraw; use a local optional region or tile key and existing primitives. Ensure nested popup windows use same mask coordinate origin (absolute screen/region coordinates, not arbitrary local origin) and restore correctly. Use current page/quality identity, never replay a transition from old page.
- [x] **Step 4: Green** `pixel_ui`, `ui`, `boot_ui` (old 400 ms still applies until PF04), both-build UI. Compare screenshot/reference for each quality; confirm normal controls drawn without delay. Commit `feat(ui): unify Bayer motion with bounded optional graph updates`.

### T15 - All rhythm and performance views (part of PF03)

**Files:** `ui_draw.c`, `pixel_ui.c`, `tests/grind/test_pixel_ui.c`, `tests/grind/test_pixel_feedback.c`, `tests/ui_test.c`.

- [x] **Step 1: Write page-specific red tests.** Fixtures must drive actual track states with different values, not just check that a screenshot exists. Use host framebuffer probes / region hashes and optional transfer counters. Cover all rows of the following matrix; exact rectangle bounds come from existing draw functions and T02 geometry audit.

| View / existing anchor | Trigger fixture | Assertion / negative case |
|---|---|---|
| HOME / `scope_paint`, `draw_graph` | STOP idle and real peak while playing | local Pulse Field changes; native scope/status not covered; OFF no optional art |
| TRACKS / `draw_mix` | set peak then consume, mute/zero level | Dynamic Peak uses one sample, existing meter/falloff, MUTE stays legible |
| PADS / `draw_pads`, `pad_body` | real hit on T1 with visible 4x2 pads | Pixel Burst in safe pad subregion; selected/muted marker and STEP counter unchanged |
| STEP/PATTERN / existing playhead draw | advance actual step | Step Pulse in changed cell, existing step and accent bits unchanged |
| GENERATE / `GR_GLIVE` | valid style commit; pending candidate | change effect only after active commit, old playhead/labels accurate |
| HUMAN/MUT / `GR_GLIVE` | successful/rejected MUT | exactly one real pulse or none |
| STYLE / `GR_GRINDPV`, `gm_pv` | browse candidate, `PV_FAIL`/stale/leave | candidate effect confined to preview; active palette unchanged |
| KEEP / `GR_GKEEP` | actual KEEP toggle | highlight correct cell, no accidental toggle of step itself |
| LOCKS / `GR_GLOCK` | actual layer lock and accepted mutation | real matrix state + layer-specific symbol; TMBR rejection none |
| LIVE / `GR_GMACRO`, `macro_bar` | SINK/SWELL level, CUT success | small bar impulse from actual value/state; no false CUT; audio state unchanged by rendering |

Test page switches at every effect phase, reduced/off, clipped popup, and protected status pixels unchanged. Assert effects do not change pattern/KEEP/lock unless deliberate fixture action (record before/after separate from drawing). Do not add new optional feature mode to any of these pages.
- [x] **Step 2: Red** `pixel_ui`, `pixel_feedback`; expected failing pixel or budget predicates for each new effect.
- [x] **Step 3: Implement region-specific effects.** Share `pf_scene`/`pf_cell`/existing shape primitives. Use existing role-colored step and meter paths, no per-view RNG or redundant timing state. Pixel Burst/Shape Morph/Phase Shift are short procedural strokes in small region. For PADS use same latched peaks; do not paint over inverted selection label/meter bar. STEP/PATTERN preserve existing playhead trail as the functional layer. For STYLE sample a separate `gm_pv`-bound scene only while preview valid (scope/revision and candidate config), never promote candidate to active. KEEP toggles use actual mask change, LOCKS uses actual `be_act[].locks`/committed layer event; no visual inference from knob merely turned. LIVE uses current `gm_sink/gm_swell`, CUT status/transport; no writes to them. Use existing region plan/paint hooks, charge actual optional windows, redraw only changed cells. Implement mutation masks from T13. If graph has no spare art region, enhance existing geometry without covering essential labels rather than adding a permanent overlay.
- [x] **Step 4: Green** `pixel_ui`, `pixel_feedback`, `ui`, `be_ui`, `vary`, `master_fx`, `cue`, both-build upstream UI. Inspect native-size screenshots for each of the ten rows, same screenshot evidence for FULL/REDUCED/OFF where relevant. Commit `feat(ui): integrate musical pixel motion across rhythm and performance views`.

### T16 - All sound, modulation and arrangement views (same PF03 PR)

**Files:** `ui_draw.c`, `pixel_ui.c`, `tests/grind/test_pixel_ui.c`, `tests/ui_test.c`, `tests/sim_test.c`.

- [x] **Step 1: Write failing tests for remaining views.**

| View / source anchor | Trigger fixture | Assertion |
|---|---|---|
| SOUND / MODEL / LAYER existing model graph | turn real TUNE/DECAY or sample layer parameter, then sound hit | Wave Motion in graph; displayed numerical parameter remains accurate; no new model/param ID |
| FX / FILTER / INSERT / SLICER / RESON / sends and shared effects | change actual value or LFO modulation | Energy Flow follows existing state; stopped/unavailable state neutral; no FFT/DSP recomputation |
| LFO / DEST | existing real phase advances / destination changes | Phase Motion reuses existing trail/phase state; off LFO not shown active |
| SONG / chain graph | actual row/step progresses using existing SONG test | Section Flow highlights actual active row; STOP clears animation; queued next row not marked active |

Check mandatory numeric display, popup/NAME/preset list, MUTE/REC/CPU/SAFE START visibility. `GRIND_NATIVE=0` same existing output. Verify optional shape appears/disappears using actual different parameters/states, unchanged musical state when merely drawing. Test unavailable FX or empty song, muted track, zero length.
- [x] **Step 2: Red** `pixel_ui` / `ui`; expected FAIL for missing targeted effect.
- [x] **Step 3: Implement through existing graph rendering.** Use real graph functions identified in T02 (`GR_MODEL`, `GR_LAYER`, `GR_FILTER`, `GR_INSERT`, `GR_SLCR`, `GR_RESON`, `GR_FX`, `GR_DLY`, `GR_REV`, `GR_CHO`, `GR_LFO`, `GR_LDEST`, `GR_SONG`). Reuse existing parameter-derived curves and state, no FFT or audio-buffer copying. A small motion accent should follow existing envelope/filter/phase instead of generating an unrelated waveform. SONG uses actual `chain`/row data, not a second sequencer. All optional regions clipped, budgeted, restored through existing damage mechanism. OFF retains functional wave/graph/step/row rendering. No changes to FX DSP, LFO destinations, project formats, track voice logic.
- [x] **Step 4: Green** `pixel_ui`, `ui`, `master_fx`, `all`, both-build UI/boot/editor and simulator host fixture. Inspect screenshots of representative SOUND, FX, LFO, SONG. Commit `feat(ui): integrate pixel motion into sound modulation and arrangement`.

### T17 - PF03 integration audit: all views, no split delivery

**Files:** `docs/grind/live-pages.md`, `docs/grind/pixel-forge-acceptance.md` (initial in-progress coverage table), `tests/grind/test_pixel_ui.c`, `tests/grind/test_pixel_feedback.c` only for found gaps.

- [x] **Step 1: Create coverage matrix** for every design section 7 row (15 including Navigation): code anchor, actual feature, fixture/test function, observed exit code, quality tests, screenshot paths, RAM/CPU effect if measured. Mark missing test case as unverified, implement only the missing assertion/behavior as part of this PR, not postpone an approved view.
- [x] **Step 2: Regression runs** `sh tests/run_grind_tests.sh all`, `python tests/grind/test_edit_sites.py`, both-build upstream UI/boot/editor, `bash tools/grind/run_ci.sh host-core`, applicable existing native and WASM lanes. Confirm popup repaint equality and exact protected UI pixels across page transitions; test rapid navigation. Do not write an extra global gate.
- [x] **Step 3: Compare target resource artifact** with PF00/PF02. Report delta in App RAM and all existing resources. If exceeding hard limit stop. Use the existing performance/host diagnostics as evidence, not substitute device measurements. Update report and page docs with implemented behavior only.
- [x] **Step 4: Commit** `docs(grind): record unified pixel motion coverage`. PF03 PR includes T13-T17 together, not a separate phase for sound views.

**PF03 completion:** all 15 approved integration areas covered within one package; no false mutation feedback, no duplicate consumers of musical data, no global release-gate changes.

---

## PF04 - BLAST IGNITION Evolution

### T18 - One-second deterministic sampler and lifecycle

**Files:** `firmware/src/grind/boot_anim.h`, `boot_anim.c`, `tests/grind/test_boot_anim.c`.

- [x] **Step 1: Update independent timing oracle first.** Preserve `GM_BOOT_OFF/PENDING/ACTIVE/DONE` semantics and original static WAKE. Use moving phases: core wake 0..199, ignition 200..449, fracture 450..749, ready 750..999, finished >=1000. Keep existing enum meanings for legacy tests when possible: e.g. `GM_BOOT_IGNITION` spans initial 0..449 and extra `subphase` encoded in frame fields, `GM_BOOT_ATTACK` 450..749, `GM_BOOT_READY` 750..999. If adding a phase is clearer, append a new internal enum without reordering old enum values; update all consumers. Declare concrete new sampler mapping in tests before implementation:

```c
/* Use existing phase IDs, explicit reveal/cursor/impact mapping. */
static const uint32_t phase_rows[][2] = {
    {0,GM_BOOT_IGNITION},{199,GM_BOOT_IGNITION},
    {200,GM_BOOT_IGNITION},{449,GM_BOOT_IGNITION},
    {450,GM_BOOT_ATTACK},{749,GM_BOOT_ATTACK},
    {750,GM_BOOT_READY},{999,GM_BOOT_READY},
    {1000,GM_BOOT_FINISHED},{UINT32_MAX,GM_BOOT_FINISHED}
};
```

In addition to phases, assert meaningful frame fields at boundaries: `revealed = 16*t/200` (0..15) for 0..199, `revealed=16,cursor=16*(t-200)/250` for 200..449; ATTACK cursor `16*(t-450)/300`, impact bins split at t=600; READY final reveal, cursor `GM_BOOT_NO_COLUMN`. Use `impact=0` for initial core, `impact=1` for ignition expansion, attack impacts 1/2. Frame key must distinguish any visible change, incl new visual seed if relevant; no animation frame outside documented bounds. Verify repeated/reverse sampling and elapsed wrap. Update lifecycle wrap test to elapsed 999/1000; e.g. start `UINT32_MAX-100`, now 898 -> elapsed 999 active, 899 -> 1000 done. Cancellation remains terminal. Existing blocked pending, skip past end, no rearm tests retained.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh boot_anim`; expected phase/deadline mismatches against 400 ms version.
- [x] **Step 3: Implement sampler and constant.** `GM_BOOT_DURATION_MS 1000u`. Piecewise integer formulas as in test, bounded 0..16. Preserve `gm_boot_step`, `gm_boot_cancel` semantics and wrap-safe unsigned delta; no new clock or blocking. Ensure frame-key bit layout accounts for new phase/impact states; if seed constant per session not part of frame key, reset previous-valid when seed changes. `gm_boot_sample(UINT32_MAX)` finished. Add only compact deterministic phase data required for render.
- [x] **Step 4: Green** `boot_anim`, portable WASM equivalent when available. Expected PASS all boundaries, repeated/reverse sampling and wrap. Commit `feat(grind): extend interruptible boot sampler to one second`.

### T19 - Generative boot rendering through the existing primitives

**Files:** `boot_draw.c`, `boot_ui.c`, `pixel_ui.c`/portable core if shared helper, `tests/grind/test_boot_draw.c`, `tests/ui_host.h`/`sim_host.h` only if necessary. No change to frozen startup initialization.

- [x] **Step 1: Write failing visual oracle for new presentation.** Existing `test_boot_draw.c` includes old 35-scene pixel oracle and 1,225 directed transitions, old 400 ms constants. Do not merely remove tests. Preserve exact static WAKE, legacy native0 title, theme-state invariance and final normal UI oracle. For changed moving artwork, define independent reference paint (direct full scene using proposed PF integer form/palette and exact boot sampler mapping), assert meaningful pixels at phase boundaries and GRIND READY text/geometry. Include cross-phase and skipped-frame transitions; `draw_changed(a,b)` framebuffer equals full-render of `b` for every tested directed pair. At equal frame key, no redundant transfer; all writes bounded. Test pattern independent of actual playing state, fixed seed reproducible; different visual seed yields changed geometry, not theme/music changes. Use host LCD counters as in existing test and compare transfer area versus PF00 old presentation and new bounded windows.
- [x] **Step 2: Red** `sh tests/run_grind_tests.sh boot_draw`; old pixel oracle fails new intended scenes, no new frame yet. Record explicit mismatches (expected design change vs actual safety regression).
- [x] **Step 3: Implement boot scenes with existing `gm_boot_draw_full`, `gm_boot_draw_changed` architecture.** Reuse PF shapes/palette in a reserved boot region with fixed INFERNO visual design, same seed for full/partial oracle of a session. SYSTEM WAKE static frame unchanged; moving 0-199 compact kernel, 200-449 expansion, 450-749 fracture, 750-999 readable brand READY. Use existing fonts, logo/geometry and canvas band rendering. No imported assets or new image buffer. Phase keys must drive correct change/skip; for changes that require cleanup repaint affected bounded region, not repeated full-screen clears. Do not stretch boot with artificial sleeps or a separate scheduler. Budget optional drawing, skip frames if behind. The existing final cleanup (`lcd_sync`, native force repaint) remains reliable and does not leave boot fragments. Boot does not depend on active GRIND config or audio availability. Preserve existing theme variables; color selection only local.
- [~] **Step 4: Green** `boot_draw`, `boot_anim` and screenshot inspection at 0, 199, 200, 449, 450, 749, 750, 999. Verify full vs incremental equality across nonconsecutive jumps and unchanged WAKE/legacy. Commit `feat(grind): render procedural PIXEL FORGE boot presentation`. *Done: tests green. Open: screenshot inspection at the eight times and the commit message of this step.*

### T20 - Boot interruption, recovery and preview compatibility

**Files:** `boot_ui.c`, `tests/grind/test_boot_ui.c`, `tests/boot_test.c`, `tests/editor_backup_test.c`, `tests/sim_boot_preview.mjs`, `tests/grind/browser_smoke.mjs`, simulator source only if actual preview time constant depends on 400, `docs/grind/acceptance.md`, `CHANGELOG.md`.

- [x] **Step 1: Audit all old duration assumptions.**

```sh
git grep -n -E 'GM_BOOT_DURATION_MS|400 ms|400u|399u|\?boot=1|boot_preview' -- firmware/src/grind tests web docs
```

Filter unrelated 400 values. Review `test_boot_ui.c` existing helpers and old natural-completion/PLAY-at-400/LOADED/overflow cases. Update only references that are specifically the BLAST IGNITION duration, not physical button hold/calibration timeouts.
- [x] **Step 2: Write failing tests for extended interruption.** At each new phase boundary 0/199/200/449/450/749/750/999 ms inject PLAY, EDIT, note, encoder, HOME tap/hold; verify same persistent outcome as normal non-boot fixture (`song.playing`, `ui.home`, selected page, note release), not transient `transport_req` consumed by frame. At 1000+ boot ended, no restart. SAFE START, calibration/persist note, UI_RESTORING, update hush and OTA/UBOOT continue to cancel or block via existing guard. Confirm original LOADED note gets full lifetime after natural/cancel paths; newer messages take priority. Test time wrap and skipped frame beyond deadline. Keep previous tests for stopped/absent/failed project, restore cancellation, no first-use delay. Simulator `?boot=1` must show intended scene without claiming true target timing.
- [x] **Step 3: Red** `boot_ui`, `boot_recovery`, `boot_restore`; expected FAIL on old assumptions or missing newly added boundary behaviors.
- [x] **Step 4: Implement minimum changes to lifecycle adapter and preview.** Preserve `gm_boot_ui_input` before normal input, `gm_boot_ui_blocked` and deferred LOADED handling, one-shot state and native final cleanup. If optional budget starved, skip/degrade boot art and preserve first input. Do not hide a dialog, delay `PLAY`, or change `main.c`/recovery. Fix simulator preview duration source to use same C sampler if already coupled; do not implement a separate JS animation. Update exact relevant time constants in fixtures/preview docs, including `tests/sim_boot_preview.mjs` and browser smoke if used. Do not alter installer/package metadata just for the preview.
- [x] **Step 5: Green** `boot_anim`, `boot_draw`, `boot_ui`, `boot_recovery`, `boot_restore`, `editor`; `node tests/sim_boot_preview.mjs` in supported built environment; both-build upstream tests. Run existing WASM+browser CI. Confirm GRIND-off original title and no new visible boot. Update `docs/grind/acceptance.md` with actual outcomes (separate hardware unknown) and CHANGELOG. Commit `test(grind): preserve startup and recovery contracts for generative boot` plus docs. *Done: all host suites, both-build upstream tests, `sim_test`, `sim_boot_preview.mjs`; WASM + browser smoke green in CI on `6b832c5` (reported by the user).*

**PF04 completion:** one-second nominal moving presentation; actual input always takes precedence, static SYSTEM WAKE and recovery behavior unchanged, no additional boot wait; measured duration depends on actual renderer and skipped frames, not a hardware claim until measured.

---

## PF05 - Integration, PF-Budgetkalibrierung und Evidenz

### T21 - Native / Host / WASM parity and legacy non-regression

**Files:** `tests/grind/test_pixel_core.c`, `test_pixel_motion.c`, `test_pixel_budget.c`, `tests/grind/test_pixel_ui.c`, `tests/grind/test_pixel_feedback.c`, `tests/sim_test.c`, `tests/grind/browser_smoke.mjs`, `docs/grind/pixel-forge-acceptance.md`. Change implementation only for demonstrated regressions; no extra framework or global gate.

- [x] **Step 1: Compare pure fixtures across targets.** Use explicit fixed-width values and stable byte/cell order (not struct padding). Make the portable pixel suites print a fixed image/scene-signature fixture for known seed, 8 forms, representative phases, 23 style entries and neutral. Test deterministic replay with same snapshot and seed; change seed and prove only the visual result changes. Run host and existing WASM core lanes and compare signatures exactly. Example future invocation inside the CI-supported environment: *Done: matrix digest `0x88e0c7ce` in `test_pixel_core`; host and WASM core lanes.*

```sh
sh tests/run_grind_tests.sh pixel_core
sh tests/run_grind_tests.sh pixel_motion
sh tests/run_grind_tests.sh pixel_budget
mkdir -p build/grind-wasm
docker run --rm -v "$PWD":/src -w /src -u "$(id -u):$(id -g)" \
  -e GRIND_WASM=1 -e EM_CACHE=/src/build/grind-wasm/emcache \
  emscripten/emsdk:6.0.11 sh tests/run_grind_tests.sh all
```

Expected: each applicable portable suite exits 0 and fixture signatures agree exactly. If compiler/simulator dependency unavailable, mark the lane unverified/blocked and use existing CI. No claimed native pixel equality from comparing two host builds.
- [ ] **Step 2: Extend native/simulator fixture with state parity cases.** Same musical inputs, style commit/cancel/undo, quality OFF/REDUCED/FULL, temporary menu, manual pad audition, muted track and page transitions. Compare snapshot fields and completed visual scene hash for same seed/phase, not differing real-time window schedules. Verify no render call writes musical parameters, pattern, settings, random state or recording ownership unexpectedly. Under `GRIND_NATIVE=0`, expected original page count, no MOTION menu or PF graph, original boot and normal recording/legacy behavior. Build the actual simulator for each variant and smoke it immediately after its build (existing runner already handles order):

```sh
bash tools/grind/run_ci.sh wasm
```

Expected: both simulator previews and applicable browser smoke/editor/web tests PASS; browser unavailable is BLOCKED, never PASS. `?boot=1` is scene preview, not measured hardware startup time. Exercise all pages in the real WASM renderer, not a parallel JavaScript visualization. Ensure keyboard/panel events, page navigation, restored view and browser reload reset profile as expected.
- [x] **Step 3: Verify audio and legacy behavior.** With identical kits, seeds, sequences and input events, compare existing host audio/hash fixtures and golden vectors before/after. For PF-native current build, vary only profile/visual seed while replaying identical input fixture, compare step/config state and sample output using existing render harness; compare without the intentional panel audition scenario as its routing deliberately differs inside new page. Check performance actions still have old semantics. For native0, compare target artifacts against both the retained RO00/B0 reference and the reproducible PF00 build with identical vendor/tool versions, flags, metadata and build timestamp constraints. A PF00 match alone must not hide a regression introduced during RO. Run `sha256sum` on both `felucca.bin` and loader image and compare actual hashes; do not normalize away functional differences. If reproducible byte comparison not possible, record exactly why and what audio/UI/section evidence was achieved. Do not equate host-only regression pass with byte-identical target binary proof. *Done: GRIND_NATIVE=0 `felucca.bin` and `ota.bin` byte-identical to B0 in CI run 46641796226 (job Native0 image identity); PF-native audio identity by the existing `audio_identity` test.*
- [~] **Step 4: Red/green any discovered regression.** Create the narrowest fixture that fails on actual behavior, make minimal correction and rerun the failing suite plus adjacent cases. Do not delete/loosen old baseline assertions to accommodate new visuals; for approved visual changes update independent oracle and preserve all invariants. Example negative probes: remove neutral fallback, allow stale commit note, bypass audition routing, return optional budget on blocked tick. Each corresponding test must fail. Restore probes before commit. *Two of four probes run (neutral fallback, blocked tick); stale commit note and audition routing not probed.*
- [x] **Step 5: Commit** `test(grind): verify pixel motion parity and legacy non-regression`.

### T22 - Quantify memory, LCD, audio headroom and responsiveness

**Files:** `docs/grind/pixel-forge-baseline.md`, `docs/grind/pixel-forge-acceptance.md`; only budget constants, `pixel_*` or affected renderer functions and their tests if evidence requires correction. No modifications to audio quality policy or frozen resources.

- [x] **Step 1: Build and collect the actual native artifact.** Existing Foundation native lane uses `GRIND_NATIVE=1`, pinned toolchain/SDK and existing `tools/grind/resource_report.py`. Download artifact from the exact resulting commit as in T01 or run in the configured native environment: *Done for `758e338` (CI run 46641796226); see the acceptance report.*

```sh
GRIND_NATIVE=1 FELUCCA_BLE=0 bash tools/grind/run_ci.sh native
```

Record exact SHA, `.data+.bss`, App RAM free, pool (including existing reserve/floor), flash, RAMTEXT, stack/ISR path evidence, target-image checksums, and actual PASS/BLOCKED/FAIL. Compare against PF00 and intermediate PF02/PF03/PF04 results. Keep separate columns for B0, B1, actual PF00 start and final PF commit: optimization delta, any upstream delta and PF growth are distinct; report the overall delta only in addition. Use the existing hard App RAM ceiling (98.304 B); if exceeded, stop per AGENTS and report measured total. Do not treat 512 B estimate as a new global gate or reduce voice cap/pool floor. If no target artifact, mark unavailable; do not derive target RAM from host `sizeof` alone.
- [x] **Step 2: Measure host drawing work under deterministic replay.** For each page and mode, run fixture with fixed input traces, record optional/mandatory pixels, actual windows, maximum optional area/update, skipped updates, popup and phase changes. Compare no-animation stable baseline vs FULL/REDUCED. A typical 32x32 transfer is theoretical ~1.36 ms at documented bandwidth, not measured draw time. Verify no optional transfer above granted budget in tests; normal static repair and mandatory display are separately accounted. Inspect that animation ticks do not force whole-graph transfer. Use screenshot/region equality at completed sweep and after interruption. Check visual continuity and reduce active ROI or update sparse tiles if full sweep is too slow. No claim of full-screen FPS from update cadence. *Done: `drawing_work_table`, 45 pages x 3 profiles, host counters.*
- [ ] **Step 3: Device measurements only if separately authorized.** Use matching firmware commit and test kit with existing device diagnostics. Normal non-BLE playback and identical timing: 90/180/300 BPM if supported by scenario; dense blast, 7/4, heavy FX, manual hits, rapid navigation/knob turns, MIDI/external clock, page transitions and modal events. Compare OFF, REDUCED, FULL, and PF00 baseline (same pattern, kit, transport, workload and run interval). Record measured audio-half maximum/percentile if available, `song.sheds` and `felucca_dbg.late` deltas, UI responsiveness, LCD draw durations and effective quality distribution. BENCH (separate workload, muted output/disabled shedding) can supplement measurements but does not replace normal PLAY stress tests. No new firmware is flashed by this plan; if not on device/authorized, mark real-hardware cases NOT MEASURED. Do not claim hardware qualification.
- [x] **Step 4: Adjust only evidence-backed knobs.** If UI latency or audio pressure increases, first shrink optional ROI/tile complexity, reduce optional rate, improve dirty-region handling or adjust hysteresis; do not change voice count, audio shed threshold, audio DSP or musical RNG. Add focused regression proving the fix and record prior/new values. Maintain FULL as requested default with automatic reduction, all three profiles, and all approved views. Re-run `pixel_budget`, `pixel_ui`, `pixel_feedback` and affected upstream tests. If an approved visual target is infeasible at existing limits, report the measured trade-off instead of silently removing a view or increasing resource limits. *No evidence called for a change; no constant touched.*
- [x] **Step 5: Commit** `perf(ui): calibrate optional pixel rendering against measured limits` only if code actually changed; otherwise `docs(grind): record pixel rendering and resource comparison`. Include evidence in acceptance report, not private logs/binary artifacts. *Documentation commit.*

### T23 - Regression matrix and existing Foundation CI

**Files:** `docs/grind/pixel-forge-acceptance.md`, relevant test files only if an actual uncovered case exists. No new global required job, no workflow-policy edits.

- [~] **Step 1: Run all applicable focused tests.** *Partly: grind suites, upstream tests both builds, edit-sites audit run locally; `run_drum_tests.sh`, `host-core`, `host-upstream`, `performance` lanes through CI (Performance: runner cancelled).*

```sh
python tools/build.py --gen-only
sh tests/run_grind_tests.sh all
python tests/grind/test_edit_sites.py
python tools/check_untouched.py --available-reference
```

Then run both-build upstream commands in section 2.2. Also `sh tests/run_drum_tests.sh` and `bash tools/grind/run_ci.sh host-core`, `host-upstream`, `performance` in supported environments. For all, record actual exit code/output and skipped/blocked cases. If Windows checkout causes documented CRLF golden failure, rerun with clean LF checkout rather than changing expected files.
- [~] **Step 2: Run existing Foundation workflow for final commit.** Confirm actual CI run matches current head and artifacts correspond to that head: *Run 46641796226 on `758e338`: gate success. The final head needs its own run.*

```sh
git rev-parse HEAD
gh run list --workflow grind.yml --commit "$(git rev-parse HEAD)" --limit 5
```

Inspect Host Core, Host Upstream, Performance, WASM and web, Native firmware and packages, license and existing Foundation gate. Do not mark optional diagnostic SKIP as a pass. Existing gate policy controls outcomes; no additional global gate. Use review findings (e.g. resource deltas, stale candidate, locked step) as scoped regression fixes.
- [x] **Step 3: Check actual diff scope.** *Done: diff-check clean, no frozen path, 69 files.*

```sh
git diff --check
git diff --stat origin/main...HEAD
git diff --name-only origin/main...HEAD
```

Use the PF branch's actual baseline (if upstream main advanced, compare against recorded merge-base and verify). No modifications in frozen paths, project/settings formats, core style IDs, existing golden pattern bytes or unrelated features. Check new `.c` units only included once, both UI harnesses linked, `GRIND_NATIVE=0` compile guards cover all PF symbols, native BLE/non-BLE conditions preserved. Confirm `tools/check_untouched.py` historical reference checks through actual native CI.
- [x] **Step 4: Complete acceptance table** AC01-AC13 with evidence: test function, command, exit result, exact head, CI link, actual measurements and unverified hardware. Each row says PASS, FAIL, BLOCKED or NOT MEASURED with reason; never self-certify. Ensure no additional release qualification beyond existing policy. Commit `test(grind): complete PIXEL FORGE regression evidence` only for actual evidence/tests added. *Done in `docs/grind/pixel-forge-acceptance.md`.*

### T24 - Documentation and handoff (no automatic merge/release/flash)

**Files:** `README.md`, `CHANGELOG.md`, `docs/grind/live-pages.md`, `docs/grind/pixel-forge-baseline.md`, `docs/grind/pixel-forge-acceptance.md`, `docs/grind/acceptance.md`, `docs/manual/03-panel.md`, `docs/manual/13-settings.md`, `docs/SIMULATOR.md`. Update additional German/English manuals or playbook sources only if their actual tracked content documents the changed pages/boot/menu; do not fabricate generated PDFs or images.

- [x] **Step 1: Audit stale references.** *Done for README, CHANGELOG, live-pages, simulator, DE manual startup line; generated PDFs untouched.*

```sh
git grep -n -E '3/8|8/8|six GRIND|six pages|400 ms|400-ms|BLAST IGNITION|GRIND pages|MOTION' -- README.md CHANGELOG.md docs web tests
```

Distinguish historical notes (preserve chronology and old evidence) from current feature description. Update GRIND 9/9 navigation, fully automatic visualizer, pad-audition semantics, transient profile (FULL default, adaptive downgrade, no saved settings), all-view effects, updated boot duration and skip behavior. Mark features implemented on the actual commit only; do not present old Preview package as containing unshipped changes. Explain that TMBR effect depends on a real supported commit, not a newly added sound engine. If installation/recovery notes exist, retain explicit hardware-unqualified status where appropriate.
- [x] **Step 2: Add concrete manual walkthroughs:** (a) ARP/SELECT to PIXEL FORGE, PLAY and style changes via existing pages; (b) STOP, manual hit reaction, no hidden recording in visualizer; (c) HOME hold -> MOTION -> OFF/REDUCED/FULL, profile resets on power cycle; (d) style preview vs active visualization; (e) mutation highlights and KEEP/LOCKS; (f) skip new boot on first key/encoder. Explain automatic quality reductions and that OFF preserves functional indicators. Keep fixed UI labels in English, explanatory text per existing manual language. *Done in `docs/grind/live-pages.md` (English); no German walkthrough added.*
- [x] **Step 3: Final evidence report and handoff.** Include exact B0/B1/PF00/head SHA, per-PR changes, optimization results, measured App RAM/current reserve, additional PF cost and all separate resource deltas if available, test summary with link to actual CI run, LCD budget and measured or explicitly unmeasured hardware responsiveness, remaining limitations. Explicit statement: target hardware compatibility not established unless device evidence actually exists. Record any intentionally deferred details and why, without deferring approved views silently. *Done: "Handoff" in `pixel-forge-acceptance.md`.*
- [x] **Step 4: Verify docs against actual code and run doc/diff checks.** Confirm no screenshot path points to absent file, no old page count in current instructions, no false claim of persisted settings or hardware-ready release. `git diff --check`. Run relevant existing tests for changed documentation-linked features if code changed during review. Commit `docs(grind): document PIXEL FORGE and measured integration status`. *`git diff --check` clean; no code changed in this step.*
- [~] **Step 5: Prepare PR for review.** Confirm branch base with `gh pr view <pr-number> --json baseRefName,headRefName,headRefOid` after opening an authorized PR; compare headRefOid to tested SHA. Provide scope, tests, resource comparison and unmeasured items. No merge, release, upload to installer or device write without explicit separate instruction. *PR #49 exists (base `main`, open); its description was not refreshed; nothing merged, released or flashed.*

**PF05 completion:** testable, documented, integrated PIXEL FORGE source with observed existing CI outcomes and clearly stated limits. This is not a new global gate or an automatic hardware-ready release.

---

## 3. Decision-to-task traceability (Q1-Q35)

| Decisions | Implementing tasks |
|---|---|
| Q1, Q5, Q7, Q13: UI, navigation, responsiveness | RO00-RO06 as prerequisite; T02-T03, T09-T12, T14-T17, T22 |
| Q2-Q4, Q6, Q8: specialized instrument, workflow, rhythm/sound balance, existing architecture | T04-T06, T08, T15-T16, T21, T24 |
| Q9-Q11, Q16-Q20: visual identity, all-view motion, musical sync, generative art and separate RNG | T04-T06, T08, T11, T14-T16, T21 |
| Q12, Q15, Q29-Q30, Q32: adaptive OFF/REDUCED/FULL and session menu | T03, T07, T10-T12, T14, T22 |
| Q14, Q23, Q33: active origin, effective mutation and protected steps | T08, T13, T15, T21 |
| Q21, Q34: generative startup around 1 second | T18-T20 |
| Q22, Q24-Q25, Q31: ARP page, quiet idle, automatic control, safe audition | T06, T08-T12, T21 |
| Q26: single Bayer dissolve | T14 |
| Q27: no persistence | T10, T21 |
| Q28: core -> visualizer -> unified motion -> boot | PF01-PF04 unchanged; RO00-RO06 precede PF00 |
| Q35: all views in same phase | PF03 T13-T17 |

## 4. Acceptance evidence matrix (record in PF05)

| AC | Tests / direct evidence | Tasks |
|---|---|---|
| AC01 | `pixel_core`, `pixel_motion`, sanitizer, explicit mapping, fixed signatures | T04-T06, T21 |
| AC02 | seed isolation + existing `rng`/`golden` + identical render fixture | T06-T07, T21 |
| AC03 | actual commit/cancel/known/unknown/undo cases, MATH and preview | T08, T13, T21 |
| AC04 | armed pad audition, controls, page count and legacy no-op | T09, T21 |
| AC05 | menu, no persistence, budget/hysteresis/blocked state | T07, T10-T12, T22 |
| AC06 | shared peak consumer and MUTE/zero/stale cases | T08, T15 |
| AC07 | layer-specific actual commit, stale undo and KEEP regression | T13, T15 |
| AC08 | all 15 page/transition rows, screenshots and popup equality | T14-T17 |
| AC09 | `boot_anim`, `boot_draw`, `boot_ui`, `boot_recovery`, `boot_restore`, browser preview | T18-T20 |
| AC10 | both-build host/UI plus reproducible native0 comparison retained from B0 | RO00, RO05-RO06; T01, T09-T10, T21, T23 |
| AC11 | actual resource artifacts, `test_edit_sites.py`, frozen audit, existing CI | RO00, RO05-RO06; T01, T12, T17, T22-T23 |
| AC12 | portable signatures, native/host/WASM simulator, browser smoke | T21, T23 |
| AC13 | actual LCD window/pixel count; separate RO/PF device audio/latency comparisons if authorized | RO03, RO05-RO06; T03, T11-T12, T22 |

## 5. Risk register and fallback rules

| Risk | Required mitigation in this plan | Fallback if evidence insufficient |
|---|---|---|
| Full-screen LCD redraw slows input | Mandatory UI first; bounded optional dirty windows, skip/reduce | Smaller art region, sparse accents, report measured cadence |
| Armed REC writes during visualizer | Explicit panel audition route, held KEYS and note releases tested | Keep pure visualizer non-editing; stop and report if safe ownership cannot be achieved |
| Competing peak consumers | One sample/consumer per visible tick | Reuse current meter source, never add second destructive read |
| Stale mutation or style | Commit/revision/undo identity, actual known origin | Neutral/track-level status instead of guessed step/layer pulse |
| Menu overflow/persistence | 12-row viewport, transient RAM-only profile | Preserve existing menu navigation/settings format |
| Adaptive quality flaps | Hysteresis, monotone unsigned time, max requested | More conservative budget based on real measurements |
| RAM overhead | RO00/B0 and RO06/B1 evidence; measure PF growth; no full buffers | No assumed KiB gain; stop on existing hard limit; never lower pool/voice cap |
| Cache lifetime regression | Preserve active/parked/restore owners, Song references, capacities and interrupted saves | Keep existing cache if equivalence is not proven |
| Compact voice aliasing | Explicit decoder/allocator contracts, no smaller-object casts, independent preview state | Retain full state where necessary; measure net gain |
| Idle shortcut changes sound | Tail, feedback, phase, modulation and wake-up equivalence | Do not skip the processing path |
| Native0 regression hidden by new baseline | Retain B0 through RO and PF; compare again at PF05 | Fix or remove offending optimization before adopting B1 |
| Boot masks first action or update | Existing Cancel/LOADED/SAFE START/OTA paths retained | Skip optional animation; normal UI takes priority |
| Native0 regression | Build guards, existing baseline comparison, old UI tests | Fix exact regression; never redefine legacy expected output |
| Hardware unavailable | Record host/native CI results separately | Device rows NOT MEASURED; existing qualification policy unchanged |

## 6. Document review and execution handoff

This plan is prepared for sequential execution of RO00-RO06 followed by PF00-PF05 using the existing PR workflow. RO06 is a local prerequisite for PF00, not a new global release gate. It does not contain completed implementation work. The initial parameter values, module/API names, panel-audition detail and visual region geometry are design-level engineering decisions; verify them against the fresh base during PF00. Resource/throughput measurements are not yet performed in this planning session. Source-derived object sizes identify candidates only; no optimization, feature removal or firmware change has been performed by this document update. There are no additional global gates and no authorization to merge/release/flash. Follow existing repo rules and provide exact observations at review.

Recommended execution: **subagent-driven development** per task, bounded code review after each package, then existing CI and owner review before merging. Alternative: **inline execution** with explicit checkpoints using `executing-plans`. Do not start either until user requests implementation.
