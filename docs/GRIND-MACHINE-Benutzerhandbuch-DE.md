# GRIND MACHINE — Benutzerhandbuch

| Merkmal | Stand |
| --- | --- |
| Ausgabe | 1.12 des Handbuchs, 10. Dezember 2026 |
| Gültig für | M-VAVE FM-1, GRIND MACHINE mit `GRIND_NATIVE=1`. Dokumentierte Firmware-Basis: Vorschau `grind-v0.1.0-preview.21` (Commit `ce2b278`, Firmware-Tree `92ec554`). Eine spätere Vorschau, deren Release-Notes denselben Firmware-Tree nennen, enthält dieselben Firmware-Quellen und wird von dieser Ausgabe abgedeckt; den Build-Commit eines Downloads nennen dessen Release-Notes, Paketname und `SHA256SUMS.txt`, nicht dieses Handbuch. BRUTAL EVOLUTION BE01 bis BE06 sind enthalten: Ebenen-Sperren, TIMBRE, BRUTAL, SINE FOLDER, SOUND MORPH mit der Session-Datei und MOVE. |
| Zielgruppe | Musikerinnen und Musiker, die Drum-Patterns erzeugen, bearbeiten und live wechseln möchten |
| Zeitbedarf | Der Einstieg hängt davon ab, ob bereits ein passender Simulator oder Build vorliegt |

GRIND MACHINE ist ein Fork von Hortator für den M-VAVE FM-1. Der GRIND-Generator schreibt Drum-Patterns in die acht Spuren des Sequenzers. Du kannst danach einzelne Schritte bearbeiten, Treffer und Pausen vor weiteren Änderungen schützen und das Ergebnis als Projekt speichern.

**Zum ersten Beat** · Im Simulator hörst du den erzeugten Rhythmus. Im USB-Webeditor steuerst du den angeschlossenen FM-1. Die Editor-Demo erlaubt dir, die Oberfläche ohne Gerät auszuprobieren.

## Den Simulator starten

1. Öffne den [GRIND MACHINE Simulator](https://dafum.github.io/grind-machine/#play).
2. Schalte **Power** ein.
3. Drücke **ARP** nach den beiden GRIDS-Seiten weiter, bis die GRIND-Regler erscheinen. Die Fußzeile zeigt dann `3/12` (zu älteren Previews siehe Hinweis).
4. Starte mit **PLAY** oder der Leertaste die Wiedergabe.

> **Ältere Previews:** Preview .21 zeigt die zehn GRIND-Seiten als `3/12` bis `12/12`. Preview .19 und Simulator-Stände aus derselben Zeit zeigen neun GRIND-Seiten als `3/11` bis `11/11` (ohne MORPH-Seite). Die Previews .17 und .18 haben nur neun Seiten der ARP-Familie (GRIND `3/9` bis `9/9`, ohne TIMBRE und BRUTAL); frühere Previews können abweichen.

Ein frisches Browserprofil enthält Mathcore 7/4 in Demo-Slot `D`. **Controls** öffnet die Maus-, Touch- und Tastaturhilfe. Regler kannst du ziehen oder mit dem Mausrad drehen. Für Tastenkombinationen arretiert ein Rechtsklick oder langes Drücken eine Schaltfläche. Erneutes Antippen löst sie.

**Reset to demos** löscht die Spielstände des aktuellen Browsers und stellt die vier Demos wieder her.

### Lokalen Simulator bauen

Verwende diesen Ablauf, wenn du eine Kopie für einen bestimmten Quellstand brauchst. Für den lokalen Browser-Build brauchst du Git, Python 3 mit Pillow, einen C-Compiler, Docker und Node.js ab Version 18.

1. Klone das Repository.

   ```sh
   git clone https://github.com/DaFum/grind-machine.git
   ```

2. Wechsle in das Verzeichnis `grind-machine`.
3. Stelle sicher, dass der Tag von Preview .21 vorhanden ist und der Checkout die aktuellen Simulatorquellen enthält. `build_sim.sh --ref` exportiert die Firmware des Tags, nimmt Simulatorseiten und Playbook aber aus deinem Arbeitsverzeichnis; ein alter Checkout zeigt sonst alte Seitennummern. Ein frischer Klon ist bereits aktuell. Ein älterer Klon braucht beide Befehle (sie verwerfen keine lokalen Änderungen; verweigert `git switch` wegen lokaler Änderungen, sichere oder committe sie zuerst):

   ```sh
   git fetch --tags
   git switch main && git pull --ff-only origin main
   ```

4. Baue den Websimulator mit aktiviertem GRIND-Generator.

   ```sh
   GRIND_NATIVE=1 bash tools/build_sim.sh --ref grind-v0.1.0-preview.21 --preview
   ```

5. Starte den lokalen Webserver.

   ```sh
   python3 -m http.server 8001 --bind 127.0.0.1 --directory build/sim/preview
   ```

6. Öffne [den Simulator](http://127.0.0.1:8001/) im Browser.
7. Betätige **ARP** wiederholt, bis `STYLE`, `AGGR`, `DENS` und `CHAOS` erscheinen.

Der Browser speichert Projekte in IndexedDB. Beim ersten Einschalten spielt der Simulator einmal pro Seitenaufruf die Startanimation, danach übernimmt die Firmware. Verwende beim nächsten Start dieselbe Browseradresse und dasselbe Browserprofil. USB, MIDI-Anschlüsse und Firmware-Updates erfordern ein echtes Gerät. [Simulator-Dokumentation](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/SIMULATOR.md)

### Das Playbook im Browser

Neben Simulator und Editor gibt es die Seite [`playbook.html`](https://dafum.github.io/grind-machine/playbook.html). Sie zeigt dasselbe Panel mit der Firmware im Browser neben sieben Kapiteln mit 35 Bedienschritten, auf Deutsch und Englisch.

1. Öffne `playbook.html` und wähle oben die Sprache.
2. Wähle bei einem Schritt **Show on panel**. Die Seite umrandet die benötigten Bedienelemente und beschriftet die 27 Tasten mit ihrer Funktion, solange **ENV**, **SEQ**, **FX**, **GLO** oder **SAVE** gehalten wird.
3. Drücke ein Bedienelement oder den Einschalter, um die Firmware zu starten, und vollziehe den Schritt nach.

Die Tastenbeschriftung ist eine Erläuterung und folgt nicht dem Zustand der Firmware. Das Playbook speichert keine Projekte. Jeder Aufruf startet mit den Demos und lässt die Spielstände des Simulators unberührt. Erhalten bleiben nur Fortschritt, Sprache und zwei Schalter der Seite im Browser.

## BLAST IGNITION ansehen

Beim Einschalten zeigt der FM-1 während der Initialisierung `SYSTEM WAKE`. Auf der ersten regulären Anzeige folgt eine Startanimation von rund 1000 ms: Ein Kern erwacht, dehnt sich aus und zerspringt in Splitter, danach erscheint die `READY`-Karte. Jede Taste, jeder Reglerschritt, ein Dialog, eine Meldung oder ein Wiederherstellungsweg beendet die Animation sofort. Die Bedienaktion wird dabei normal ausgeführt. Die Animation läuft einmal pro Einschalten und speichert nichts.

Seit Preview .10 optimiert BLAST IGNITION 2.0 die Display-Übertragung beim Start. [PR #42](https://github.com/DaFum/grind-machine/pull/42)

Öffne die [BLAST-IGNITION-Vorschau](https://dafum.github.io/grind-machine/?boot=1#play) im Browser. Sie zeigt dieselbe Szene 1000 ms lang ohne Zugriff auf die Browser-Spielstände. Das ist eine Szenenvorschau, keine Zeitmessung am Gerät. **Esc** führt zur Demo-Schleife zurück. Bei reduzierter Bewegung zeigt die Vorschau das abschließende `READY`-Bild. [Simulator-Dokumentation](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/15-simulator.md)

## Einen D-Beat erzeugen

Verwende ein Testprojekt oder speichere dein aktuelles Projekt vorab. Eine neue GRIND-Erzeugung kann die Schritte und das Raster aller acht Spuren ersetzen.

1. Stoppe den Transport mit **PLAY**, falls er läuft.
2. Tippe **ARP**, bis die GRIND-Seite mit `STYLE` erscheint (Fußzeile `3/12`).
3. Drehe **KNOB 1** bei `STYLE` auf `DBET`. Zeigt `STYLE` schon `DBET`, erzeugt dieser Schritt kein neues Pattern: Wende `DBET` über die Stilvorschau an oder wähle zuerst einen anderen Stil und kehre dann zu `DBET` zurück.
4. Tippe **ARP**, um die Seite mit `KIT` zu öffnen.
5. Drehe **KNOB 4** bei `KIT` einen Rastschritt nach rechts.

   Das Display zeigt `AGAIN: ROLE KIT`. Die Aktion ersetzt die Modelle, die Klangparameter und die MIDI-Notenzuordnung der acht Spuren.

6. Drehe **KNOB 4** innerhalb von rund 1,5 Sekunden erneut nach rechts.

   `ROLE KIT SET` bestätigt die Zuordnung. Pegel, Panorama, Effekt-Sends und die Sequenzschritte bleiben erhalten.

7. Drücke **PLAY**.

Der D-Beat läuft mit den Klängen des Rollen-Kits. Auf **SEQ** siehst du die aktiven Schritte der gewählten Spur. Mit **ALGORITHM** wechselst du die Spur. Im Simulator bewegst du einen Regler per Ziehen oder Mausrad. [GRIND-Bedienlogik](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/ui.c)

## Einen Treffer oder eine Pause schützen

Bearbeite zunächst das Pattern, das du variieren möchtest. Du kannst mit **SEQ** einen Schritt durch Antippen seiner weißen Taste ein- oder ausschalten.

1. Wähle die Spur mit **ALGORITHM**.
2. Öffne mit **ARP** die GRIND-Seite mit `KEEP` (Fußzeile `5/12`).
3. Tippe **ENV**, falls `STEPS` noch aus ist. Das Schloss im Display zeigt den Modus an.
4. Halte die weiße Taste des gewünschten Schritts, bis `STEP … KEPT` erscheint.
5. Öffne mit **ARP** die GRIND-Seite mit `MUT`.
6. Drehe **KNOB 2** bei `MUT`, um eine Variation zu erzeugen.

Der geschützte Schritt behält seinen Zustand, auch wenn er eine Pause war. Tippe **ENV** erneut, um `STEPS` zu verlassen. Für Schritte in einer anderen Bank halte **ENV** und drücke **OCT+** oder **OCT-**.

| Aufgabe | Bedienung auf der Seite mit `KEEP` | Anzeige |
| --- | --- | --- |
| Ganze Spur schützen | **KNOB 1** nach rechts drehen | `TRACK KEPT` |
| Schutz der gewählten Spur aufheben | **KNOB 1** nach links drehen | `TRACK FREE` |
| Schutz aller Spuren aufheben | **KNOB 3** bei `FREE` nach rechts drehen | `ALL FREE` |
| Letzte GRIND-Änderung umkehren | **KNOB 2** bei `UNDO` nach rechts drehen | `UNDONE` |
| GRIND-Änderung wiederherstellen | **KNOB 2** bei `UNDO` erneut nach rechts drehen | `REDONE` |

Seit Preview .9 zeigt die dritte GRIND-Seite den Schutzstatus für die ersten 16 Schritte aller acht Spuren. Gefüllte Felder sind geschützt. Der Rahmen markiert die gewählte Spur. `KEEP` zählt auch geschützte Schritte in späteren Bänken. Daneben steht der aktuelle `VARY`-Wert. Das Raster verwendet die Rollenfarben. Während der Wiedergabe markiert ein Balken unter dem aktuellen Schritt jeder Spur die Position, der gerade gespielte Schritt erscheint gerastert als Spur.

![KEEP-Raster mit acht Spuren und markierten Schutzfeldern](manual-lcd/keep.png)

`UNDO` stellt den Pattern-Zustand vor der letzten GRIND-Änderung samt Spurlängen wieder her. Sichere spätere Handarbeit vorher, wenn du sie behalten möchtest. `KEEP` gilt bis zum Laden oder Einwechseln eines anderen Patterns und wird beim Speichern nicht mitgesichert.

## Ein Pattern während der Wiedergabe wechseln

1. Starte ein einzelnes Pattern mit **PLAY**. Beende vorher eine laufende **SONG**-Kette.
2. Öffne mit **ARP** die GRIND-Seite mit `WHEN`.
3. Wähle mit **KNOB 3** den Umschaltpunkt.
4. Ändere `MUT` oder kehre zur Seite mit `STYLE` zurück und wähle einen anderen Stil.

Bei `STEP` beginnt das neue Pattern am nächsten Schritt. Bei `END` wartet es bis zum Ende der längsten laufenden Spur. Beim Wechsel beginnen alle acht Spuren gemeinsam bei Schritt 1. Im Stillstand wird ein gültiges Pattern sofort übernommen. Eine neuere Erzeugung ersetzt eine noch wartende. Stoppen verwirft eine ausstehende Änderung. Änderst du Schritte, `LEN`, `DIV`, `SWG` oder `SRC`, kann die wartende Erzeugung verworfen werden. Änderst du `KEEP` nach dem Vorbereiten eines Patterns, verwirft die Firmware dieses Pattern. Erzeuge es erneut, damit der neue Schutz berücksichtigt wird. [Tests für Pattern-Wechsel](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/tests/grind/test_cue.c)

Seit Preview .9 zeigen die ersten zwei GRIND-Seiten (`3/12` und `4/12`) beim Drehen von `STYLE`, `AGGR`, `DENS`, `CHAOS`, `HUMAN` oder `MUT` das resultierende Pattern. Eine gültige Änderung wird im Stillstand sofort und beim Abspielen am gewählten `WHEN`-Umschaltpunkt wirksam. Die Anzeige meldet `LIVE AT STEP` oder `LIVE AT END`. Solange eine Änderung auf die Übernahme wartet, kann das Raster weiterhin das vorige Bild zeigen. Während der Wiedergabe umrahmt ein Playhead den aktuellen Schritt jeder Spur. Der zuletzt gespielte Schritt erscheint gerastert, der davor nur mit seinen Ecken.

![Generator-Raster mit Rollen und LIVE-AT-END-Anzeige](manual-lcd/generator.png)

## Ein Projekt speichern und prüfen

Wähle einen freien Slot oder einen Slot, dessen gespeicherten Inhalt du ersetzen möchtest.

1. Stoppe den Transport.
2. Tippe **SAVE**, bis `PROJECT` erscheint.
3. Wähle mit **KNOB 1** bei `SLOT` einen der vier Slots `A` bis `D`.
4. Drehe **KNOB 4** bei `SAVE` einen Rastschritt nach rechts.
5. Drehe **KNOB 4** innerhalb von rund 1,5 Sekunden erneut nach rechts.
6. Reagiere bei `OVERWRITE …?` mit **OCT+**, wenn du die Änderungen im Zielslot überschreiben möchtest. Mit **OCT-** brichst du ab.
7. Prüfe, ob `SAVED` erscheint.

Zum Laden verwendest du auf `PROJECT` **KNOB 3** bei `LOAD` mit derselben doppelten Drehung. Bei `DISCARD EDITS?` verwirft **OCT+** die ungespeicherten Änderungen des gewählten Slots. Der letzte erfolgreich gespeicherte Slot wird beim normalen Start geladen. `SAVED (RAM)` bedeutet, dass die Änderungen nur im Arbeitsspeicher vorliegen.

Das Projekt speichert das erzeugte musikalische Ergebnis. `STYLE` und `WHEN` gehören zu den Geräteeinstellungen. Beim nächsten Start kommen die übrigen Generatorregler mit den Werkswerten des Stils zurück, `MUT` beginnt bei 0. [Projektspeicher](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/06-projects.md)

## Bedienreferenz

Die ARP-Familie hat zwölf Seiten: zwei GRIDS-Seiten und zehn GRIND-Seiten. Die Fußzeile zählt die ganze Familie, deshalb tragen die GRIND-Seiten `3/12` bis `12/12`. Das gilt ab Preview .21 (Preview .19 hat elf Seiten, `3/11` bis `11/11`, ohne MORPH). Die Previews .17 und .18 haben nur neun Seiten der ARP-Familie (GRIND `3/9` bis `9/9`, ohne TIMBRE und BRUTAL); frühere Previews können abweichen. Mit **ARP** oder **SELECT** blätterst du weiter.

| GRIND-Seite | Fußzeile | Regler | Anzeige | Funktion |
| --- | --- | --- | --- | --- |
| Erste | `3/12` | 1 | `STYLE` | Einer von 23 Stilen. Setzt dessen Werkswerte und `MUT` auf 0. |
| Erste | `3/12` | 2 | `AGGR` | Aggressivität, 0–100 %. |
| Erste | `3/12` | 3 | `DENS` | Trefferdichte, 0–100 %. |
| Erste | `3/12` | 4 | `CHAOS` | Rhythmische Unregelmäßigkeit, 0–100 %. |
| Zweite | `4/12` | 1 | `HUMAN` | Menschlich wirkende Timing-Abweichungen, 0–100 %. |
| Zweite | `4/12` | 2 | `MUT` | Variationsnummer, 0–99. Erzeugt eine andere Fassung des Stils. |
| Zweite | `4/12` | 3 | `WHEN` | Übernahme bei `STEP` oder `END`. |
| Zweite | `4/12` | 4 | `KIT` | `ROLE` weist die passenden Klänge zu. Bestätigung und Stillstand erforderlich. |
| Dritte | `5/12` | 1 | `KEEP` | Zahl geschützter Schritte der gewählten Spur. |
| Dritte | `5/12` | 2 | `UNDO` | Wechselt zwischen dem Zustand vor und nach der letzten GRIND-Änderung. |
| Dritte | `5/12` | 3 | `FREE` | Hebt mit `ALL` alle Schrittmarkierungen auf. |
| Dritte | `5/12` | 4 | `VARY` | Anschlagvariation während der Wiedergabe, 0-100. |
| Vierte (LIVE) | `6/12` | 1-4 | `SINK`, `SWELL`, `CUT`, `MOVE` | Live-Effekte, Performance-Stopp und mit `MOVE` die Weite der LFO-Bewegung aller Spuren (0–200 %, 100 neutral). Name und Wert stehen groß über einem Balken. |
| Fünfte (Stilbrowser) | `7/12` | 1-3 | `STYLE`, `BANK`, `APPLY` | Stil und Bank vor der Übernahme ansehen. |
| Sechste (LOCKS) | `8/12` | 1-4 | `RHY`, `TIME`, `TMBR`, `MUT` | Ebenen der gewählten Spur schützen und variieren. Die Grafik ist eine Matrix aller acht Spuren. |
| Siebte (TIMBRE) | `9/12` | 1-4 | `CURV`, `AMT`, `SPAN`, `TARG` | Klangverlauf der gewählten FM-Spur über ihre Schritte. |
| Achte (BRUTAL) | `10/12` | 1-4 | `MODE`, `BRUT`, `TUNE`, `DEC` | Modus und Intensität der gewählten FM-Spur, dazu ihre eigenen Regler `TUNE` und `DECAY`. |
| Neunte (MORPH) | `11/12` | 1-4 | `POS`, `CAP A`, `CAP B`, `MORPH` | Anschlagsweiser Morph der gewählten FM-Spur zwischen zwei aufgenommenen Klängen (Session-RAM, nicht im Projekt gespeichert). |
| Zehnte (PIXEL FORGE) | `12/12` | keine | — | Musikgesteuerte Grafik, ohne Wirkung auf die Musik. |

Eine GRIND-Seite baut sich beim Öffnen in einer Überblendung auf: Ein 4×4-Bayer-Muster füllt das Bild über sieben Stufen. Bei voller Bewegungsqualität dauert das rund eine Sekunde, bei `REDUCED` gibt es zwei Stufen. Unter hoher Last erscheint das fertige Bild sofort.

| Spur | Rolle | Spur | Rolle |
| --- | --- | --- | --- |
| T1 | Kick | T5 | Crash |
| T2 | Snare | T6 | China |
| T3 | Hi-Hat | T7 | Hohes Tom |
| T4 | Ride | T8 | Tiefes Tom |

Seit Preview .10 verwenden die Schrittbalken, die PADS und die Zeilen der GRIND-Vorschau Rollenfarben. Die Darstellung hängt vom Display-Thema ab. Die Reihenfolge der Rollen ist `K` Kick, `S` Snare, `H` Hi-Hat, `R` Ride, `C` Crash, `X` China, `TH` hohes Tom und `TL` tiefes Tom.

![STEP-Ansicht mit farbigen Schrittbalken der ausgewählten Spur](manual-lcd/step.png)

### Die 23 Stile

| Display | Stil | Display | Stil |
| --- | --- | --- | --- |
| `TRAD` | Traditional | `ABRP` | Abrupt Break |
| `HAMR` | Hammer | `STOP` | Stop-and-Go |
| `BOMB` | Bomb | `BRKD` | Breakdown |
| `GRAV` | Gravity | `2STP` | Two-Step |
| `BLST` | Grind Blast | `HALF` | Half-Time |
| `DBET` | D-Beat | `CHAO` | Chaos |
| `SKNK` | Skank | `INDU` | Industrial |
| `2XBS` | Doublebass | `POLY` | Polymetric |
| `TECH` | Technical | `SLDG` | Sludge |
| `BRUT` | Brutal | `FUNR` | Funeral |
| `FSLO` | Fast-Slow | `STNR` | Stoner |
| `MATH` | Mathcore 7/4 | | |

Bei `FSLO` zeigt die Werksreferenz ein Pattern mit 32 Schritten statt 16. Bei `POLY` laufen im Werksmuster Snare und China mit 12 beziehungsweise 15 Schritten, die übrigen Spuren mit 16. [Stilreferenz aus den Testdaten](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/tests/grind/golden/styles-v1.csv)

## Einen Stil ansehen und als Pattern übernehmen

Die fünfte GRIND-Seite (Fußzeile `7/12`) zeigt das Raster als visuelle Vorschau. `STYLE` auf dieser Seite allein ändert das laufende Pattern nicht.

1. Drücke **ARP**, bis `STYLE`, `BANK` und `APPLY` erscheinen.
2. Wähle mit **KNOB 1** den Stil. `MATH` öffnet Mathcore 7/4.
3. Blättere mit **KNOB 2** in 16-Schritt-Bänken durch längere Patterns.
4. Prüfe das Vorschauraster. Es zeigt die acht Rollen und berücksichtigt `KEEP`.
5. Drehe **KNOB 3** bei `APPLY` nach rechts auf `OK`, um das Pattern zu übernehmen.

![Farbiges Raster der GRIND-Stilvorschau mit Rollenkürzeln und NOT SET](manual-lcd/style-browser.png)

Im Stilbrowser kennzeichnet `NOT SET` das angezeigte Pattern. Erst `APPLY` sendet die Änderung zur Übernahme.

Im Stillstand erfolgt die Übernahme sofort. Während der Wiedergabe gilt `WHEN` von Seite 2. Bei `PREVIEW WAITS` warte auf die Vorschau. Bei `KEEP DOES NOT FIT` prüfe den Schrittschutz. Verlässt du die Seite vor `APPLY`, bleibt das aktuelle Pattern aktiv.

**Mathcore 7/4** basiert auf Technical und gruppiert sieben Viertel als 3+2+2. Ein Takt dauert bei Sechzehnteln 28 Schritte. Der nächste Takt beginnt nach Schritt 28. Das Referenzpattern setzt die betonten Kick-Schläge auf 1, 13 und 21, die Snare auf 9, 17 und 25. [GRIND-Seiten](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md)

Ein 7/4-Takt umfasst bei `1/8` 14 Schritte, bei `1/16` 28 und bei `1/32` 56. Bei `1/16` passen zwei Takte in 56 Schritte. Prüfe `LEN` und `DIV` auf der Seite **PATTERN**, wenn du ein gespeichertes Mathcore-Pattern öffnest. Die 22 Stile der Preview .1 stehen weiterhin in der Stilliste. `MATH` kam in Preview .5 als 23. Eintrag hinzu. Preview .2 bis .4 lesen die gespeicherte MATH-Stilwahl als `STYLE 1`. Preview .1 speichert die Stilwahl noch nicht. Die Stilwahl ist eine Geräteeinstellung. Das erzeugte Pattern speicherst du separat im Projekt. [Changelog](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/CHANGELOG.md#unreleased)

## Eine einzelne Spur variieren

Die erste GRIND-Seite folgt auf zwei GRIDS-Seiten. Deshalb zeigt die Fußzeile für die sechste GRIND-Seite, `LOCKS`, `8/12`. Diese Seite arbeitet nur auf der mit **ALGORITHM** gewählten Spur. Sie unterscheidet Rhythmus, Mikrotiming und Klangverlauf (`TMBR`). `KEEP` und Schritte mit Parameter-Lock- oder MOTION-Ereignissen bleiben bei dieser Mutation geschützt.

1. Wähle mit **ALGORITHM** die Zielspur.
2. Öffne mit **ARP** die Seite mit `RHY`, `TIME`, `TMBR` und `MUT`.
3. Setze `RHY` mit **KNOB 1** auf `LOCK`, wenn Treffer, Akzente, Ratchets und Noten erhalten bleiben sollen.
4. Lass `TIME` mit **KNOB 2** auf `FREE`, wenn sich das Mikrotiming ändern darf.
5. Drehe **KNOB 4** bei `MUT` einen Rasterpunkt nach rechts.

Im Stillstand zeigt die Seite `MUTATING` und übernimmt die Mutation sofort. Während der Wiedergabe zeigt `PENDING END`, dass sie bis zum Ende des längsten Patterns wartet. `MUTATED` bestätigt die Übernahme. `LOCKED` bedeutet, dass alle Ebenen der Spur gesperrt sind.

`TMBR` schützt das TIMBRE-Rezept der Spur vor `MUT`. Der Klangverlauf wirkt nur auf dem Modell `FM`. Sind `RHY` und `TIME` gesperrt und ist `TMBR` frei, ändert `MUT` auf einer FM-Spur nur das Rezept, kein Schritt- oder Timing-Byte. `UNDO` stellt das vorige Rezept wieder her. Liegt die Spur auf einem anderen Modell, meldet die Seite in diesem Fall `FM ONLY`.

Die Grafik der Seite ist eine Matrix der acht Spuren mit den Spalten `RHY`, `TIME` und `TMBR` in Rollenfarben. Ein gefülltes Feld bedeutet, dass diese Ebene der Spur gesperrt ist. Der Buchstabe der gewählten Spur ist unterstrichen.

Ebenensperren bleiben bei Projektwechseln in derselben Sitzung erhalten. Speichere das resultierende Pattern mit **SAVE**. Die Sperrschalter selbst sind keine Projektdaten.

Die Abbildung stammt noch aus Preview .10 und zeigt die LOCKS-Seite ohne Matrix und mit der alten Fußzeile. [Verhalten der Spurmutation](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/be_runtime.c)

![GRIND-Spurmutation mit den Reglern RHY, TIME, TMBR und MUT](manual-lcd/layer-locks.png)

## Den Klang einer FM-Spur mit TIMBRE führen

Die siebte GRIND-Seite, `TIMBRE` (Fußzeile `9/12`), gibt der gewählten Spur einen Klangverlauf über ihre Schritte. Das Rezept bewegt pro Schritt einen Regler des Modells `FM`: `INDEX`, `MDEC` oder `FBK`. Es überschreibt keinen Reglerwert, keine Parameter-Locks und keine MOTION-Daten.

1. Wähle mit **ALGORITHM** die Spur. Öffne mit **EDIT** die erste **SOUND**-Seite und wähle mit **KNOB 1** das Modell `FM`.
2. Öffne mit **ARP** die Seite mit `CURV`, `AMT`, `SPAN` und `TARG`.
3. Wähle mit **KNOB 4** bei `TARG` den Zielregler, etwa `INDEX`.
4. Wähle mit **KNOB 1** bei `CURV` einen der sechs Verläufe: `UP`, `DOWN`, `ALT`, `CHAOS`, `MOTIF` oder `PULSE`.
5. Lege mit **KNOB 3** bei `SPAN` fest, über wie viele Schritte (1–64) ein Durchlauf reicht.
6. Erhöhe mit **KNOB 2** `AMT` (0–100 %) und starte die Wiedergabe mit **PLAY**.

Die Grafik zeigt einen Balken je Schritt eines Durchlaufs. Nach oben hebt der Verlauf den Zielregler an, nach unten senkt er ihn. Änderungen wirken sofort und ohne Bestätigung.

| Regler | Anzeige | Funktion |
| --- | --- | --- |
| 1 | `CURV` | Form des Verlaufs: `UP`, `DOWN`, `ALT`, `CHAOS`, `MOTIF`, `PULSE`. |
| 2 | `AMT` | Stärke, 0–100 %. Bei 0 klingt die Spur wie ohne TIMBRE. |
| 3 | `SPAN` | Schritte pro Durchlauf, 1–64. |
| 4 | `TARG` | Zielregler des FM-Modells: `INDEX`, `MDEC` oder `FBK`. |

Der Verlauf wird beim tatsächlichen FM-Treffer berechnet. Ein Ratchet spielt den Wert des Schritts, der ihn ausgelöst hat. MOTION- und Parameter-Lock-Werte haben Vorrang, ein LFO moduliert weiter um das Ergebnis. Liegt die Spur auf einem anderen Modell, meldet die Seite beim Drehen `FM ONLY` und behält kein Rezept.

Das TIMBRE-Rezept liegt nur im Arbeitsspeicher und wird nicht im Projekt gespeichert. Beim Laden eines Projekts oder beim Einwechseln eines anderen Patterns beginnt es wieder neutral. Die Ebenensperren auf `LOCKS` bleiben dabei erhalten. [TIMBRE im Quellcode](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/be_runtime.c)

## Eine FM-Spur mit BRUTAL verzerren

Die achte GRIND-Seite, `BRUTAL` (Fußzeile `10/12`), schaltet für die gewählte Spur auf dem Modell `FM` einen von vier Perkussionsmodi zu.

1. Wähle mit **ALGORITHM** eine Spur mit dem Modell `FM`.
2. Öffne mit **ARP** die Seite mit `MODE`, `BRUT`, `TUNE` und `DEC`.
3. Wähle mit **KNOB 1** bei `MODE` einen Modus.
4. Erhöhe mit **KNOB 2** `BRUT` (0–127).
5. Spiele die Spur ab. Stimme mit **KNOB 3** (`TUNE`) und **KNOB 4** (`DEC`) Tonhöhe und Ausklang nach.

| `MODE` | Wirkung laut Quellcode |
| --- | --- |
| `OFF` | Die normale FM-Stimme. |
| `METAL` | Verstimmter Modulator, unterhalb der Nyquist-Frequenz begrenzt. |
| `GROWL` | Subton bei der halben Trägerfrequenz, höchstens 25 %. |
| `CHAOS` | Begrenzter Waveshaper im Feedback-Pfad. |
| `NOISE` | Phasenrauschen je Stimme mit festem Startwert. |

`TUNE` und `DEC` sind die eigenen Regler `TUNE` und `DECAY` der Spur, dieselben wie auf der **SOUND**-Seite. Bei gehaltenem Schritt im Modus `STEPS` setzen sie wie dort einen Parameter-Lock. Der Modus wird beim Treffer in die Stimme übernommen. Eine ausklingende Stimme behält ihren Klang, erst der nächste Treffer verwendet die neue Einstellung. Bei `MODE OFF` oder `BRUT 0` klingt die Spur wie ohne BRUTAL. Auf einem anderen Modell meldet die Seite `FM ONLY`.

`MODE` und `BRUT` sind Sitzungszustand und werden nicht gespeichert. Ein Wechsel von Projekt, Slot oder Variation, ein Modellwechsel und das Laden eines Presets setzen beide auf `OFF` und 0 zurück. Den Klang selbst hat für dieses Handbuch niemand am Gerät gehört. Die Modusbeschreibungen stammen aus dem Quellcode und dem Changelog. [Changelog](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/CHANGELOG.md#unreleased)

## PIXEL FORGE ansehen

Die letzte Seite der ARP-Familie, `PIXEL FORGE` (Fußzeile `12/12`), zeigt eine musikgesteuerte Grafik. Form und Farben folgen dem übernommenen Stil, Bewegung und Spuranzeigen folgen Transport und Spurpegeln. Die Seite hat keine Regler und hat keinen Einfluss auf die Musik.

1. Drücke **ARP** oder drehe **SELECT**, bis die Fußzeile `12/12` zeigt.
2. Starte mit **PLAY**. Bild und die acht Spuranzeigen bewegen sich mit dem Pattern.
3. Wähle auf der ersten GRIND-Seite oder im Stilbrowser einen anderen Stil und übernimm ihn. PIXEL FORGE folgt dem übernommenen Stil, nicht der Vorschau.
4. Stoppe den Transport und spiele ein Pad. Die Spur erklingt, ihre Anzeige reagiert.

Auf dieser Seite haben **KNOB 1–4**, **PRESETS**, **REC** und **ENV** keine Funktion. Die Pads spielen die Spuren, nehmen aber nie auf, auch nicht bei scharf geschalteter Aufnahme. **FX**, **GLO**, **SEQ**, **SAVE**, **PLAY**, das Menü und die Navigation arbeiten wie überall. **HOME** verlässt die Seite. Nach einer übernommenen Änderung markieren die Seiten `KEEP` und `LOCKS` die betroffenen Felder. Eine reine Timing-Änderung erhält keine Markierung.

**Bewegungsqualität wählen.** Halte **HOME**, wähle mit **SELECT** die Zeile **MOTION** und mit **KNOB 1** `OFF`, `REDUCED` oder `FULL`. Nach jedem Einschalten und nach **RESET TO DEFAULT** gilt `FULL`, gespeichert wird die Wahl nicht. Bei hoher Audiolast senkt die Firmware die Qualität selbst: ab 70 % auf `REDUCED`, ab 85 % oder beim Abschalten einer Stimme auf `OFF`. Nach zwei Sekunden unter 60 % steigt sie wieder um eine Stufe, höchstens bis zur gewählten. Bei `OFF` verschwinden Grafik und Spurzeile, der Text der Seite bleibt. Diese Schwellen sind Startwerte, keine am Gerät gemessenen Grenzen. [PIXEL FORGE](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md#pixel-forge-grind-page-9-footer-1111-after-brutal)

## Die Wiedergabe live formen

| Regler | Wirkung |
| --- | --- |
| `VARY` · `5/12` | Variiert die Anschlagstärke regulärer Drum-Steps und Ratchets, auch bei Handprogrammierung und `KEEP`. 100 erlaubt bis zu ±8, 0 deaktiviert die Variation. Die Steps bleiben unverändert. |
| `SINK` · `6/12` | Schiebt den Masterfilter in Richtung Tiefpass. |
| `SWELL` · `6/12` | Erhöht die Delay- und Hall-Sends. |
| `MOVE` · `6/12` | Skaliert, wie weit die LFOs alle Spuren bewegen, 0–200 % (100 neutral); siehe *MOVE: wie weit die LFOs alle Spuren bewegen*. Wird nicht gespeichert. |
| `CUT` · `6/12` | Stoppt die normale Wiedergabe, kappt die Stimmen und verwirft wartende Änderungen. Delay und Hall klingen aus. Mit **PLAY** startest du wieder. |

Die Wiedergabeeffekte `VARY`, `SINK` und `SWELL` werden nicht im Projekt gespeichert. [Live-Regler](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md)

## Weitere Funktionen des Sequenzers

| Aufgabe | Einstieg | Was du dort einstellst |
| --- | --- | --- |
| Schritte programmieren | **SEQ** öffnen, Spur mit **ALGORITHM** wählen | Weiße Tasten für Treffer. **OCT-** und **OCT+** für Bänke zu je 16 Schritten, bis zu 64 Schritte pro Spur. |
| Treffer verfeinern | Auf `STEP` eine Schritttaste halten | **KNOB 1–4** für `PROB`, `RATCH`, `ACCENT`, `NUDGE`. |
| Reglerwert je Schritt ändern | Auf einer Klang- oder Effektseite **ENV** aktivieren | Schritttaste halten, unterstützten Regler drehen. `LOCK STEP …` zeigt den gehaltenen Schritt an. |
| Einspielen und aufnehmen | Auf `TRACKS` **REC** drücken | Ausgewählte Spur scharf schalten, dann Wiedergabe mit **PLAY** starten. Ein **REC**-Tipp auf einer anderen Seite aktiviert in der Regel `REC ALL`. |
| Noten spielen | **SEL** | `KEYS` spielt die gewählte Spur tonal. Für Step-Recording bei gestopptem Transport auf `STEP` **REC** drücken. |
| Klang auswählen | **EDIT** oder **PRESETS** | Drum-Modelle, SAMPLE und ACID sowie Presets der gewählten Spur. |
| Klang formen | **FX**, **LFO** oder **GLO** | Spurfilter und Effekte, Modulation, globale Effekte. **FX** halten für `PERFORM`. |
| Spuren abhören | **GLO** halten | Weiße Tasten schalten Spuren stumm, schwarze Tasten schalten sie solo. |
| Song oder Varianten nutzen | **SEQ** bis `SONG`, **SAVE** halten für die Cue-Ansicht | Projekte verketten oder Varianten im laufenden Betrieb einwechseln. |

Im USB-Webeditor kannst du auch Klangparameter, Presets, Projekte, Schritte und Sample-Sets bearbeiten. Eine Sample-Sicherung als `.fsmp` ist ein eigener Arbeitsgang. Ein Projekt-Backup liest den gespeicherten Stand. [Hortator-Webeditor und geerbte Funktionen](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md)

### Zwischen Mixer und PADS wechseln

1. Öffne **TRACKS**.
2. Halte **SEL** etwa 0,7 Sekunden.

Die acht Spuren erscheinen als 4×2-Pad-Raster mit Spurnummer, Modell und Pegelanzeige. Halte die Taste erneut, um zu den Mixerzeilen zurückzukehren. Ein kurzer Druck schaltet weiterhin `KEYS`.

![PADS mit acht farbigen Pads, Spurnummern und Pegelanzeigen](manual-lcd/pads.png)

### Tempo und Swing ablesen

Öffne mit **GLO** die Seite **GLOBAL 1/7**. Die Anzeige zeigt BPM, Taktquelle und den Swing-Wert `SWG`. Auf dem 16-Schritt-Lineal verschiebt Swing die Zwischenschläge. Während der Wiedergabe markiert ein Block den aktuellen Schritt der gewählten Spur.

![GLOBAL 1/7 mit BPM, Taktquelle, Swing und Positionsmarker](manual-lcd/global.png)

### Zwei gespeicherte Projekte als Song spielen

**Eine leere Kette vorbereiten.** Öffne bei gestoppter Wiedergabe **SONG 4/4**. Gibt es bereits Zeilen, kannst du auf der jeweiligen Zeile **REC** halten und `DELETE ROW n?` mit **OCT+** bestätigen. Um alle Song-Zeilen zu löschen, wähle mit **KNOB 1** die Position `+`. Halte **REC** und bestätige `CLEAR SONG?` mit **OCT+**. Bei einer leeren Kette ist `+` die einzige Position. Neue Zeilen werden an eine vorhandene Kette angehängt und spielen nach den vorhandenen Zeilen.

Verwende zwei belegte Slots, beispielsweise A und B. Drücke **SEQ** bis **SONG 4/4**. Wähle mit **KNOB 1** die Position `+`, mit **KNOB 2** Slot A und mit **KNOB 3** zwei Wiederholungen. Wähle erneut `+` und füge B mit einer Wiederholung hinzu. Stelle **LOOP** mit **KNOB 4** auf **OFF**. Drücke auf der SONG-Seite **PLAY**. Du hörst A zweimal und danach B einmal, jeweils mit Variation 1.

### Spieltiming und Reglerbewegungen aufnehmen

Für eingespielte Noten wähle vor der Aufnahme unter **GLO → GLOBAL 3/7** mit **KNOB 4** das Raster **QUANT**. **1/16** legt jeden Treffer auf den nächstgelegenen Schritt: auf den laufenden, solange der Treffer vor dessen Mitte kommt, sonst auf den folgenden. **OFF** erhält den zeitlichen Versatz als **NUDGE**. Spiele denselben Rhythmus mit beiden Einstellungen ein und vergleiche die versetzten Schritte auf **STEP**.

Für eine Reglerfahrt wähle auf **TRACKS** mit **ALGORITHM** eine hörbare Spur. Drücke **REC**, starte mit **PLAY** und drehe auf **LFO 1/4** den Regler **RATE** des ersten LFO. Stoppe nach einem Durchlauf. Öffne mit **SEQ** die Seite **MOTION 3/4**. Der Zähler **MOTION** zeigt aufgezeichnete Ereignisse. Mit **KNOB 1** schaltest du ihre Wiedergabe aus und wieder ein. Für einen hörbaren Vergleich weise dem LFO wie unten beschrieben ein Ziel zu.

### Klang schichten, modulieren und absenken

| Aufgabe | Bedienung | Ergebnis prüfen |
| --- | --- | --- |
| Sample unter einen Drum-Sound legen | Wähle die Spur mit **ALGORITHM**. Bei ausgeschaltetem **KEYS** drücke **EDIT**, dann **OCT+**. Wähle auf **LAYER 1/2** ein belegtes **SET**, einen **SLOT** und erhöhe **LEVEL**. | Spiele einen Treffer. Bei **LEVEL 0** hörst du das Modell allein. **OCT-** führt zurück. |
| Stereo-Panorama bewegen | Öffne mit **LFO** die Seite **DEST 4/4**. Wähle mit **KNOB 1–4** nacheinander einen freien Slot, **LFO 1**, **PAN** und eine Tiefe über null. | Spiele die Spur in Stereo. Erhöhe **DEPTH** und vergleiche die Bewegung mit **DEPTH 0**. |
| Eine Spur bei jedem Kick absenken | Spiele ein Pattern mit Kick und einer anhaltenden zweiten Spur. Gehe von **HOME** mit **SELECT** zu **COMP 2/3**. Wähle unter **SRC** die Kickspur. Aktiviere mit der weißen Taste der zweiten Spur deren **DUCK**. | Senke **THRSH**, bis die zweite Spur bei jeder Kick kurz leiser wird. Schalte **DUCK** zum Vergleich wieder aus. |

Auf beiden **LAYER**-Seiten zeigen Balken den Pegel `LEVEL` und die Ausklingzeit `DECAY`. Ein mittig ausgerichtetes Lineal zeigt `TUNE`. Bei `LEVEL` über 0 stehen unten Set und Slot. Bei `LEVEL 0` erscheint `LAYER OFF`.

![LAYER mit LEVEL- und DECAY-Balken, TUNE-Lineal und Sample-Slot](manual-lcd/layer.png)

### Fills, Schrittwerkzeuge und Wiederholungen einsetzen


**Fill spielen.** Halte auf **STEP** einen aktiven Schritt und stelle **PROB** auf `FILL`. Wechsle zu **HOME**, starte das Pattern und halte **REC**. Bei `FILL` in der Kopfzeile hörst du den markierten Treffer. `!FILL` spielt nur außerhalb eines Fills.

**Einen Schritt kopieren.** Halte **SEQ**, bis **TOOLS** erscheint. Halte **F#3** und tippe die weiße Taste des Quellschritts. Halte danach **G#3** und tippe die Zieltaste. Prüfe den kopierten Schritt auf **STEP**. Mit **OCT−** und **OCT+** wechselst du die Schrittbank.

**Einen Schritt live wiederholen.** Halte beim Abspielen **FX** und die weiße Spurtaste zwischen **F3** und **F4**. Die Spur wiederholt ihren Schritt. Lass die Spurtaste los, damit das Pattern an der aktuellen Position weiterläuft.

### Eine Spur mit GRIDS spielen

1. Öffne mit **ARP** die Seite **GRIDS 1/12**. Wähle bei **MODE** mit **KNOB 1** `MAP` für eine Rhythmuskarte oder `EUCL` für gleichmäßig verteilte Treffer.
2. Wähle die Spur mit **ALGORITHM**. Öffne über **SEQ** die Seite **PATTERN 2/4** und stelle **SRC** auf `G-KCK` (Kick), `G-SNR` (Snare) oder `G-HAT` (Hi-Hat).
3. Starte die Wiedergabe. Ändere auf **GRIDS 2/12** die Dichte des gewählten Kanals. Du hörst mehr oder weniger Treffer. Stelle **SRC** wieder auf `STEP`, um die programmierten Schritte der Spur zu hören.

### Spureffekte ausprobieren

Wähle eine Spur mit **ALGORITHM** und starte ein Pattern. Drücke **FX** wiederholt oder drehe **SELECT**, um zur gewünschten Seite zu wechseln.

Auf **FX 3/8** zeigen beschriftete Balken die Send-Pegel für Delay, Reverb und Chorus (`DLY`, `REV`, `CHO`). Der Zahlenwert bleibt auch bei 0 sichtbar.

![FX-Send-Balken mit Beschriftungen und Zahlenwerten](manual-lcd/fx-sends.png)

| Effekt | Einstellen und abhören |
| --- | --- |
| **INSERT 4/8 und 5/8** | Wähle unter **TYPE** `CRUSH`. Ändere **BITS** und vergleiche den Klang auf Seite 5/8 mit **MIX** bei 0 und über 0. |
| **INSERT-Typ `SINE` (SINE FOLDER)** | Nur in Builds mit `GRIND_NATIVE=1` (Preview .21); ein Build mit `GRIND_NATIVE=0` hat neun INSERT-Typen und kein `SINE`. Wähle `SINE` bei **TYPE**; es ist der zehnte Typ, nach `CHOR`. `A` ist `FOLD` (1× bis 4×), `B` ist `SYMM` (Verstärkung der positiven und negativen Hälfte; 64 ist gleich), `C` ist `BIAS` (Phasenversatz von bis zu einer Viertelperiode; 64 ist keiner). Erhöhe **MIX** und `FOLD` und vergleiche die zusätzlichen Obertöne mit `MIX` auf 0. Stille bleibt bei jeder Einstellung still. Der Typ wird wie jeder andere `TYPE` im Projekt gespeichert; kein Projektformat hat sich geändert. Nicht am Gerät gehört oder gemessen. |
| **SRR auf 5/8** | Drehe **KNOB 2** bei **SRR** aus `OFF`. Vergleiche die niedrigere Abtastrate mit `OFF`. |
| **SLICER 6/8** | Stelle **SLCR** auf `GATE`. Wähle mit **PAT** das Raster und ändere **RATE**. Bei einer Spur mit langem Ausklang hörst du, wie der Effekt den Klang im Takt unterbricht. |
| **RESON 7/8** | Wähle unter **MODEL** `STRNG` und ändere **TUNE**. Vergleiche das hörbare Nachschwingen mit **MIX** bei 0. |

[Sequencer](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/04-sequencer.md) · [PERFORM](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/05-playing.md#perform) · [GRIDS](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/09-modulation.md#grids) · [FX](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/08-effects.md)

## GRIND im USB-Webeditor bedienen

### Den FM-1 verbinden

Du brauchst einen FM-1 mit GRIND-kompatibler Firmware, ein USB-Datenkabel und einen Browser mit Web MIDI und SysEx. Chrome oder Edge auf einem Computer sind die einfachste Wahl. Mit der [Editor-Demo](https://dafum.github.io/grind-machine/webapp/editor/?mock) kannst du die Oberfläche zuerst ohne Gerät ausprobieren. Der dort angezeigte FM-1 ist eine Simulation.

1. Verbinde den FM-1 per USB mit dem Computer.
2. Öffne den [GRIND MACHINE Editor](https://dafum.github.io/grind-machine/webapp/editor/).
3. Klicke auf **Connect**.
4. Erlaube MIDI mit SysEx, falls der Browser danach fragt.
5. Öffne den Reiter **GRIND**.

Der Reiter zeigt sieben Generator-Einstellungen und die acht Spuren im Bereich **Keep steps**. Bei älterer kompatibler Firmware erscheinen nur die unterstützten Reiter. Die Demo dient zum Testen der Bedienung. Nutze den Simulator für hörbare Firmware-Wiedergabe.

### Eine Spur im Reiter Sound bearbeiten

1. Öffne **Sound** und wähle unter **Track** eine Spur. Prüfe, ob der FM-1 dieselbe Spur anzeigt.
2. Ändere einen Klangwert im Browser und höre die Spur ab. Drehe anschließend den entsprechenden Regler am FM-1. Der Wert im Browser folgt.

### Ein Preset laden und die Benutzerliste schreiben

1. Wähle die Zielspur und öffne **Presets**.
2. Wähle ein Werks-Preset und klicke auf **Load onto track N**. Spiele einen Treffer auf der Zielspur ab. Das Werks-Preset ändert den Klang der Spur. Bei Benutzer-Presets mit `+FX` werden auch die gespeicherten Effekte geladen.
3. Für ein eigenes Preset wähle in der Benutzerliste einen Slot und klicke auf dessen **Save Tn** für die ausgewählte Spur. Bestätige gegebenenfalls das Überschreiben.
4. Stoppe die Wiedergabe und klicke auf **Write to FM-1**. Warte auf den Abschluss und prüfe den gespeicherten Slot mit **Read FM-1**.

[Web editor](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md)

### Einen Rhythmus erzeugen und variieren

Arbeite in einem Testprojekt oder sichere dein aktuelles Pattern zuerst. Ein neuer Stil kann das Raster und die Schritte aller acht Spuren ersetzen.

1. Stoppe die Wiedergabe am FM-1.
2. Öffne **GRIND**.
3. Wähle in **Style** den Stil **D-Beat**.
4. Klicke auf **Apply role kit**, falls du die acht passenden Instrumentklänge laden möchtest.
5. Bestätige die Änderung der Klänge im Dialog.
6. Starte die Wiedergabe am FM-1.
7. Wähle in **Apply at** zwischen **Next step** und **Pattern end**.
8. Klicke auf **New variation**.

Beim Live-Wechsel meldet der Editor zunächst `Waiting for the selected playback boundary.`, sofern die Änderung noch wartet. Nach der Übernahme zeigt er `Pattern applied.`. **Pattern end** bezieht sich auf die längste Spur. Beim Wechsel beginnen alle Spuren wieder bei Schritt 1.

| Ziel | Bedienung im Reiter GRIND |
| --- | --- |
| Dichte, Charakter und Timing ändern | **Aggression (%)**, **Density (%)**, **Chaos (%)**, **Humanize (%)** und **Mutation**. |
| Einzelnen Treffer oder eine Pause schützen | Unter **Track** die Spur wählen und die Schrittnummer anklicken. Erneutes Anklicken hebt den Schutz auf. |
| Mehrere Markierungen verwalten | **Keep track** schützt die Schritte der gewählten Spur. **Free track** löst diesen Schutz. **Free all tracks** hebt sämtliche Markierungen auf. |
| Letzte GRIND-Änderung umkehren | **Undo** wählen und bestätigen. **Redo** stellt das erzeugte Pattern wieder her. Spätere Schrittänderungen können dabei überschrieben werden. |

### Das Browser-Pattern auf dem FM-1 speichern

Im Browser speicherst du in das geladene Projekt. Wenn am Gerät noch kein Projekt geladen ist, wähle mit **SAVE** am FM-1 einen Slot und speichere dort zuerst.

1. Stoppe die Wiedergabe am FM-1.
2. Öffne **Patterns** im Editor.
3. Klicke auf **Save on FM-1**.
4. Prüfe, ob `Saved slot A on the FM-1.` erscheint. Der Buchstabe entspricht dem tatsächlich gespeicherten Slot.

Öffne anschließend **Projects**, wenn du zusätzlich eine Backup-Datei anlegen möchtest. Das Backup übernimmt den gespeicherten Stand des Slots. [GRIND-Reiter im Quellcode](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/web/editor/tab_grind.mjs) · [Speichern im Reiter Patterns](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/web/editor/tab_patterns.mjs)

Die Reiter **Sound**, **Presets**, **Projects**, **Patterns** und **Samples** ergänzen GRIND. **Projects** sichert und restauriert gespeicherte Slots. Stoppe den Transport vor einer Wiederherstellung oder einem Sample-Upload. Ein abgebrochener Sample-Upload kann den Zielslot leer hinterlassen. Behalte die Originaldatei. `VARY`, die LIVE-Regler, die Stilvorschau und die Ebenensperren bedienst du auf dem FM-1-Panel oder im Simulator. Der USB-Editor benötigt eine USB-Verbindung.

### Ein Projekt sichern und in einem anderen Slot prüfen

1. Stoppe die Wiedergabe und speichere das bearbeitete Projekt auf dem FM-1. Öffne im USB-Webeditor **Projects** und wähle beim Quellslot **Back up**. Prüfe, ob die Datei im Downloadordner liegt.
2. Wähle einen freien Zielslot. Falls du einen belegten Slot verwendest, sichere zuerst auch dessen Inhalt. Klicke am Zielslot auf **Restore here…** und öffne die zuvor heruntergeladene Projektdatei. Prüfe den Zielslot in der Rückfrage, bevor du das Überschreiben bestätigst.
3. Warte auf die Meldung **Restored into** mit dem Zielslot. Klicke auf **Read again**, lade den Zielslot auf dem FM-1 und spiele ein bekanntes Pattern ab.

**Mehrere Slots sichern.** **Back up all** sichert die gespeicherten Projekte einschließlich Variationen und Parametersperren sowie die 96 Benutzer-Presets mit ihren Effekten. Sichere eigene Samples separat als `.fsmp`. Bei **Restore all…** schreibt der Editor zuerst die Presets und danach die enthaltenen Projekte. Bricht der Vorgang ab, zeigt **Already restored** die bereits geschriebenen Einträge. Prüfe diese mit **Read again**, bevor du fortfährst.

### Eine Variation aus einem Slot oder einer Datei kopieren

1. Stoppe die Wiedergabe und lade auf dem FM-1 den Zielslot. Sichere ihn vorher, wenn du seinen Inhalt behalten willst.
2. Öffne **Patterns** und wähle **Copy variation…**.
3. Wähle unter **From** entweder **the FM-1** und den Quellslot oder **a file…** und **Choose a file…**. Bei einer Gesamtsicherung wähle zusätzlich das Quellprojekt.
4. Wähle die Quellvariation und unter **into … (loaded) VAR** die Zielvariation.
5. Wähle **Copy** und prüfe die Zuordnung in der Rückfrage. Das Kopieren ersetzt Schritte und Timing der Zielvariation. Wenn du die Option für die Locks einschaltest, ersetzt der Editor die Parametersperren des gesamten Zielslots. Das betrifft alle seine Variationen. Aus einer Datei werden keine `MOTION`-Ereignisse kopiert.
6. Bestätige die Kopie. Prüfe nach der Meldung `Copied …` die Zielvariation im Raster und höre sie ab. Stoppe anschließend die Wiedergabe und wähle **Save on FM-1**, wenn du das Ergebnis behalten willst. [Patterns](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md#patterns)

### Ein Sample-Set sichern und zurückspielen

1. Verbinde den FM-1 mit dem Webeditor und öffne **Samples**. Die Karten **USR1**, **USR2** und **USR3** zeigen die gespeicherten Sets. Notiere den Namen und die Anzahl der Samples im Quellslot.
2. Wähle auf dessen Karte **Back up**. Prüfe, ob die Datei mit der Endung `.fsmp` im Downloadordner liegt.
3. Stoppe den FM-1. Wähle einen leeren Zielslot oder sichere zuerst dessen Inhalt. **Restore…** ersetzt das gesamte Set im Zielslot.
4. Klicke auf der Zielkarte auf **Restore…** und wähle die gesicherte Datei. Lass den FM-1 angeschlossen, bis der Editor die Wiederherstellung bestätigt.
5. Vergleiche Namen und Anzahl auf der Zielkarte. Höre mit **Play** ein bekanntes Sample ab.

### Eine einzelne WAV-Datei importieren

1. Stoppe die Wiedergabe und öffne **Samples**. Wähle **Load a sound file…** und öffne eine WAV-Datei.
2. Ziehe **Start** und **End** in der Wellenform auf den benötigten Ausschnitt.
3. Wähle bei **Set** den Zielslot und bei **Into** die Aktion zum Hinzufügen. Prüfe, ob Platz vorhanden ist. Eine niedrigere **Rate** benötigt weniger Speicher.
4. Klicke auf **Preview** und höre den Ausschnitt ab. Klicke auf **Add to USR1**, wenn USR1 dein Ziel ist. Warte auf den Abschluss und prüfe den neuen Eintrag mit **Play**.

### Einen Loop schneiden und auf den FM-1 schreiben

1. Sichere ein bereits belegtes Zielset. Stoppe die Wiedergabe und öffne auf dessen Karte **Chop a sound…**. Wähle eine WAV-Datei.
2. Wähle **Auto**, um Anschläge zu erkennen, **Beats** für ein musikalisches Raster oder **Equal** für gleich lange Teile. Bei **Auto** regelt **Sensitivity** die Zahl der Schnitte. Bei **Beats** gib das Tempo ein oder wähle **Detect**.
3. Klicke auf eine Schnittmarke und ziehe sie an die gewünschte Stelle. Ein Klick in die Wellenform ergänzt eine Marke, ein Doppelklick entfernt sie. Klicke zum Vorhören auf eine Slice-Nummer.
4. Prüfe vor dem Schreiben, wie viele Teile in den Zielslot passen. Ein Set fasst maximal 16 Samples. Klicke zum Schreiben auf **Add 4 slices to USR1**, wenn vier Slices in USR1 passen. Auf der Schaltfläche stehen die tatsächliche Anzahl und der Zielslot. Warte auf den Abschluss und höre einen neuen Eintrag mit **Play** ab.

**Wann wird geschrieben?** Hinzufügen, Ersetzen und Schneiden übertragen das ganze Set sofort beim Bestätigen. Nach Verschieben, Umbenennen oder Löschen eines Samples wähle auf der Karte **Write USR1** (für Slot 1). **Undo changes** lädt den Gerätestand erneut. Bricht ein Upload ab, kann der Zielslot leer sein. Lass den Editor offen und schreibe das dort vorhandene Set erneut oder sichere es mit **Save as file**.

### Die Slices auf dem FM-1 spielen und aufnehmen

1. Wähle mit **ALGORITHM** die Spur. Öffne mit **EDIT** die Klangseiten und wähle auf der ersten **SOUND**-Seite mit **KNOB 1** das Modell `SAMPL`.
2. Wähle auf **SOUND 2/5** unter **SET** das Set mit deinen Slices, etwa `USR1`.
3. Stelle auf **SOUND 4/5** den Regler **PLAY** auf `CHOP`.
4. Aktiviere **KEYS** mit **SEL** am FM-1. Spiele die ersten weißen Tasten. Sie wählen Samples 1–16 in der Reihenfolge des Sets. Bei Slice 5 von 12 zeigt das Display `CHOP 5/12`. Schwarze Tasten und weiße Tasten ohne zugewiesenes Sample bleiben stumm.
5. Schalte die Spur für die Live-Aufnahme scharf und spiele die Slices wie im Aufnahmeabschnitt beschrieben ein. Spiel das Pattern anschließend ohne Aufnahme ab. Jeder aufgenommene Schritt spielt den Slice, den du eingespielt hast.

Mit `PLAY KEY` spielen die Tasten das unter **SLOT** gewählte Sample in verschiedenen Tonhöhen. In `CHOP` wählt MIDI-Note 60 (C4) Sample 1, Note 61 Sample 2 und so weiter. Die Auswahl wiederholt sich nach 16 Noten.

| Einstellung | Wirkung |
| --- | --- |
| **LOOP** → `LOOPI` auf **SOUND 5/5** | Wiederholt den Bereich von **START** bis **END** auch nach dem Loslassen der Taste. Der nächste Treffer der Spur, ein Choke oder **STOP** beendet die Schleife. |
| **LOOP** → `ONE` auf **SOUND 5/5** | Spielt von **START** bis **END**, unabhängig von der Notenlänge. |
| **CUT** → `ON` auf **SOUND 4/5** | Ein neuer Treffer beendet das noch klingende Sample derselben Spur. Bei `OFF` können sich Treffer überlagern. Der **CUT**-Regler auf der GRIND-Live-Seite stoppt die Wiedergabe. |

[Sample-Modell](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/07-sounds.md#samples)

## MIDI und USB-Audio anschließen

Die Standard-Preview ohne Bluetooth bietet USB-MIDI und USB-Audio. Wähle am Gerät im Menü **USB AUDIO** die Kanalbelegung für deine DAW.

| Modus | Eingangskanäle in der DAW |
| --- | --- |
| `2 CH` | Stereo-Master auf 1-2 |
| `10 CH MIX` | Acht Mono-Spuren auf 1-8 und Stereo-Master auf 9-10 |
| `10 CH FX` | Acht Mono-Spuren auf 1-8 und Effektreturns für Chorus, Delay und Hall auf 9-10 |

Beim Wechsel zwischen 2 und 10 Kanälen meldet sich das Gerät nach dem Schließen des Menüs erneut an. Der Wechsel zwischen `10 CH MIX` und `10 CH FX` erfolgt direkt. Wähle die Eingänge in der DAW bei Bedarf neu. [USB-Audio](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/11-usb-audio.md) · [MIDI](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/10-midi.md)

### MIDI-Controller zuweisen und die Clock wählen

1. Verbinde einen MIDI-Controller, der CC-Daten sendet. Wähle am FM-1 die gewünschte Spur und öffne die Seite des Zielreglers.
2. Halte **GLO**, drücke die Taste **G4** und lasse **GLO** los. Bei `LEARN: TURN OR PRESS` drehe den Zielregler.
3. Bewege den Regler am Controller. Prüfe, ob die Anzeige dessen CC-Nummer und den gewünschten Spurparameter nennt. Beende mit **OCT+**. Bewege den Controller erneut und prüfe die Wertänderung.

| Aufgabe | Einstellung | Prüfung |
| --- | --- | --- |
| Der DAW folgen | Auf **GLOBAL 1/7** unter **CLK** die Quelle **USB** wählen. In der DAW die MIDI-Clock-Ausgabe zum FM-1 aktivieren. | Starte die DAW. Die Schritte laufen im DAW-Tempo, der Temporegler zeigt `CLK USB`. |
| Die DAW vom FM-1 takten | **CLK INT** und auf **SYSTEM 2/7** **SYNC USB** wählen. Die DAW auf externe MIDI-Clock stellen. | **PLAY** am FM-1 startet den Empfänger, **STOP** hält ihn an. |
| Eingehende Noten verteilen | **SYSTEM 2/7 → ROUT**: **NOTE** nutzt die Drum-Noten auf **CH**, **SEL** spielt die gewählte Spur tonal auf **CH**, **TRACK** ordnet Kanal 1–8 den Spuren 1–8 zu. | Sende bei **TRACK** Note 60 auf Kanal 2. Spur 2 erklingt in ihrer Grundstimmung. |
| Controllerdaten weiterleiten | Für einen Controller am TRS-Eingang **GLOBAL 3/7 → THRU ON** wählen und die USB-MIDI-Eingabe in der DAW beobachten. | Eine gespielte Note oder ein CC erscheint am USB-Ausgang des FM-1. |

### Reglergeschwindigkeit und Tastenbeleuchtung einstellen

Halte **HOME** etwa 0,7 Sekunden. Das Menü hat im GRIND-Build 13 Zeilen, darunter **MOTION** für PIXEL FORGE, und scrollt nach der zwölften. Wähle mit **SELECT** die Zeile **ACCEL** und mit **KNOB 1** den Wert **OFF** für genau einen Werteschritt pro Rastung. Für Orientierung im Dunkeln wähle **BACKLIGHT → DIM LO**. Die unbetätigten Tasten leuchten schwach. Für die Displayfarben verwende **COLOR**. Halte **HOME** erneut, um das Menü zu schließen und zu speichern.

## Geräteeinstellungen zurücksetzen und Kalibrierung abbrechen

### Geräteeinstellungen zurücksetzen

Der Reset setzt unter anderem Farbthema, USB-Audio, Hintergrundbeleuchtung, Tastenbelegung sowie den GRIND-Stil und den Umschaltpunkt zurück. **MOTION** steht danach wieder auf `FULL`. Gespeicherte Projekte, Presets und Samples bleiben erhalten.

1. Halte **HOME**, um das Gerätemenü zu öffnen.
2. Wähle mit **SELECT** die Zeile **RESET TO DEFAULT**.
3. Drücke **OCT+**. Die Zeile zeigt `SURE?`.
4. Drücke innerhalb von etwa 1,5 Sekunden erneut **OCT+**.

`DEFAULTS SET` bestätigt den Reset.

### Eine begonnene Kalibrierung abbrechen

1. Halte bei einer Tastenabfrage eine Taste etwa 1,5 Sekunden gedrückt. Bei einer Reglerabfrage drückst du kurz eine Taste.
2. Prüfe, ob `SETUP CANCELLED` erscheint.

Die bisherige Tasten- und Reglerbelegung bleibt erhalten. Nach etwa 30 Sekunden ohne Eingabe bricht die Kalibrierung ebenfalls ab. [Gerätemenü](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/ui_menu.c) · [Kalibrierung](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/ui_input.c)

## Song-Ausschnitte im Terminal untersuchen

Starte Python 3 im Repository-Verzeichnis. **list** zeigt die verfügbaren Titel. **compare** vergleicht viertaktige Fenster mit den 22 GRIND-Stilen. Beide Befehle lesen Daten lokal.

```sh
python3 tools/songs_pattern.py list assets/songs/rhythm_songs.json
python3 tools/songs_pattern.py compare assets/songs/rhythm_songs.json
```

Mit `show` und einem Titel aus der Liste zeigst du ein einzelnes Fenster an. `--bar` legt seinen Starttakt fest, `--shift` verschiebt die Treffer um ganze Sechzehntel. Für einen Transfer zeigt `python3 tools/songs_pattern.py send --help` die Optionen. `send` benötigt `mido` und `python-rtmidi`, einen gestoppten FM-1 und ein geladenes Projekt. Sichere das Zielpattern zuerst. `--save` speichert nach dem Schreiben. [Werkzeug und Referenzdaten](https://github.com/DaFum/grind-machine/tree/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/assets/songs)

## Firmware installieren oder wiederherstellen

### Eine Preview-Installation vorbereiten

> **Achtung:** Die GRIND-Previews sind laut Projekt für physische FM-1-Geräte nicht qualifiziert. Ein Firmwarewechsel kann das Gerät vorübergehend unbenutzbar machen. Beginne bei unbekannter Gerätevariante oder ungeklärter Wiederherstellung im [Browser-Simulator](https://dafum.github.io/grind-machine/#play).

1. Ermittle die genaue Gerätevariante und die bisherige Firmware. Sichere Projekte, Presets, Samples und Einstellungen, soweit dein Ausgangssystem das unterstützt.
2. Lade den FM-1 auf. Verwende ein bekannt funktionierendes USB-Datenkabel.
3. Halte den offiziellen Updater, die passende Originalfirmware und den Wiederherstellungsweg bereit. Stelle vor Schritt 4 sicher, dass jede Bedingung in Abschnitt 3 der [GRIND-Installationsanleitung](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md) erfüllt ist (bekannte Firmwareversion, Sicherung der gespeicherten Daten, geladenes Gerät, bewährtes Datenkabel, vorher erreichter Wiederherstellungsweg). Die ältere Upstream-Geräteanleitung ist ein historisches Dokument und nicht das Verfahren für GRIND-Previews.
4. Vergleiche das Paket mit **Preview .21** (`grind-machine-ce2b278.fwsc`), Quellstand `ce2b278`, und den Prüfsummen desselben Releases (`SHA256SUMS.txt`). Veröffentlichte GRIND-Pakete sind die Variante `GRIND_NATIVE=1` (**Native1**; sie startet mit BLAST IGNITION). Ein Build mit `GRIND_NATIVE=0` (**Native0**) wird hier nicht veröffentlicht und zeigt den HORTATOR-Titel. Installiere nicht aus Preview .20: Tag und Assets nennen verschiedene Commits. GRIND-Pakete tragen die Identität `FM-1_984`. Ein USB-Portname allein identifiziert das Firmwarepaket nicht. Das vollständige Verfahren mit Abbruchbedingungen steht in der [GRIND-Installationsanleitung](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md) (englisch).
5. Installiere die geprüfte Datei mit `python3 tools/fm1_install.py grind-machine-<commit>.fwsc` (vorher nur lesend `--info`; das Werkzeug braucht einen Checkout des Repositorys sowie `mido` mit `python-rtmidi`, siehe Installationsanleitung). Lass das Gerät während des Schreibens verbunden und halte bei unerwarteten Meldungen an. Der [GRIND-Webinstaller](https://dafum.github.io/grind-machine/webapp/installer/) ist nicht gleichwertig: Er holt sein eigenes Paket (angezeigt als `drum-X.Y.Z+<Commit>`) und schreibt nicht die Datei, deren Prüfsumme du geprüft hast; ein gleicher Commit beweist keine gleichen Bytes.

[Preview-Paket](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.21) · [GRIND-Installationsanleitung](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md) · [Kompatibilität](https://github.com/DaFum/grind-machine/blob/main/docs/grind/compatibility.md)

### SAFE START und Rückkehr zur Originalfirmware

1. Schalte den FM-1 aus. Halte **SEQ** beim Einschalten gedrückt, bis `SAFE START` und `NO AUDIO - USB UPDATE READY` erscheinen.
2. Lass **SEQ** los. In diesem Zustand bleibt die USB-Updatefunktion verfügbar. Die Drum-Engine startet nicht. Schalte zum Verlassen aus.
3. Verwende für die reguläre Rückkehr **M-UPGRADE** und das passende offizielle FM-1-Paket. M-VAVE listete am 28. November 2026 **V16**. Prüfe vor dem Schreiben, welche Firmware für dein Gerät und dein Verfahren vorgesehen ist.
4. Wenn die normalen Updatewege scheitern, prüfe den Projektleitfaden für macOS im USB-Bootmodus. Dieser Weg erwartet ausdrücklich das geprüfte **V15**-Paket mit SHA-256-Präfix `db1642b2`. Er setzt ein erkanntes `WL80UBOOT1.00`, den dokumentierten Flash-Helfer und ein vollständiges Backup voraus.

Ein erkanntes USB-MIDI-Gerät, ein geladener Firmware-Container oder `Resuming OTA recovery` ist ein Zwischenstand. Bei `Timed out waiting for a MIDI device response` während der Übertragung ist der Schreibvorgang nicht als abgeschlossen bestätigt. Schließe andere MIDI-Programme, prüfe die Verbindung und folge dem dokumentierten Wiederherstellungsweg. Sichere das Fehlerprotokoll zur Diagnose.

[M-VAVE Downloads](https://www.m-vave.com/download) · [macOS-Wiederherstellung](https://github.com/DaFum/grind-machine/blob/main/docs/RECOVERY.md)

## Fehler beheben

### Gerät und Firmware

| Symptom oder Meldung | Wahrscheinliche Ursache | Prüfung | Abhilfe |
| --- | --- | --- | --- |
| Kein Ton | Transport gestoppt, Lautstärke niedrig oder Spuren stumm. | Prüfe Lauflicht, **MASTER**, Spurpegel und Solo/Mute. | Starte **PLAY**, prüfe den Audioausgang und hebe die betreffenden Stummschaltungen auf. |
| `LOAD FAILED: SLOT …` beim Einschalten | Der zuletzt gespeicherte Slot lässt sich nicht laden. | Prüfe, ob `START NEW PROJECT?` erscheint. | Drücke **OCT+**, um die Startauswahl zu vergessen, oder **OCT-**, um sie beim nächsten Start erneut zu versuchen. In beiden Fällen startet das Werkskit. |
| `SAVED (RAM)` am FM-1 | Der Firmware steht kein unterstützter Flash-Speicher zur Verfügung. | Prüfe den Flash-Typ und die Kompatibilität mit der installierten Firmware. | Sichere zugängliche Daten vor dem Ausschalten. Änderungen im RAM gehen dabei verloren. |
| MIDI-Zeitüberschreitung beim Update | Der Updater erhielt keine erwartete MIDI-Antwort. | Prüfe Phase, Gerätemeldung und USB-Datenverbindung. | Folge dem Wiederherstellungsabschnitt und sichere das Protokoll. |
| `NO CHANGE` bei `MUT` | Die Mutation hat keine Änderung ergeben. | Prüfe `KEEP` und bei einer Spurmutation die Ebenensperren. | Versuche eine weitere Variation oder gib gezielt Schritte beziehungsweise Ebenen frei. |
| `TRACK DIFFERS` bei `MUT` | Die Spurkonfiguration wird nicht unterstützt. | Prüfe unter **PATTERN** die Quelle `SRC` und die Division `DIV`. | Wähle für die betreffende Spur eine unterstützte Quelle und Division, etwa `STEP` und `1/16` anstelle von `16T`. |
| `KEEP DOES NOT FIT` | Geschützte Schritte passen nicht ins Zielraster. | Vergleiche die geschützten Positionen mit den neuen Spurlängen. | Löse nur die betroffenen Markierungen oder wähle einen passenden Stil. |
| `NOT APPLIED` | Schritte, Timing oder `KEEP` haben sich nach dem Vorbereiten geändert. | Prüfe die letzten Änderungen am Panel oder im Browser. | Löse die Erzeugung erneut aus. |
| `STOP THE SONG` | Eine Song-Kette läuft. | Prüfe die Seite `SONG`. | Stoppe die Wiedergabe und wiederhole die Aktion. |
| `STOP FIRST` bei `KIT` | Der Transport läuft. | Prüfe die Transportanzeige. | Stoppe mit **PLAY** und bestätige `ROLE` erneut mit zwei Drehungen. |
| `AGAIN: ROLE KIT` erscheint erneut | Das Bestätigungsfenster ist abgelaufen. | Achte auf die Zeit zwischen den beiden Drehungen. | Drehe zweimal zügig nach rechts. |
| `NOTHING TO UNDO` | Der aktuelle Zustand enthält keine verfügbare GRIND-Änderung. | Prüfe, ob eine Erzeugung übernommen wurde. | Lade bei Bedarf die gespeicherte Projektfassung. Beachte die Rückfrage beim Verwerfen von Änderungen. |
| `PREVIEW WAITS` | Eine GRIND-Änderung wartet auf Übernahme. | Prüfe `WHEN` und den Transport. | Warte auf die Umschaltgrenze oder stoppe, um die wartende Änderung zu verwerfen. |
| `PENDING END` | Eine Spurmutation wartet auf das Pattern-Ende. | Prüfe, ob das längste Pattern noch läuft. | Warte bis zum Ende. |
| `LOCKED` bei `MUT` auf `LOCKS` | Alle Ebenen der Spur sind gesperrt. | Prüfe `RHY`, `TIME` und `TMBR`. | Gib mindestens eine Ebene mit `FREE` frei. |
| `FM ONLY` | TIMBRE, BRUTAL oder eine reine Klangmutation betrifft eine Spur, die nicht auf dem Modell `FM` liegt. | Prüfe das Modell auf der ersten **SOUND**-Seite. | Wähle für die Spur das Modell `FM` oder gib auf `LOCKS` `RHY` oder `TIME` frei. |

### USB-Webeditor

| Symptom oder Meldung | Wahrscheinliche Ursache | Prüfung | Abhilfe |
| --- | --- | --- | --- |
| Reiter **GRIND** fehlt | Die Firmware stellt die GRIND-Befehle für den Editor nicht bereit. | Vergleiche den Build des FM-1 mit der Preview im Installer. | Nutze für einen Gerätetest eine passende Firmware. Öffne für einen Test ohne Gerät die Editor-Demo. |
| Backup enthält das alte Pattern | **Projects** liest den gespeicherten Slot. | Prüfe die Speichermeldung unter **Patterns**. | Stoppe den FM-1, speichere mit **Save on FM-1** und erstelle das Backup erneut. |

### Simulator und Browserspeicher

| Symptom oder Meldung | Wahrscheinliche Ursache | Prüfung | Abhilfe |
| --- | --- | --- | --- |
| **ARP** zeigt nur `GRIDS` | GRIND wurde beim Build nicht aktiviert. | Prüfe den Build-Schalter und ob du die Seitenfolge vollständig durchlaufen hast. | Baue den Simulator mit `GRIND_NATIVE=1` und lade die neu gebaute Seite. |
| Der Simulator meldet `This browser blocks storage here` oder `Saving to this browser failed`. | Der Browser konnte den IndexedDB-Speicher nicht öffnen oder beschreiben. | Prüfe, ob die Website im aktuellen Browserprofil Daten speichern darf. | Lass die Seite offen. Sobald der Speicher wieder verfügbar ist, speichere erneut, bevor du die Seite schließt. |

## SOUND MORPH und die Session-Datei

> **Stand:** SOUND MORPH und die Session-Übertragung (BE05, gemergt in #62, #64 und #65) sind in Preview .21 enthalten. Sie sind aus Quellcode, Host-Tests und CI abgeleitet, nicht auf einem Gerät gemessen. Die Seitenzahlen zählen die ARP-Familie in Preview .21 (`3/12` bis `12/12`); Preview .19 zeigt `3/11` bis `11/11` und hat keine MORPH-Seite.

### Eine FM-Spur zwischen zwei Klängen morphen

Die neunte GRIND-Seite, `MORPH` (Fußzeile `11/12`, nach `BRUTAL`; `PIXEL FORGE` ist die zehnte, `12/12`), spielt die gewählte Spur auf dem Modell `FM` zwischen zwei Klängen, die du aufnimmst.

1. Wähle mit **ALGORITHM** eine Spur auf dem Modell `FM` und stelle ihren Klang ein.
2. Öffne mit **ARP** die Seite mit `POS`, `CAP A`, `CAP B` und `MORPH`. Drehe **KNOB 2** (`CAP A`) in die rechte Raste: Der aktuelle FM-Klang der Spur wird Ende A. Der Regler ruht bei `--`.
3. Ändere den Klang und drehe dann **KNOB 3** (`CAP B`) in die rechte Raste für Ende B.
4. Stelle `POS` (0–100) mit **KNOB 1** ein: 0 ist A, 100 ist B. Schalte `MORPH` mit **KNOB 4** ein.
5. Spiele die Spur. Jeder Anschlag klingt bei `POS` zwischen A und B. Eine bereits klingende Stimme behält ihre Werte vom Anschlag. Eine `POS`-Änderung wirkt ab dem nächsten Schritt oder Roll; ein laufender Roll behält sein gemerktes `POS` nur, solange die beiden Aufnahmen kompatibel bleiben. Ein späterer Anschlag des Rolls kann neue Endpunkte oder Automation nutzen, und macht eine neue Aufnahme das Paar unkompatibel, wird der Rest des Rolls nicht mehr gemorpht (`TIMBRE`-Kontur, Automation, Parameter-Locks und LFOs wirken wie gewohnt weiter).

Die Grafik sagt in Worten, was fehlt: `EMPTY: CAP A AND CAP B`, `A CAPTURED: CAP B`, `B CAPTURED: CAP A`, `READY: MORPH ON`, `ON: NEXT HIT AT POS`. Eine Spur auf einem anderen Modell meldet `FM ONLY`, und ein Wechsel der Spur auf ein anderes Modell löscht beide Aufnahmen (zurück auf `FM` zeigt die Seite `EMPTY: CAP A AND CAP B`). Beide Aufnahmen müssen außerdem in `RATIO` und im `BRUTAL`-`MODE` übereinstimmen: Weicht eines davon ab, zeigt die Seite `MODEL MISMATCH: CAP AGAIN` und `MORPH` lässt sich nicht einschalten. Stetige Regler wie `INDEX` dürfen abweichen.

Der Morph liegt unter **MOTION** und Parameter-Locks: Ein gelockter oder aufgenommener Wert gewinnt. Er endet (`MORPH` aus) bei einer manuellen Änderung des Grundklangs, **INIT SOUND**, einem bestätigten Preset-Laden, einer `MODE`- oder `BRUT`-Änderung auf `BRUTAL` oder einem Modellwechsel. Eine **PRESETS**-Vorschau setzt ihn aus. Der Zustand gehört zur Session und wird nicht mit einem Projekt gespeichert.

### Die Session im Webeditor sichern und zurückspielen

Der Reiter **GRIND** des Editors zeigt ein Feld **Session (BRUTAL EVOLUTION)**, wenn die FM-1-Firmware den Session-Transfer anbietet (Editor-Protokoll Minor 6, Capability 0x400). Die Session ist das, was nur im RAM lebt: die `TIMBRE`-Rezepte der acht Spuren, die `MORPH`-Endpunkte mit `POS` und `MORPH` an oder aus sowie die `KEEP`-Maske.

| Schaltfläche | Wirkung |
| --- | --- |
| **Read session** | Liest einen konsistenten Zustand von der FM-1. Ändert sich die FM-1 während des Lesens, sagt der Editor es und du liest erneut. |
| **Save package** | Speichert eine JSON-Datei (`grind-be-session`) mit der Session und den Mustern, gegen die sie gelesen wurde. |
| **Save bare record** | Speichert nur den 576-Byte-Datensatz `.bev1`. Er lässt sich nicht gegen die Muster der FM-1 prüfen. |
| **Session file**, **Apply file** | Datei wählen, dann anwenden. Vor deiner Bestätigung wird nichts an die FM-1 gesendet. |

Das Anwenden ersetzt Rezepte, Endpunkte und `KEEP` auf der FM-1. Ein Import, der etwas ändert, verwirft das **UNDO** der FM-1; wendest du eine Session an, die die FM-1 schon hat, ändert sich nichts und **UNDO** bleibt (das Feld meldet „The FM-1 already had this session: nothing changed."). Die FM-1 übernimmt alles in einem Schritt oder gar nicht. Lesen und Anwenden werden beide abgelehnt, solange eine Song-Kette läuft, eine externe Clock führt, ein Restore, Sample-Upload oder Update läuft oder ein Preset vorgehört wird. Das Anwenden wird zusätzlich abgelehnt, solange der Transport spielt oder ein PLAY ansteht, solange ein Slot- oder Variations-Cue oder ein GRIND-Muster wartet oder erzeugt wird, und bei einem Datensatz mit eingeschaltetem `MORPH`, wenn eine Spur mit `MORPH` an keine `FM`-Stimme ist (`MORPH NEEDS AN FM VOICE`); das Lesen blockieren diese Fälle nicht. Ein Lesen oder ein Import wird außerdem abgelehnt, wenn sich der exportierte Zustand während des Vorgangs ändert (eine Eingabe am Panel) oder die Verbindung wechselt: Das Token ist dann veraltet. Ein laufender Import endet zusätzlich bei **STOP**, **CUT**, fünf Sekunden ohne Anfrage oder wenn ein GRIND-Muster zugelassen wird; ein Lesen hat keinen solchen Besitzer und keine Frist, und ein **STOP**, das kein exportiertes Byte ändert, verdirbt es nicht. Eine Ablehnung vor dem Commit schreibt nichts; lies die Session erneut. Die Prüfung gilt nur für die laufende Übertragung und bei einem Paket dafür, dass Muster und Regler der FM-1 noch denen entsprechen, mit denen das Paket gespeichert wurde; **eine früher gespeicherte Datei ersetzt neuere KEEP-, Rezept-, Morph- oder Layer-Lock-Einstellungen** nach deiner Bestätigung, und ein nackter Datensatz hat gar keine solche Prüfung. Eine Ablehnung vor der Bestätigung des Commits durch die FM-1 lässt den Live-Zustand unverändert; eine verlorene Antwort ist keine Ablehnung: Bleibt die Antwort auf den Commit aus, verbinde neu und lies die Session, um zu sehen, ob sie angewendet wurde. Ist der Commit einmal bestätigt, gilt der Import, was danach auch passiert. Nach dem Anwenden liest der Editor die Session zurück: „Applied and verified" heißt, sie entspricht dem Gesendeten; schlägt das Zurücklesen fehl oder weicht ab, meldet das Feld den Import als angewendet, aber ungeprüft, und du liest erneut (ein Fehler beim Zurücklesen heißt nicht, dass nichts geschrieben wurde). Samples und Presets, auf die sich der Klang bezieht, sind nicht Teil der Datei und werden nie geprüft.

**Sichere die Session, bevor du den Kontext ersetzt.** Rezepte, Endpunkte, `POS`, `MORPH` und `KEEP` gehen verloren, wenn die FM-1 ein Projekt lädt oder ein Cue das Muster oder die Variation wechselt, auch bei laufendem Gerät; der Rückweg zum früheren Slot oder zur früheren Variation holt sie nicht zurück. Die Layer-Locks (`RHY`, `TIME`, `TMBR`) sind deine Einstellung und bleiben. Ein Paket prüft, dass Muster und Regler der FM-1 den gespeicherten entsprechen, stellt sie aber nicht wieder her: Spiele zuerst das passende Projekt separat zurück.

### MOVE: wie weit die LFOs alle Spuren bewegen

> **Stand:** `MOVE` ist BRUTAL EVOLUTION BE06 (T15 bis T17, gemergt in #67) und in Preview .21 enthalten. Es ist aus Quellcode, Host-Tests und CI abgeleitet, nicht auf einem Gerät gehört oder gemessen; die Zielkosten eines nicht neutralen `MOVE` sind nicht gemessen.

Die Seite `LIVE` (vierte GRIND-Seite, Fußzeile `6/12`: `SINK`, `SWELL`, `CUT`) hat einen vierten Regler, **KNOB 4** `MOVE`, 0–200 %. Die Grafik zeigt `MOVE ALL` und den Wert, zum Beispiel `MOVE ALL 100%`: ein Wert für alle acht Spuren.

`MOVE` skaliert nur, wie weit die LFOs ein Ziel bewegen, nicht den eingestellten Klang. Bei 100 % ist alles genau wie vorher. Bei 0 % lassen die skalierten LFO-Wege ihr Ziel auf dem eingestellten Wert stehen; bei 200 % bewegen sie es doppelt so weit, weiterhin innerhalb des Reglerbereichs. Die Reglerwerte, `POS` und an/aus von `MORPH`, die aufgenommenen Endpunkte und die LFO-Einstellungen (Tiefe, Rate, Phase, Zufall) bleiben unverändert. Bei 0 % laufen die LFOs im Hintergrund weiter, ein Hochdrehen von `MOVE` setzt also dort fort, wo sie gerade sind; die Klangquelle selbst wird nicht stummgeschaltet.

`MOVE` skaliert die LFO-Bewegung nur dieser Ziele:

- auf einer Spur mit dem generischen Modell `FM`: `TUNE`, `DECAY`, `INDEX`, `MDEC`, `SWEEP`, `FBK` (nicht `RATIO`, nicht `VEL`) sowie die `TIMBRE`-Kontur auf `INDEX`, `MDEC` oder `FBK`;
- `LEVEL`, `PAN`;
- der Resonator: `DECAY`, `MIX`, `TONE`, `POS`, die Feinstimmung des LFO-Wegs `R.TUN` und `STRCT` nur mit dem Modell `STRNG`, `PIPE` oder `MODAL` (nicht `CHORD`);
- das Filter `CUT` und `RESO`, `SRR` sowie `DST`, `CHO`, `DLY` und `REV`;
- `MIX` des INSERT und seine Regler A, B und C für den laufenden Typ: die Drives (`SOFT`, `HARD`, `FOLD`, `FUZZ`), die gesweepten Typen (`PHASR`, `FLANG`, `CHOR`) und `SINE`; bei `CRUSH` nur C (der Tiefpass), nicht `BITS` und `RATE`. Solange der INSERT `OFF` ist oder nach einem Typwechsel ein vorheriger Typ noch ausblendet, werden A, B und C nicht skaliert.

Alles andere bewegt sich wie bisher, auch bei 0 %: Regler anderer Modelle, Auswahlen und stufige Werte, `VARY`, `SINK`, `SWELL`, `CUT`, Gate und Velocity, Clock, Mikrotiming und Swing sowie Geschwindigkeit und Phase des LFO selbst.

`MOVE` ist ein Live-Regler: Er wird **nicht mit einem Projekt gespeichert**. Ein Projekt, gespeichert bei beliebigem `MOVE`, ist dieselbe Datei wie eines bei 100 %, und Projekte von vor `MOVE` laden mit 100 %. Er kehrt auf 100 % zurück beim Laden eines Projekts, beim Musterwechsel eines Cues, bei **INIT ALL** und beim Einschalten.

**MOVE in der Session-Datei.** Eine Session-Datei enthält `MOVE` (Header-Byte 10 des `.bev1`-Datensatzes; das Layout bleibt gleich). Das Lesen der Session nimmt das aktuelle `MOVE` mit; ändert sich `MOVE` während des Lesens, ist das Lesen veraltet und du liest erneut. Das Anwenden setzt das `MOVE` der Datei im selben einzigen Schritt wie den Rest. Eine Datei, die sich nur in `MOVE` unterscheidet, wird einmal angewendet; eine identische Datei ändert nichts. Firmware mit `MOVE` bietet Editor-Protokoll Minor 7 und Capability 0x800 neben 0x400. Auf älterer Firmware mit Session-Transfer, aber ohne `MOVE` (0x400 ohne 0x800) lehnt der Editor eine Datei, deren `MOVE` nicht 100 % ist, ab, bevor er etwas sendet, sagt, dass die FM-1 aktualisiert werden muss, und sperrt **Apply file**; eine solche Datei wird nie mit stillschweigend verworfenem `MOVE` angewendet.

## Prüfstand

Diese Ausgabe dokumentiert die Firmware-Basis [Preview .21](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.21) (`grind-v0.1.0-preview.21`, Commit `ce2b278`, Firmware-Tree `92ec554`). Sie nennt nicht den Commit, der sie selbst enthält; die Identität eines veröffentlichten Builds steht in dessen Release-Notes. Gegenüber Preview .19 (`b926606`) ergänzt es BE04 SINE FOLDER, BE05 SOUND MORPH mit der Session-Datei, BE06 MOVE, die MORPH-Seite (PIXEL FORGE rückt dadurch von `11/11` auf `12/12`) und interne Vereinfachungen, die keinen Regler ändern. Die Firmware zeigt `1.0.1`, der Preview-Tag identifiziert den GRIND-Build. Die Bedienabläufe wurden mit Firmware-Quellcode, Webeditor und der Seitenliste des Simulators abgeglichen. Die Abbildungen verwenden LCD-Aufnahmen aus dem Firmware-Renderer des Host-Tests. Die Aufnahmen in `docs/manual-lcd/` zeigen noch den Stand von Preview .10. Seitenfußzeilen, Farben und die LOCKS-Matrix weichen deshalb vom aktuellen Display ab. Für TIMBRE, BRUTAL, MORPH, MOVE und PIXEL FORGE gibt es noch keine Abbildungen.

Automatisierte Browser-Prüfungen in der Veröffentlichungsroutine ersetzen keine Prüfung auf einem physischen FM-1. Für diese Ausgabe wurde kein Firmwarepaket auf Hardware installiert. Das Verhalten von TIMBRE, BRUTAL, SINE FOLDER, MORPH, MOVE und PIXEL FORGE ist aus Quellcode, Host-Tests und CI abgeleitet, nicht am Gerät gemessen oder gehört. [Veröffentlichungsroutine](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/.github/workflows/grind-preview.yml)

## Glossar

| Begriff | Bedeutung |
| --- | --- |
| Bank | Gruppe von 16 Schritten, die über die weißen Tasten erreichbar ist. |
| BRUTAL | Perkussionsmodus einer FM-Spur (`METAL`, `GROWL`, `CHAOS`, `NOISE`) mit Intensität `BRUT`. |
| Cue | Vorgemerkter Wechsel zu einem anderen Projekt oder einer Variante. |
| GRIDS | Geerbter Rhythmusgenerator in derselben Seitenfamilie wie GRIND. |
| KEEP | Temporärer Schutz für Treffer und Pausen bei der GRIND-Erzeugung. |
| Morph | Anschlagsweise Mischung einer FM-Spur zwischen zwei aufgenommenen Klängen A und B (`POS`). |
| MOVE | Live-Regler auf der Seite `LIVE`, 0–200 %: skaliert, wie weit die LFOs freigegebene Ziele auf allen Spuren bewegen; 100 % ist unverändert, nicht im Projekt gespeichert. |
| Session | Der nur im RAM liegende BRUTAL-EVOLUTION-Zustand (Rezepte, Morph-Endpunkte, KEEP und auf Firmware, die es unterstützt, MOVE), den der Webeditor lesen und anwenden kann. |
| Parameter-Lock | Klang- oder Effektwert, den der Sequenzer für einen bestimmten Schritt verwendet. |
| Pattern | Abfolge der Schritte einer oder mehrerer Spuren. |
| PIXEL FORGE | Grafikseite am Ende der ARP-Familie, gesteuert von Stil, Transport und Spurpegeln. |
| Ratchet | Mehrere schnelle Treffer innerhalb eines Schritts. |
| Rolle | Instrumentaufgabe einer GRIND-Spur, etwa Kick oder Snare. |
| TIMBRE | Klangverlauf einer FM-Spur über ihre Schritte, ein Rezept aus Kurve, Stärke, Länge und Zielregler. |
| Transport | Start und Stopp des Sequenzers. |
| Variation | Alternative Schrittfolge eines Projekts. Der Regler `MUT` erzeugt einen neuen Entwurf. |
