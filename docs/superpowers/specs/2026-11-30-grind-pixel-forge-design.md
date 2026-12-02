# GRIND MACHINE: PIXEL FORGE

**Designspezifikation v1.1 | 30. November 2026 | FM-1 Edition**

> Controlled Chaos. Procedural Brutality. Musical Precision.

**Status:** Produkt- und Designentscheidungen Q1-Q35 vom Nutzer genehmigt. Die nachfolgenden technischen Detailfestlegungen konkretisieren diese Entscheidungen; Parameter mit dem Vermerk *Startwert* werden gegen die reale Zielhardware vermessen. Kein implementierter oder hardwarequalifizierter Funktionsstand, keine Freigabe zur Installation.

**Repository:** [DaFum/grind-machine](https://github.com/DaFum/grind-machine)  
**Referenz:** [`1c5ab570c88fbf9d39d86390710abcd3af20f2bd`](https://github.com/DaFum/grind-machine/commit/1c5ab570c88fbf9d39d86390710abcd3af20f2bd), Main, PR #47.  
**Ziel:** M-VAVE FM-1, LCD 240 x 240, nicht-BLE (`GRIND_NATIVE=1 FELUCCA_BLE=0`); bestehende andere Build-Konfigurationen nicht beschädigen.  
**Begleitplan:** [RO00-RO06 + PF00-PF05 Implementation Plan](../plans/2026-11-30-grind-pixel-forge-implementation.md).

## 0. Ressourcenoptimierung vor PIXEL FORGE

**Zusätzlicher Planungsauftrag vom 30. November 2026:** Vor PIXEL FORGE wird ein eigener Optimierungsabschnitt **RO00-RO06** durchgeführt. Er soll belegbar Ressourcen freigeben und unnötige Arbeit reduzieren. Erst sein dokumentierter Abschluss bildet die Grundlage für PF00. Die genehmigten PIXEL-FORGE-Entscheidungen Q1-Q35, die Pakete PF00-PF05 und die Abnahmekriterien AC01-AC13 bleiben erhalten.

### 0.1 Ziel, Reihenfolge und Umfang

Die erste Wahl sind **verhaltensgleiche Optimierungen**: kompaktere interne Zustände, nachweisbar sichere Wiederverwendung von Arbeitsspeicher sowie weniger unnötige DSP- und LCD-Arbeit. Bestehende musikalische Funktionen werden durch diese Planung nicht zur Entfernung freigegeben. Eine bewusste Funktionsreduktion wird in RO04 nur als gesonderte Produktoption mit gemessenem Nutzen und konkretem Verlust bewertet. Berührt eine spätere Auswahl genehmigte Q-/AC-Verträge oder PF03-Ansichten, muss vor ihrer Umsetzung eine ausdrückliche Designrevision auch die Folgeaufgaben und Abnahmekriterien anpassen; bis dahin gilt der vollständige bestehende Umfang.

| Paket | Geplantes Ergebnis |
|---|---|
| RO00 | Aktuellen Zielbuild und Ausgangszustand B0 erfassen; Speicherregionen, Symbolgrößen, Audio-/UI-Kosten und Referenztests getrennt dokumentieren. |
| RO01 | Sample-Layer-Voices und Offline-Klangvorschau auf unnötig breite Zustände prüfen; belegbar sichere Kompaktierung bei gleichem Klang und Verhalten umsetzen. |
| RO02 | Konvertierungs-Scratch, Variations- und Lockbanken nach Besitz, Lebensdauer und gleichzeitiger Nutzung untersuchen; nur belegbar sichere Änderungen übernehmen. |
| RO03 | Wiederholte DSP-Berechnungen, wirkungslose Leerlaufarbeit und unnötige LCD-Transfers reduzieren, ohne Klangfahnen, Phase, Timing oder Bedienung zu ändern. |
| RO04 | Verbleibenden Bedarf bewerten; optionale Funktionsreduktionen einzeln entscheiden lassen, falls sie überhaupt erforderlich sind. Standardumfang bleibt bis zu einer ausdrücklichen Wahl erhalten. |
| RO05 | Vorher-/Nachher-Vergleich, Regressionen und bestehende Ressourcenprüfungen für den tatsächlich ausgewählten Umfang durchführen. |
| RO06 | Ergebnisstand B1 mit belegten Deltas, verbleibenden Reserven und offenen Messpunkten abschließen; Übergang zu PF00 dokumentieren. |

Ein geprüfter Kandidat darf mit begründetem Verzicht enden, wenn er keinen relevanten Nutzen bringt oder eine Schutzregel verletzt. Es gibt keine Pflicht, jede mögliche Umstrukturierung auszuführen oder Funktionen zu streichen. Ein Paket mit Änderungen bleibt unabhängig von PIXEL FORGE überprüfbar; grafische Neuerungen beginnen erst nach RO06.

### 0.2 Ressourcen getrennt bilanzieren

| Ressource | Bestehender Vertrag / Nachweis |
|---|---|
| App-RAM | `.data + .bss` maximal **98.304 B**; freie statische App-Bytes sind die Differenz zum gemessenen Zielbuild. |
| Pool | Eigener Bereich von **344.064 B** (`0x54000`), mit mindestens **8.192 B** freier Reserve. Freier Pool ist kein freies App-RAM. |
| Weitere Speicherbereiche | `.noinit`, `.ram_bss`, Flash, RAMTEXT und Stack separat ausweisen; buildabhängige Platzierung beachten. |
| Audio / Bedienung | Audio-Halbblockzeiten, Late-Halves, Voice-Sheds, Eingabeverhalten und LCD-Fläche/Fensterzahl getrennt vom Speichergewinn prüfen. |

Die Grenzen stammen aus [`resource_report.py` am Referenzcommit](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/tools/grind/resource_report.py). Die aktuelle freie App-RAM-Menge ist in dieser Planung **nicht gemessen**. Historische 95.160/98.304 B beziehungsweise daraus berechnete 3.144 B sind keine aktuelle Reserve. Es wird weder ein pauschaler Gewinn noch ein Ziel von 12-16 KiB freiem App-RAM zugesichert. Das spätere PIXEL-FORGE-Planungsziel von <=512 B zusätzlichem statischem Zustand bleibt davon getrennt.

### 0.3 Quellbelegte Prüfkandidaten, keine Einsparzusagen

Die folgenden Angaben beziehen sich auf den gepinnten Referenzstand, überwiegend `GRIND_NATIVE=1 FELUCCA_BLE=0`. Objektgrößen aus Deklarationen sind kein gemessenes Netto-Delta eines neuen Zielbuilds.

| Kandidat | Belegter Ansatzpunkt | Prüfung / Grenze |
|---|---|---|
| Sample-Layer | `track_t.lv[NDV]` verwendet vollständige `dvoice_t`-Zustände; 8 Tracks mit je 2 Layer-Voices | Eigenen kompakten Zustand prüfen; Decoder, Sample-Ende, Stealing und Declick müssen unverändert funktionieren. Keine kleinere Struktur auf `dvoice_t *` casten. |
| Offline-Klangvorschau | `vg_trk` ist ein vollständiger `track_t` in **`.pool`** | Vorschau-Kontext kompakt halten; sie kann vom Audio-ISR unterbrochen werden und benötigt unabhängigen Zustand. Keine App-RAM-Ersparnis aus diesem Pool-Objekt ableiten. |
| Altformat-Konvertierung | `proj_old` hat am Referenzstand 3.840 B Nutzgröße | Exklusive Lebensdauer mit anderem Scratch prüfen; alle unterstützten alten Projekte weiterhin laden. Nicht lediglich auf den Stack verschieben. |
| Variationen | `var_buf[2]`: 2 x 3.584 B = 7.168 B; im Plain-Build `.bss`, bei BLE `.ram_bss` | Aktive Bank und Park-/Stagingbank schützen unterschiedliche Zustände. Ungespeicherte Änderungen, Cue, Paste und Kapazität erhalten. |
| MOTION / Parameter-Locks | `lk_slot[4]` in `project.c`: 4 x 3.208 B = 12.832 B; zusätzlich aktive `mo.b` | Song referenziert Slotbanken direkt. Kein einfaches Löschen vermeintlich doppelter Kopien; nicht mit BRUTAL-EVOLUTION-Layer-Locks verwechseln. |
| SAMPLE PING-PONG | `smpl_loop_t` ist Teil von `dm_state_t`; `hh_t` ist nach üblichem 32-Bit-Layout größer | Weglassen von PING-PONG verspricht keine kleinere Union. Ziel-Layout zuerst prüfen. |
| USB 10 CH | `ua8_ring` belegt im Plain-Build 10.240 B Pool; zusätzlich existieren App-Puffer | Nur optionale Stereo-only-Produktvariante nach ausdrücklicher Wahl; Firmware-Fork, MIDI, CDC, Stereo-Audio und Recovery separat prüfen. |

Quellen: [`core.h`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/core.h), [`dm_state.h`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/dm_state.h), [`dm_dsp.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/dm_dsp.c), [`project.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/project.c), [`varpack.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/varpack.c), [`lockbank.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/lockbank.c), [`motion.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/motion.c), [`usb_app8.c`](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/usb_app8.c).

### 0.4 Schutzregeln und Übergang zu PIXEL FORGE

- Voice-Cap, Klang einschließlich Tails, Sample-Funktionen, Timing, musikalischer RNG, Undo, KEEP, Locks, Song/Cue, Projektkapazitäten, Backup/Restore, SAFE START und Update-Fähigkeit erhalten.
- Bestehende IDs, Dateiformate und Protokolle nicht neu definieren. `GRIND_NATIVE=0` bleibt bit-identisch; Originalreferenzen aus B0 bis zum Abschluss von PF05 aufbewahren. Frozen-Pfade und vorhandene Ressourcenprüfungen gelten auch für RO.
- Speicher nicht bloß in einen anderen knappen Bereich verschieben und als Gesamtgewinn verbuchen. Mehr Stack, neue Metadaten oder zusätzliche ISR-Arbeit in der Bilanz mitrechnen.
- RO06 setzt nachvollziehbare native Ressourcenbelege und die erforderlichen Regressionen für den ausgewählten Umfang voraus. Fehlende Evidenz wird als BLOCKED beziehungsweise NOT MEASURED geführt. Ein Kandidat ohne tragfähigen Nachweis wird nicht übernommen.
- **RO06 ist eine lokale Projektabhängigkeit vor PF00**, kein neuer globaler Foundation-/Alpha-/Release-Gate. Fehlende Gerätemessungen bleiben separat offen und werden nicht als Hardwarequalifikation ausgegeben.
- Drei Bezüge erhalten: **B0 vor Optimierung**, **B1 nach Optimierung**, **PF-Endstand**. PF00 prüft B1 und ergänzt seine UI-spezifische Baseline. Hat sich `main` seit B1 relevant geändert, die betroffenen Nachweise aktualisieren.

## 1. Produktziel und Umfang

GRIND MACHINE ist ein spezialisierter Extreme-Metal-Drumcomputer. Er verbindet authentische rhythmische Grundlagen mit bewusst übermenschlichen, maschinellen Eskalationsmöglichkeiten. Der primäre Workflow lautet **Generate -> Edit -> Evolve**. Rhythmus und aggressives Sounddesign sind gleichrangig; Live-Performance bleibt eine wichtige Funktion, ist jedoch nicht der alleinige Produktzweck.

PIXEL FORGE macht musikalische Zustände sichtbar: prozedural erzeugte geometrische Pixelmuster, stilabhängige dynamische Farbpaletten und rhythmisch reaktive Bewegungen. Die bestehende Hortator/Felucca-Architektur bleibt das Fundament. Das Feature soll Navigation, Feedback und visuelle Identität verbessern, ohne einen neuen musikalischen Workflow, eine zweite Audio-Engine oder einen generischen Grafikbaukasten einzuführen.

### 1.1 Anforderungen und Nicht-Ziele

- Eigenständige, automatisch reagierende Visualizer-Seite in der GRIND-Familie und musikalisch sinnvolle Animationen in allen relevanten Ansichten.
- Brutalistische Industrial-Ästhetik: harte geometrische Formen, Pixelraster, gezielte Farbdynamik, klare Typografie und konsistente Statuszeichen.
- Gemeinsame Animationssprache: vorhandenen Bayer-Dissolve wiederverwenden; keine zufällige Auswahl konkurrierender Seitenübergänge.
- FULL als temporärer Startzustand, REDUCED und OFF im Systemmenü; effektive Qualität ist adaptiv. Keine Persistenz, keine Visual-Presets, keine visuellen Knob-Parameter auf der Visualizer-Seite.
- Generative Erweiterung von BLAST IGNITION auf rund 1.000 ms unter Erhalt des bisherigen nichtblockierenden Startvertrags.
- Kein Austausch des Sequencers, keine neuen Styles oder Klangmodelle, kein Vorziehen von noch nicht implementiertem DNA/TIMBRE, keine neuen MIDI-/USB-Protokolle, keine Web-only Animation als Ersatz für native Darstellung.
- Keine Änderung globaler Release-Gates, kein automatisches Flashen, kein automatisches Merge oder Release. Native Ressourcenlimits, Frozen-Code-Vertrag und Legacy-Kompatibilität gelten weiter.

## 2. Belegter Ist-Stand

| Gegenstand | Befund am Referenzstand | Folgerung |
|---|---|---|
| Display / Renderer | `ui_draw.c`: 240 x 240; Teilfenster mittels `rg_plan`, `rg_add`, `rg_win`, `cv_begin_win`, `cv_blit`; vorhandener Canvas in Bändern | Vorhandene Zeichenprimitiven und Damage-/Popup-Mechanik benutzen; kein zusätzlicher Vollbildpuffer. |
| LCD | Kommentar `ui_draw.c:24-26`: ca. 1,33 us/Pixel bei 12 MHz, ca. 77 ms pro Vollbild | Übertragene Fläche und Fensterzahl sind ebenso wichtig wie Rechenaufwand. |
| GRIND | `pages.c`: 2 GRIDS- plus 6 GRIND-Seiten; Generate, Feel, Protect, LIVE, Browse, LOCKS | Neue PIXEL-FORGE-Seite als 9/9; vorhandene Reihenfolge bleibt. |
| Motion | Playhead-Trail, Rollenfarben `C_ROLE`, `gx_page`/`gx_trans`, 4x4-Bayer-Maske mit 7 Schritten | Ausbauen statt duplizieren; bestehende Statusfarben bleiben. |
| PADS/TRACKS | `draw_mix`/`draw_pads` entnehmen `trk[k].peak` und setzen es zurück; meter falloff in `mx.meter[]` | Ein gemeinsamer Peak-Verbraucher für die jeweils sichtbare Ansicht; keine zweite konkurrierende Entnahme. |
| Aktiver Style | `gmrt.ctl.active_config`, `native_revision`, `active_revision`, `commits`; `be_cfg_known` kennzeichnet bekannte Generatorherkunft | Kein Visualizer-Style aus einem vorgemerkten Panelwert; MATH ist TECH/7-4, kein neuer Algorithmus. |
| Mutation | `be_commit_hook`, `be_post_commit`, `be_undo_hook`; BE-Layer `BE_RHY`, `BE_TIME`, `BE_TMBR` | Nur erfolgreich publizierte Veränderung visualisieren; Layer-Rezeptzuordnung und Undo erhalten. |
| Last | `audio.c`: `song.cpu_q8` (geglättete Q8-Last), `song.sheds`, native Diagnostik `felucca_dbg.late` / `last_us`; Voice-Shed-Schwelle 85 % | Bestehende Audio-Strategie nicht ändern; UI begrenzen, vor und nach Überlast reagieren. |
| Boot | `GM_BOOT_DURATION_MS=400`, `gm_boot_step`, `gm_boot_ui_blocked`, `gm_boot_ui_input`; LOADED-Sonderfall | Dauer auf 1.000 ms, bestehende Zustandsmaschine und Cancel-Pfade erhalten. |
| RAM | `AGENTS.md`: historisch 95.160/98.304 B App-RAM; PADS-Plan nennt 95.696 B für einen späteren CI-Build | Beides historische Werte, keine neue Messung für `1c5ab57`; RO00 ermittelt B0, RO06 bestätigt B1, PF00 übernimmt die geprüfte Optimierungsbasis. |

Die ältere [Hardware-BENCH-Messung](../../PERFORMANCE.md) vom 08.10.2026 betrifft ein anderes Firmware-Image. Bei 44,1 kHz/256 Samples dauert ein Audio-Halbblock ca. 5,804 ms; dort löst >85 % Renderzeit Voice-Shedding aus. Sie begründet die Priorität von Audio, beweist aber keine Echtzeitfähigkeit der aktuellen GRIND-Preview.

## 3. Domänenbegriffe und Verantwortlichkeiten

| Begriff | Bedeutung |
|---|---|
| Active Pattern | Die tatsächlich in den nativen Tracks laufenden bzw. geladenen Steps und Timingwerte. |
| Active Origin | Die belegte GRIND-Generatorherkunft des Active Pattern; nicht das Versprechen, dass alle Steps seit Generierung unverändert sind. |
| Candidate | Ein noch nicht publiziertes GRIND-Ergebnis, dessen Vorschau auf eine Basisrevision bezogen ist. |
| Visual Snapshot | Konsistente, kleine Momentaufnahme des musikalischen Zustands für rein visuelle Auswertung. |
| Visual Seed | Von der Musik getrennte Startzahl für reproduzierbare geometrische Variation. |
| Formfamilie | Prozedural berechnete geometrische Klasse mit charakteristischer Bewegung. |
| Palette | Geordnete, begrenzte Menge visueller RGB565-Farben einer Stilfamilie. |
| Visualizer | Eigenständige, nicht editierende GRIND-Ansicht für generative Bilddarstellung. |
| Mutation Pulse | Kurzlebiges Feedback einer tatsächlich wirksamen publizierten Mutation. |
| Requested Profile | Vom Nutzer für die laufende Sitzung gewähltes maximales Motion-Profil. |
| Effective Profile | Unter Berücksichtigung von Last und Sicherheitszustand tatsächlich eingesetztes Profil. |
| Dirty Region | Bildschirmbereich, dessen bestehende Darstellung sich geändert hat oder wiederhergestellt werden muss. |

Die Musik bleibt Eigentum von Sequencer, Controller und BRUTAL EVOLUTION. PIXEL FORGE besitzt weder die Pattern-Daten noch eine Kopie des musikalischen Zustands zur Bearbeitung. Designregel: Eine Grafik darf einen musikalischen Zustand **abbilden**, niemals erzeugen, bestätigen oder verändern.

## 4. Architektur und Schnittstellen

```mermaid
flowchart TD
  A[Sequencer / Transport / Live Peaks] --> S[Visual Snapshot Adapter]
  B[GRIND active_config / known / revisions] --> S
  C[Committed mutation metadata] --> S
  S --> M[PIXEL FORGE Core: Form + Palette + Phase + Visual Seed]
  L[Existing audio load and display timings] --> P[Adaptive Resource Controller]
  P --> M
  M --> V[GRIND Visualizer]
  M --> U[Unified UI Motion]
  M --> I[BLAST IGNITION]
  V --> R[Existing region renderer / LCD]
  U --> R
  I --> R
```

### 4.1 Portable Core

Pure C99, ohne Firmware-Header, Heap, Float, trigonometric runtime calls, dynamische Assets oder Seiteneffekte auf die Musik. Bevorzugt eine kompakte Funktionssammlung in `firmware/src/grind/pixel.h`, `pixel_core.c`, `pixel_palette.c`, `pixel_motion.c`, `pixel_budget.c`; bei tatsächlichem Platzgewinn sind Zusammenfassungen zulässig. `pixel_ui.c` vermittelt die nativen Hooks. Native Einbindung unter `GRIND_NATIVE` gemäß Textual-Include-Architektur; die Host- und WASM-Varianten verwenden denselben Core.

Der Plan legt als logische Verträge `pf_snapshot`, `pf_motion`, `pf_budget`, `pf_scene` und `pf_rgb565` fest. Keine Wire- oder Flash-Strukturen. Byte-Anordnung für Debug-Hashes explizit festlegen, niemals C-Padding serialisieren. Der Core generiert pro logischer Zelle einen Palette-Index; die UI zeichnet Rechtecke in den vorhandenen Canvas. Farbe wird in Host-Ordnung berechnet, die vorhandenen `cv_*`-Primitiven erledigen die native Byte-Anordnung.

### 4.2 Snapshot und Thread-Grenzen

- Native UI liest in einem kurzen vorhandenen IRQ-Guard wenige Skalare: aktive Konfiguration, `be_cfg_known`, Revisionen, Transport, BPM, per-track Phase/Index und Peaks, CPU-Q8, Sheds. Keine Schleife über 512 Steps, keine Grafikarbeit, keine Formatierung und keine Allokation bei deaktivierten IRQs.
- `song.cpu_q8` entspricht 256 bei 100 %; auf >100 % nicht stillschweigend wrappen. `song.sheds` per unsigned Differenz oder Ungleichheit erkennen. Native Diagnosefelder nur lesen, wenn im entsprechenden Harness vorhanden; keine neuen Audio-ISR-Timer. Effektive Last ist keine Garantie gegen einzelne Spitzen.
- Für `trk[].peak` die vorhandene Consumer-Semantik bewahren: exakt eine Abfrage/Entnahme pro sichtbarem UI-Takt. TRACKS/PADS behalten Pegel, Falloff und MUTE-Regeln; Visualizer verwendet dieselbe Quelle. Keine Peak-Entnahme durch das Core-Sampling, keine Änderung am musikalischen Zufall. Stale Peaks nach Ansichtwechsel nicht als neue Treffer ausgeben. UI-Teildraws verwenden denselben eingefrorenen Samplewert, auch wenn Popup-Damage mehrere Fenster erzeugt.
- Per-track `seq_idx` und `seq_cnt` liefern Step-/Fortschrittsindikatoren; Peaks sind Audioenergie, **kein exakter Hit-Zähler**. Schnelle Ratchets werden als verdichtete Impulse dargestellt, nicht mit erfundenen Einzelhits. Manuelle Hits bei STOP erzeugen visuelles Feedback aus den Peaks; externe MIDI-Hits ebenso, wenn sie tatsächlich Klang auslösen. Kein zusätzlicher Hit-Ring im ISR.
- BPM aus laufendem Transport/Clock-Zustand, nicht aus dem historischen Generator-BPM der Konfiguration. Ungültige Längen (0) und unbekannte Style-IDs defensiv behandeln. Track-Rollen beziehen sich auf die GRIND-Rollen 1-8; manuell geladene andere Kits bleiben bedienbar.
- `be_cfg_known==0` bedeutet NEUTRAL. `be_cfg_known==1` erlaubt die Anzeige der Herkunft, nicht den Anspruch, manuelle Edits seien nie passiert. Visuelle Energie/Bewegung stammt immer aus den tatsächlichen laufenden Zuständen. Keine erneute Generatorausführung für die Animation.

### 4.3 Publikationsgrenze und Mutation

Der bestehende Controller ist die einzige Autorität für Publikation. `gm_runtime_commit()` konsumiert eine gültige Stage, kopiert aktuelle Steps ins bestehende Undo, publiziert die Stage, ruft die BE-Hooks und `gm_ctl_commit()` auf. Visual Feedback darf frühestens nach `be_post_commit()` als kurze Metadaten-Bestätigung sichtbar werden. Ein abgelehnter, ersetzter, gestoppter oder abgebrochener Request ist kein Commit.

**Implementierungsdetail:** Die kleinste nötige Metadaten-Quittung (Revision, Commit-Zähler, Request-Art, Track, Layer-Maske) wird atomar mit der vorhandenen Publikation bereitgestellt; keine zusätzliche Arbeit am Audiopfad außer wenigen begrenzten Metadaten-Schreibzugriffen innerhalb des bereits bestehenden Guards, falls sich die Daten nicht sicher aus vorhandenen Feldern gewinnen lassen. Kein Zeichnen, Vergleichen aller Steps oder RNG im Commit/ISR. Layer-Feedback nur für tatsächlich wirksame Layer (gegebenenfalls Vergleich der vorhandenen Recipe-Keys im UI). TMBR-only ist an diesem Stand noch nicht implementiert: kein vortäuschendes Feedback für eine abgelehnte TMBR-Anfrage.

Ein UI-Consumer darf die bestehende Undo-Kopie nur bei passender `native_revision`, `undo_id`, `undo_ok` und Commit-Identität als Vorher-Nachher-Basis verwenden. Pro Track bzw. kleinem Bank-Ausschnitt kurz unter Guard lesen, außerhalb des Guards vergleichen, anschließend die Identität erneut verifizieren. Bei Konflikt veralteten Effekt verwerfen und aktuellen Status darstellen. Kein neuer kompletter Pattern-Snapshot, kein Eingriff in Undo/Redo.

- Whole-pattern: Palette/Grundform wechselt erst nach Erfolg; eine Style-Vorschau darf einen eigenen Candidate-Style ausschließlich innerhalb der bestehenden Vorschau anzeigen.
- Layer-Commit: Herkunft und Style bleiben erhalten; RHY/TIME/TMBR werden anhand ihrer tatsächlichen Wirkung gekennzeichnet.
- UNDO/REDO: Ursprung aus aktuellem `active_config`/`be_cfg_known` nach Swap übernehmen; keine alte Commit-Animation wiederholen.
- Project-Load/Cue-Patternwechsel: neue Herkunft oder NEUTRAL; vorige Impulse verwerfen. Manuelle Edit-/KEEP-Revisionen invalidieren veraltete Highlight-Masken; KEEP allein ist keine neue Mutation.

### 4.4 Timing und Zufall

Zeitsteuerung aus bestehenden Transport-/UI-Momentaufnahmen, monotone Millisekunden-Differenzen als unsigned (`now - previous`); keine Warte-Schleifen, kein Frame-Backlog, keine Verzögerung von Eingaben. Musikalische Bewegungen folgen Transport und Hit-Energie, UI-Übergänge und Boot der UI-Zeit. Bei Clock-Verlust folgt die Anzeige dem tatsächlichen Transportzustand, sie simuliert keine weiterlaufende Musik.

Ein lokaler Visual-Hash/Seed mit eigener Namespace-Konstante und eigenem Zustand; kein `gm_random`, keine Verwendung/Veränderung der Playback-RNG-Folge. Der Seed wird aus einer visuellen Session-Identität (z. B. einmalig gelesene UI-Zeit plus separate Konstante) und bekannter Pattern-Herkunft abgeleitet. Feste Eingabefolge + Seed -> reproduzierbare Bildwerte in Host und WASM; ein anderer Boot-Seed darf andere Formen erzeugen. Das ist kein kryptografischer RNG.

Bei STOP: gedämpfte langsame Grundphase, manuelle Hit-Reaktion; bei PLAY: Phase aus musikalischem Fortschritt. Bei Wiedereinstieg aus OFF oder Popup wird die aktuelle Szene neu abgeleitet statt alte Frames nachzuholen.

## 5. Visuelle Spezifikation

### 5.1 Formbibliothek

Alle Formen arbeiten auf einem begrenzten, normierten logischen Zellraster (z. B. 16x16, Startwert; FULL und REDUCED unterscheiden Sampling und Pixelbudget). Koordinaten zentriert, ganzzahlige Abstands-/Modulo-/Bitoperationen. Palette-Index 0 ist Hintergrund, 1..5 sind Farbstufen; statische Text-/Warnfarben liegen außerhalb der Effektpalette. Begrenzte Variation bei Chaos, begrenzte Leuchtdichteänderung, keine schnellen großflächigen Blitzwechsel. Keine Partikel-Listen, kein unbeschränkter Fraktalrekursionsbaum.

| Familie | Geometrie / zeitliches Verhalten | Musikalischer Treiber |
|---|---|---|
| BLAST CORE | Radiale, quantisierte Ringe und Kern; energieabhängige Ringstärke | Kick/Snare, AGGR |
| FRACTURE | Diagonale, gespiegelte Splitter und Bruchlinien | Snare, MUT |
| CHAOS MATRIX | Gehashte Zellaktivierung und begrenzte Cluster | DENS, CHAOS, schnelle Hits |
| VOID RINGS | Quadratische oder rautenförmige Ringkonturen | Cymbal-Peaks, längere Perioden |
| MATH FRACTURE | Asymmetrische modulare Linien/Gruppen | Meter, Phasenverhältnisse, Technical/MATH |
| GLITCH FIELD | Blockweise, deterministisch wandernde Störmuster | CHAOS und Variation |
| DOOM PULSE | Langsame expandierende Druckfronten | Kick, Bassenergie, langsame Phase |
| SCAN FORGE | Gerichtete Balken, Pixelband und versetzte Linien | Toms, SINK/SWELL / Bewegung |

Ein Formalgorithmus darf mit Intensität, Phase, DENS und CHAOS variieren, bleibt jedoch mit derselben Stilfamilie wiedererkennbar. Anstatt numerische Chaos-Werte direkt als Modulo-Divisor zu verwenden, werden sichere begrenzte Intervalle definiert. Bei Nullenergie ist die Szene ruhiger, nicht undefiniert.

### 5.2 Paletten

Referenzfarben sRGB-Hex als Designvorgabe; Implementierung kompakte RGB565-Tabellen. Abgestufte Paletten erlauben Intensität durch Auswahl statt kostspieliger Alpha-Blends.

| Palette | Farben (dunkel -> hell) |
|---|---|
| INFERNO | `#A82828 #D83C28 #FB6030 #FF9E43 #FFE1A0` |
| BLOOD | `#9A2639 #C8344A #EC4058 #FB7181 #FFD0D0` |
| TOXIC | `#367E36 #58AC38 #85D938 #B5EF50 #ECFFC0` |
| IMPACT | `#925420 #C27B24 #EDA32C #FFD151 #FFF0AC` |
| CIRCUIT | `#1D688E #258EBC #27BAE4 #6CE6FA #CCFAFF` |
| VOID | `#6949A0 #865BCB #AB74F2 #D096FF #EFD7FF` |
| GLITCH | `#7751A6 #AC60D5 #ED88F7 #50E2F5 #CCF861` |
| NEUTRAL | `#526172 #748699 #9CABBC #C9D4DF #F3F7FF` |

Form und Palette werden getrennt von `settings.palette` und `C_ROLE` gewählt. PIXEL FORGE verwendet einen festen anthrazitfarbenen Hintergrund mit heller Schrift. Status- und Warnfarben in der nativen Kopf- und Fußzeile folgen dem System-Theme. Die Helligkeitsstufen der Formen ergeben sich aus ihrer Geometrie, der Phase und der Energie. GLITCH darf punktuell Cyan und Gelbgrün einsetzen.

### 5.3 Vollständige Style-Zuordnung (Startdesign)

| Core-ID / UI-Entry | Style | Form | Palette |
|---|---|---|---|
| 1 | TRAD | BLAST CORE | INFERNO |
| 2 | HAMR | BLAST CORE | INFERNO |
| 3 | BOMB | FRACTURE | INFERNO |
| 4 | GRAV | BLAST CORE | INFERNO |
| 5 | BLST | CHAOS MATRIX | TOXIC |
| 6 | DBET | SCAN FORGE | TOXIC |
| 7 | SKNK | CHAOS MATRIX | TOXIC |
| 8 | 2XBS | BLAST CORE | BLOOD |
| 9, normal | TECH | MATH FRACTURE | CIRCUIT |
| 10 | BRUT | FRACTURE | BLOOD |
| 11 | FSLO | VOID RINGS | IMPACT |
| 12 | ABRP | FRACTURE | IMPACT |
| 13 | STOP | SCAN FORGE | IMPACT |
| 14 | BRKD | FRACTURE | IMPACT |
| 15 | 2STP | SCAN FORGE | IMPACT |
| 16 | HALF | VOID RINGS | IMPACT |
| 17 | CHAO | GLITCH FIELD | GLITCH |
| 18 | INDU | SCAN FORGE | GLITCH |
| 19 | POLY | MATH FRACTURE | GLITCH |
| 20 | SLDG | DOOM PULSE | VOID |
| 21 | FUNR | VOID RINGS | VOID |
| 22 | STNR | DOOM PULSE | VOID |
| 9, Grid 7/4 (UI-Entry 23) | MATH | MATH FRACTURE | CIRCUIT |
| unbekannt / ungültig | MANUAL / UNKNOWN | VOID RINGS | VOID im Visualizer, NEUTRAL für Akzente anderer Seiten |

Core-IDs, gespeicherte Style-IDs und Golden-Vektoren bleiben unverändert. TECH und MATH nutzen dieselbe Formfamilie, aber MATH berücksichtigt das 3+2+2-Meter; der Label- und Phasenunterschied ist explizit. Neue Styles erhalten einen sicheren Neutral-Fallback statt eines Arrays außerhalb seiner Grenzen.

### 5.4 Mutation, KEEP und LOCKS

- RHY: kompakter Pixel-Burst in einer tatsächlich geänderten Step-Zelle/Trackzeile.
- TIME: versetzte Linie oder kurzer Phase-Shift; keine falsche Verschiebung des Playhead-Symbols.
- TMBR: Spectral-Morph-Kontur nur bei einem wirksamen Klanglayer-Commit; ist die Funktion im Build nicht verfügbar, bleibt die Anzeige des Locks funktional, aber ohne Erfolgspuls.
- Bei mehreren wirksamen Layern unabhängige Symbole im selben kleinen Bereich kombinieren, keine Vollbild-Layeranimation.
- Die tatsächlichen KEEP-Zellen, Layer-Locks und geänderten Steps sind sichtbar; LOCK und Highlight haben verschiedene Formen und/oder Labels. Blinkende Locks bedeuten keinen Zustandswechsel, wenn keiner stattfand.
- Startwert für kurzzeitige Mutation-Hervorhebung: 250 ms, an messbare Kosten und Lesbarkeit anpassen. OFF zeigt ausschließlich den normalen, statischen Zustand; REDUCED eine vereinfachte Hervorhebung.

## 6. Visualizer: Layout, Interaktion und Navigation

### 6.1 Layout-Vertrag

Eine eigene GRIND-Seite (`GR_PIXEL`, Arbeitsname) an das Ende der ARP-/GRIDS-Familie, nur in `GRIND_NATIVE=1`. Die bestehende 3/8-8/8-Seitennummerierung wird auf 3/9-9/9 erweitert; bestehende Reihenfolge unverändert. Keine neue globale Taste, keine Änderung des Panel-Layouts, keine zusätzlichen editierbaren IDs `GU_*`.

An die bestehende UI-Geometrie anpassen. Der folgende Aufriss ist ein Designziel, kein pixelgenauer Ersatz für die nativen `Y_*`-Konstanten:

```text
0   +----------------------------------+ 240
    | PIXEL FORGE             BPM / CPU |  Header (native)
    | BRUTAL / MATH / MANUAL            |  Herkunft / Zustand
    |                                  |
    |          [PIXEL FIELD]            |  reservierter Graphbereich
    |      prozedurale Form / Farbe      |  kein zus. Framebuffer
    |                                  |
    | K S H R C X T L   level/pulse     |  Trackzustand
    | PLAY / STOP  FULL>REDUCED   9/9   |  Status/Breadcrumb
240 +----------------------------------+
```

Die native Statusleiste bleibt außerhalb des Effekts. PIXEL FORGE nutzt die frei gewordene Reglerzeile und den Graphbereich für seinen Kopf, ein 160 × 128 Pixel großes Feld und acht Trackanzeigen. Der Kopf enthält Herkunft, Transport und Bewegungsprofil. Das Feld behält 16 × 16 logische Zellen. Pro LCD-Fenster gehen nur eine oder zwei benachbarte, geänderte Zellen zum Display. Beim Öffnen ordnet die gemeinsame 4 × 4 Bayer-Matrix den Aufbau der Grafik. Die statische Fläche wird beim Öffnen einmal aufgebaut und bei Popups über die vorhandenen Damage-Regionen repariert.

### 6.2 Bedienelemente

| Eingabe | Verhalten |
|---|---|
| ARP, SELECT | Bestehende Seitennavigation; Visualizer erreichbar und verlassbar. |
| HOME/andere Familientasten | Bestehende Navigation, keine verzögerte Reaktion wegen Animation. |
| PLAY | Normaler Transport, STOP/Start-Semantik unverändert. |
| MASTER | Bestehende Lautstärkesteuerung. |
| KNOB 1-4 | Keine Bearbeitung in der reinen Visualizer-Ansicht; bereits ausdrücklich geöffnete Performance-/Dialog-Kontexte behalten ihre Funktion. |
| PRESETS | In der reinen Visualizer-Ansicht konsumieren/ignorieren, kein verdeckter Preset-Load. |
| ALGORITHM | Darf die sichtbare Trackauswahl beibehalten bzw. wechseln, ohne Parameter zu verändern; keine neue Funktion. |
| Acht Drum-Keys | Explizites Pad-Audition: normaler Klang/Note-Off, keine versteckte Aufnahme, selbst wenn eine REC-Spur vorher bewaffnet war. |
| ENV/SCL/OCT | Kein verstecktes Step-, KEEP-, Lock-, Accent- oder chromatisches Recording. Kein Neuordnen der globalen Tastenfunktionen; der zuvor gewählte Modus außerhalb des Visualizers bleibt erhalten. |
| REC | Kein unsichtbares Arm/Step-Record auf dieser Seite. Zum Aufnehmen in TRACKS/SEQ navigieren. Bereits ausdrücklich gewählte externe MIDI-Aufnahmerouten bleiben bestehende Funktion, REC-Status muss sichtbar sein. |
| Gehaltenes FX/GLO/SAVE/SEQ | Bestehende explizite Performance-, Mute-, Cue- oder Tools-Kontexte haben Vorrang. Beim Rücksprung keine klemmenden Keys oder Encoder. |

**Aus Q31 abgeleitete Detailfestlegung:** Visualizer-Pad-Audition ist nicht recording. `seq.c:input_hit()` kann im Normalfall bei `song.rec` und PLAY Steps schreiben; ein bloßes leeres `page_desc` genügt deshalb nicht. Der Plan verwendet einen spezifischen, rein auditiven Panel-Modus (bestehende Key-Ownership-Pipeline; keine neue Audio-Engine), der nur den Recording-Anteil der physischen Pad-Route auslässt. Bereits gehaltene KEYS-Aufnahmephrasen dürfen beim Seitenwechsel nicht weiter TIEs schreiben. Releases müssen ihre bestehenden Note-Offs weiterhin ausführen. Kein globales Löschen von `song.rec`, kein Eingriff in externe MIDI-Aufnahme oder bewusst geöffnete musikalische Kontexte.

## 7. Unified UI Motion (eine gemeinsame Phase PF03)

Funktionale Animationen werden mit den vorhandenen Anzeigen kombiniert, nicht als zweite überlagernde UI. Alle folgenden Ansichten gehören zu derselben Entwicklungsphase; interne getrennte Commits zum Testen sind zulässig, keine Verschiebung von SOUND/FX/SONG in eine spätere optionale Roadmap.

| Ansicht | Neuer/erweiterter Effekt | Datengrundlage | Priorität / Region |
|---|---|---|---|
| HOME | Pulse Field als Rahmen-/Scope-Akzent | tatsächliche Scope-/Pegel-Energie | Status zuerst; kleine Scope-Region |
| TRACKS | Dynamic Peak | bestehender Meter und Track-Aktivität | bestehende Meterzelle, kein zweiter Consumer |
| PADS | Pixel Burst | derselbe Peak-Sample, MUTE | nicht über Trackname/MUTE; Pad-Akzentfenster |
| SEQUENCER (STEP/PATTERN) | Step Pulse | bestehende Step-/Playhead-Zustände | kleine Step-Zellen; Trail nicht doppeln |
| GENERATE | Shape Morph | nur aktives Pattern, vorliegende Commit-Identität | kleine dekorative Region / geänderte Steps |
| HUMAN/MUT | Mutation Pulse | akzeptierter MUT-Commit | Änderungsindikator, kein falsches Pulsieren |
| STYLE BROWSER | Preview Motion | gültiger angezeigter Candidate | nur Vorschau, kein globaler Style-Wechsel |
| KEEP | Pixel Highlight | realer KEEP-Toggle / Status | betroffene Zelle; geschützter Zustand lesbar |
| LOCKS | Layer Pulse | bestehende BE-Locks/Commit-Metadaten | einzelne Matrixzelle bzw. Trackzeile |
| SOUND (Model, Layer) | Wave Motion | dargestellte Hüllkurve/Parameter, tatsächlicher Peak | vorhandener Soundgraph; keine DSP-Analyse |
| FX (Filter, Sends, Insert, Slicer, Reson) | Energy Flow | tatsächliche Parameter/Modulation | kleiner Graphakzent; statische Werte bleiben |
| LFO / DEST | Phase Motion | reale LFO-Phase bzw. vorhandene Trail-Info | vorhandenen LFO-Graph nutzen |
| LIVE | Macro Pulse | aktuelle SINK/SWELL, akzeptierte CUT-Rückmeldung | Balken/Akzent; CUT nicht vortäuschen |
| SONG | Section Flow | existierender Chain-/Row-Fortschritt | aktive Zeile, kein unabhängiger Takt |
| NAVIGATION | Bayer-Dissolve | UI-Zeit/Seitenwechsel | Graphbereich, nicht Dialog/Status/Footer |

OFF deaktiviert optionale PIXEL-FORGE-Effekte; funktionale bestehende Anzeigen (Pegel, Steps, Scope soweit funktional, Playhead, Warnungen) bleiben. Die vorhandene GRIND-Dissolve-Animation wird von demselben Profil gesteuert. REDUCED verkürzt den Übergang (z. B. 2 Maskenstufen), FULL behält eine visuell charakteristische 4x4-Bayer-Sequenz; auf neuer Eingabe oder Modalzustand sofort finale normale Darstellung. Die statische Oberfläche bleibt unmittelbar bedienbar, auch wenn ein Effektframe ausfällt. Keine vollen Graphtransfers nur wegen eines Zeit-Ticks im `graph_signature()`.

## 8. Adaptive Qualitäts- und Ressourcenpolitik

| Merkmal | OFF | REDUCED | FULL |
|---|---|---|---|
| Normale UI / Status | ja | ja | ja |
| Procedural Art | aus, statischer Zustand | wenige Formen / gröbere Zellen | alle freigegebenen Formen, begrenzte Komplexität |
| Farbvariation | statisch | begrenzt | dynamisch innerhalb Palette |
| Optionales Hit-Feedback | aus | vereinfacht | voll im Budget |
| Dissolve | aus | kurz | adaptiv, bestehende Designsprache |
| Zeit-/Pixelbudget | keine optionalen Fenster | klein | größer, aber strikt begrenzt |

Requested Profile wird im RAM gehalten, FULL bei Power-on/Host-Cold-Reset, explizite Wahl über HOME-Hold-Menü (Zeile `MOTION`). `SELECT` wählt Zeile, KNOB 1 oder OCT+ setzt Profil nach bestehendem Menümuster; keine Speicherung. Effektives Profil kann den gewählten Wert nur absenken. OFF bleibt OFF. Ein normaler Projektwechsel oder TOOLS INIT ändert die Session-Wahl nicht; `RESET TO DEFAULT` setzt FULL als abgeleitete, konsistente Reset-Regel. Bestehende `settings_save()`-Aufrufe anderer Menüpunkte bleiben; Profil geht nicht in Settings-Serialisierung ein.

### 8.1 Initiale Budgetannahmen (keine neuen harten Release-Gates)

| Größe | Startwert / Strategie | Einordnung |
|---|---|---|
| LCD Pixeltransfer | 1,33 us/Pixel aus Quellkommentar | Theorie, zusätzliche Fenster-/CPU-Kosten messen |
| Optionales Renderfenster | 16 x 16 physische Pixel als Tile, maximal 256 px | Startwert, vorhandener Renderer |
| FULL | bis 4 optionale Tiles / Update, max. 1.024 px, nominal 15 Hz | Startwert, ca. 1,36 ms reine LCD-Daten pro Update |
| REDUCED | bis 1 Tile / Update, max. 256 px, nominal 6-8 Hz | Startwert, ca. 0,34 ms reine LCD-Daten |
| OFF | keine optionalen Tile-Transfers | funktionale Neuzeichnung ausgenommen |
| Lastreduktion | FULL->REDUCED ab ca. 70 % geglättet; Sheds / >=85 % -> OFF temporär | Startwert, nicht bestehender Audio-Shed-Schwellenwert ändern |
| Erholung | z. B. 2 s stabil unter 60 %, nur eine Stufe; bei >65 % nicht erholen | Startwert; Hysterese mit geräteeigenen Messwerten kalibrieren |
| Zusätzlicher statischer App-RAM | klein halten; Planungsziel <=512 B gesamt für Core/UI/Budget inkl. Puffer-Metadaten | **kein neues hartes Limit**, mit Map prüfen; bestehende Grenze 98.304 B ist verbindlich |

Ein Vollbild hat 57.600 Pixel; ein 240x120-Graph 28.800 Pixel (ca. 38,4 ms nur LCD-Daten). Dagegen beträgt der reine Transfer für 64x64 ca. 5,45 ms und für 32x32 ca. 1,36 ms. Ein einzelner Transfer kann Eingabereaktion beeinträchtigen, auch wenn Audiointerrupts präemptieren. Native UI-Messung muss dies erfassen.


Die genannten 15 bzw. 6-8 Hz sind optionale **Update-Takte**, keine garantierten vollständigen Bildraten. Eine 128x80-Fläche umfasst 40 Tiles; bei vier Tiles pro Update braucht ein Vollsweep zehn Updates. Für flüssige Bewegung deshalb kleinere aktive Formregionen und sparse Fenster einsetzen; Geometrie und Takt erst anhand der realen LCD-Kosten festlegen.

Die Parameter sind Vorschläge und dürfen in PF00/PF02 auf Grundlage des bestätigten RO06-Stands angepasst werden. Das <=512-B-Ziel beschreibt ausschließlich den zusätzlichen PIXEL-FORGE-Zustand, nicht den Optimierungsgewinn. Konservatives Verhalten, falls keine brauchbare Messung verfügbar ist: niedrige Zeichenbudgets, nicht behaupten, FULL sei auf Hardware qualifiziert. Keine Verringerung der Voice-Cap, Pool-Floor oder bereits vorhandenen Recovery-Margen zur Finanzierung.

### 8.2 Rendering und Zustandskonsistenz

Die bisherige Regionplanung kann eine Signatur vor dem eigentlichen Zeichnen aktualisieren. Ein budgetbedingt ausgelassenes Tile darf daher nicht als vollständig gerendert markiert werden. Normale UI-Regionen/Popup-Reparatur behalten ihre bestehenden Signaturen und laufen zuerst; optionale Animationen erhalten eine kleine eigene Sweep-/Tile-Identität. Pro Tile: aktive Szene und Clip bestimmen, nur bei ausreichendem Restbudget rendern, Signatur/Index erst nach erfolgreichem Transfer fortschreiben. Keine Änderung der gemeinsam genutzten `rg`-Daten mitten in einer anderen laufenden Regionsschleife.

Visuelle Phase für einen Sweep einfrieren; die nächste Szene erst am Sweep-Ende beginnen. Bei Eingabe, Popup, Seitenwechsel, Themewechsel oder gesunkener Qualität Rest-Sweep verwerfen, vorhandene Damage-/Force-Reparatur ausführen, aktuelle Szene neu starten. Keine alte Tile-Warteschlange nachspielen. Die visuellen Artefakte müssen bei FULL->OFF sofort aus dem jeweils sichtbaren Bereich entfernt werden; diese einmalige statische Reparatur ist keine optionale Animation und bleibt budgetiert in der normalen UI. Ein Vollbild-Framebuffer wäre 115.200 B bei RGB565 und ist ausgeschlossen.

Kontinuierliche Aktualisierung betrifft nur reservierte Visual-Regionen. Zähler, Warnungen, Menü, Dialoge, Popups, Name-/Preset-Listen, MUTE, Tools, Cue-Map, SAFE START und Restore/Update dürfen nicht überzeichnet oder verdeckt werden. Bei sichtbarem Modalzustand optionale Motion aussetzen, bis die normale UI wieder verfügbar ist. Keine neue Hardware-IRQ-Disable-Region für Zeichnen/LCD.

## 9. BLAST IGNITION Evolution

Bestehendes statisches SYSTEM WAKE während Initialisierung unverändert. Der folgende Ablauf beginnt erst an der ersten geeigneten normalen UI-Zeichnung und endet innerhalb der nominellen 1.000 ms (unterbrechbar, übersprungene Frames werden nicht nachgeholt).

| Zeit ab Start | Phase | Bildidee |
|---|---|---|
| 0-199 ms | CORE WAKE (bestehende moving IGNITION-Phase erweitert) | Verdichteter Pixelkern, erste Formen |
| 200-449 ms | IGNITION | Radialer Druck, INFERNO-Palette |
| 450-749 ms | FRACTURE | Geometrische Bruchlinien, Pixel-Splitter |
| 750-999 ms | READY | Klarer GRIND MACHINE Markenname, beruhigter Hintergrund |
| >=1.000 ms | FINISHED | Normaler UI-Pfad, saubere Wiederherstellung |

Der Sampler bleibt deterministisch und zustandslos pro Zeit/Seed; die bestehende `gm_boot_clock` ist der einzige Boot-Lifecycle. Bestehende Phasen-IDs für Tests/Simulator soweit sinnvoll beibehalten, Semantik und Fixture-Orakel aktualisieren. Boot-Modus verwendet einen festen visuellen Startstil (Markenpalette INFERNO) statt vorgetäuschter Pattern-Herkunft.

`gm_boot_ui_input()` beendet bei allen Tasten/Notes/Encoderereignissen und bei blockierenden Zuständen die Szene vor der normalen Verarbeitung. `gm_boot_ui_blocked()` behält SAFE START, `persist_note`, Dialoge, Menüs, Restore, Transport, `ed.hush`, OTA und UBOOT. LOADED wird nicht verschluckt und behält seine bisherige Anzeigedauer. Kein erneutes Arming nach Cancel oder FINISHED; kein Schlafen, kein blockierender Wait, keine Verzögerung der Hardware-Initialisierung. Boot-Frame-Keys erfassen alle sichtbaren Zustände; `draw_changed(a,b)` muss identisch zu Vollzeichnung von `b` sein, auch bei ausgelassenen Frames und Wraparound. OFF-Profil unterbindet optionale Animationen; das Boot-Profil beginnt normalerweise FULL, da nichts persistent gespeichert wird.

## 10. Projekt- und Ressourcenverträge

- Die Schutzregeln gelten für RO und PF. Ziel-App-RAM maximal 98.304 B; separater Pool 344.064 B mit mindestens 8.192 B freier Reserve (bestehende Linker-/Audit-Verträge); alle nativen anderen Ressourcen-Checks, Pool-Floor, Stack, Flash, RAMTEXT, ISR-Kosten weiter erfüllen. Aktuelle Zahlen am konkreten Commit ermitteln.
- Alles neue GRIND-spezifische Verhalten hinter `#if GRIND_NATIVE`; keine Auswirkung auf Default-Build (auch UI-Menü, Page IDs, Klang, Boot, Speicherlayout). Bestehende Style-/Parameter-IDs, Settings-Bits, Golden-Patterns, Project-/USB-Formate unverändert.
- Textual-Include-Einheit `felucca.c` und tatsächliche Host-/Sim-Include-Anker, neue Hooks in beiden Harnesses. Portable Module nicht von Firmware-Headern abhängig machen. Keine neuen Abhängigkeiten.
- Frozen-Pfade gemäß `AGENTS.md` und `tools/check_untouched.py` nicht ändern; besonders HAL, Loader, OTA, USB, `main.c`, `storage.c`, `app.ld`, Boot-Guard-Tail. Kein Ändern von `tools/frozen_base.txt`, um Checks zu umgehen.
- Keine neue Audio-Engine, kein Pixelzeichnen im Audio-ISR. Wenn ein spezifischer Panel-Audition-Modus oder minimale Commit-Metadaten nötig sind, nur bestehende native Zeit-/Guard-Verträge verwenden; keine neue Musiklogik oder zusätzliche unbeschränkte ISR-Arbeit.
- Kein zusätzlicher kompletter Bild-/Patternpuffer, keine persistierten Motion-Felder, keine neue Flash-Sektion. Der Browser nutzt denselben C-Core und die gleiche virtuelle Firmware; JavaScript ist keine unabhängige Rekonstruktion des PIXEL FORGE.

## 11. Verifikation und Abnahme innerhalb bestehender Verfahren

| ID | Erwartetes Verhalten / Nachweis | Geplante Umsetzung |
|---|---|---|
| AC01 | Core deterministisch, begrenzte Eingaben/Outputs, Bounds/UBSan, alle 23 UI-Styles / neutral | PF01 |
| AC02 | Visual-Seed/Qualität haben keinen Einfluss auf musikalischen RNG, Golden-Patterns und Audio bei identischen Eingaben | PF01, PF05 |
| AC03 | Aktive Herkunft vs Candidate, MATH, manuelle Edits/Load/Undo, gestoppte/abgelehnte Mutation korrekt | PF02, PF03 |
| AC04 | Visualizer 9/9 nur GRIND, Navigation, PLAY/Master/Pad-Audition; keine versteckten Record-/Preset-/KEEP-Edits | PF02 |
| AC05 | FULL/REDUCED/OFF, temporäres Menü, keine Persistenz, Hysterese/Pixelbudget, Pflichtstatus bleibt | PF02, PF05 |
| AC06 | Peak-Sampling einmal, MUTE/Nullpegel ohne stale Meter, keine veralteten Impulse | PF02/PF03 |
| AC07 | Mutation-Feedback nur nach Commit und wirksamen Layern; KEEP und Locks lesbar | PF03 |
| AC08 | Alle 15 relevanten Ansichten/Integrationsbereiche; keine Artefakte bei Modal-, Seiten-, Themewechsel | PF03 |
| AC09 | Startpräsentation ca. 1.000 ms, 0/199/200/449/450/749/750/999/1000 ms, Wrap/Cancel/Restore/LOADED | PF04 |
| AC10 | `GRIND_NATIVE=0` alte Audio-/UI-Ausgabe, keine neuen sichtbaren Modi/IDs oder Binärabweichungen | RO05/RO06 und alle PF, PF05 Vergleich gegen B0 und PF00 |
| AC11 | Bestehende Resource-Checks und Frozen-/Edit-Site-Audit bestehen; keine neue zusätzliche globale Gate-Logik | RO05/RO06 und alle PF, PF05 |
| AC12 | Host-/WASM-Core und Simulator, Browser-Smoke, Native CI gleicher Commit | PF05 |
| AC13 | Keine zusätzlichen vermeidbaren Late-Halves/Voice-Sheds oder relevanten Eingabeverluste vs. gemessener Basis; dokumentierte LCD-Zeichenkosten | RO05/RO06, PF00, PF02, PF05 (Gerätebefunde separat) |

Native CI und Host/WASM belegen unterschiedliche Aspekte; ein erfolgreicher Host-/WASM-Test ersetzt keine echte Gerätemessung. Fehlende Hardwaredaten werden als nicht gemessen dokumentiert, nicht als PASS. Kein neues allgemeines Release-Gate. Bestehende Hardware-/Recovery-Freigaben werden weder verschärft noch aufgehoben.

## 12. Lieferplan

| PR | Ergebnis | Abhängigkeit |
|---|---|---|
| RO00 | Aktueller Ausgangsstand B0, Kosten-/Besitzkarte, unveränderte Legacy-Referenzen | keine |
| RO01 | Kompakte Layer-/Vorschau-Zustände oder begründeter Verzicht | RO00 |
| RO02 | Sichere Scratch-/Cache-Optimierung oder begründeter Verzicht | RO01; Größen nach RO01 neu prüfen |
| RO03 | Belegte DSP-/LCD-Entlastung bei gleicher Semantik | RO02 |
| RO04 | Bedarf und optionale Funktionsreduktionen bewerten; keine automatische Entfernung | RO03 |
| RO05 | Vergleich B0 -> Ergebnis, Regression und native Ressourcenbelege | ausgewählter Umfang RO01-RO04 |
| RO06 | Ergebnisstand B1 und dokumentierter Übergang zu PF00 | RO05 |
| PF00 | Ressourcen-, Renderer-, Runtime- und Testbaseline nach Optimierung; konkrete Mess-/Arbeitsparameter | RO06; bestätigter B1-Stand |
| PF01 | Portable Core, Paletten, Seed, Zeit-/Budget-Primitive, Tests | PF00 |
| PF02 | Eigenständige Visualizer-Seite, Read-only Adapter, sicheres Input-Routing, Session-Menü, adaptive Regelung | PF01 |
| PF03 | Unified UI Motion: alle 15 Integrationsbereiche und revisionssichere Mutation-Feedbacks | PF02 |
| PF04 | BLAST IGNITION Evolution auf ca. 1.000 ms und generative Formen | PF01-PF03 |
| PF05 | Gesamttests, Simulator, Regression, Ressourcenvergleich und konsistente Dokumentation | PF00-PF04 |

Pro PR aktuelles `main` und Abhängigkeiten prüfen, kleine testbare Commits, bestehende CI-Checks, keine automatischen Merges/Releases/Flash-Aktionen. Die Plan-Datei gibt konkrete Implementierungsaufgaben und Befehle vor.

## 13. Entscheidungsregister (35 GrillMe-Entscheidungen)

| Q | Wahl | Genehmigte Entscheidung |
|---|---|---|
| Q1 | D | UI, Bedienbarkeit und Performance optimieren. |
| Q2 | A | Spezialisierter Extreme-Metal-Drumcomputer (ersetzt ursprüngliches C). |
| Q3 | B | Menschliches Drumming plus maschinelle Brutalität. |
| Q4 | C | Generieren, gezielt bearbeiten, evolutionär weiterentwickeln. |
| Q5 | C | Navigation aus Sicht von Metal-Musikern optimieren. |
| Q6 | B | Rhythmus und aggressives Sounddesign gleichrangig. |
| Q7 | B | Audio-Headroom, geringe Latenz, flüssige Bedienung. |
| Q8 | A | Eigene Produktidentität auf Hortator/Felucca. |
| Q9 | C | Brutalist Industrial mit musikalisch reaktiven Elementen. |
| Q10 | B | Konsistente Animationen in allen relevanten Ansichten. |
| Q11 | C | Musikbewegung an Transport/Hits, UI-Übergänge unabhängig. |
| Q12 | B | Adaptive Animationsqualität. |
| Q13 | C | Musikalische Workflows, vorhandene Hardware-Tasten beachten. |
| Q14 | B | Veränderte Steps hervorheben, KEEP/LOCKS sichtbar lassen. |
| Q15 | B | OFF / REDUCED / FULL. |
| Q16 | C | Integrierte Animationen plus eigenständiger Visualizer. |
| Q17 | C | Prozedurale Formalgorithmen, kontrollierte Variation. |
| Q18 | B | Stilabhängige Farbpaletten mit dynamischen Farbwechseln. |
| Q19 | C | Hits, Pegel, AGGR, DENS, CHAOS und MUT. |
| Q20 | B | Deterministische Grundformen, dynamische Variation. |
| Q21 | B | BLAST IGNITION generativ erweitern. |
| Q22 | A | Zusätzliche GRIND-Seite (ARP). |
| Q23 | B | Aktiver Rhythmus bestimmt Bild, Candidate nur in Vorschau. |
| Q24 | C | Ruhige Grundanimation bei STOP, manuelle Hits reagieren. |
| Q25 | C | Vollautomatisch, keine Visualizer-Knobs. |
| Q26 | A | Einheitlicher Bayer-Dissolve. |
| Q27 | A | Keine Speicherung. |
| Q28 | B | Core -> Visualizer -> integrierte UI -> BLAST IGNITION. |
| Q29 | A | FULL mit automatischer Lastreduktion als Startprofil. |
| Q30 | B | Temporäre Auswahl im Systemmenü. |
| Q31 | B | Keine unbeabsichtigten Pattern-Edits, explizite Performance/Transport/Navigation. |
| Q32 | C | Rate, Formkomplexität und Zeichenfläche adaptiv reduzieren. |
| Q33 | B | RHY, TIME und TMBR durch unterschiedliche Formen unterscheiden. |
| Q34 | B | Startpräsentation auf ca. eine Sekunde verlängern. |
| Q35 | C | Alle vorgesehenen Ansichten in einer gemeinsamen Phase integrieren. |

Zusätzlicher Auftrag vom 30. November 2026: eigener Optimierungsabschnitt RO00-RO06 vor PIXEL FORGE. Q28 bleibt die interne PF-Reihenfolge; Funktionsstreichungen sind nicht beschlossen.

Zusatzvorgaben: Animationen in Ansichten; Pixelanimationen, die verschiedene Formen und Farben generieren; bestehende Grafikfunktionen, Testverfahren und Ressourcenlimits; keine neuen globalen Release-Gates; Spezifikation/Plan ohne Firmware-Implementierung.

## 14. Transparenz: technische Festlegungen und Messlücken

Die Zuordnung aller Styles, die konkreten Farben, ROI/Tiles, Budget-/Hysterese-Startwerte, Namespaces/Modulnamen, die nähere Pad-Audition-Semantik, Menü-Reset-Regel und das Boot-Storyboard sind technische Konkretisierungen der genehmigten Entscheidungen, keine weiteren separat beantworteten Grill-Fragen. Messwerte und konkrete Raster-/Update-Frequenz können in PF00-PF02 angepasst werden, ohne das Produktziel zu ändern. TMBR-Visualisierung zeigt nur verfügbare wirksame Layer; der Plan implementiert keine fehlende Klangschicht. Die Hardware ist nicht vermessen worden, das Repository wurde für diese Spezifikation nur gelesen. Auch RO00-RO06 ist ein künftiger Arbeitsabschnitt: weder Speichergewinne noch eine aktuelle freie Reserve sind durch diese Planrevision nachgewiesen. Der bisherige CI-/Recovery-Vertrag bleibt maßgeblich.

### Referenzquellen (gepinnter Stand)

- [AGENTS.md](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/AGENTS.md)
- [GRIND Live Pages](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/docs/grind/live-pages.md)
- [Native Renderer / Input / Menü](https://github.com/DaFum/grind-machine/tree/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src): `ui_draw.c`, `ui_input.c`, `ui_menu.c`, `ui.c`, `pages.c`, `seq.c`, `audio.c`, `felucca.c`.
- [GRIND Runtime / BE / Boot](https://github.com/DaFum/grind-machine/tree/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/firmware/src/grind): `controller.h`, `runtime.c`, `be_runtime.c`, `be.h`, `grind.h`, `ui.c`, `boot_anim.h`, `boot_anim.c`, `boot_ui.c`.
- [Performance](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/docs/PERFORMANCE.md), [Boot Acceptance](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/docs/grind/acceptance.md).
- [Foundation Workflow](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/.github/workflows/grind.yml), [CI Runner](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/tools/grind/run_ci.sh), [GRIND Test Runner](https://github.com/DaFum/grind-machine/blob/1c5ab570c88fbf9d39d86390710abcd3af20f2bd/tests/run_grind_tests.sh).
