// SPDX-License-Identifier: GPL-3.0-only
// The playbook's content (web/sim/playbook.js renders it), German and English. A plain string is language-neutral
// (firmware tokens, key names, numbers); L(de, en) is text per language. Strings may use **bold**, `code` and
// [text](url) only.
const L = (de, en) => ({ de, en });

export function tr(v, lang) {
  if (typeof v === 'string') return v;
  return v?.[lang] ?? v?.en ?? '';
}

export const CHAPTERS = [
  { id: 'ch1', num: '01', short: L('Quickstart (5 Min)', 'Quickstart (5 min)'), title: L('Quickstart: Erstes Pattern in 5 Minuten', 'Quickstart: your first pattern in 5 minutes'), sources: '02-quick-start.md · Benutzerhandbuch DE' },
  { id: 'ch2', num: '02', short: L('Beat & Sounddesign', 'Beats & sound design'), title: L('Beat-Creation & Sounddesign', 'Beat creation & sound design'), sources: '04-sequencer.md · 07-sounds.md' },
  { id: 'ch3', num: '03', short: L('Sequenzer-Tricks', 'Sequencer tricks'), title: L('Erweiterte Sequenzer-Tricks (P-Locks & Tools)', 'Advanced sequencer tricks (P-locks & tools)'), sources: '04-sequencer.md · CHANGELOG.md' },
  { id: 'ch4', num: '04', short: L('Live & Cue-Matrix', 'Live & cue matrix'), title: L('Live-Performance & Cue-Matrix', 'Live performance & cue matrix'), sources: 'DEVICE_STEPS.md · 05-playing.md' },
  { id: 'ch5', num: '05', short: L('Song & Arrangement', 'Song & arrangement'), title: L('Arrangement & Song-Modus', 'Arrangement & song mode'), sources: '06-projects.md · DEVICE_STEPS.md' },
  { id: 'ch6', num: '06', short: L('Backup & Web-Editor', 'Backup & web editor'), title: L('Data-Management, Samples & Backup', 'Data management, samples & backup'), sources: '14-web-editor.md · 06-projects.md' },
  { id: 'ch7', num: '07', short: L('Notfall-Playbook', 'Emergency playbook'), title: L('Notfall-Playbook: Safe Start, UBOOT & Reset', 'Emergency playbook: Safe Start, UBOOT & reset'), sources: '16-install.md · RECOVERY.md · 17-troubleshooting.md' },
];

export const WORKFLOW_STEPS = {
  ch1: [
    {
      id: 'ch1-s1',
      title: L('Transport stoppen & Test-Slot wählen', 'Stop the transport & pick a test slot'),
      detail: L('Stoppe eine laufende Wiedergabe mit PLAY. Lade ein entbehrliches Testprojekt oder sichere das aktuelle Projekt vorab. Eine neue GRIND-Erzeugung kann Schritte und Raster aller acht Spuren ersetzen.',
        'Stop a running playback with PLAY. Load a disposable test project or save the current one first. A new GRIND generation can replace the steps and grid of all eight tracks.'),
      controls: ['PLAY'], legend: 'normal',
      screen: { title: 'STOPPED', msg: L('BEREIT FÜR GRIND', 'READY FOR GRIND'), sub: L('Transport gestoppt · Slot A', 'Transport stopped · slot A') },
    },
    {
      id: 'ch1-s2',
      title: L('GRIND-Generator öffnen & Stil „DBET“ wählen', 'Open the GRIND generator & choose the style “DBET”'),
      detail: L('Tippe wiederholt ARP, bis die GRIND-Seite mit STYLE, AGGR, DENS und CHAOS erscheint. Drehe KNOB 1 (STYLE) auf DBET (D-Beat). Ist DBET bereits gewählt, wechsle kurz zu einem anderen Stil und zurück oder übernimm DBET im Stilbrowser mit APPLY.',
        'Tap ARP repeatedly until the GRIND page with STYLE, AGGR, DENS and CHAOS appears. Turn KNOB 1 (STYLE) to DBET (D-Beat). If DBET is already selected, switch to another style and back, or apply DBET in the style browser with APPLY.'),
      controls: ['ARP', 'KNOB1'], legend: 'grind',
      screen: { title: 'GRIND 3/12', msg: 'STYLE: DBET', sub: L('D-Beat geladen · AGGR/DENS/CHAOS aktiv', 'D-Beat loaded · AGGR/DENS/CHAOS active') },
    },
    {
      id: 'ch1-s3',
      title: L('Rollen-Kit zuweisen (Doppel-Dreh auf KIT)', 'Assign the role kit (double turn on KIT)'),
      detail: L('Tippe noch einmal ARP (Anzeige 4/12 mit HUMAN, MUT, WHEN, KIT). Drehe KNOB 4 (KIT) 1× nach rechts → Display zeigt „AGAIN: ROLE KIT“. Drehe innerhalb von 1,5 Sekunden erneut nach rechts → „ROLE KIT SET“ bestätigt die Zuordnung der acht Rollen. Sie ersetzt Modelle, Klangparameter und MIDI-Notenzuordnungen der acht Spuren.',
        'Tap ARP once more (page 4/12 with HUMAN, MUT, WHEN, KIT). Turn KNOB 4 (KIT) once to the right → the display shows “AGAIN: ROLE KIT”. Turn right again within 1.5 seconds → “ROLE KIT SET” confirms the assignment of the eight roles. It replaces the models, sound parameters and MIDI note mappings of the eight tracks.'),
      controls: ['ARP', 'KNOB4'], legend: 'grind',
      screen: { title: 'GRIND 4/12', knobs: [{ k: 'HUMAN', v: '0%' }, { k: 'MUT', v: '0' }, { k: 'WHEN', v: 'END' }, { k: 'KIT', v: 'ROLE' }], msg: 'ROLE KIT SET', sub: L('T1–T8 Klänge zugewiesen (Level/FX bleiben)', 'T1–T8 sounds assigned (level/FX stay)') },
    },
    {
      id: 'ch1-s4',
      title: L('Beat starten & Spuren inspizieren', 'Start the beat & inspect the tracks'),
      detail: L('Drücke PLAY. Dein D-Beat läuft! Tippe SEQ, um die aktiven Steps auf den weißen Tasten zu sehen, und drehe ALGORITHM, um zwischen T1 (Kick) bis T8 (Tiefes Tom) umzuschalten.',
        'Press PLAY. Your D-beat is running! Tap SEQ to see the active steps on the white keys, and turn ALGORITHM to switch between T1 (kick) and T8 (low tom).'),
      controls: ['PLAY', 'SEQ', 'ALGORITHM'], legend: 'normal',
      screen: { title: 'SEQ · STEP', msg: L('▶ DBET LÄUFT', '▶ DBET RUNNING'), sub: L('ALGORITHM wechselt T1–T8 · Weiß = Steps', 'ALGORITHM switches T1–T8 · white = steps') },
    },
    {
      id: 'ch1-s5',
      title: L('Erstes Projekt am Gerät dauerhaft speichern', 'Save your first project permanently on the device'),
      detail: L('Drücke PLAY (Stopp). Tippe SAVE bis „PROJECT“. Wähle mit KNOB 1 einen freien Slot oder den Slot, den du überschreiben willst. Drehe KNOB 4 (SAVE) zweimal zügig nach rechts (1,5 s). Bei „OVERWRITE …?“ bestätigt OCT+ das Überschreiben, OCT− bricht ab. Prüfe „SAVED“. „SAVED (RAM)“ bedeutet, dass die Änderungen nur im Arbeitsspeicher liegen. Im Playbook übst du das Speichern nur: Das Ergebnis überlebt ein Neuladen nicht.',
        'Press PLAY (stop). Tap SAVE until “PROJECT”. Use KNOB 1 to choose a free slot or the slot you want to overwrite. Turn KNOB 4 (SAVE) twice quickly to the right (1.5 s). At “OVERWRITE …?” OCT+ confirms the overwrite, OCT− cancels. Check for “SAVED”. “SAVED (RAM)” means the changes exist only in working memory. In the playbook you only rehearse the save: the result does not survive a reload.'),
      controls: ['PLAY', 'SAVE', 'KNOB1', 'KNOB4', 'OCT+'], legend: 'normal',
      screen: { title: 'PROJECT', knobs: [{ k: 'SLOT', v: 'A' }, { k: 'NAME', v: '—' }, { k: 'LOAD', v: '—' }, { k: 'SAVE', v: '—' }], msg: 'SAVED · SLOT A', sub: L('Letzter Slot lädt beim Einschalten automatisch', 'The last slot loads automatically at power-on') },
    },
  ],
  ch2: [
    {
      id: 'ch2-s1',
      title: L('Spur & Drum-Modell (45 Engines) auswählen', 'Choose a track & drum model (45 engines)'),
      detail: L('Wähle die Spur mit ALGORITHM. Drücke EDIT (SOUND 1/3) und drehe KNOB 1 (MODEL), um durch alle 45 Modelle (MD TRX/EFM, MODERN Plaits/FM/ACID/SAMPL, CLASSIC 808/909) zu blättern. Mit SELECT blätterst du durch die Sound-Seiten 1/3–3/3.',
        'Choose the track with ALGORITHM. Press EDIT (SOUND 1/3) and turn KNOB 1 (MODEL) to browse all 45 models (MD TRX/EFM, MODERN Plaits/FM/ACID/SAMPL, CLASSIC 808/909). SELECT pages through the sound pages 1/3–3/3.'),
      controls: ['ALGORITHM', 'EDIT', 'KNOB1', 'SELECT'], legend: 'normal',
      screen: { title: 'SOUND 1/3', knobs: [{ k: 'MODEL', v: 'BDTRX' }, { k: 'TUNE', v: '—' }, { k: 'DECAY', v: '—' }, { k: 'SWEEP', v: '—' }], msg: 'MODEL: BDTRX', sub: 'MODEL · TUNE · DECAY · SWEEP' },
    },
    {
      id: 'ch2-s2',
      title: L('Factory- & User-Presets nutzen', 'Use factory & user presets'),
      detail: L('Drehe PRESETS für schnelles Durchschalten (151 Factory Presets ändern nur den Sound; 96 User Presets laden auch Track-FX). Halte EDIT gedrückt, um die Preset-Liste zum Speichern/Löschen eigener User-Presets zu öffnen.',
        'Turn PRESETS to step through quickly (151 factory presets change only the sound; 96 user presets also load track FX). Hold EDIT to open the preset list for saving/deleting your own user presets.'),
      controls: ['PRESETS', 'EDIT'], legend: 'normal',
      screen: { title: 'PRESETS', msg: 'SUBTHUMP (MD)', sub: L('Geänderte Knobs zeigen * neben dem Namen', 'Changed knobs show * next to the name') },
    },
    {
      id: 'ch2-s3',
      title: L('64-Step-Sequencing & Akzente setzen', '64-step sequencing & setting accents'),
      detail: L('Öffne SEQ (STEP). Weiße Tasten schalten Steps 1–16 ein/aus. Mit OCT− und OCT+ wechselst du zwischen 4 Bänken (bis 64 Steps). Halte OCT+ und tippe eine weiße Taste für einen ACCENT.',
        'Open SEQ (STEP). White keys switch steps 1–16 on/off. OCT− and OCT+ move between 4 banks (up to 64 steps). Hold OCT+ and tap a white key for an ACCENT.'),
      controls: ['SEQ', 'OCT+', 'OCT-'], legend: 'normal',
      screen: { title: 'SEQ · STEP', msg: L('BANK 1..4 (64 ST)', 'BANK 1..4 (64 ST)'), sub: L('OCT+ halten + Step = ACCENT', 'Hold OCT+ + step = ACCENT') },
    },
    {
      id: 'ch2-s4',
      title: L('Micro-Editing: PROB, RATCH, ACCENT & NUDGE', 'Micro-editing: PROB, RATCH, ACCENT & NUDGE'),
      detail: L('Halte eine weiße Step-Taste (0,3s) gedrückt. Drehe währenddessen: KNOB 1 = PROB (0–100%, 1-SHOT, 1/2..8/8, FILL, !FILL), KNOB 2 = RATCH (1–4 Rolls), KNOB 3 = ACC, KNOB 4 = NUDGE (−50 bis +50 Hundertstel Step).',
        'Hold a white step key (0.3 s). While holding, turn: KNOB 1 = PROB (0–100%, 1-SHOT, 1/2..8/8, FILL, !FILL), KNOB 2 = RATCH (1–4 rolls), KNOB 3 = ACC, KNOB 4 = NUDGE (−50 to +50 hundredths of a step).'),
      controls: ['SEQ', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'], legend: 'normal',
      screen: { title: 'STEP 7 EDIT', msg: 'PROB 75% · RATCH 3', sub: L('ACC ON · NUDGE +15 (gestreift = PROB)', 'ACC ON · NUDGE +15 (striped = PROB)') },
    },
    {
      id: 'ch2-s5',
      title: L('Klangverlauf einer FM-Spur formen (TIMBRE, Anzeige 9/12)', 'Shape the timbre of an FM track (TIMBRE, page 9/12)'),
      detail: L('Wähle die Spur mit ALGORITHM, öffne mit EDIT die erste SOUND-Seite und stelle mit KNOB 1 das Modell FM ein. Tippe ARP bis Anzeige 9/12 (CURV, AMT, SPAN, TARG). KNOB 4 (TARG) wählt den Zielregler INDEX, MDEC oder FBK, KNOB 1 (CURV) eine der sechs Kurven UP, DOWN, ALT, CHAOS, MOTIF oder PULSE, KNOB 3 (SPAN) die Steps pro Durchlauf (1–64). Erhöhe KNOB 2 (AMT, 0–100 %) und starte mit PLAY. Bei AMT 0 klingt die Spur wie ohne TIMBRE. Änderungen wirken sofort und ändern weder Steps noch Timing; MOTION- und Parameter-Lock-Werte haben Vorrang. Auf einem anderen Modell meldet die Seite beim Drehen „FM ONLY“ und behält kein Rezept. Das Rezept liegt nur im Arbeitsspeicher.',
        'Choose the track with ALGORITHM, open the first SOUND page with EDIT and set the model FM with KNOB 1. Tap ARP until page 9/12 (CURV, AMT, SPAN, TARG). KNOB 4 (TARG) chooses the target knob INDEX, MDEC or FBK, KNOB 1 (CURV) one of the six contours UP, DOWN, ALT, CHAOS, MOTIF or PULSE, KNOB 3 (SPAN) the steps per pass (1–64). Raise KNOB 2 (AMT, 0–100%) and start with PLAY. At AMT 0 the track sounds as it does without TIMBRE. Changes take effect at once and change neither steps nor timing; MOTION and parameter-lock values take precedence. On another model the page reports “FM ONLY” when you turn a knob and keeps no recipe. The recipe lives only in working memory.'),
      controls: ['ALGORITHM', 'EDIT', 'ARP', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4', 'PLAY'], legend: 'grind',
      screen: { title: 'GRIND 9/12', knobs: [{ k: 'CURV', v: 'UP' }, { k: 'AMT', v: '50%' }, { k: 'SPAN', v: '16' }, { k: 'TARG', v: 'INDEX' }], msg: 'CURV: UP', sub: L('Ein Balken pro Step eines Durchlaufs · anderes Modell: FM ONLY', 'One bar per step of a pass · another model: FM ONLY') },
    },
    {
      id: 'ch2-s6',
      title: L('FM-Spur verzerren (BRUTAL, Anzeige 10/12)', 'Distort an FM track (BRUTAL, page 10/12)'),
      detail: L('Wähle mit ALGORITHM eine Spur auf dem Modell FM und tippe ARP bis Anzeige 10/12 (MODE, BRUT, TUNE, DEC). KNOB 1 (MODE) wählt OFF, METAL, GROWL, CHAOS oder NOISE, KNOB 2 (BRUT) die Stärke 0–127. KNOB 3 (TUNE) und KNOB 4 (DEC) sind die eigenen Regler TUNE und DECAY der Spur, dieselben wie auf der SOUND-Seite; bei gehaltenem Step in STEPS setzen sie einen Parameter-Lock. Der Modus wird beim Treffer in die Stimme übernommen: Eine ausklingende Stimme behält ihren Klang, erst der nächste Treffer verwendet die neue Einstellung. Bei MODE OFF oder BRUT 0 klingt die Spur wie ohne BRUTAL. MODE und BRUT sind Sitzungszustand und werden nicht gespeichert; ein Wechsel von Projekt, Slot oder Variation, ein Modellwechsel und das Laden eines Presets setzen sie auf OFF und 0 zurück. Auf einem anderen Modell meldet die Seite „FM ONLY“. Am Gerät noch nicht angehört: Die Modusbeschreibungen stammen aus Quellcode und Changelog.',
        'With ALGORITHM, choose a track on the FM model and tap ARP until page 10/12 (MODE, BRUT, TUNE, DEC). KNOB 1 (MODE) chooses OFF, METAL, GROWL, CHAOS or NOISE, KNOB 2 (BRUT) the intensity 0–127. KNOB 3 (TUNE) and KNOB 4 (DEC) are the track’s own TUNE and DECAY knobs, the same as on the SOUND page; with a step held in STEPS they set a parameter lock. The mode is taken into the voice at the hit: a decaying voice keeps its sound, only the next hit uses the new setting. At MODE OFF or BRUT 0 the track sounds as it does without BRUTAL. MODE and BRUT are session state and are not saved; a change of project, slot or variation, a model change and loading a preset reset them to OFF and 0. On another model the page reports “FM ONLY”. Not yet heard on a device: the mode descriptions come from the source code and the changelog.'),
      controls: ['ALGORITHM', 'ARP', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'], legend: 'grind',
      screen: { title: 'GRIND 10/12', knobs: [{ k: 'MODE', v: 'METAL' }, { k: 'BRUT', v: '64' }, { k: 'TUNE', v: '—' }, { k: 'DEC', v: '—' }], msg: 'MODE: METAL', sub: L('Gilt ab dem nächsten Treffer · anderes Modell: FM ONLY', 'Applies from the next hit · another model: FM ONLY') },
    },
  ],
  ch3: [
    {
      id: 'ch3-s1',
      title: L('STEPS-Modus (ENV) für Elektron-artige Parameter-Locks aktivieren', 'Enable STEPS mode (ENV) for Elektron-style parameter locks'),
      detail: L('Tippe ENV (LED leuchtet, Schloss-Symbol 🔒 erscheint oben rechts). Jetzt bleiben die 16 weißen Tasten auf JEDER Klang- oder Effektseite (HOME, EDIT, FX, LFO, FILTER, RESON) deine Step-Tasten! Bankwechsel in STEPS: ENV halten + OCT+/OCT−.',
        'Tap ENV (LED lights, lock symbol 🔒 appears at the top right). Now the 16 white keys stay your step keys on EVERY sound or effect page (HOME, EDIT, FX, LFO, FILTER, RESON)! Changing banks in STEPS: hold ENV + OCT+/OCT−.'),
      controls: ['ENV'], legend: 'steps',
      screen: { title: 'SOUND 1/3 🔒', knobs: [{ k: 'MODEL', v: 'BDTRX' }, { k: 'TUNE', v: '—' }, { k: 'DECAY', v: '—' }, { k: 'SWEEP', v: '—' }], msg: L('STEPS-MODUS AKTIV', 'STEPS MODE ACTIVE'), sub: L('Weiße Tasten = Steps auf jeder Seite', 'White keys = steps on every page') },
    },
    {
      id: 'ch3-s2',
      title: L('Parameter-Lock auf einen Step setzen & gezielt löschen', 'Set a parameter lock on a step & clear it selectively'),
      detail: L('Halte im STEPS-Modus eine Step-Taste und drehe einen aufnehmbaren Regler (z. B. TUNE, CUTOF, DECAY, FX-Sends). Die Top-Bar meldet „LOCK STEP n“, die Zelle wird invertiert. Löschen: Step halten + OCT− antippen (nur Seite) oder OCT− 0,6s halten (alle Locks dieses Steps).',
        'In STEPS mode, hold a step key and turn a recordable control (e.g. TUNE, CUTOF, DECAY, FX sends). The top bar reports “LOCK STEP n” and the cell is inverted. To clear: hold the step + tap OCT− (this page only) or hold OCT− for 0.6 s (all locks of this step).'),
      controls: ['ENV', 'KNOB2', 'OCT-'], legend: 'steps',
      screen: { title: 'LOCK STEP 5', knobs: [{ k: 'MODEL', v: 'BDTRX' }, { k: 'TUNE', v: '+12' }, { k: 'DECAY', v: '—' }, { k: 'SWEEP', v: '—' }], msg: 'TUNE +12 (LOCKED)', sub: L('Step+OCT−: Seite frei · 0,6s: Alles frei', 'Step+OCT−: page free · 0.6 s: all free') },
    },
    {
      id: 'ch3-s3',
      title: L('Schritte oder Pausen vor GRIND schützen (KEEP)', 'Protect steps or rests from GRIND (KEEP)'),
      detail: L('Wähle Spur (ALGORITHM), öffne ARP → Anzeige 5/12 (KEEP), aktiviere ENV (STEPS). Halte die Step-Taste bis „STEP … KEPT“ erscheint (schützt Treffer UND Pausen!). KNOB 1 rechts schützt ganze Spur (TRACK KEPT), KNOB 3 rechts gibt alles frei (ALL FREE).',
        'Choose a track (ALGORITHM), open ARP → page 5/12 (KEEP), enable ENV (STEPS). Hold the step key until “STEP … KEPT” appears (protects hits AND rests!). KNOB 1 right protects the whole track (TRACK KEPT), KNOB 3 right frees everything (ALL FREE).'),
      controls: ['ARP', 'ENV', 'KNOB1', 'KNOB3'], legend: 'steps',
      screen: { title: 'GRIND 5/12 🔒', knobs: [{ k: 'KEEP', v: '1' }, { k: 'UNDO', v: '—' }, { k: 'FREE', v: '—' }, { k: 'VARY', v: '0' }], msg: 'STEP 5 KEPT', sub: L('Bleibt bei MUT-Variationen unverändert', 'Stays unchanged through MUT variations') },
    },
    {
      id: 'ch3-s4',
      title: L('Step-Tools (SEQ 0,4s halten): Copy, Merge, Fill & Duplicate', 'Step tools (hold SEQ 0.4 s): copy, merge, fill & duplicate'),
      detail: L('Halte SEQ gedrückt (0,4s): Schwarze Tasten werden zu 10 Profi-Tools! Z. B. F#3 (COPY STEP) halten + Step tippen kopiert inkl. PROB, RATCH, NUDGE & Locks; G#3 (PASTE STEP) fügt beliebig oft ein; C#5 (DUPLICATE) verdoppelt alle Spuren (bis 64 Steps).',
        'Hold SEQ (0.4 s): the black keys become 10 pro tools! E.g. hold F#3 (COPY STEP) + tap a step copies it including PROB, RATCH, NUDGE & locks; G#3 (PASTE STEP) pastes as often as you like; C#5 (DUPLICATE) doubles all tracks (up to 64 steps).'),
      controls: ['SEQ'], legend: 'seqhold',
      screen: { title: 'STEP TOOLS', msg: 'F#3 CPY · G#3 PST', sub: L('Clipboard bleibt projektübergreifend im RAM', 'The clipboard stays in RAM across projects') },
    },
    {
      id: 'ch3-s5',
      title: L('GRIND-Änderungen rückgängig machen (UNDO / REDO)', 'Undo GRIND changes (UNDO / REDO)'),
      detail: L('Öffne ARP → Anzeige 5/12 (KEEP). Drehe KNOB 2 (UNDO) nach rechts → „UNDONE“ stellt das Pattern vor der letzten GRIND-Erzeugung inkl. Spurlängen wieder her. Nochmal rechts → „REDONE“.',
        'Open ARP → page 5/12 (KEEP). Turn KNOB 2 (UNDO) to the right → “UNDONE” restores the pattern from before the last GRIND generation, including track lengths. Right again → “REDONE”.'),
      controls: ['ARP', 'KNOB2'], legend: 'grind',
      screen: { title: 'GRIND 5/12', knobs: [{ k: 'KEEP', v: '0' }, { k: 'UNDO', v: '—' }, { k: 'FREE', v: '—' }, { k: 'VARY', v: '0' }], msg: 'UNDONE / REDONE', sub: L('Achtung: spätere Handarbeit vorher sichern!', 'Careful: save later manual work first!') },
    },
  ],
  ch4: [
    {
      id: 'ch4-s1',
      title: L('PERFORM-Glitches & Repeat Step (FX halten)', 'PERFORM glitches & repeat step (hold FX)'),
      detail: L('Halte FX gedrückt (oder stelle MENU > PERFORM PAGE für Einrast-Modus). Schwarze Tasten triggern Buffer-Glitches (F#3..A#3 Repeat 1/8..1/32, C#4 Reverse, D#4 Tape Stop, F#4/G#4 LPF/HPF, A#4 Freeze, C#5/D#5 Oct). Weiße Tasten F3–F4 = REPEAT STEP für T1–T8, D5–G5 wählen die Rate.',
        'Hold FX (or set MENU > PERFORM PAGE for latch mode). Black keys trigger buffer glitches (F#3..A#3 repeat 1/8..1/32, C#4 reverse, D#4 tape stop, F#4/G#4 LPF/HPF, A#4 freeze, C#5/D#5 oct). White keys F3–F4 = REPEAT STEP for T1–T8, D5–G5 choose the rate.'),
      controls: ['FX'], legend: 'fxhold',
      screen: { title: 'PERFORM', msg: 'GLITCH & RPT STEP', sub: L('KNOB 1–4 (FILTER/CRUSH/THROW/DEPTH) bleiben an!', 'KNOB 1–4 (FILTER/CRUSH/THROW/DEPTH) stay active!') },
    },
    {
      id: 'ch4-s2',
      title: L('GRIND LIVE-Makros (Anzeige 6/12): SINK, SWELL, CUT & MOVE', 'GRIND LIVE macros (page 6/12): SINK, SWELL, CUT & MOVE'),
      detail: L('Tippe ARP bis Anzeige 6/12 (LIVE). SINK (0–100) senkt den Master-LPF weich ab, SWELL (0–100) flutet Delay/Reverb (THROW), CUT stoppt Transport und schneidet sofort alle Stimmen ab, während Hall- und Delay-Fahnen ausklingen! Das Display zeigt SINK und SWELL als Balken mit Wert, darunter eine Hinweiszeile. KNOB 4 (MOVE, 0–200 %, neutral 100) skaliert, wie weit die LFOs alle Spuren bewegen; er wird nicht gespeichert.',
        'Tap ARP until page 6/12 (LIVE). SINK (0–100) lowers the master LPF smoothly, SWELL (0–100) floods delay/reverb (THROW), CUT stops the transport and cuts all voices instantly while reverb and delay tails ring out! The screen shows SINK and SWELL as bars with their values and a hint line below. KNOB 4 (MOVE, 0–200 %, neutral 100) scales how far the LFOs move all tracks; it is not stored.'),
      controls: ['ARP', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'], legend: 'grind',
      screen: { title: 'GRIND 6/12', knobs: [{ k: 'SINK', v: '0' }, { k: 'SWELL', v: '0' }, { k: 'CUT', v: '—' }, { k: 'MOVE', v: '100%' }], msg: 'SINK · SWELL · CUT · MOVE', sub: L('Perfekt für harte Drops & Übergänge', 'Perfect for hard drops & transitions') },
    },
    {
      id: 'ch4-s3',
      title: L('Mute & Solo taktgenau steuern (GLO halten)', 'Control mute & solo in time (hold GLO)'),
      detail: L('Halte GLO (0,4s): Weiße Tasten F3–F4 muten T1–T8, schwarze F#3–A#4 schalten Solo. Mit D#5 (MUTE: NEXT BAR) warten Mutes blinkend auf die nächste Eins; C#5 schaltet auf MUTE: NOW. F#5 wechselt Solo zwischen Toggle (TGL) und Momentary (MOM).',
        'Hold GLO (0.4 s): white keys F3–F4 mute T1–T8, black keys F#3–A#4 switch solo. With D#5 (MUTE: NEXT BAR) mutes wait, blinking, for the next downbeat; C#5 switches to MUTE: NOW. F#5 toggles solo between toggle (TGL) and momentary (MOM).'),
      controls: ['GLO'], legend: 'glohold',
      screen: { title: 'MUTE / SOLO', msg: 'MUTE: NEXT BAR', sub: L('Box voll=an · Rahmen=Mute · S=Solo', 'Box filled = on · frame = mute · S = solo') },
    },
    {
      id: 'ch4-s4',
      title: L('Live Fill-Ins auslösen (REC halten)', 'Trigger live fill-ins (hold REC)'),
      detail: L('Programmiere Fill-Schritte, indem du auf SEQ → STEP deren PROB über 8/8 hinaus auf FILL (nur bei Fill) oder !FILL (nur ohne Fill) drehst. Halte live auf einer beliebigen Seite außerhalb von SEQ die Taste REC (0,4s) → „FILL“ erscheint oben und spielt dein Fill-In.',
        'Program fill steps by turning their PROB on SEQ → STEP beyond 8/8 to FILL (only during a fill) or !FILL (only without a fill). Live, on any page outside SEQ, hold REC (0.4 s) → “FILL” appears at the top and plays your fill-in.'),
      controls: ['REC'], legend: 'normal',
      screen: { title: '▶ 160 · FILL', msg: L('LIVE FILL AKTIV', 'LIVE FILL ACTIVE'), sub: L('Solange REC gehalten wird (außerhalb SEQ)', 'As long as REC is held (outside SEQ)') },
    },
    {
      id: 'ch4-s5',
      title: L('Taktgenaue Cue-Matrix & 8 Variationen (SAVE halten)', 'Cue matrix in time & 8 variations (hold SAVE)'),
      detail: L('Auf HOME/SEQ wählen die schwarzen Tasten 1–8 direkt Variation 1–8 (wechselt am Pattern-Ende; doppelter Druck = nächster Step). Für Slots & Kombis: SAVE halten + Weiß 1–4 (A–D) + Schwarz 1–8 (Var 1–8) → z. B. „CUE>B3“. Neue Variationen starten als Kopie der laufenden!',
        'On HOME/SEQ the black keys 1–8 select variation 1–8 directly (switches at the pattern end; double press = next step). For slots & combinations: hold SAVE + white 1–4 (A–D) + black 1–8 (var 1–8) → e.g. “CUE>B3”. New variations start as a copy of the running one!'),
      controls: ['SAVE'], legend: 'savehold',
      screen: { title: 'CUE A1', msg: L('CUE>B3 GEQUEUET', 'CUE>B3 QUEUED'), sub: L('Wechselt exakt am Ende der längsten Spur', 'Switches exactly at the end of the longest track') },
    },
    {
      id: 'ch4-s6',
      title: L('PIXEL FORGE öffnen & Pads anspielen (Anzeige 12/12)', 'Open PIXEL FORGE & play the pads (page 12/12)'),
      detail: L('Tippe ARP oder drehe SELECT, bis die Fußzeile 12/12 PIXEL FORGE zeigt. Die Seite hat keine Regler und keinen Einfluss auf die Musik. Starte mit PLAY: Grafik und die acht Spuranzeigen bewegen sich mit dem Pattern. Form und Farben folgen dem übernommenen Stil, nicht der Vorschau im Stilbrowser (7/12). Stoppe und spiele ein Pad: Die Spur klingt und ihre Anzeige reagiert. Die Pads nehmen hier nie auf, auch nicht bei scharf geschalteter Aufnahme. KNOB 1–4, PRESETS, REC und ENV haben hier keine Funktion; FX, GLO, SEQ, SAVE, PLAY, das Menü und die Navigation arbeiten wie überall, HOME verlässt die Seite. Im Host-Test geprüft, am Gerät noch nicht ausprobiert.',
        'Tap ARP or turn SELECT until the footer shows 12/12 PIXEL FORGE. The page has no knobs and no influence on the music. Start with PLAY: the picture and the eight track meters move with the pattern. Shape and colours follow the applied style, not the preview in the style browser (7/12). Stop and play a pad: the track sounds and its meter responds. The pads never record here, even with recording armed. KNOB 1–4, PRESETS, REC and ENV have no function here; FX, GLO, SEQ, SAVE, PLAY, the menu and navigation work as everywhere, HOME leaves the page. Checked in the host tests, not yet tried on a device.'),
      controls: ['ARP', 'SELECT', 'PLAY', 'HOME'], legend: 'grind',
      screen: { title: 'PIXEL FORGE', msg: L('KEINE REGLER · PADS OHNE AUFNAHME', 'NO KNOBS · PADS DO NOT RECORD'), sub: L('Fußzeile 12/12 · folgt dem übernommenen Stil', 'Footer 12/12 · follows the applied style') },
    },
    {
      id: 'ch4-s7',
      title: L('Bewegungsqualität wählen (HOME halten → MOTION)', 'Choose the motion quality (hold HOME → MOTION)'),
      detail: L('Halte HOME etwa 0,7 Sekunden für das Menü. Es hat im GRIND-Build 13 Zeilen und scrollt nach der zwölften. Wähle mit SELECT die Zeile MOTION und mit KNOB 1 OFF, REDUCED oder FULL. Nach jedem Einschalten und nach RESET TO DEFAULT gilt FULL; gespeichert wird die Wahl nicht. Bei hoher Audiolast senkt die Firmware die Qualität selbst: ab 70 % auf REDUCED, ab 85 % oder beim Abschalten einer Stimme auf OFF. Nach zwei Sekunden unter 60 % steigt sie wieder um eine Stufe, höchstens bis zur gewählten. Bei OFF verschwinden Grafik und Spurzeile, der Text der Seite bleibt. Diese Schwellen sind Startwerte, keine am Gerät gemessenen Grenzen. Halte HOME erneut, um das Menü zu schließen.',
        'Hold HOME for about 0.7 seconds for the menu. In the GRIND build it has 13 rows and scrolls after the twelfth. Choose the MOTION row with SELECT and OFF, REDUCED or FULL with KNOB 1. After every power-on and after RESET TO DEFAULT, FULL applies; the choice is not saved. Under high audio load the firmware lowers the quality itself: from 70% to REDUCED, from 85% or when a voice is shut off to OFF. After two seconds below 60% it rises again by one stage, at most to the chosen one. At OFF the graphics and track row disappear; the page’s text remains. These thresholds are starting values, not limits measured on the device. Hold HOME again to close the menu.'),
      controls: ['HOME', 'SELECT', 'KNOB1'], legend: 'normal',
      screen: { title: 'MENU', knobs: [{ k: 'MOTION', v: 'FULL' }], msg: 'MOTION: FULL', sub: L('OFF · REDUCED · FULL · nur RAM, nicht gespeichert', 'OFF · REDUCED · FULL · RAM only, not saved') },
    },
  ],
  ch5: [
    {
      id: 'ch5-s1',
      title: L('Slots A–D duplizieren (SAVE → COPY)', 'Duplicate slots A–D (SAVE → COPY)'),
      detail: L('Stoppe den Transport (STOP TO PASTE). Tippe SAVE 3× bis zur COPY-Seite. Wähle mit KNOB 1 den Quell-Slot und drehe KNOB 2 (COPY → „COPIED A“, markiert mit #). Wähle den Ziel-Slot mit KNOB 1 und drehe KNOB 3 (PASTE) zweimal rechts („AGAIN: PASTE“).',
        'Stop the transport (STOP TO PASTE). Tap SAVE 3× to the COPY page. Choose the source slot with KNOB 1 and turn KNOB 2 (COPY → “COPIED A”, marked with #). Choose the target slot with KNOB 1 and turn KNOB 3 (PASTE) twice to the right (“AGAIN: PASTE”).'),
      controls: ['PLAY', 'SAVE', 'KNOB1', 'KNOB2', 'KNOB3'], legend: 'normal',
      screen: { title: 'COPY SLOT', knobs: [{ k: 'SLOT', v: 'B' }, { k: 'COPY', v: '—' }, { k: 'PASTE', v: '—' }], msg: 'COPIED A → B*', sub: L('Inkl. Kit, Steps, Locks, Var & Song (noch im RAM!)', 'Incl. kit, steps, locks, var & song (still in RAM!)') },
    },
    {
      id: 'ch5-s2',
      title: L('Kopierten Slot sichern oder Paste rückgängig machen', 'Save the copied slot or undo the paste'),
      detail: L('Der kopierte Zielslot trägt „ COPY“ im Namen und liegt zunächst im RAM (B*). Nochmals PASTE auf denselben Slot vor dem Speichern macht es rückgängig (PASTE UNDONE). Zum Behalten: SAVE → PROJECT → KNOB 4 (2× rechts).',
        'The copied target slot carries “ COPY” in its name and initially lives in RAM (B*). Pasting again onto the same slot before saving undoes it (PASTE UNDONE). To keep it: SAVE → PROJECT → KNOB 4 (2× right).'),
      controls: ['SAVE', 'KNOB4'], legend: 'normal',
      screen: { title: 'PROJECT', knobs: [{ k: 'SLOT', v: 'B' }, { k: 'NAME', v: '—' }, { k: 'LOAD', v: '—' }, { k: 'SAVE', v: '—' }], msg: 'SAVED · SLOT B', sub: L('Slot B am Gerät dauerhaft im Flash gesichert', 'Slot B saved permanently in device flash') },
    },
    {
      id: 'ch5-s3',
      title: L('Song-Chain im SONG-Screen programmieren', 'Program the song chain on the SONG screen'),
      detail: L('Tippe SEQ bis „SONG“ (bis zu 16 Zeilen). Auf der „+“-Zeile drehst du KNOB 2 (SLOT A–D) oder KNOB 3 (REPS x1–x16), um eine Zeile hinzuzufügen. Mit KNOB 1 (ROW) navigierst du durch bestehende Zeilen.',
        'Tap SEQ until “SONG” (up to 16 rows). On the “+” row, turn KNOB 2 (SLOT A–D) or KNOB 3 (REPS x1–x16) to add a row. KNOB 1 (ROW) navigates through existing rows.'),
      controls: ['SEQ', 'KNOB1', 'KNOB2', 'KNOB3'], legend: 'normal',
      screen: { title: 'SEQ · SONG', knobs: [{ k: 'ROW', v: '1' }, { k: 'SLOT', v: 'A' }, { k: 'REPS', v: 'x2' }, { k: 'LOOP', v: 'OFF' }], msg: 'ROW 1: A x2', sub: L('+ Zeile: KNOB 2/3 drehen zum Hinzufügen', '+ row: turn KNOB 2/3 to add') },
    },
    {
      id: 'ch5-s4',
      title: L('Loop aktivieren, Zeilen löschen & Song abspielen', 'Enable loop, delete rows & play the song'),
      detail: L('Stelle KNOB 4 (LOOP) auf ON für Endlosschleife (OFF stoppt nach der letzten Zeile). REC halten auf einer Zeile → „DELETE ROW n?“; auf „+“ → „CLEAR SONG?“ (OCT+ bestätigt). PLAY startet den Song (jede Zeile spielt Variation 1 ihres Slots).',
        'Set KNOB 4 (LOOP) to ON for an endless loop (OFF stops after the last row). Hold REC on a row → “DELETE ROW n?”; on “+” → “CLEAR SONG?” (OCT+ confirms). PLAY starts the song (each row plays variation 1 of its slot).'),
      controls: ['KNOB4', 'REC', 'OCT+', 'PLAY'], legend: 'normal',
      screen: { title: 'SONG · 2 LEFT', knobs: [{ k: 'ROW', v: '1' }, { k: 'SLOT', v: 'A' }, { k: 'REPS', v: 'x2' }, { k: 'LOOP', v: 'ON' }], msg: '▶ ROW 1: A (LOOP ON)', sub: L('Während SONG: Edits & Cue gesperrt (STOP FIRST)', 'During SONG: edits & cue locked (STOP FIRST)') },
    },
  ],
  ch6: [
    {
      id: 'ch6-s1',
      title: L('Am Gerät speichern & RAM-Edits (*) verstehen', 'Save on the device & understand RAM edits (*)'),
      detail: L('Änderungen leben im RAM (im Projekt-Menü als A* markiert) — auch wenn du zwischendurch zu Slot B wechselst! Vor dem Ausschalten oder Backup: Stoppe den Transport und öffne SAVE → PROJECT. Wähle einen freien Slot oder den Slot, den du überschreiben willst. Drehe KNOB 4 zweimal rechts. Bei „OVERWRITE …?“ bestätigt OCT+ das Überschreiben, OCT− bricht ab. Prüfe „SAVED“. Bei „SAVED (RAM)“ liegen die Änderungen nur im Arbeitsspeicher.',
        'Changes live in RAM (marked A* in the project menu) — even if you switch to slot B in between! Before powering off or backing up: stop the transport and open SAVE → PROJECT. Choose a free slot or the slot you want to overwrite. Turn KNOB 4 twice to the right. At “OVERWRITE …?” OCT+ confirms the overwrite, OCT− cancels. Check for “SAVED”. With “SAVED (RAM)” the changes exist only in working memory.'),
      controls: ['PLAY', 'SAVE', 'KNOB1', 'KNOB4'], legend: 'normal',
      screen: { title: 'PROJECT', knobs: [{ k: 'SLOT', v: 'A' }, { k: 'NAME', v: '—' }, { k: 'LOAD', v: '—' }, { k: 'SAVE', v: '—' }], msg: 'SLOT A* → SAVED', sub: L('Achtung: LOAD auf A* fragt DISCARD EDITS?', 'Careful: LOAD on A* asks DISCARD EDITS?') },
    },
    {
      id: 'ch6-s2',
      title: L('USB-Web-Editor verbinden (Chrome/Edge + SysEx)', 'Connect the USB web editor (Chrome/Edge + SysEx)'),
      detail: L('Verbinde den FM-1 über ein USB-Datenkabel (Bluetooth ist KEIN Editor-Link!). Öffne den GRIND USB-Editor in Chrome oder Edge, klicke „Connect“ und erlaube Web MIDI inkl. SysEx. Tabs: Sound, GRIND, Presets, Projects, Patterns, Samples.',
        'Connect the FM-1 with a USB data cable (Bluetooth is NOT an editor link!). Open the GRIND USB editor in Chrome or Edge, click “Connect” and allow Web MIDI including SysEx. Tabs: Sound, GRIND, Presets, Projects, Patterns, Samples.'),
      controls: ['ARP'], legend: 'grind',
      screen: { title: 'USB WEB-EDITOR', msg: L('SYSEX VERBUNDEN', 'SYSEX CONNECTED'), sub: 'Sound · GRIND · Presets · Projects · Patterns · Samples' },
    },
    {
      id: 'ch6-s3',
      title: L('Zwei-Schritt-Regel für Browser-Backups (JSON/Projektdatei)', 'Two-step rule for browser backups (JSON/project file)'),
      detail: L('WICHTIG: Ein Backup im Reiter „Projects“ liest immer den im Flash gespeicherten Stand! Deshalb: 1) Transport am FM-1 stoppen → Reiter „Patterns“ → „Save on FM-1“ speichert den aktuell geladenen Slot. Prüfe „Saved slot X“. Sichere weitere bearbeitete Slots einzeln. 2) Reiter „Projects“ → Einzel-Slot oder Komplett-Backup inkl. 96 User-Presets herunterladen.',
        'IMPORTANT: A backup in the “Projects” tab always reads the state saved in flash! So: 1) Stop the transport on the FM-1 → “Patterns” tab → “Save on FM-1” saves the currently loaded slot. Check for “Saved slot X”. Save other edited slots one by one. 2) “Projects” tab → download a single slot or a full backup including 96 user presets.'),
      controls: ['PLAY', 'SAVE'], legend: 'normal',
      screen: { title: 'BACKUP WORKFLOW', msg: L('1. SAVE · 2. BACKUP', '1. SAVE · 2. BACKUP'), sub: L('Projects-Export sichert nur den Flash-Stand!', 'The Projects export backs up only the flash state!') },
    },
    {
      id: 'ch6-s4',
      title: L('Sample-Sets (USR1–3) schneiden, laden & separat als .fsmp sichern', 'Chop, load & separately back up sample sets (USR1–3) as .fsmp'),
      detail: L('Im Reiter „Samples“ (Transport gestoppt!): WAV importieren, Trim/Normalize/Resample oder „Chop“ (Auto/Beats/Equal) nutzen. Bis zu 16 Samples pro Set (Mono IMA ADPCM ≤44,1 kHz; USR1=80 KiB, USR2/3=48 KiB). Immer separat als .fsmp sichern — Projekt-Backups enthalten keine Samples!',
        'In the “Samples” tab (transport stopped!): import WAV, use Trim/Normalize/Resample or “Chop” (Auto/Beats/Equal). Up to 16 samples per set (mono IMA ADPCM ≤44.1 kHz; USR1=80 KiB, USR2/3=48 KiB). Always back up separately as .fsmp — project backups contain no samples!'),
      controls: ['EDIT'], legend: 'normal',
      screen: { title: 'SAMPL · USR1', msg: 'SLOT 3/16 · 80 KiB', sub: L('Separate .fsmp-Sicherung anlegen!', 'Make a separate .fsmp backup!') },
    },
  ],
  ch7: [
    {
      id: 'ch7-s1',
      title: L('30-Sekunden Boot-Guard-Regel beachten', 'Observe the 30-second boot-guard rule'),
      detail: L('Lasse den FM-1 nach jedem Einschalten mindestens 30 Sekunden eingeschaltet! Der Boot-Guard wertet zwei Neustarts innerhalb der ersten 30 Sekunden als Fehlstart und zwingt das Gerät automatisch in den eingebauten Bootloader.',
        'Leave the FM-1 switched on for at least 30 seconds after every power-on! The boot guard treats two restarts within the first 30 seconds as a failed start and automatically forces the device into the built-in bootloader.'),
      controls: ['HOME'], legend: 'normal',
      screen: { title: 'BOOT GUARD', msg: L('MIND. 30s LAUFEN', 'RUN AT LEAST 30s'), sub: L('2× Neustart <30s → Automatischer Bootloader', '2× restart <30s → automatic bootloader') },
    },
    {
      id: 'ch7-s2',
      title: L('Safe Start aktivieren (SEQ beim Einschalten halten)', 'Activate Safe Start (hold SEQ at power-on)'),
      detail: L('Bei FELUCCA CRASH, Endlos-Neustart, schwarzem Bildschirm oder defektem Auto-Load-Slot: Gerät ausschalten, SEQ gedrückt halten, einschalten und halten bis „SAFE START (NO AUDIO - USB UPDATE READY)“ erscheint. Lädt kein Projekt, kein Audio, aber USB-Update ist aktiv!',
        'On FELUCCA CRASH, an endless restart loop, a black screen or a faulty auto-load slot: switch the device off, hold SEQ, switch on and keep holding until “SAFE START (NO AUDIO - USB UPDATE READY)” appears. No project loads, no audio, but USB update is active!'),
      controls: ['SEQ'], legend: 'seqhold',
      screen: { title: 'SAFE START', msg: 'NO AUDIO · USB READY', sub: L('Kein Projekt geladen · Ausschalten zum Beenden', 'No project loaded · switch off to exit') },
    },
    {
      id: 'ch7-s3',
      title: L('Firmware über GRIND-Webinstaller oder M-UPGRADE wiederherstellen', 'Restore firmware via the GRIND web installer or M-UPGRADE'),
      detail: L('Die GRIND-Previews (ab .21) sind für physische FM-1-Geräte nicht qualifiziert. Sichere deine Daten und prüfe den Rückweg mit der Originalfirmware und einer bekannt funktionierenden Firmware nach der GRIND-Installationsanleitung. Vergleiche erst danach Paket, Commit ce2b278 und SHA256SUMS.txt. Verwende für die reguläre Rückkehr M-UPGRADE mit dem passenden offiziellen FM-1-Paket.',
        'The GRIND previews (.21 and later) are not qualified for physical FM-1 devices. Back up your data and verify the way back with the original firmware and a known-working firmware according to the GRIND installation guide. Only then compare the package, commit ce2b278 and SHA256SUMS.txt. For the regular return, use M-UPGRADE with the matching official FM-1 package.'),
      controls: ['SEQ', 'SAVE'], legend: 'normal',
      screen: { title: 'USB UPDATE', msg: 'WEB-INSTALLER / M-UPGRADE', sub: L('Immer vorher Projekte, Presets & .fsmp sichern!', 'Always back up projects, presets & .fsmp first!') },
    },
    {
      id: 'ch7-s4',
      title: L('Hard-Recovery (UBOOT / kein Start mehr)', 'Hard recovery (UBOOT / no start at all)'),
      detail: L('Wenn reguläre Updatewege scheitern, prüfe RECOVERY.md oder RECOVERY_WINDOWS.md für dein Verfahren. Der dokumentierte macOS-USB-Bootweg setzt WL80UBOOT1.00, ein vollständiges Backup, den dokumentierten Flash-Helfer und das dort geprüfte V15-Paket (SHA-256-Präfix db1642b2) voraus.',
        'If the regular update paths fail, check RECOVERY.md or RECOVERY_WINDOWS.md for your procedure. The documented macOS USB boot route requires WL80UBOOT1.00, a complete backup, the documented flash helper and the V15 package verified there (SHA-256 prefix db1642b2).'),
      controls: [], legend: 'normal',
      screen: { title: 'UBOOT RECOVERY', msg: L('RECOVERY.md PRÜFEN', 'CHECK RECOVERY.md'), sub: L('Hardware-Rettung per USB-Bootloader', 'Hardware rescue via the USB bootloader') },
    },
  ],
};

const VAR8 = ['VAR|1', 'VAR|2', 'VAR|3', 'VAR|4', 'VAR|5', 'VAR|6', 'VAR|7', 'VAR|8', '', '', ''];

export const LEGENDS = {
  normal: {
    label: 'NORMAL / SEQ',
    desc: L('Weiße Tasten = Steps 1–16 (auf HOME: Tracks T1–T8) · Schwarze Tasten 1–8 = Variationen 1–8',
      'White keys = steps 1–16 (on HOME: tracks T1–T8) · black keys 1–8 = variations 1–8'),
    white: ['1|T1', '2|T2', '3|T3', '4|T4', '5|T5', '6|T6', '7|T7', '8|T8', '9', '10', '11', '12', '13', '14', '15', '16'],
    black: VAR8,
    activeWhite: [0, 4, 8, 12], activeBlack: [0], controls: ['SEQ'],
  },
  grind: {
    label: 'ARP (GRIND)',
    desc: L('ARP öffnet GRIDS & GRIND-Seiten · KNOB 1–4 steuern Parameter · KIT erfordert 2× Rechtsdreh (gestoppt)',
      'ARP opens the GRIDS & GRIND pages · KNOB 1–4 control parameters · KIT needs 2× right turn (stopped)'),
    white: ['1|KICK', '2|SNR', '3|HAT', '4|RIDE', '5|CRSH', '6|CHIN', '7|HTOM', '8|LTOM', '9', '10', '11', '12', '13', '14', '15', '16'],
    black: VAR8,
    activeWhite: [0, 2, 3, 4, 6, 10, 12], activeBlack: [0], controls: ['ARP', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'],
  },
  steps: {
    label: 'ENV (STEPS)',
    desc: L('ENV aktiv (Schloss sichtbar): Weiße Tasten bleiben auf JEDER Seite Steps 1–16 (auch auf EDIT/FX/LFO)!',
      'ENV active (lock visible): white keys stay steps 1–16 on EVERY page (also on EDIT/FX/LFO)!'),
    white: ['S1', 'S2', 'S3', 'S4', 'LOCK|★', 'S6', 'S7', 'S8', 'S9', 'S10', 'S11', 'S12', 'S13', 'S14', 'S15', 'S16'],
    black: VAR8,
    activeWhite: [0, 4, 8, 12], activeBlack: [], controls: ['ENV', 'KNOB1', 'KNOB3'],
  },
  seqhold: {
    label: L('SEQ HALTEN', 'SEQ HOLD'),
    desc: L('SEQ halten: Weiße Tasten = Steps der Bank · Schwarze Tasten = 10 Step-Werkzeuge (kein Ton/Rec)',
      'Hold SEQ: white keys = steps of the bank · black keys = 10 step tools (no sound/rec)'),
    white: ['1', '2', '3', '4', '5|SEL', '6|SEL', '7|SEL', '8|SEL', '9|SEL', '10|SEL', '11|SEL', '12|SEL', '13', '14', '15', '16'],
    black: ['CPY|ST', 'PST|ST', 'CPY|PG', 'REPL', 'MERGE', 'FILL', 'CPY|SL', 'PST|SL', 'DUP|x2', 'CLR', ''],
    activeWhite: [4, 5, 6, 7, 8, 9, 10, 11], activeBlack: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9], controls: ['SEQ'],
  },
  fxhold: {
    label: L('FX HALTEN', 'FX HOLD'),
    desc: L('FX halten: Schwarze = Glitches (momentan) · Weiße 1–8 = Repeat Step T1–T8 · D5–G5 = Rate (1/4..1/32)',
      'Hold FX: black = glitches (momentary) · white 1–8 = repeat step T1–T8 · D5–G5 = rate (1/4..1/32)'),
    white: ['RPT|T1', 'RPT|T2', 'RPT|T3', 'RPT|T4', 'RPT|T5', 'RPT|T6', 'RPT|T7', 'RPT|T8', '', '', '', '', '1/4', '1/8', '1/16', '1/32'],
    black: ['RPT|1/8', 'RPT|1/16', 'RPT|1/32', 'REV', 'TAPE', 'LPF|SW', 'HPF|SW', 'FREEZ', 'OCT|UP', 'OCT|DN', ''],
    activeWhite: [14], activeBlack: [0, 1, 2, 3, 4, 5, 6, 7, 8, 9], controls: ['FX', 'KNOB1', 'KNOB2', 'KNOB3', 'KNOB4'],
  },
  glohold: {
    label: L('GLO HALTEN', 'GLO HOLD'),
    desc: L('GLO halten: Weiß 1–8 = Mute T1–T8 · Schwarz 1–8 = Solo · C#5 = NOW · D#5 = NEXT BAR · F#5 = TGL/MOM · G4 = LEARN',
      'Hold GLO: white 1–8 = mute T1–T8 · black 1–8 = solo · C#5 = NOW · D#5 = NEXT BAR · F#5 = TGL/MOM · G4 = LEARN'),
    white: ['M|T1', 'M|T2', 'M|T3', 'M|T4', 'M|T5', 'M|T6', 'M|T7', 'M|T8', 'LEARN', '', '', '', '', '', '', ''],
    black: ['S|T1', 'S|T2', 'S|T3', 'S|T4', 'S|T5', 'S|T6', 'S|T7', 'S|T8', 'M:NOW', 'M:BAR', 'TGL|MOM'],
    activeWhite: [0, 1, 3, 4, 6, 7], activeBlack: [9, 10], controls: ['GLO'],
  },
  savehold: {
    label: L('SAVE HALTEN', 'SAVE HOLD'),
    desc: L('SAVE halten: Weiß 1–4 = Slots A–D · Schwarz 1–8 = Variationen 1–8 · Kombi Slot+Var (z. B. B3) möglich!',
      'Hold SAVE: white 1–4 = slots A–D · black 1–8 = variations 1–8 · combining slot + var (e.g. B3) is possible!'),
    white: ['SLOT|A', 'SLOT|B', 'SLOT|C', 'SLOT|D', '', '', '', '', '', '', '', '', '', '', '', ''],
    black: VAR8,
    activeWhite: [0, 1], activeBlack: [0, 2], controls: ['SAVE'],
  },
};

export const CONTROL_INFO = {
  MASTER: L('MASTER: Analoger Lautstärkeregler (0–1023). Steuert Ausgangspegel und ggf. USB-Audio.', 'MASTER: analog volume control (0–1023). Sets the output level and, where applicable, USB audio.'),
  SELECT: L('SELECT: Blättert Seiten innerhalb einer Sektion (z. B. SOUND 1/3..3/3, GLO 1/7..7/7). Auf TRACKS stellt SELECT die BPM ein!', 'SELECT: pages through a section (e.g. SOUND 1/3..3/3, GLO 1/7..7/7). On TRACKS, SELECT sets the BPM!'),
  PRESETS: L('PRESETS: Lädt pro Rastschritt das nächste/vorherige Preset auf die gewählte Spur (151 Factory + 96 User Slots).', 'PRESETS: each detent loads the next/previous preset onto the selected track (151 factory + 96 user slots).'),
  ALGORITHM: L('ALGORITHM: Wählt auf jeder Seite sofort die aktive Spur T1 bis T8 (Kick, Snare, Hat, Ride, Crash, China, High Tom, Low Tom).', 'ALGORITHM: on every page, instantly selects the active track T1 to T8 (kick, snare, hat, ride, crash, china, high tom, low tom).'),
  'OCT-': L('OCT−: Vorherige 16-Step-Bank (Bank 1–4 = 64 Steps), Abbrechen/NEIN in Dialogen, oder in STEPS (Step halten + OCT−) zum Löschen von Parameter-Locks.', 'OCT−: previous 16-step bank (banks 1–4 = 64 steps), cancel/NO in dialogs, or in STEPS (hold a step + OCT−) to clear parameter locks.'),
  'OCT+': L('OCT+: Nächste 16-Step-Bank, Bestätigen/JA in Dialogen, oder gedrückt halten + Step tippen für ACCENT.', 'OCT+: next 16-step bank, confirm/YES in dialogs, or hold + tap a step for ACCENT.'),
  KNOB1: L('KNOB 1: Ändert Parameter 1 der aktuellen Seite (z. B. STYLE, MODEL, PROB bei gehaltenem Step, SLOT, KEEP).', 'KNOB 1: changes parameter 1 of the current page (e.g. STYLE, MODEL, PROB with a held step, SLOT, KEEP).'),
  KNOB2: L('KNOB 2: Ändert Parameter 2 der aktuellen Seite (z. B. AGGR, MUT, UNDO, RATCH bei gehaltenem Step, DECAY).', 'KNOB 2: changes parameter 2 of the current page (e.g. AGGR, MUT, UNDO, RATCH with a held step, DECAY).'),
  KNOB3: L('KNOB 3: Ändert Parameter 3 der aktuellen Seite (z. B. DENS, WHEN, FREE, ACC bei gehaltenem Step, LOAD).', 'KNOB 3: changes parameter 3 of the current page (e.g. DENS, WHEN, FREE, ACC with a held step, LOAD).'),
  KNOB4: L('KNOB 4: Ändert Parameter 4 der aktuellen Seite (z. B. CHAOS, KIT ROLE, NUDGE bei gehaltenem Step, SAVE).', 'KNOB 4: changes parameter 4 of the current page (e.g. CHAOS, KIT ROLE, NUDGE with a held step, SAVE).'),
  FX: L('FX: Antippen öffnet Spur-FX (DIST, INSERT, SLICER, RESON, FILTER). Halten öffnet PERFORM-Glitch-Screen!', 'FX: tap to open track FX (DIST, INSERT, SLICER, RESON, FILTER). Hold to open the PERFORM glitch screen!'),
  SEL: L('SEL: Kurz drücken schaltet KEYS. Auf TRACKS etwa 0,7 s halten, um zwischen Mixerzeilen und dem 4×2-Pad-Raster zu wechseln.', 'SEL: a short press switches KEYS. On TRACKS, hold for about 0.7 s to switch between the mixer rows and the 4×2 pad grid.'),
  ENV: L('ENV: Schaltet STEPS-Modus um (Schloss im Display). Weiße Tasten sind dann auf jeder Seite Steps für Parameter-Locks & KEEP!', 'ENV: toggles STEPS mode (lock in the display). White keys are then steps on every page, for parameter locks & KEEP!'),
  LFO: L('LFO: Öffnet die 2 LFOs pro Spur (10 Wellenformen mit Morph, SYNC/Hz/TIME, Zielwahl auf Seite 4/4).', 'LFO: opens the 2 LFOs per track (10 waveforms with morph, SYNC/Hz/TIME, target selection on page 4/4).'),
  EDIT: L('EDIT: Öffnet SOUND-Seiten (MODEL, Klangregler, LVL/PAN/CHOKE) und LAYER (OCT+). EDIT halten öffnet PRESETS-Liste (Save/Delete).', 'EDIT: opens the SOUND pages (MODEL, sound controls, LVL/PAN/CHOKE) and LAYER (OCT+). Holding EDIT opens the PRESETS list (save/delete).'),
  GLO: L('GLO: Antippen öffnet GLOBAL/SYSTEM/MUTE/DLY/REVERB/CHORUS (1/7–7/7). Halten (0,4s) öffnet MUTE/SOLO-Screen!', 'GLO: tap to open GLOBAL/SYSTEM/MUTE/DLY/REVERB/CHORUS (1/7–7/7). Hold (0.4 s) to open the MUTE/SOLO screen!'),
  HOME: L('HOME: Wechselt zwischen HOME-Makros und TRACKS-Übersicht. Halten öffnet das Hauptmenü (z. B. PERFORM PAGE).', 'HOME: switches between the HOME macros and the TRACKS overview. Holding opens the main menu (e.g. PERFORM PAGE).'),
  SAVE: L('SAVE: Antippen wechselt PROJECT → TOOLS → COPY. Halten (0,4s) öffnet die Live-CUE-MATRIX (Slots A–D & Var 1–8)!', 'SAVE: tapping cycles PROJECT → TOOLS → COPY. Hold (0.4 s) to open the live CUE MATRIX (slots A–D & var 1–8)!'),
  ARP: L('ARP: Öffnet GRIDS (1/12–2/12), dann zehn GRIND-Seiten (3/12–12/12): Erzeugung, Timing und Kit, KEEP, LIVE (mit MOVE), Stilbrowser, LOCKS, TIMBRE, BRUTAL, MORPH und PIXEL FORGE (ohne Regler).', 'ARP: opens GRIDS (1/12–2/12), then ten GRIND pages (3/12–12/12): generation, timing and kit, KEEP, LIVE (with MOVE), style browser, LOCKS, TIMBRE, BRUTAL, MORPH and PIXEL FORGE (no knobs).'),
  SEQ: L('SEQ: Antippen wechselt STEP → PATTERN → MOTION → SONG. Halten (0,4s) öffnet STEP TOOLS. Beim Einschalten halten = SAFE START!', 'SEQ: tapping cycles STEP → PATTERN → MOTION → SONG. Hold (0.4 s) to open STEP TOOLS. Hold at power-on = SAFE START!'),
  PLAY: L('PLAY: Startet/Stoppt den Transport. Stoppen verwirft wartende Live-GRIND-Änderungen oder gequeuete Cues.', 'PLAY: starts/stops the transport. Stopping discards pending live GRIND changes or queued cues.'),
  REC: L('REC: Auf TRACKS: Spur scharfschalten; sonst REC ALL. Halten (0,4s) außerhalb SEQ = FILL! Auf SEQ halten = CLEAR TRACK / DELETE ROW.', 'REC: on TRACKS: arm the track; otherwise REC ALL. Hold (0.4 s) outside SEQ = FILL! Hold on SEQ = CLEAR TRACK / DELETE ROW.'),
};

export const GRIND_STYLES = [
  { code: 'TRAD', name: 'Traditional', cat: 'BLAST', desc: L('Klassischer alternierender Grindcore-Blastbeat.', 'Classic alternating grindcore blast beat.') },
  { code: 'HAMR', name: 'Hammer', cat: 'BLAST', desc: L('Gleichzeitige Kick & Snare (Hammer Blast) für maximale Wand.', 'Simultaneous kick & snare (hammer blast) for a maximum wall of sound.') },
  { code: 'BOMB', name: 'Bomb', cat: 'BLAST', desc: L('Schnelle Doublebass-Kick unter halbierten Snare-Schlägen.', 'Fast double-bass kick under halved snare hits.') },
  { code: 'GRAV', name: 'Gravity', cat: 'BLAST', desc: L('Extrem dichte Snare-Rolls im Gravity-Blast-Stil.', 'Extremely dense snare rolls in gravity-blast style.') },
  { code: 'BLST', name: 'Grind Blast', cat: 'BLAST', desc: L('Roher, ungezügelter Grind-Blast mit Cymbal-Akzenten.', 'Raw, unbridled grind blast with cymbal accents.') },
  { code: 'DBET', name: 'D-Beat', cat: 'PUNK', desc: L('Legendärer Crust-/Discharge-Groove (Kick-Kick-Snare-Push).', 'Legendary crust/Discharge groove (kick-kick-snare push).') },
  { code: 'SKNK', name: 'Skank', cat: 'PUNK', desc: L('Schneller Thrash-/Hardcore-Skank-Beat (Kick-Snare-Wechsel).', 'Fast thrash/hardcore skank beat (kick-snare alternation).') },
  { code: '2XBS', name: 'Doublebass', cat: 'BLAST', desc: L('Durchgehende 16tel-Doublebass-Basis mit akzentuierter Snare.', 'Continuous 16th-note double-bass base with an accented snare.') },
  { code: 'TECH', name: 'Technical', cat: 'ODD', desc: L('Synkopierte Tech-Death-Figuren und versetzte Akzente.', 'Syncopated tech-death figures and displaced accents.') },
  { code: 'BRUT', name: 'Brutal', cat: 'BLAST', desc: L('Brutal-Death-Pattern mit harten Stopps und Blast-Wechseln.', 'Brutal-death pattern with hard stops and blast changes.') },
  { code: 'FSLO', name: 'Fast-Slow', cat: 'GROOVE', desc: L('Werksreferenz nutzt 32 Schritte statt 16: Wechsel zwischen High-Speed & Half-Time.', 'The factory reference uses 32 steps instead of 16: switching between high speed & half-time.') },
  { code: 'ABRP', name: 'Abrupt Break', cat: 'GROOVE', desc: L('Unvermittelte Pausen und harte Wiedereinstiege.', 'Sudden pauses and hard re-entries.') },
  { code: 'STOP', name: 'Stop-and-Go', cat: 'GROOVE', desc: L('Zerhackte Stakkato-Schläge mit markanten Stille-Lücken.', 'Chopped staccato hits with distinct gaps of silence.') },
  { code: 'BRKD', name: 'Breakdown', cat: 'GROOVE', desc: L('Schwerer Mosh-/Hardcore-Breakdown mit China & Crash.', 'Heavy mosh/hardcore breakdown with china & crash.') },
  { code: '2STP', name: 'Two-Step', cat: 'PUNK', desc: L('Treibender Hardcore-Two-Step-Groove.', 'Driving hardcore two-step groove.') },
  { code: 'HALF', name: 'Half-Time', cat: 'GROOVE', desc: L('Schleppender Half-Time-Groove mit wuchtiger Snare auf der 3.', 'Dragging half-time groove with a hefty snare on beat 3.') },
  { code: 'CHAO', name: 'Chaos', cat: 'ODD', desc: L('Unberechenbare, stark synkopierte Noise-/Grind-Strukturen.', 'Unpredictable, heavily syncopated noise/grind structures.') },
  { code: 'INDU', name: 'Industrial', cat: 'GROOVE', desc: L('Maschinell-stampfender Industrial-Metal-Rhythmus.', 'Mechanical, stomping industrial-metal rhythm.') },
  { code: 'POLY', name: 'Polymetric', cat: 'ODD', desc: L('Werksmuster: Snare (12 Steps) & China (15 Steps) gegen 16 Steps!', 'Factory pattern: snare (12 steps) & china (15 steps) against 16 steps!') },
  { code: 'SLDG', name: 'Sludge', cat: 'GROOVE', desc: L('Zäher, schwerer Sludge-Groove mit tiefen Toms.', 'Sticky, heavy sludge groove with deep toms.') },
  { code: 'FUNR', name: 'Funeral', cat: 'GROOVE', desc: L('Extrem sparsamer, schwerer Funeral-Doom-Puls.', 'Extremely sparse, heavy funeral-doom pulse.') },
  { code: 'STNR', name: 'Stoner', cat: 'GROOVE', desc: L('Rollender, erdiger Stoner-Rock-Groove.', 'Rolling, earthy stoner-rock groove.') },
  { code: 'MATH', name: 'Mathcore 7/4', cat: 'ODD', desc: L('Seit Preview .5 der 23. Eintrag: Technical-Pattern im 3+2+2 Sieben-Viertel-Takt.', 'The 23rd entry since preview .5: technical pattern in 3+2+2 seven-four time.') },
];

export const TRACK_ROLES = [
  { id: 'T1', role: L('Kick', 'Kick'), key: 'F3 (1)' },
  { id: 'T2', role: L('Snare', 'Snare'), key: 'G3 (2)' },
  { id: 'T3', role: L('Hi-Hat', 'Hi-hat'), key: 'A3 (3)' },
  { id: 'T4', role: L('Ride', 'Ride'), key: 'B3 (4)' },
  { id: 'T5', role: L('Crash', 'Crash'), key: 'C4 (5)' },
  { id: 'T6', role: L('China', 'China'), key: 'D4 (6)' },
  { id: 'T7', role: L('Hohes Tom', 'High tom'), key: 'E4 (7)' },
  { id: 'T8', role: L('Tiefes Tom', 'Low tom'), key: 'F4 (8)' },
];

export const SOUND_MODELS = [
  { name: 'BDTRX', bank: 'MD', type: 'Kick', voices: 1, knobs: 'TUNE DECAY SWEEP SDEC / PUNCH NOISE SUB CLIP', desc: L('Digitaler Sinus-Kick mit Pitch-Drop, Sub-Halbharmonischer & Hard-Clip (Decay 7ms–4s).', 'Digital sine kick with pitch drop, sub half-harmonic & hard clip (decay 7 ms–4 s).') },
  { name: 'SDTRX', bank: 'MD', type: 'Snare', voices: 1, knobs: 'TUNE DECAY SNAP TONE / BUMP BENV CLIP', desc: L('Snare mit 2 Tönen & festem Noise-Burst; SNAP >64 addiert 1,44 kHz Ring.', 'Snare with 2 tones & a fixed noise burst; SNAP >64 adds a 1.44 kHz ring.') },
  { name: 'TMTRX', bank: 'MD', type: 'Tom', voices: 1, knobs: 'TUNE DECAY RAMP RDEC / DAMP DIST DTYP', desc: L('Digitales Tom: Click + fallende Sinus-Ramp mit Distortion-Sag.', 'Digital tom: click + falling sine ramp with distortion sag.') },
  { name: 'CGTRX', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY RAMP RDEC / DAMP DIST DTYP', desc: L('Conga-Engine basierend auf TMTRX mit Conga-Tuning.', 'Conga engine based on TMTRX with conga tuning.') },
  { name: 'CPTRX', bank: 'MD', type: 'Clap', voices: 1, knobs: 'TUNE DECAY CLPY HARD / RATE ROOM RSIZ RTUN', desc: L('4 Noise-Bursts mit Resonanz-LPF und einstellbarer Room-Fahne.', '4 noise bursts with a resonant LPF and an adjustable room tail.') },
  { name: 'RSTRX', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY DIST', desc: L('Rimshot aus Sinus und Click; DIST verbiegt den Sinus.', 'Rimshot from sine and click; DIST bends the sine.') },
  { name: 'CBTRX', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY ENH DAMP / TONE BUMP PTCH', desc: L('Cowbell aus 2 Tönen mit Resonator-Grit (ENH) und Bandpass.', 'Cowbell from 2 tones with resonator grit (ENH) and a bandpass.') },
  { name: 'CHTRX', bank: 'MD', type: 'Hat', voices: 1, knobs: 'TUNE DECAY GAP HPF / LPF MTAL', desc: L('Closed Hat: MTAL morpht von Rauschen zu Metall, DECAY=Hold, GAP=Decay.', 'Closed hat: MTAL morphs from noise to metal, DECAY = hold, GAP = decay.') },
  { name: 'OHTRX', bank: 'MD', type: 'Hat', voices: 1, knobs: 'TUNE DECAY GAP HPF / LPF MTAL', desc: L('Open Hat mit typischem Hold-Dip (Choke-Gruppe 1 mit CHTRX).', 'Open hat with the typical hold dip (choke group 1 with CHTRX).') },
  { name: 'CYTRX', bank: 'MD', type: 'Cymbal', voices: 2, knobs: 'TUNE DECAY RICH TOP / TTUN SIZE PEAK', desc: L('Cymbal mit 5,2 kHz Bell-Peak und hellerem Top-Layer.', 'Cymbal with a 5.2 kHz bell peak and a brighter top layer.') },
  { name: 'SHTRX', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY ATT REV / DAMP RATL TONE HARD', desc: L('Maracas/Shaker mit körnigem Rauschen und Rattle.', 'Maracas/shaker with grainy noise and rattle.') },
  { name: 'CLTRX', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY DUAL ENH / TUNE2 CLICK', desc: L('Claves aus zwei reinen Tönen mit Dual-Delay.', 'Claves from two pure tones with dual delay.') },
  { name: 'B2TRX', bank: 'MD', type: 'Kick', voices: 1, knobs: 'TUNE DECAY RAMP HOLD / TICK NOISE DIRT DIST', desc: L('Zweiter Bass-Drum-Typ: 50 Hz Sinus, langer Hold, Quantizer-DIRT & Hard-Clip.', 'Second bass-drum type: 50 Hz sine, long hold, quantizer DIRT & hard clip.') },
  { name: 'BDEFM', bank: 'MD', type: 'Kick', voices: 1, knobs: 'TUNE DECAY RAMP RDEC / MOD MFRQ MDEC MFB', desc: L('FM Bass Drum mit Pitch-Ramp und Feedback-Grit (MFB >40).', 'FM bass drum with pitch ramp and feedback grit (MFB >40).') },
  { name: 'SDEFM', bank: 'MD', type: 'Snare', voices: 1, knobs: 'TUNE DECAY NOIS NDEC / MOD MFRQ MDEC HPF', desc: L('FM Snare: Noise-modulierter Ton + separater Noise-Burst.', 'FM snare: noise-modulated tone + separate noise burst.') },
  { name: 'TMEFM', bank: 'MD', type: 'Tom', voices: 1, knobs: 'TUNE DECAY RAMP RDEC / MOD MFRQ MDEC CLIC', desc: L('FM Tom mit charakteristischem metallischem Grit.', 'FM tom with characteristic metallic grit.') },
  { name: 'CPEFM', bank: 'MD', type: 'Clap', voices: 1, knobs: 'TUNE DECAY CLPS CDEC / MOD MFRQ MDEC HPF', desc: L('FM Clap mit re-getriggertem FM-Burst (Default: BUZZCLAP).', 'FM clap with a retriggered FM burst (default: BUZZCLAP).') },
  { name: 'RSEFM', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY MOD HPF / SNAR SPTC SDEC SMOD', desc: L('FM Rimshot + zuschaltbare zweite Snare-Stimme.', 'FM rimshot + switchable second snare voice.') },
  { name: 'CBEFM', bank: 'MD', type: 'Perc', voices: 1, knobs: 'TUNE DECAY SNAP FB / MOD MFRQ MDEC', desc: L('FM Cowbell aus zwei FM-Tönen mit Feedback und 4,5 ms Snap.', 'FM cowbell from two FM tones with feedback and a 4.5 ms snap.') },
  { name: 'HHEFM', bank: 'MD', type: 'Hat', voices: 1, knobs: 'TUNE DECAY TREM TFRQ / MOD MFRQ MDEC FB', desc: L('FM Hi-Hat mit Feedback-Chaos und re-startendem Tremolo.', 'FM hi-hat with feedback chaos and a retriggering tremolo.') },
  { name: 'CYEFM', bank: 'MD', type: 'Cymbal', voices: 2, knobs: 'TUNE DECAY FB HPF / MOD MFRQ MDEC', desc: L('FM Cymbal aus vier FM-Paaren, bis zu 11s Modulation-Decay.', 'FM cymbal from four FM pairs, up to 11 s of modulation decay.') },
  { name: 'BOOM', bank: 'MODERN', type: 'Kick', voices: 1, knobs: 'TUNE DECAY TONE PUNCH', desc: L('Plaits Analog Kick: Impuls in Resonator mit Overdrive (CPU-heavy).', 'Plaits analog kick: impulse into a resonator with overdrive (CPU-heavy).') },
  { name: 'PUNCH', bank: 'MODERN', type: 'Kick', voices: 1, knobs: 'TUNE DECAY TONE FM', desc: L('Plaits Synthetic Kick: verzerrter Sinus mit FM & Pitch-Hüllkurve (heavy).', 'Plaits synthetic kick: distorted sine with FM & pitch envelope (heavy).') },
  { name: 'SNAP', bank: 'MODERN', type: 'Snare', voices: 1, knobs: 'TUNE DECAY TONE SNAP', desc: L('Plaits Analog Snare: 5 Kessel-Moden + Bandpass-Noise (heavy).', 'Plaits analog snare: 5 shell modes + bandpass noise (heavy).') },
  { name: 'CRACK', bank: 'MODERN', type: 'Snare', voices: 1, knobs: 'TUNE DECAY FM SNAP', desc: L('Plaits Synthetic Snare: 2 verzerrte FM-Sinus + Noise (heavy).', 'Plaits synthetic snare: 2 distorted FM sines + noise (heavy).') },
  { name: 'METAL', bank: 'MODERN', type: 'Hat', voices: 1, knobs: 'TUNE DECAY TONE NOISE', desc: L('808-ähnliche metallische Hat aus 6 Rechteck-Oszillatoren.', '808-like metallic hat from 6 square oscillators.') },
  { name: 'HISS', bank: 'MODERN', type: 'Hat', voices: 1, knobs: 'TUNE DECAY TONE NOISE', desc: L('Trashige Hat aus ringmodulierten Square/Saw-Paaren.', 'Trashy hat from ring-modulated square/saw pairs.') },
  { name: 'SKIN', bank: 'MODERN', type: 'Tom', voices: 1, knobs: 'TUNE DECAY TONE HEAD / POS BEND STICK', desc: L('Physisches Trommelfell-Modell (Toms, Timpani bis Tabla, heavy).', 'Physical drum-head model (toms, timpani to tabla, heavy).') },
  { name: 'FM', bank: 'MODERN', type: 'Perc', voices: 2, knobs: 'TUNE DECAY INDEX RATIO / MDEC SWEEP FBK VEL', desc: L('2-Op FM-Percussion (16 feste Ratios von 0.5 bis 14) für Glocken, Zaps & FM-Kicks.', '2-op FM percussion (16 fixed ratios from 0.5 to 14) for bells, zaps & FM kicks.') },
  { name: 'ACID', bank: 'MODERN', type: 'Synth', voices: 1, knobs: 'TUNE DECAY CUTOF RESO / ENVMD ACCNT WAVE GATE', desc: L('303-Mono-Bass (SAW/SQR, 24dB Ladder, Slide/Tie). Maximal 2 ACID-Spuren pro Projekt!', '303 mono bass (SAW/SQR, 24 dB ladder, slide/tie). Maximum 2 ACID tracks per project!') },
  { name: 'SAMPL', bank: 'MODERN', type: 'Sample', voices: 2, knobs: 'TUNE DECAY TONE DRIVE / SET SLOT START END', desc: L('Sample-Player für Factory- & User-Sets (USR1–3, je bis zu 16 Slices, Loop/Env).', 'Sample player for factory & user sets (USR1–3, up to 16 slices each, loop/env).') },
  { name: 'K808', bank: 'CLASSIC', type: 'Kick', voices: 1, knobs: 'TUNE DECAY TONE DIP / DRIVE', desc: L('Klassische 808-Kick mit Pitch-Dip und Drive.', 'Classic 808 kick with pitch dip and drive.') },
  { name: 'K909', bank: 'CLASSIC', type: 'Kick', voices: 1, knobs: 'TUNE DECAY SWEEP CLICK / SWPT DRIVE', desc: L('Druckvolle 909-Kick mit regelbarem Attack-Click.', 'Punchy 909 kick with an adjustable attack click.') },
  { name: 'S808', bank: 'CLASSIC', type: 'Snare', voices: 1, knobs: 'TUNE DECAY TONE SNAP / NTONE', desc: L('808-Snare mit 2 Tönen und Snappy-Rauschen.', '808 snare with 2 tones and snappy noise.') },
  { name: 'S909', bank: 'CLASSIC', type: 'Snare', voices: 1, knobs: 'TUNE DECAY BODY SNAP / NTONE', desc: L('909-Snare mit kräftigem Body und knackigem Teppich.', '909 snare with a strong body and crisp snares.') },
  { name: 'C808', bank: 'CLASSIC', type: 'Clap', voices: 1, knobs: 'TUNE DECAY TONE TAIL', desc: L('Klassischer 808-Handclap.', 'Classic 808 handclap.') },
  { name: 'C909', bank: 'CLASSIC', type: 'Clap', voices: 1, knobs: 'TUNE DECAY TONE SPRD', desc: L('909-Clap mit regelbarem Burst-Spread.', '909 clap with an adjustable burst spread.') },
  { name: 'HATC', bank: 'CLASSIC', type: 'Hat', voices: 1, knobs: 'TUNE DECAY TONE BRITE', desc: L('Closed 808 Metal Hat.', 'Closed 808 metal hat.') },
  { name: 'HATO', bank: 'CLASSIC', type: 'Hat', voices: 1, knobs: 'TUNE DECAY TONE BRITE', desc: L('Open 808 Metal Hat.', 'Open 808 metal hat.') },
  { name: 'CYMB', bank: 'CLASSIC', type: 'Cymbal', voices: 2, knobs: 'TUNE DECAY TONE BAL', desc: L('Klassisches Analog-Becken.', 'Classic analog cymbal.') },
  { name: 'COWB', bank: 'CLASSIC', type: 'Perc', voices: 1, knobs: 'TUNE DECAY TONE TAIL', desc: L('808 Cowbell (mit TUNE stimmbar).', '808 cowbell (tunable with TUNE).') },
  { name: 'TOM', bank: 'CLASSIC', type: 'Tom', voices: 2, knobs: 'TUNE DECAY NOISE DROP', desc: L('Klassisches Analog-Tom mit Pitch-Drop.', 'Classic analog tom with pitch drop.') },
  { name: 'CONGA', bank: 'CLASSIC', type: 'Perc', voices: 2, knobs: 'TUNE DECAY SLAP DROP', desc: L('Analoge Conga mit Slap-Anteil.', 'Analog conga with a slap component.') },
  { name: 'RIM', bank: 'CLASSIC', type: 'Perc', voices: 1, knobs: 'TUNE DECAY TONE DRIVE', desc: L('Rimshot (1667 Hz & 455 Hz, High-Pass & Drive).', 'Rimshot (1667 Hz & 455 Hz, high-pass & drive).') },
  { name: 'CLAVE', bank: 'CLASSIC', type: 'Perc', voices: 1, knobs: 'TUNE DECAY CLICK DROP', desc: L('Analoge Claves.', 'Analog claves.') },
];

export const SYMPTOMS = [
  {
    msg: L('ARP zeigt nur GRIDS', 'ARP shows only GRIDS'), severity: 'warn',
    cause: L('GRIND wurde beim Build nicht aktiviert (GRIND_NATIVE=1 fehlt) oder die Seitenfolge wurde nicht komplett durchlaufen.', 'GRIND was not enabled in the build (GRIND_NATIVE=1 missing) or the page sequence was not stepped through completely.'),
    check: L('Tippe ARP mehrfach hintereinander durch. Prüfe beim Simulator den Build-Schalter.', 'Tap ARP through several times in a row. In the simulator, check the build switch.'),
    fix: L('Baue den Simulator mit git fetch --tags && git switch main && git pull --ff-only origin main && GRIND_NATIVE=1 bash tools/build_sim.sh --ref grind-v0.1.0-preview.21 --preview neu und lade die Seite neu (Browser-Cache leeren). Am Gerät zuerst den installierten Build prüfen. Für einen Firmwarewechsel die Geräteinstallation aus dem Handbuch befolgen.',
      'Rebuild the simulator with git fetch --tags && git switch main && git pull --ff-only origin main && GRIND_NATIVE=1 bash tools/build_sim.sh --ref grind-v0.1.0-preview.21 --preview and reload the page (clear the browser cache). On the device, check the installed build first. To change firmware, follow the device installation in the manual.'),
  },
  {
    msg: 'KEEP DOES NOT FIT', severity: 'warn',
    cause: L('Geschützte Schritte (KEEP) liegen außerhalb der Spurlänge des neu gewählten GRIND-Stils (z. B. Wechsel von 32 Steps FSLO auf 16 Steps).', 'Protected steps (KEEP) lie outside the track length of the newly chosen GRIND style (e.g. switching from 32-step FSLO to 16 steps).'),
    check: L('Vergleiche die Positionen deiner geschützten Steps mit der Ziel-Spurlänge.', 'Compare the positions of your protected steps with the target track length.'),
    fix: L('Öffne ARP → KEEP-Seite und löse betroffene Markierungen (KNOB 1 links = TRACK FREE oder KNOB 3 rechts = ALL FREE) oder wähle einen passenden Stil.', 'Open ARP → KEEP page and release the affected marks (KNOB 1 left = TRACK FREE or KNOB 3 right = ALL FREE) or choose a suitable style.'),
  },
  {
    msg: 'NO CHANGE', severity: 'info',
    cause: L('MUT hat keine Änderung ergeben.', 'MUT produced no change.'),
    check: L('Prüfe KEEP und bei einer Spurmutation die Ebenensperren.', 'Check KEEP and, for a track mutation, the layer locks.'),
    fix: L('Versuche eine weitere Variation oder gib gezielt Schritte oder Ebenen frei.', 'Try another variation or deliberately free steps or layers.'),
  },
  {
    msg: 'TRACK DIFFERS', severity: 'warn',
    cause: L('MUT unterstützt die Spurkonfiguration nicht.', 'MUT does not support the track configuration.'),
    check: L('Prüfe unter PATTERN die Quelle SRC und die Division DIV.', 'Under PATTERN, check the source SRC and the division DIV.'),
    fix: L('Wähle für die betreffende Spur eine unterstützte Quelle und Division, etwa STEP und 1/16 anstelle von 16T.', 'Choose a supported source and division for that track, such as STEP and 1/16 instead of 16T.'),
  },
  {
    msg: 'NOT APPLIED', severity: 'info',
    cause: L('Schritte, Timing (LEN/DIV/SWG/SRC) oder KEEP-Markierungen wurden verändert, während ein Live-Pattern auf seine Umschaltgrenze wartete.', 'Steps, timing (LEN/DIV/SWG/SRC) or KEEP marks were changed while a live pattern was waiting for its switch boundary.'),
    check: L('Prüfe, ob du nach dem Auslösen von STYLE/MUT noch Steps oder KEEP editiert hast.', 'Check whether you still edited steps or KEEP after triggering STYLE/MUT.'),
    fix: L('Erzeuge das Pattern erneut (z. B. MUT drehen), damit die Firmware den aktuellen Schutz berücksichtigt.', 'Generate the pattern again (e.g. turn MUT) so the firmware takes the current protection into account.'),
  },
  {
    msg: 'STOP FIRST / STOP TO EDIT / STOP THE SONG', severity: 'info',
    cause: L('Sicherheits-Sperre: Bestimmte Aktionen (ROLE KIT, SAVE, PASTE, Song-Edits, Cue während SONG, Sample-Upload) sind nur im Stillstand erlaubt.', 'Safety lock: certain actions (ROLE KIT, SAVE, PASTE, song edits, cue during SONG, sample upload) are allowed only while stopped.'),
    check: L('Prüfe die Transportanzeige (▶) und ob auf SEQ → SONG eine Kette läuft.', 'Check the transport indicator (▶) and whether a chain is running on SEQ → SONG.'),
    fix: L('Drücke PLAY, um den Transport bzw. die Song-Kette zu stoppen, und wiederhole den Befehl.', 'Press PLAY to stop the transport or the song chain, and repeat the command.'),
  },
  {
    msg: L('AGAIN: ROLE KIT (erscheint erneut)', 'AGAIN: ROLE KIT (appears again)'), severity: 'info',
    cause: L('Das Bestätigungsfenster von ca. 1,5 Sekunden zwischen erstem und zweitem Dreh ist abgelaufen.', 'The confirmation window of about 1.5 seconds between the first and second turn has expired.'),
    check: L('Achte auf das Timing an KNOB 4 (KIT) oder KNOB 4 (SAVE).', 'Watch your timing on KNOB 4 (KIT) or KNOB 4 (SAVE).'),
    fix: L('Drehe den Regler zweimal zügig hintereinander einen Rastschritt nach rechts.', 'Turn the knob one detent to the right twice in quick succession.'),
  },
  {
    msg: L('Backup enthält das alte Pattern', 'Backup contains the old pattern'), severity: 'warn',
    cause: L('Der Projects-Tab im Web-Editor liest ausschließlich den im Flash gespeicherten Slot — keine ungespeicherten RAM-Änderungen!', 'The Projects tab in the web editor reads only the slot saved in flash — no unsaved RAM changes!'),
    check: L('Siehst du im Gerät ein Sternchen (z. B. A*) oder fehlte die Meldung „Saved slot X on the FM-1“?', 'Do you see an asterisk on the device (e.g. A*), or was the message “Saved slot X on the FM-1” missing?'),
    fix: L('Stoppe den FM-1, klicke im Web-Editor unter Patterns auf „Save on FM-1“ (oder speichere am Gerät via SAVE) und erstelle erst danach das Backup unter Projects.', 'Stop the FM-1, click “Save on FM-1” under Patterns in the web editor (or save on the device via SAVE) and only then create the backup under Projects.'),
  },
  {
    msg: L('Reiter GRIND fehlt im Web-Editor', 'GRIND tab missing in the web editor'), severity: 'warn',
    cause: L('Die installierte Firmware auf dem FM-1 stellt die GRIND-SysEx-Befehle nicht bereit (z. B. Upstream-Hortator oder ältere Version).', 'The firmware installed on the FM-1 does not provide the GRIND SysEx commands (e.g. upstream Hortator or an older version).'),
    check: L('Vergleiche den Firmware-Build auf dem FM-1 mit der GRIND-Preview (drum-X.Y.Z+COMMIT).', 'Compare the firmware build on the FM-1 with the GRIND preview (drum-X.Y.Z+COMMIT).'),
    fix: L('Nutze für Tests ohne Gerät die GRIND Editor-Demo. Die GRIND-Previews (ab .21) sind für physische FM-1-Geräte nicht qualifiziert: Bevor du einen passenden Build installierst, prüfe Qualifizierung und Rückweg in der [GRIND-Installationsanleitung](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md).', 'For tests without a device, use the GRIND editor demo. The GRIND previews (.21 and later) are not qualified for physical FM-1 units: before you install a matching build, check the qualification and the way back in the [GRIND installation guide](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md).'),
  },
  {
    msg: 'SAVE C FIRST', severity: 'warn',
    cause: L('Ungespeicherte Variationen des genannten Slots liegen noch im RAM.', 'Unsaved variations of the named slot are still in RAM.'),
    check: L('Prüfe in SAVE → PROJECT, welcher Slot mit * markiert ist.', 'In SAVE → PROJECT, check which slot is marked with *.'),
    fix: L('Stoppe, lade bzw. cue den genannten Slot (z. B. C) und speichere ihn mit SAVE ab. Danach sind andere Slots wieder frei.', 'Stop, load or cue the named slot (e.g. C) and save it with SAVE. After that, other slots are free again.'),
  },
  {
    msg: 'VARIATIONS FULL', severity: 'warn',
    cause: L('Die Variation passt nicht mehr in den verfügbaren Variationsspeicher.', 'The variation no longer fits in the available variation memory.'),
    check: L('Prüfe, ob die Meldung beim Speichern oder beim Wechsel der Variation erscheint.', 'Check whether the message appears when saving or when switching variation.'),
    fix: L('Verringere die Änderungen der Variation gegenüber ihrem Ausgangspattern und versuche die Aktion erneut. Prüfe bei SAVE die Bestätigung SAVED.', 'Reduce the variation’s changes relative to its base pattern and try the action again. When saving, check for the SAVED confirmation.'),
  },
  {
    msg: 'LOCKS FULL / MOTION FULL', severity: 'warn',
    cause: L('Das gemeinsame Projekt-Limit von 1024 Events (alle 8 Spuren: Parameter-Locks + Motion-Events) ist erreicht.', 'The shared project limit of 1024 events (all 8 tracks: parameter locks + motion events) has been reached.'),
    check: L('Öffne SEQ → MOTION und prüfe die Zähler MOTION (KNOB 2) und LOCKS (KNOB 3).', 'Open SEQ → MOTION and check the MOTION (KNOB 2) and LOCKS (KNOB 3) counters.'),
    fix: L('Lösche nicht benötigte Motion-Daten (KNOB 4 CLEAR) oder entferne einzelne Step-Locks (in STEPS: Step halten + OCT− 0,6s halten).', 'Delete motion data you do not need (KNOB 4 CLEAR) or remove individual step locks (in STEPS: hold the step + hold OCT− for 0.6 s).'),
  },
  {
    msg: 'SAVED (RAM)', severity: 'danger',
    cause: L('Am FM-1 steht der Firmware kein unterstützter Flash-Speicher zur Verfügung. Im Simulator verwaltet der Browser die dauerhafte Speicherung getrennt.', 'On the FM-1 the firmware has no supported flash memory available. In the simulator, the browser manages persistent storage separately.'),
    check: L('Am FM-1 Flash-Kompatibilität prüfen. Im Simulator auf „This browser blocks storage here“ oder „Saving to this browser failed“ achten.', 'On the FM-1, check flash compatibility. In the simulator, watch for “This browser blocks storage here” or “Saving to this browser failed”.'),
    fix: L('Am Gerät zugängliche Daten vor dem Ausschalten sichern. Projects exportiert nur gespeicherte Slots. Im Simulator den Tab offen lassen und erneut speichern, sobald der Browserspeicher verfügbar ist.', 'On the device, back up accessible data before powering off. Projects exports only saved slots. In the simulator, keep the tab open and save again as soon as browser storage is available.'),
  },
  {
    msg: 'LOAD FAILED: SLOT ... / Bootloop / Crash', severity: 'danger',
    cause: L('Der zuletzt gespeicherte Slot ist leer/beschädigt oder ein Firmware-Fehler (FELUCCA CRASH) verhindert den regulären Start.', 'The last saved slot is empty/damaged or a firmware error (FELUCCA CRASH) prevents the regular start.'),
    check: L('Reagiert das Gerät noch auf Tasten beim Einschalten? (Hinweis: 2× Ausschalten <30s triggert Bootloader!)', 'Does the device still respond to keys at power-on? (Note: switching off 2× within <30 s triggers the bootloader!)'),
    fix: L('Bei START NEW PROJECT? vergisst OCT+ die Startauswahl. OCT− versucht den gespeicherten Slot beim nächsten Start erneut. In beiden Fällen startet das Werkskit. Bei einem Bootloop versuche SAFE START und folge dem dokumentierten Wiederherstellungsweg.', 'At START NEW PROJECT? OCT+ forgets the startup selection. OCT− retries the saved slot at the next start. In both cases the factory kit starts. With a bootloop, try SAFE START and follow the documented recovery path.'),
  },
  {
    msg: L('Kein Ton am Ausgang', 'No sound at the output'), severity: 'info',
    cause: L('Transport gestoppt, MASTER-Poti unten, Spur stummgeschaltet (MUTE) oder eine andere Spur auf SOLO.', 'Transport stopped, MASTER pot at the bottom, track muted (MUTE) or another track on SOLO.'),
    check: L('Halte GLO gedrückt: Umrandete Boxen = Muted, „S“ = Solo, halb gefüllt = durch fremdes Solo stumm.', 'Hold GLO: framed boxes = muted, “S” = solo, half-filled = silenced by another track’s solo.'),
    fix: L('Starte PLAY, drehe MASTER hoch, prüfe Spur-LEVEL und hebe Mutes/Solos im GLO-Screen auf.', 'Start PLAY, turn MASTER up, check the track LEVEL and clear mutes/solos on the GLO screen.'),
  },
];

export const GRIND_PARAMS = {
  cards: [
    { title: 'ARP · GRIND 3/12', body: L('**STYLE** (22+1 Stile), **AGGR** (0–100%), **DENS** (0–100%), **CHAOS** (0–100%).', '**STYLE** (22+1 styles), **AGGR** (0–100%), **DENS** (0–100%), **CHAOS** (0–100%).') },
    { title: 'ARP · GRIND 4/12', body: L('**HUMAN** (Timing 0–100%), **MUT** (Variation 0–99), **WHEN** (STEP/END), **KIT** (ROLE 2× rechts).', '**HUMAN** (timing 0–100%), **MUT** (variation 0–99), **WHEN** (STEP/END), **KIT** (ROLE 2× right).') },
    { title: L('ARP · GRIND 5/12 und 6/12', 'ARP · GRIND 5/12 and 6/12'), body: L('5/12: **KEEP**, **UNDO**, **FREE** (ALL), **VARY**.\n6/12 LIVE: **SINK**, **SWELL**, **CUT**, **MOVE**.', '5/12: **KEEP**, **UNDO**, **FREE** (ALL), **VARY**.\n6/12 LIVE: **SINK**, **SWELL**, **CUT**, **MOVE**.') },
    { title: L('ARP · GRIND 7/12 und 8/12', 'ARP · GRIND 7/12 and 8/12'), body: L('7/12 Stilbrowser: **STYLE**, **BANK**, **APPLY**.\n8/12 LOCKS: **RHY**, **TIME**, **TMBR**, **MUT**.', '7/12 style browser: **STYLE**, **BANK**, **APPLY**.\n8/12 LOCKS: **RHY**, **TIME**, **TMBR**, **MUT**.') },
    { title: L('ARP · GRIND 9/12 und 10/12', 'ARP · GRIND 9/12 and 10/12'), body: L('9/12 TIMBRE: **CURV**, **AMT** (0–100%), **SPAN** (1–64), **TARG**.\n10/12 BRUTAL: **MODE**, **BRUT** (0–127), **TUNE**, **DEC**.', '9/12 TIMBRE: **CURV**, **AMT** (0–100%), **SPAN** (1–64), **TARG**.\n10/12 BRUTAL: **MODE**, **BRUT** (0–127), **TUNE**, **DEC**.') },
    { title: 'ARP · GRIND 11/12', body: L('11/12 MORPH: **POS** (0–100), **CAP A**, **CAP B**, **MORPH** (nur FM-Spuren; Sitzungszustand, nicht im Projekt).', '11/12 MORPH: **POS** (0–100), **CAP A**, **CAP B**, **MORPH** (FM tracks only; session state, not in a project).') },
    { title: 'ARP · PIXEL FORGE 12/12', body: L('Keine Regler. Grafik nach dem übernommenen Stil; Pads spielen, nehmen aber nie auf. Qualität: MENU > **MOTION**.', 'No knobs. Graphics from the applied style; the pads play but never record. Quality: MENU > **MOTION**.') },
  ],
  notes: [
    L('Die Fußzeile zählt die beiden GRIDS-Seiten mit: 3/12–12/12 gelten ab Preview .21 (Preview .19: 3/11–11/11, ohne MORPH). Die Previews .17 und .18 zeigen 3/9–9/9, ohne TIMBRE und BRUTAL; frühere Previews können abweichen. Auf den ersten zwei GRIND-Seiten lösen STYLE, AGGR, DENS, CHAOS, HUMAN und MUT eine Erzeugung aus. Gültige Änderungen greifen im Stillstand sofort, beim Spielen am gewählten WHEN-Umschaltpunkt. Bis dahin kann das Raster das vorige Bild zeigen.',
      'The footer also counts the two GRIDS pages: 3/12–12/12 apply from Preview .21 on (Preview .19: 3/11–11/11, without MORPH). Previews .17 and .18 show 3/9–9/9, without TIMBRE and BRUTAL; earlier previews may differ. On the first two GRIND pages, STYLE, AGGR, DENS, CHAOS, HUMAN and MUT trigger a generation. Valid changes take effect immediately when stopped, and at the chosen WHEN switch point while playing. Until then the grid may still show the previous picture.'),
    L('**7/12 · Stilbrowser:** Wähle STYLE mit KNOB 1 und blättere mit BANK in 16-Schritt-Bänken. NOT SET kennzeichnet die Vorschau. Drehe KNOB 3 bei APPLY nach rechts, um das Pattern zu übernehmen.',
      '**7/12 · Style browser:** Choose STYLE with KNOB 1 and page through 16-step banks with BANK. NOT SET marks the preview. Turn KNOB 3 at APPLY to the right to adopt the pattern.'),
    L('**8/12 · LOCKS (Spurmutation):** Wähle die Spur mit ALGORITHM. RHY und TIME legen fest, welche Ebenen geschützt sind; das Display zeigt für alle acht Spuren, welche Ebenen gesperrt sind (gefüllt = gesperrt). KNOB 4 bei MUT variiert die Spur. Bleibt TMBR frei, ändert MUT auch das Klangrezept einer FM-Spur (nur Metadaten, kein Step-Byte); sind RHY und TIME gesperrt, mutiert nur TMBR.',
      '**8/12 · LOCKS (track mutation):** Choose the track with ALGORITHM. RHY and TIME determine which layers are protected; the screen shows for all eight tracks which layers are locked (filled = locked). KNOB 4 at MUT varies the track. If TMBR stays free, MUT also changes the timbre recipe of an FM track (metadata only, no step byte); with RHY and TIME locked, only TMBR mutates.'),
    L('**9/12 · TIMBRE:** Nur für eine Spur auf dem Modell FM: CURV wählt eine der sechs Kurven UP, DOWN, ALT, CHAOS, MOTIF oder PULSE, AMT die Stärke (0 = unverändert), SPAN die Steps pro Durchlauf und TARG den Zielregler INDEX, MDEC oder FBK. Die Änderung wirkt sofort und lässt Steps und Timing unberührt; MOTION- und PLOCK-Werte haben Vorrang. Andere Modelle zeigen FM ONLY.',
      '**9/12 · TIMBRE:** Only for a track on the FM model: CURV chooses one of the six contours UP, DOWN, ALT, CHAOS, MOTIF or PULSE, AMT the amount (0 = unchanged), SPAN the steps per pass and TARG the target knob INDEX, MDEC or FBK. A change is live at once and leaves steps and timing alone; MOTION and PLOCK values take precedence. Other models show FM ONLY.'),
    L('**10/12 · BRUTAL:** Nur für eine Spur auf dem Modell FM, sonst FM ONLY. MODE (OFF, METAL, GROWL, CHAOS, NOISE) und BRUT (0–127) werden beim Treffer in die Stimme übernommen; OFF oder BRUT 0 ist die normale FM-Stimme. TUNE und DEC sind die eigenen Regler TUNE und DECAY der Spur. MODE und BRUT sind nur Sitzungszustand: Projekt-, Slot- oder Variationswechsel, Modellwechsel und Preset-Laden setzen sie zurück.',
      '**10/12 · BRUTAL:** Only for a track on the FM model, otherwise FM ONLY. MODE (OFF, METAL, GROWL, CHAOS, NOISE) and BRUT (0–127) are taken into the voice at the hit; OFF or BRUT 0 is the normal FM voice. TUNE and DEC are the track’s own TUNE and DECAY knobs. MODE and BRUT are session state only: a project, slot or variation change, a model change and a preset load reset them.'),
    L('**12/12 · PIXEL FORGE:** Musikgesteuerte Grafik ohne Regler und ohne Einfluss auf die Musik. Die Pads spielen die Spuren, nehmen aber nie auf. Die Qualität wählst du im Menü (HOME halten, 13 Zeilen) unter MOTION: OFF, REDUCED oder FULL.',
      '**12/12 · PIXEL FORGE:** Music-driven graphics with no knobs and no influence on the music. The pads play the tracks but never record. Choose the quality in the menu (hold HOME, 13 rows) under MOTION: OFF, REDUCED or FULL.'),
    L('**In Preview .21 (BE05):** Eine MORPH-Seite folgt auf BRUTAL (POS, CAP A, CAP B, MORPH; Fußzeile 11/12, PIXEL FORGE dann 12/12): Die gewählte FM-Spur morpht anschlagsweise zwischen zwei aufgenommenen Klängen. Sie ist wie BRUTAL nur Sitzungszustand. Der Webeditor kann ihn samt TIMBRE-Rezepten und KEEP als Session-Datei lesen und anwenden (BE_GET/BE_SET); das Anwenden ist atomar oder wird abgelehnt; ein Import, der etwas ändert, verwirft UNDO, ein identischer ist ein No-op. Die Session geht bei einem Projektladen oder Cue-Wechsel verloren, also vorher sichern; ein Paket wird nur angewendet, solange Muster und Regler der FM-1 noch zu den gespeicherten passen, daher das Projekt aufbewahren und vor dem Anwenden zurückspielen. Danach (BE06, ebenfalls in Preview .21): KNOB 4 der LIVE-Seite ist MOVE (0–200 %, Anzeige MOVE ALL nnn%) und skaliert für alle Spuren nur, wie weit die LFOs freigegebene stetige Ziele bewegen; 100 % ist unverändert, 0 % lässt die eingestellten Werte stehen, ohne die Quelle stummzuschalten. MOVE wird nicht im Projekt gespeichert und steht nach Projektladen, Cue-Musterwechsel, INIT ALL und Einschalten wieder auf 100 %. Die Session-Datei trägt MOVE; eine ältere Firmware ohne MOVE-Unterstützung lehnt eine Datei mit MOVE ungleich 100 % ab, bevor etwas gesendet wird. Dieses Playbook beschreibt den Stand von Preview .21.',
      '**In Preview .21 (BE05):** A MORPH page follows BRUTAL (POS, CAP A, CAP B, MORPH; footer 11/12, PIXEL FORGE then 12/12): the selected FM track morphs hit by hit between two captured sounds. Like BRUTAL it is session state only. The web editor can read and apply it with the TIMBRE recipes and KEEP as a session file (BE_GET/BE_SET); applying is atomic or refused; an import that changes something drops UNDO, an identical one is a no-op. The session is lost on a project load or a cue switch, so save it first; a package is applied only while the patterns and knobs on the FM-1 still match the ones it was saved with, so keep the project and restore it before applying. After that (BE06, also in Preview .21): KNOB 4 of the LIVE page is MOVE (0–200 %, shown as MOVE ALL nnn%) and scales, for all tracks, only how far the LFOs move approved continuous destinations; 100 % is unchanged, 0 % leaves the set values in place without muting the source. MOVE is not saved in a project and returns to 100 % after a project load, a cue’s pattern switch, INIT ALL and power-on. The session file carries MOVE; older firmware without MOVE support refuses a file with MOVE other than 100 % before anything is sent. This playbook describes the Preview .21 state.'),
    L('**Live-Anzeigen:** Auf 5/12 zeigt KEEP die ersten 16 Schritte aller acht Spuren und zählt auch geschützte Schritte in späteren Bänken. FX 3/8 zeigt die Send-Pegel für CHO, DLY und REV. LAYER zeigt LEVEL, DECAY und TUNE. Set und Slot erscheinen bei LEVEL über 0, bei 0 erscheint LAYER OFF. GLOBAL 1/7 zeigt BPM, Taktquelle und Swing auf einem 16-Schritt-Lineal mit Positionsmarker bei Wiedergabe.',
      '**Live displays:** On 5/12, KEEP shows the first 16 steps of all eight tracks and also counts protected steps in later banks. FX 3/8 shows the send levels for CHO, DLY and REV. LAYER shows LEVEL, DECAY and TUNE. Set and slot appear when LEVEL is above 0; at 0, LAYER OFF appears. GLOBAL 1/7 shows BPM, clock source and swing on a 16-step ruler with a position marker during playback.'),
    L('**PADS und Rollenfarben:** Halte auf TRACKS SEL etwa 0,7 s, um zwischen Mixerzeilen und dem 4×2-Pad-Raster zu wechseln. Kurz drücken schaltet KEYS. Die Rollen K (Kick), S (Snare), H (Hi-Hat), R (Ride), C (Crash), X (China), TH (hohes Tom) und TL (tiefes Tom) verwenden in Schrittbalken, PADS und GRIND-Vorschau Farben des gewählten Display-Themas.',
      '**PADS and role colors:** On TRACKS, hold SEL for about 0.7 s to switch between the mixer rows and the 4×2 pad grid. A short press switches KEYS. The roles K (kick), S (snare), H (hi-hat), R (ride), C (crash), X (china), TH (high tom) and TL (low tom) use colors of the selected display theme in step bars, PADS and the GRIND preview.'),
    L('**BLAST IGNITION 2.0** optimiert die Display-Übertragung beim Start. Die Startanimation läuft wie bisher ab.',
      '**BLAST IGNITION 2.0** optimizes the display transfer at startup. The startup animation runs as before.'),
  ],
};

export const STEP_TOOLS = {
  rows: [
    ['F#3', 'COPY STEP', L('Taste halten + Step antippen: kopiert Step inkl. Accent, PROB, RATCH, Note, Slide/Tie, NUDGE & P-Locks.', 'Hold the key + tap a step: copies the step including accent, PROB, RATCH, note, slide/tie, NUDGE & P-locks.')],
    ['G#3', 'PASTE STEP', L('Taste halten + Ziel-Steps antippen: fügt den gepufferten Step samt Locks überall ein.', 'Hold the key + tap target steps: pastes the buffered step with its locks everywhere.')],
    ['A#3', 'COPY PAGE', L('Kopiert alle 16 Steps der aktuell angezeigten Bank ins Clipboard.', 'Copies all 16 steps of the currently shown bank to the clipboard.')],
    ['C#4', 'REPLACE', L('Überschreibt die aktuelle Bank komplett mit dem Clipboard.', 'Overwrites the current bank completely with the clipboard.')],
    ['D#4', 'MERGE', L('Fügt nur die aktiven Steps des Clipboards hinzu; vorhandene Steps bleiben bestehen.', 'Adds only the active steps of the clipboard; existing steps remain.')],
    ['F#4', 'FILL', L('Wiederholt das Clipboard über die gesamte Spurlänge bis LEN.', 'Repeats the clipboard across the whole track length up to LEN.')],
    ['G#4', 'COPY SEL', L('KNOB 1 = START, KNOB 2 = END (1–64); erneut G#4 kopiert den exakten Bereich.', 'KNOB 1 = START, KNOB 2 = END (1–64); pressing G#4 again copies the exact range.')],
    ['A#4', 'PASTE SEL', L('Danach Ziel-Step tippen (kein Wrap über Step 64). Halten für mehrfaches Einfügen.', 'Then tap the target step (no wrap beyond step 64). Hold for multiple pastes.')],
    ['C#5', 'DUPLICATE', L('Verdoppelt das Pattern ALLER Spuren (LEN × 2, max. 64) und kopiert die erste Hälfte.', 'Doubles the pattern of ALL tracks (LEN × 2, max. 64) and copies the first half.')],
    ['D#5', 'CLEAR', L('Fragt „CLEAR TRACK n?“ (OCT+ löscht Steps, Motion & Locks; OCT− bricht ab).', 'Asks “CLEAR TRACK n?” (OCT+ clears steps, motion & locks; OCT− cancels).')],
  ],
};

export const LOCK_COMPARE = [
  { title: L('Parameter-Locks (ENV)', 'Parameter locks (ENV)'), body: L('Gelten nur für ihren einen Step, danach kehrt der Reglerwert zurück. LFO moduliert um den Lock-Wert. Spielen immer — unabhängig von MOTION PLAY/CLEAR. Teilen sich **1024 Events** mit MOTION.', 'Apply only to their one step, after which the control value returns. The LFO modulates around the lock value. They always play — independent of MOTION PLAY/CLEAR. They share **1024 events** with MOTION.') },
  { title: 'MOTION (SEQ → MOTION)', body: L('Live aufgenommene Reglerfahrten pro Step bei scharfgeschalteter Spur. Schaltbar über PLAY (ON/OFF) und löschbar über CLEAR (lässt P-Locks unberührt!). Nicht lock-/recordbar: MODEL, Filter-/Insert-/Reson-Typ, LFO WAVE/DEST/SRC.', 'Control moves recorded live per step while the track is armed. Switchable via PLAY (ON/OFF) and erasable via CLEAR (leaves P-locks untouched!). Not lockable/recordable: MODEL, filter/insert/reson type, LFO WAVE/DEST/SRC.') },
  { title: 'GRIND KEEP (ARP 5/12)', body: L('Temporärer Schutz für Treffer UND Pausen vor neuen GRIND-Generierungen. Wird **nicht** im Projekt gespeichert und verfällt beim Laden/Cue eines anderen Patterns.', 'Temporary protection for hits AND rests against new GRIND generations. It is **not** saved in the project and expires when another pattern is loaded/cued.') },
];

export const LIVE_CARDS = [
  {
    title: L('1. PERFORM (FX halten)', '1. PERFORM (hold FX)'), legend: 'fxhold',
    items: [
      L('**F#3/G#3/A#3:** Repeat 1/8, 1/16, 1/32', '**F#3/G#3/A#3:** repeat 1/8, 1/16, 1/32'),
      L('**C#4/D#4:** Reverse · Tape Stop', '**C#4/D#4:** reverse · tape stop'),
      L('**F#4/G#4/A#4:** LPF · HPF · Freeze', '**F#4/G#4/A#4:** LPF · HPF · freeze'),
      L('**C#5/D#5:** Oct Up · Oct Down', '**C#5/D#5:** oct up · oct down'),
      L('**KNOB 1–4:** Filter, Crush, Throw, Depth (bleiben an → gelbes `FX`!)', '**KNOB 1–4:** filter, crush, throw, depth (stay active → yellow `FX`!)'),
    ],
    button: L('PERFORM am Panel zeigen', 'Show PERFORM on the panel'),
  },
  {
    title: L('2. MUTE / SOLO (GLO halten)', '2. MUTE / SOLO (hold GLO)'), legend: 'glohold',
    items: [
      L('**Weiß F3–F4:** Mute T1–T8', '**White F3–F4:** mute T1–T8'),
      L('**Schwarz F#3–A#4:** Solo T1–T8 (mehrfach!)', '**Black F#3–A#4:** solo T1–T8 (multiple!)'),
      L('**C#5 / D#5:** MUTE NOW / NEXT BAR', '**C#5 / D#5:** MUTE NOW / NEXT BAR'),
      L('**F#5:** SOLO Toggle / Momentary', '**F#5:** SOLO toggle / momentary'),
      L('**G4:** MIDI LEARN An/Aus', '**G4:** MIDI LEARN on/off'),
    ],
    button: L('MUTE/SOLO am Panel zeigen', 'Show MUTE/SOLO on the panel'),
  },
  {
    title: L('3. CUE-MATRIX (SAVE halten)', '3. CUE MATRIX (hold SAVE)'), legend: 'savehold',
    items: [
      L('**Weiß 1–4:** Slots A–D queuen', '**White 1–4:** queue slots A–D'),
      L('**Schwarz 1–8:** Variation 1–8 queuen', '**Black 1–8:** queue variation 1–8'),
      L('**Kombi:** Slot + Var (z. B. `CUE>B3`)', '**Combination:** slot + var (e.g. `CUE>B3`)'),
      L('**Doppeldruck:** Wechsel am nächsten Step', '**Double press:** switch at the next step'),
      L('**Aktiven Slot drücken:** Cue abbrechen', '**Press the active slot:** cancel the cue'),
    ],
    button: L('CUE MAP am Panel zeigen', 'Show CUE MAP on the panel'),
  },
];

export const SLOT_VS_VAR = {
  cards: [
    { title: L('SLOT-WECHSEL (A → B)', 'SLOT CHANGE (A → B)'), body: L('Lädt neue Sounds, Steps, Timing & Locks (alte Stimmen faden 5 ms vor der Grenze klickfrei aus). **Bleibt erhalten:** Tempo, Swing, Clock/MIDI, Master-FX, GRIDS, Mutes und gewählte Spur.', 'Loads new sounds, steps, timing & locks (old voices fade out click-free 5 ms before the boundary). **Stays unchanged:** tempo, swing, clock/MIDI, master FX, GRIDS, mutes and selected track.') },
    { title: L('VARIATIONS-WECHSEL (1 → 2..8)', 'VARIATION CHANGE (1 → 2..8)'), body: L('Wechselt **nur** Steps und Timing (LEN, DIV, SWG, SRC pro Spur). Sounds und Parameter-Locks werden geteilt — ausklingende Becken/Halls laufen nahtlos weiter! Hinweis: Bei 40 BPM sind REPEAT 1/8 und REVERSE deaktiviert.', 'Changes **only** steps and timing (LEN, DIV, SWG, SRC per track). Sounds and parameter locks are shared — ringing cymbals/reverbs continue seamlessly! Note: at 40 BPM, REPEAT 1/8 and REVERSE are disabled.') },
  ],
};

export const MEMORY = {
  sets: [
    { name: L('USR1 Sample-Set', 'USR1 sample set'), size: '80 KiB', pct: 100, body: L('Bis zu 16 Samples (Mono IMA ADPCM ≤44,1 kHz). Ideal für ein komplettes Custom-Kit oder geloopte Breaks.', 'Up to 16 samples (mono IMA ADPCM ≤44.1 kHz). Ideal for a complete custom kit or looped breaks.') },
    { name: L('USR2 Sample-Set', 'USR2 sample set'), size: '48 KiB', pct: 60, body: L('Bis zu 16 Samples. Ältere 80-KiB-Uploads werden einmalig auf 48 KiB gekürzt (`USR2 SHORTENED TO 48K`).', 'Up to 16 samples. Older 80 KiB uploads are shortened once to 48 KiB (`USR2 SHORTENED TO 48K`).') },
    { name: L('USR3 Sample-Set', 'USR3 sample set'), size: '48 KiB', pct: 60, body: L('Bis zu 16 Samples. Jeder Upload sendet das gesamte Set im Stillstand (Abbruch leert den Slot → Quelle behalten!).', 'Up to 16 samples. Every upload sends the whole set while stopped (aborting empties the slot → keep the source!).') },
  ],
  stores: {
    title: L('Was wird wo gespeichert?', 'What is stored where?'),
    items: [
      L('**Projekt-Slots A–D:** Sounds, Steps, P-Locks, Motion (1024 Events), 8 Variationen, Song-Chain.', '**Project slots A–D:** sounds, steps, P-locks, motion (1024 events), 8 variations, song chain.'),
      L('**Geräteeinstellungen:** GRIND `STYLE` & `WHEN`, Mute-Modus (NOW/BAR), Solo-Modus (TGL/MOM).', '**Device settings:** GRIND `STYLE` & `WHEN`, mute mode (NOW/BAR), solo mode (TGL/MOM).'),
      L('**User Presets (96 Slots):** Sound + Track-FX (`+FX`: DIST, Sends, FILTER, INSERT, SRR, RESON).', '**User presets (96 slots):** sound + track FX (`+FX`: DIST, sends, FILTER, INSERT, SRR, RESON).'),
      L('**Sample-Backup (`.fsmp`):** Eigener Export-Schritt unter „Samples“!', '**Sample backup (`.fsmp`):** a separate export step under “Samples”!'),
    ],
  },
  safety: {
    title: L('Web-Editor Sicherheits-Checkliste', 'Web editor safety checklist'),
    items: [
      L('Browser: **Chrome oder Edge** auf Desktop (Web MIDI + SysEx freigeben).', 'Browser: **Chrome or Edge** on desktop (allow Web MIDI + SysEx).'),
      L('Verbindung: Nur **USB-Datenkabel** (Bluetooth ist kein Editor-Link).', 'Connection: **USB data cable** only (Bluetooth is not an editor link).'),
      L('Kein laufender DAW-Clock-Sync bei großen Uploads (sonst Clock-Jitter).', 'No running DAW clock sync during large uploads (otherwise clock jitter).'),
      L('Vor jedem Firmware-Update: 1) Alle Slots sichern, 2) User-Presets exportieren, 3) `.fsmp` Sample-Sets sichern!', 'Before every firmware update: 1) back up all slots, 2) export user presets, 3) back up `.fsmp` sample sets!'),
    ],
  },
};

export const HW_NOTE = {
  title: L('Hardware-Preview Hinweis (GRIND-Previews ab .21)', 'Hardware preview note (GRIND previews from .21)'),
  body: L('Die GRIND-Previews (ab .21) sind für physische FM-1-Geräte nicht qualifiziert. Nutze bei unbekannter Gerätevariante oder ungeklärter Wiederherstellung zuerst den [Browser-Simulator](https://dafum.github.io/grind-machine/#play). Für ein Update und den vorherigen Wiederherstellungstest folge der [GRIND-Installationsanleitung](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md).',
    'The GRIND previews (.21 and later) are not qualified for physical FM-1 devices. With an unknown device variant or an unresolved recovery, use the [browser simulator](https://dafum.github.io/grind-machine/#play) first. For an update and the preceding recovery test, follow the [GRIND installation guide](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md).'),
};

export const PRACTICE = {
  title: L('Ohne Hardware üben: der Simulator auf dieser Seite', 'Practise without hardware: the simulator on this page'),
  body: L('Panel und Display auf dieser Seite sind die echte GRIND-MACHINE-Firmware, als WebAssembly kompiliert (dieselbe wie auf der Simulator-Seite). Schalte zuerst den Strom ein. Regler drehst du per Ziehen oder Mausrad. Zum Halten einer Taste (SEQ, FX, GLO, SAVE bei Halte-Schritten) klickst du rechts oder hältst 600 ms gedrückt; erneutes Antippen lässt sie los. Die Computertastatur spielt mit: Z X C … und Q W E …, Leertaste = PLAY, Enter = REC, Esc = HOME, ← → = OCT− OCT+. Firmware-Projekte werden hier nicht gespeichert (Neuladen = frische Demos; die Simulator-Seite behält ihre eigenen Speicherstände). Checkliste, Sprache, gewähltes Kapitel und die beiden Schalter merkt sich die Seite im Browser. Hervorgehobene Bedienelemente zeigen, wo du drücken musst.',
    'The panel and display on this page are the real GRIND MACHINE firmware compiled to WebAssembly (the same as on the simulator page). Switch the power on first. Turn knobs by dragging or with the mouse wheel. To hold a button (SEQ, FX, GLO, SAVE for the hold steps), right-click it or long-press for 600 ms; tap it again to release. The computer keyboard plays too: Z X C … and Q W E …, Space = PLAY, Enter = REC, Esc = HOME, ← → = OCT− OCT+. Firmware projects are not saved here (reload = fresh demos; the simulator page keeps its own saves). The page remembers your checklist, language, chapter and its two switches in the browser. Highlighted controls show where to press.'),
};

export const INTRO = {
  title: L('Playbook für GRIND MACHINE', 'Playbook for GRIND MACHINE'),
  body: L('Schritt-für-Schritt-Workflows für die GRIND MACHINE auf dem M-VAVE FM-1, mit einem Live-Panel zum Mitmachen. Sieben Kapitel führen vom ersten Pattern bis zur Notfall-Wiederherstellung. Dein Fortschritt wird in diesem Browser gespeichert.',
    'Step-by-step workflows for the GRIND MACHINE on the M-VAVE FM-1, with a live panel to follow along. Seven chapters take you from your first pattern to emergency recovery. Your progress is stored in this browser.'),
};

export const RULES = {
  title: L('WICHTIGE MERKREGELN', 'KEY RULES'),
  items: [
    L('**Bestätigen / Abbrechen:** `OCT+` = JA, `OCT−` = NEIN.', '**Confirm / cancel:** `OCT+` = YES, `OCT−` = NO.'),
    L('**Doppel-Dreh (1,5s):** Destruktive Aktionen (`ROLE KIT`, `SAVE`, `LOAD`, `PASTE`) fordern zweimaliges Rechtsdrehen.', '**Double turn (1.5 s):** Destructive actions (`ROLE KIT`, `SAVE`, `LOAD`, `PASTE`) require turning right twice.'),
    L('**30s Boot-Guard:** FM-1 nach dem Einschalten mind. 30 s laufen lassen (2× Abbruch <30 s → Bootloader!).', '**30 s boot guard:** after power-on, let the FM-1 run for at least 30 s (2× interruption <30 s → bootloader!).'),
    L('**RAM vs. Flash:** Edits leben im RAM (`A*`) bis zum expliziten `SAVE`.', '**RAM vs. flash:** edits live in RAM (`A*`) until an explicit `SAVE`.'),
  ],
};
