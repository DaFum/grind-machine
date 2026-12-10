# GRIND MACHINE — User Manual

| Item | Status |
| --- | --- |
| Edition | 1.12 of the manual, 10 December 2026 |
| Applies to | M-VAVE FM-1, GRIND MACHINE with `GRIND_NATIVE=1`. Documented firmware baseline: preview `grind-v0.1.0-preview.21` (commit `ce2b278`, firmware tree `92ec554`). A later preview whose release notes list the same firmware tree carries the same firmware sources and is covered by this edition; the build commit of a download is in its own release notes, package name and `SHA256SUMS.txt`, not in this manual. BRUTAL EVOLUTION BE01 to BE06 are included: layer locks, TIMBRE, BRUTAL, SINE FOLDER, SOUND MORPH with the session file, and MOVE. |
| Audience | Musicians who want to generate, edit and switch drum patterns live |
| Time needed | Getting started depends on whether a suitable simulator or build is already available |

GRIND MACHINE is a fork of Hortator for the M-VAVE FM-1. The GRIND generator writes drum patterns into the eight tracks of the sequencer. You can then edit individual steps, protect hits and rests from further changes, and save the result as a project.

**To the first beat** · In the simulator you hear the generated rhythm. In the USB web editor you control the connected FM-1. The editor demo lets you try the interface without a device.

## Start the simulator

1. Open the [GRIND MACHINE Simulator](https://dafum.github.io/grind-machine/#play).
2. Switch **Power** on.
3. Keep pressing **ARP** past the two GRIDS pages until the GRIND knobs appear. The footer then shows `3/12` (for older previews, see the note).
4. Start playback with **PLAY** or the space bar.

> **Older previews:** Preview .21 shows the ten GRIND pages as `3/12` to `12/12`. Preview .19 and simulator builds of the same period show nine GRIND pages as `3/11` to `11/11` (no MORPH page). Previews .17 and .18 have only nine ARP-family pages (GRIND `3/9` to `9/9`, without TIMBRE and BRUTAL); earlier previews may differ.

A fresh browser profile contains Mathcore 7/4 in demo slot `D`. **Controls** opens the mouse, touch and keyboard help. You can drag knobs or turn them with the mouse wheel. For button combinations, a right-click or long press latches a button. Tapping it again releases it.

**Reset to demos** deletes the saved state of the current browser and restores the four demos.

### Build a local simulator

Use this procedure when you need a copy for a specific source revision. For the local browser build you need Git, Python 3 with Pillow, a C compiler, Docker and Node.js version 18 or later.

1. Clone the repository.

   ```sh
   git clone https://github.com/DaFum/grind-machine.git
   ```

2. Change into the `grind-machine` directory.
3. Make sure the Preview .21 tag is available and the checkout contains the current simulator sources. `build_sim.sh --ref` exports the firmware of the tag, but takes the simulator pages and playbook from your working tree, so an old checkout would show old page numbers. A fresh clone is already current. An older clone needs both commands (neither discards local changes; if `git switch` refuses because of local changes, commit or set them aside first):

   ```sh
   git fetch --tags
   git switch main && git pull --ff-only origin main
   ```

4. Build the web simulator with the GRIND generator enabled.

   ```sh
   GRIND_NATIVE=1 bash tools/build_sim.sh --ref grind-v0.1.0-preview.21 --preview
   ```

5. Start the local web server.

   ```sh
   python3 -m http.server 8001 --bind 127.0.0.1 --directory build/sim/preview
   ```

6. Open [the simulator](http://127.0.0.1:8001/) in the browser.
7. Press **ARP** repeatedly until `STYLE`, `AGGR`, `DENS` and `CHAOS` appear.

The browser stores projects in IndexedDB. On first power-on the simulator plays the boot animation once per page load, then the firmware takes over. Use the same browser address and the same browser profile next time. USB, MIDI connections and firmware updates require a real device. [Simulator documentation](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/SIMULATOR.md)

### The playbook in the browser

Besides the simulator and editor there is the page [`playbook.html`](https://dafum.github.io/grind-machine/playbook.html). It shows the same panel with the firmware in the browser next to seven chapters with 35 steps, in German and English.

1. Open `playbook.html` and choose the language at the top.
2. On a step, choose **Show on panel**. The page outlines the controls you need and labels the 27 keys with their function while **ENV**, **SEQ**, **FX**, **GLO** or **SAVE** is held.
3. Press a control or the power switch to start the firmware, and follow the step.

The key labels are an explanation and do not follow the state of the firmware. The playbook saves no projects. Each visit starts with the demos and leaves the simulator's saved state untouched. Only progress, language and two of the page's switches are kept in the browser.

## Watch BLAST IGNITION

At power-on the FM-1 shows `SYSTEM WAKE` during initialisation. On the first regular screen a boot animation of about 1000 ms follows: a core wakes, expands and shatters into shards, then the `READY` card appears. Any key, any knob detent, a dialog, a message or a recovery path ends the animation immediately. The control action is carried out as normal. The animation runs once per power-on and saves nothing.

Since Preview .10, BLAST IGNITION 2.0 optimises the display transfer at boot. [PR #42](https://github.com/DaFum/grind-machine/pull/42)

Open the [BLAST IGNITION preview](https://dafum.github.io/grind-machine/?boot=1#play) in the browser. It shows the same scene for 1000 ms without access to the browser's saved state. This is a scene preview, not a timing measurement on the device. **Esc** returns to the demo loop. With reduced motion, the preview shows the final `READY` image. [Simulator documentation](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/15-simulator.md)

## Generate a D-beat

Use a test project or save your current project first. A new GRIND generation can replace the steps and grid of all eight tracks.

1. Stop the transport with **PLAY** if it is running.
2. Tap **ARP** until the GRIND page with `STYLE` appears (footer `3/12`).
3. Turn **KNOB 1** at `STYLE` to `DBET`. If `STYLE` already shows `DBET`, this step generates no new pattern: apply `DBET` through the style preview, or first choose another style and then return to `DBET`.
4. Tap **ARP** to open the page with `KIT`.
5. Turn **KNOB 4** at `KIT` one detent to the right.

   The display shows `AGAIN: ROLE KIT`. The action replaces the models, the sound parameters and the MIDI note mapping of the eight tracks.

6. Turn **KNOB 4** to the right again within about 1.5 seconds.

   `ROLE KIT SET` confirms the assignment. Levels, pan, effect sends and the sequence steps are kept.

7. Press **PLAY**.

The D-beat plays with the sounds of the role kit. On **SEQ** you see the active steps of the selected track. Use **ALGORITHM** to change the track. In the simulator you move a knob by dragging or with the mouse wheel. [GRIND control logic](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/ui.c)

## Protect a hit or a rest

First edit the pattern you want to vary. With **SEQ** you can switch a step on or off by tapping its white key.

1. Select the track with **ALGORITHM**.
2. Use **ARP** to open the GRIND page with `KEEP` (footer `5/12`).
3. Tap **ENV** if `STEPS` is still off. The lock on the display shows the mode.
4. Hold the white key of the step you want until `STEP … KEPT` appears.
5. Use **ARP** to open the GRIND page with `MUT`.
6. Turn **KNOB 2** at `MUT` to generate a variation.

The protected step keeps its state, even if it was a rest. Tap **ENV** again to leave `STEPS`. For steps in another bank, hold **ENV** and press **OCT+** or **OCT-**.

| Task | Control on the page with `KEEP` | Display |
| --- | --- | --- |
| Protect a whole track | Turn **KNOB 1** to the right | `TRACK KEPT` |
| Release the selected track | Turn **KNOB 1** to the left | `TRACK FREE` |
| Release all tracks | Turn **KNOB 3** at `FREE` to the right | `ALL FREE` |
| Undo the last GRIND change | Turn **KNOB 2** at `UNDO` to the right | `UNDONE` |
| Redo the GRIND change | Turn **KNOB 2** at `UNDO` to the right again | `REDONE` |

Since Preview .9 the third GRIND page shows the protection state of the first 16 steps of all eight tracks. Filled cells are protected. The frame marks the selected track. `KEEP` also counts protected steps in later banks. The current `VARY` value is shown next to it. The grid uses the role colours. During playback a bar under each track's current step marks the position, and the step just played appears dithered as a track.

![KEEP grid with eight tracks and marked protection cells](manual-lcd/keep.png)

`UNDO` restores the pattern state from before the last GRIND change, including track lengths. Save later manual work first if you want to keep it. `KEEP` applies until another pattern is loaded or cued in, and is not stored when saving.

## Switch a pattern during playback

1. Start a single pattern with **PLAY**. Stop a running **SONG** chain first.
2. Use **ARP** to open the GRIND page with `WHEN`.
3. Choose the switch point with **KNOB 3**.
4. Change `MUT`, or return to the page with `STYLE` and choose another style.

With `STEP` the new pattern starts at the next step. With `END` it waits until the end of the longest running track. On the switch, all eight tracks start together at step 1. When stopped, a valid pattern is applied immediately. A newer generation replaces one that is still waiting. Stopping discards a pending change. If you change steps, `LEN`, `DIV`, `SWG` or `SRC`, the waiting generation can be discarded. If you change `KEEP` after a pattern has been prepared, the firmware discards that pattern. Generate it again so that the new protection is taken into account. [Pattern switch tests](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/tests/grind/test_cue.c)

Since Preview .9 the first two GRIND pages (`3/12` and `4/12`) show the resulting pattern while you turn `STYLE`, `AGGR`, `DENS`, `CHAOS`, `HUMAN` or `MUT`. A valid change takes effect immediately when stopped, and at the chosen `WHEN` switch point during playback. The display reports `LIVE AT STEP` or `LIVE AT END`. While a change is waiting to be applied, the grid can still show the previous image. During playback a playhead frames each track's current step. The step played last appears dithered, the one before it only with its corners.

![Generator grid with roles and LIVE AT END display](manual-lcd/generator.png)

## Save and check a project

Choose a free slot or a slot whose saved content you want to replace.

1. Stop the transport.
2. Tap **SAVE** until `PROJECT` appears.
3. Use **KNOB 1** at `SLOT` to choose one of the four slots `A` to `D`.
4. Turn **KNOB 4** at `SAVE` one detent to the right.
5. Turn **KNOB 4** to the right again within about 1.5 seconds.
6. At `OVERWRITE …?`, answer with **OCT+** if you want to overwrite the changes in the target slot. **OCT-** cancels.
7. Check that `SAVED` appears.

To load, use **KNOB 3** at `LOAD` on `PROJECT` with the same double turn. At `DISCARD EDITS?`, **OCT+** discards the unsaved changes of the selected slot. The last successfully saved slot is loaded at normal startup. `SAVED (RAM)` means the changes exist only in working memory.

The project stores the generated musical result. `STYLE` and `WHEN` belong to the device settings. At the next startup the other generator knobs come back with the style's factory values, and `MUT` starts at 0. [Project storage](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/06-projects.md)

## Control reference

The ARP family has twelve pages: two GRIDS pages and ten GRIND pages. The footer counts the whole family, so the GRIND pages carry `3/12` to `12/12`. This applies from Preview .21 on (Preview .19 has eleven pages, `3/11` to `11/11`, without MORPH). Previews .17 and .18 have only nine ARP-family pages (GRIND `3/9` to `9/9`, without TIMBRE and BRUTAL); earlier previews may differ. Use **ARP** or **SELECT** to page forward.

| GRIND page | Footer | Knob | Display | Function |
| --- | --- | --- | --- | --- |
| First | `3/12` | 1 | `STYLE` | One of 23 styles. Sets its factory values and `MUT` to 0. |
| First | `3/12` | 2 | `AGGR` | Aggression, 0–100%. |
| First | `3/12` | 3 | `DENS` | Hit density, 0–100%. |
| First | `3/12` | 4 | `CHAOS` | Rhythmic irregularity, 0–100%. |
| Second | `4/12` | 1 | `HUMAN` | Human-sounding timing deviations, 0–100%. |
| Second | `4/12` | 2 | `MUT` | Variation number, 0–99. Generates a different version of the style. |
| Second | `4/12` | 3 | `WHEN` | Apply at `STEP` or `END`. |
| Second | `4/12` | 4 | `KIT` | `ROLE` assigns the matching sounds. Requires confirmation and a stopped transport. |
| Third | `5/12` | 1 | `KEEP` | Number of protected steps on the selected track. |
| Third | `5/12` | 2 | `UNDO` | Toggles between the state before and after the last GRIND change. |
| Third | `5/12` | 3 | `FREE` | With `ALL`, clears all step marks. |
| Third | `5/12` | 4 | `VARY` | Velocity variation during playback, 0-100. |
| Fourth (LIVE) | `6/12` | 1-4 | `SINK`, `SWELL`, `CUT`, `MOVE` | Live effects, performance stop and, with `MOVE`, how far the LFOs move all tracks (0–200 %, 100 neutral). Name and value are shown large above a bar. |
| Fifth (style browser) | `7/12` | 1-3 | `STYLE`, `BANK`, `APPLY` | View style and bank before applying. |
| Sixth (LOCKS) | `8/12` | 1-4 | `RHY`, `TIME`, `TMBR`, `MUT` | Protect and vary layers of the selected track. The graphic is a matrix of all eight tracks. |
| Seventh (TIMBRE) | `9/12` | 1-4 | `CURV`, `AMT`, `SPAN`, `TARG` | Timbre contour of the selected FM track across its steps. |
| Eighth (BRUTAL) | `10/12` | 1-4 | `MODE`, `BRUT`, `TUNE`, `DEC` | Mode and intensity of the selected FM track, plus its own `TUNE` and `DECAY` knobs. |
| Ninth (MORPH) | `11/12` | 1-4 | `POS`, `CAP A`, `CAP B`, `MORPH` | Hit-wise morph of the selected FM track between two captured sounds (session RAM, not saved in a project). |
| Tenth (PIXEL FORGE) | `12/12` | none | — | Music-driven graphics, with no effect on the music. |

A GRIND page builds up in a fade when it opens: a 4×4 Bayer pattern fills the image over seven stages. At full motion quality this takes about one second; at `REDUCED` there are two stages. Under high load the finished image appears immediately.

| Track | Role | Track | Role |
| --- | --- | --- | --- |
| T1 | Kick | T5 | Crash |
| T2 | Snare | T6 | China |
| T3 | Hi-hat | T7 | High tom |
| T4 | Ride | T8 | Low tom |

Since Preview .10 the step bars, the PADS and the rows of the GRIND preview use role colours. The rendering depends on the display theme. The order of the roles is `K` kick, `S` snare, `H` hi-hat, `R` ride, `C` crash, `X` china, `TH` high tom and `TL` low tom.

![STEP view with coloured step bars of the selected track](manual-lcd/step.png)

### The 23 styles

| Display | Style | Display | Style |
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

For `FSLO` the factory reference shows a pattern with 32 steps instead of 16. For `POLY` the factory pattern runs snare and china at 12 and 15 steps respectively, the other tracks at 16. [Style reference from the test data](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/tests/grind/golden/styles-v1.csv)

## View a style and apply it as a pattern

The fifth GRIND page (footer `7/12`) shows the grid as a visual preview. `STYLE` on this page alone does not change the running pattern.

1. Press **ARP** until `STYLE`, `BANK` and `APPLY` appear.
2. Choose the style with **KNOB 1**. `MATH` opens Mathcore 7/4.
3. Use **KNOB 2** to page through longer patterns in 16-step banks.
4. Check the preview grid. It shows the eight roles and takes `KEEP` into account.
5. Turn **KNOB 3** at `APPLY` to the right to `OK` to apply the pattern.

![Coloured grid of the GRIND style preview with role abbreviations and NOT SET](manual-lcd/style-browser.png)

In the style browser, `NOT SET` marks the displayed pattern. Only `APPLY` sends the change to be applied.

When stopped, the change is applied immediately. During playback, `WHEN` from page 2 applies. At `PREVIEW WAITS`, wait for the preview. At `KEEP DOES NOT FIT`, check the step protection. If you leave the page before `APPLY`, the current pattern stays active.

**Mathcore 7/4** is based on Technical and groups seven quarter notes as 3+2+2. At sixteenths, one bar lasts 28 steps. The next bar starts after step 28. The reference pattern puts the accented kick hits on 1, 13 and 21, the snare on 9, 17 and 25. [GRIND pages](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md)

A 7/4 bar spans 14 steps at `1/8`, 28 at `1/16` and 56 at `1/32`. At `1/16`, two bars fit into 56 steps. Check `LEN` and `DIV` on the **PATTERN** page when you open a saved Mathcore pattern. The 22 styles of Preview .1 are still in the style list. `MATH` was added in Preview .5 as the 23rd entry. Previews .2 to .4 read the saved MATH style choice as `STYLE 1`. Preview .1 does not yet save the style choice. The style choice is a device setting. You save the generated pattern separately in the project. [Changelog](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/CHANGELOG.md#unreleased)

## Vary a single track

The first GRIND page follows two GRIDS pages. That is why the footer for the sixth GRIND page, `LOCKS`, shows `8/12`. This page works only on the track selected with **ALGORITHM**. It distinguishes rhythm, microtiming and timbre contour (`TMBR`). `KEEP` and steps with parameter-lock or MOTION events stay protected during this mutation.

1. Select the target track with **ALGORITHM**.
2. Use **ARP** to open the page with `RHY`, `TIME`, `TMBR` and `MUT`.
3. Set `RHY` to `LOCK` with **KNOB 1** if hits, accents, ratchets and notes should be kept.
4. Leave `TIME` at `FREE` with **KNOB 2** if the microtiming may change.
5. Turn **KNOB 4** at `MUT` one detent to the right.

When stopped, the page shows `MUTATING` and applies the mutation immediately. During playback, `PENDING END` shows that it waits until the end of the longest pattern. `MUTATED` confirms that it was applied. `LOCKED` means that all layers of the track are locked.

`TMBR` protects the track's TIMBRE recipe from `MUT`. The timbre contour acts only on the `FM` model. If `RHY` and `TIME` are locked and `TMBR` is free, `MUT` on an FM track changes only the recipe, not a single step or timing byte. `UNDO` restores the previous recipe. If the track is on another model, the page reports `FM ONLY` in this case.

The page's graphic is a matrix of the eight tracks with the columns `RHY`, `TIME` and `TMBR` in role colours. A filled cell means that this layer of the track is locked. The letter of the selected track is underlined.

Layer locks are kept across project changes within the same session. Save the resulting pattern with **SAVE**. The lock switches themselves are not project data.

The illustration still comes from Preview .10 and shows the LOCKS page without the matrix and with the old footer. [Track mutation behaviour](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/be_runtime.c)

![GRIND track mutation with the knobs RHY, TIME, TMBR and MUT](manual-lcd/layer-locks.png)

## Shape the sound of an FM track with TIMBRE

The seventh GRIND page, `TIMBRE` (footer `9/12`), gives the selected track a timbre contour across its steps. Per step, the recipe moves one knob of the `FM` model: `INDEX`, `MDEC` or `FBK`. It overwrites no knob value, no parameter locks and no MOTION data.

1. Select the track with **ALGORITHM**. Use **EDIT** to open the first **SOUND** page and choose the `FM` model with **KNOB 1**.
2. Use **ARP** to open the page with `CURV`, `AMT`, `SPAN` and `TARG`.
3. Use **KNOB 4** at `TARG` to choose the target knob, for example `INDEX`.
4. Use **KNOB 1** at `CURV` to choose one of the six contours: `UP`, `DOWN`, `ALT`, `CHAOS`, `MOTIF` or `PULSE`.
5. Use **KNOB 3** at `SPAN` to set how many steps (1–64) one pass covers.
6. Raise `AMT` (0–100%) with **KNOB 2** and start playback with **PLAY**.

The graphic shows one bar per step of a pass. Upwards, the contour raises the target knob; downwards, it lowers it. Changes take effect immediately and without confirmation.

| Knob | Display | Function |
| --- | --- | --- |
| 1 | `CURV` | Shape of the contour: `UP`, `DOWN`, `ALT`, `CHAOS`, `MOTIF`, `PULSE`. |
| 2 | `AMT` | Amount, 0–100%. At 0 the track sounds as it does without TIMBRE. |
| 3 | `SPAN` | Steps per pass, 1–64. |
| 4 | `TARG` | Target knob of the FM model: `INDEX`, `MDEC` or `FBK`. |

The contour is computed at the actual FM hit. A ratchet plays the value of the step that triggered it. MOTION and parameter-lock values take precedence; an LFO keeps modulating around the result. If the track is on another model, the page reports `FM ONLY` when you turn a knob and keeps no recipe.

The TIMBRE recipe lives only in working memory and is not stored in the project. When a project is loaded or another pattern is cued in, it starts neutral again. The layer locks on `LOCKS` are kept. [TIMBRE in the source code](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/grind/be_runtime.c)

## Distort an FM track with BRUTAL

The eighth GRIND page, `BRUTAL` (footer `10/12`), adds one of four percussion modes to the selected track on the `FM` model.

1. Select a track with the `FM` model with **ALGORITHM**.
2. Use **ARP** to open the page with `MODE`, `BRUT`, `TUNE` and `DEC`.
3. Choose a mode with **KNOB 1** at `MODE`.
4. Raise `BRUT` (0–127) with **KNOB 2**.
5. Play the track. Fine-tune pitch and decay with **KNOB 3** (`TUNE`) and **KNOB 4** (`DEC`).

| `MODE` | Effect according to the source code |
| --- | --- |
| `OFF` | The normal FM voice. |
| `METAL` | Detuned modulator, limited below the Nyquist frequency. |
| `GROWL` | Sub-tone at half the carrier frequency, at most 25%. |
| `CHAOS` | Bounded waveshaper in the feedback path. |
| `NOISE` | Per-voice phase noise with a fixed seed. |

`TUNE` and `DEC` are the track's own `TUNE` and `DECAY` knobs, the same as on the **SOUND** page. With a step held in `STEPS` mode they set a parameter lock, as they do there. The mode is taken into the voice at the hit. A decaying voice keeps its sound; only the next hit uses the new setting. At `MODE OFF` or `BRUT 0` the track sounds as it does without BRUTAL. On another model the page reports `FM ONLY`.

`MODE` and `BRUT` are session state and are not saved. A change of project, slot or variation, a model change and loading a preset reset both to `OFF` and 0. Nobody has heard the sound itself on the device for this manual. The mode descriptions come from the source code and the changelog. [Changelog](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/CHANGELOG.md#unreleased)

## Watch PIXEL FORGE

The last page of the ARP family, `PIXEL FORGE` (footer `12/12`), shows music-driven graphics. Shape and colours follow the applied style; motion and track meters follow the transport and track levels. The page has no knobs and has no influence on the music.

1. Press **ARP** or turn **SELECT** until the footer shows `12/12`.
2. Start with **PLAY**. The image and the eight track meters move with the pattern.
3. On the first GRIND page or in the style browser, choose another style and apply it. PIXEL FORGE follows the applied style, not the preview.
4. Stop the transport and play a pad. The track sounds and its meter responds.

On this page **KNOB 1–4**, **PRESETS**, **REC** and **ENV** have no function. The pads play the tracks but never record, even with recording armed. **FX**, **GLO**, **SEQ**, **SAVE**, **PLAY**, the menu and navigation work as everywhere else. **HOME** leaves the page. After an applied change, the `KEEP` and `LOCKS` pages mark the affected cells. A pure timing change gets no mark.

**Choose motion quality.** Hold **HOME**, choose the **MOTION** row with **SELECT**, and `OFF`, `REDUCED` or `FULL` with **KNOB 1**. After every power-on and after **RESET TO DEFAULT**, `FULL` applies; the choice is not saved. Under high audio load the firmware lowers the quality itself: from 70% to `REDUCED`, from 85% or when a voice is shut off to `OFF`. After two seconds below 60% it rises again by one stage, at most to the chosen one. At `OFF` the graphics and track row disappear; the page's text remains. These thresholds are starting values, not limits measured on the device. [PIXEL FORGE](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md#pixel-forge-grind-page-9-footer-1111-after-brutal)

## Shape playback live

| Knob | Effect |
| --- | --- |
| `VARY` · `5/12` | Varies the velocity of regular drum steps and ratchets, including hand-programmed steps and `KEEP`. 100 allows up to ±8, 0 disables the variation. The steps stay unchanged. |
| `SINK` · `6/12` | Pushes the master filter towards low-pass. |
| `SWELL` · `6/12` | Raises the delay and reverb sends. |
| `MOVE` · `6/12` | Scales how far the LFOs move all tracks, 0–200 % (100 neutral); see *MOVE: how far the LFOs move all tracks*. Not stored. |
| `CUT` · `6/12` | Stops normal playback, cuts the voices and discards pending changes. Delay and reverb ring out. Start again with **PLAY**. |

The playback effects `VARY`, `SINK` and `SWELL` are not stored in the project. [Live knobs](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/grind/live-pages.md)

## More sequencer functions

| Task | Where to start | What you set there |
| --- | --- | --- |
| Program steps | Open **SEQ**, select the track with **ALGORITHM** | White keys for hits. **OCT-** and **OCT+** for banks of 16 steps each, up to 64 steps per track. |
| Refine hits | Hold a step key on `STEP` | **KNOB 1–4** for `PROB`, `RATCH`, `ACCENT`, `NUDGE`. |
| Change a knob value per step | Turn on **ENV** on a sound or effect page | Hold the step key, turn a supported knob. `LOCK STEP …` shows the held step. |
| Play in and record | Press **REC** on `TRACKS` | Arm the selected track, then start playback with **PLAY**. A **REC** tap on another page usually turns on `REC ALL`. |
| Play notes | **SEL** | `KEYS` plays the selected track chromatically. For step recording with the transport stopped, press **REC** on `STEP`. |
| Choose a sound | **EDIT** or **PRESETS** | Drum models, SAMPLE and ACID, and presets of the selected track. |
| Shape the sound | **FX**, **LFO** or **GLO** | Track filter and effects, modulation, global effects. Hold **FX** for `PERFORM`. |
| Monitor tracks | Hold **GLO** | White keys mute tracks, black keys solo them. |
| Use song or variants | **SEQ** until `SONG`, hold **SAVE** for the cue view | Chain projects or cue in variants while running. |

In the USB web editor you can also edit sound parameters, presets, projects, steps and sample sets. A sample backup as `.fsmp` is a separate operation. A project backup reads the saved state. [Hortator web editor and inherited functions](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md)

### Switch between mixer and PADS

1. Open **TRACKS**.
2. Hold **SEL** for about 0.7 seconds.

The eight tracks appear as a 4×2 pad grid with track number, model and level meter. Hold the button again to return to the mixer rows. A short press still toggles `KEYS`.

![PADS with eight coloured pads, track numbers and level meters](manual-lcd/pads.png)

### Read tempo and swing

Use **GLO** to open the **GLOBAL 1/7** page. The display shows BPM, clock source and the swing value `SWG`. On the 16-step ruler, swing shifts the offbeats. During playback a block marks the current step of the selected track.

![GLOBAL 1/7 with BPM, clock source, swing and position marker](manual-lcd/global.png)

### Play two saved projects as a song

**Prepare an empty chain.** With playback stopped, open **SONG 4/4**. If rows already exist, you can hold **REC** on the row in question and confirm `DELETE ROW n?` with **OCT+**. To delete all song rows, choose the position `+` with **KNOB 1**. Hold **REC** and confirm `CLEAR SONG?` with **OCT+**. In an empty chain, `+` is the only position. New rows are appended to an existing chain and play after the existing rows.

Use two occupied slots, for example A and B. Press **SEQ** until **SONG 4/4**. Choose the position `+` with **KNOB 1**, slot A with **KNOB 2** and two repeats with **KNOB 3**. Choose `+` again and add B with one repeat. Set **LOOP** to **OFF** with **KNOB 4**. Press **PLAY** on the SONG page. You hear A twice and then B once, each with variation 1.

### Record playing timing and knob movements

For notes you play in, choose the **QUANT** grid with **KNOB 4** under **GLO → GLOBAL 3/7** before recording. **1/16** puts each hit on the nearest step: on the current one as long as the hit comes before its middle, otherwise on the following one. **OFF** keeps the timing offset as **NUDGE**. Play the same rhythm in with both settings and compare the offset steps on **STEP**.

For a knob movement, select an audible track on **TRACKS** with **ALGORITHM**. Press **REC**, start with **PLAY** and turn the **RATE** knob of the first LFO on **LFO 1/4**. Stop after one pass. Use **SEQ** to open the **MOTION 3/4** page. The **MOTION** counter shows recorded events. With **KNOB 1** you turn their playback off and on again. For an audible comparison, assign a destination to the LFO as described below.

### Layer, modulate and duck sound

| Task | Control | Check the result |
| --- | --- | --- |
| Layer a sample under a drum sound | Select the track with **ALGORITHM**. With **KEYS** off, press **EDIT**, then **OCT+**. On **LAYER 1/2**, choose an occupied **SET**, a **SLOT** and raise **LEVEL**. | Play a hit. At **LEVEL 0** you hear the model alone. **OCT-** goes back. |
| Move the stereo pan | Use **LFO** to open the **DEST 4/4** page. With **KNOB 1–4**, choose in turn a free slot, **LFO 1**, **PAN** and a depth above zero. | Play the track in stereo. Raise **DEPTH** and compare the movement with **DEPTH 0**. |
| Duck a track on every kick | Play a pattern with a kick and a sustained second track. From **HOME**, go to **COMP 2/3** with **SELECT**. Choose the kick track under **SRC**. Turn on **DUCK** for the second track with its white key. | Lower **THRSH** until the second track briefly gets quieter on every kick. Turn **DUCK** off again to compare. |

On both **LAYER** pages, bars show the level `LEVEL` and the decay time `DECAY`. A centred ruler shows `TUNE`. With `LEVEL` above 0, set and slot are shown at the bottom. At `LEVEL 0`, `LAYER OFF` appears.

![LAYER with LEVEL and DECAY bars, TUNE ruler and sample slot](manual-lcd/layer.png)

### Use fills, step tools and repeats


**Play a fill.** On **STEP**, hold an active step and set **PROB** to `FILL`. Switch to **HOME**, start the pattern and hold **REC**. With `FILL` in the header you hear the marked hit. `!FILL` plays only outside a fill.

**Copy a step.** Hold **SEQ** until **TOOLS** appears. Hold **F#3** and tap the white key of the source step. Then hold **G#3** and tap the target key. Check the copied step on **STEP**. Use **OCT−** and **OCT+** to change the step bank.

**Repeat a step live.** During playback, hold **FX** and the white track key between **F3** and **F4**. The track repeats its step. Release the track key so that the pattern continues at the current position.

### Play a track with GRIDS

1. Use **ARP** to open the **GRIDS 1/12** page. At **MODE**, choose with **KNOB 1** `MAP` for a rhythm map or `EUCL` for evenly spread hits.
2. Select the track with **ALGORITHM**. Open the **PATTERN 2/4** page via **SEQ** and set **SRC** to `G-KCK` (kick), `G-SNR` (snare) or `G-HAT` (hi-hat).
3. Start playback. On **GRIDS 2/12**, change the density of the selected lane. You hear more or fewer hits. Set **SRC** back to `STEP` to hear the track's programmed steps.

### Try track effects

Select a track with **ALGORITHM** and start a pattern. Press **FX** repeatedly or turn **SELECT** to move to the page you want.

On **FX 3/8**, labelled bars show the send levels for delay, reverb and chorus (`DLY`, `REV`, `CHO`). The numeric value stays visible even at 0.

![FX send bars with labels and numeric values](manual-lcd/fx-sends.png)

| Effect | Set and listen |
| --- | --- |
| **INSERT 4/8 and 5/8** | Choose `CRUSH` under **TYPE**. Change **BITS** and compare the sound on page 5/8 with **MIX** at 0 and above 0. |
| **INSERT type `SINE` (SINE FOLDER)** | Only in `GRIND_NATIVE=1` builds (Preview .21); a `GRIND_NATIVE=0` build has nine INSERT types and no `SINE`. Choose `SINE` under **TYPE**; it is the tenth type, after `CHOR`. `A` is `FOLD` (1× to 4×), `B` is `SYMM` (the gain of the positive and negative halves; 64 is equal), `C` is `BIAS` (a phase offset of up to a quarter cycle; 64 is none). Raise **MIX** and `FOLD` and compare the added upper harmonics with `MIX` at 0. Silence stays silent for every setting. The type is stored in the project like any other `TYPE`; no project format changed. Not heard or measured on a device. |
| **SRR on 5/8** | Turn **KNOB 2** at **SRR** away from `OFF`. Compare the lower sample rate with `OFF`. |
| **SLICER 6/8** | Set **SLCR** to `GATE`. Choose the grid with **PAT** and change **RATE**. On a track with a long decay you hear the effect chop the sound in time. |
| **RESON 7/8** | Choose `STRNG` under **MODEL** and change **TUNE**. Compare the audible ringing with **MIX** at 0. |

[Sequencer](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/04-sequencer.md) · [PERFORM](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/05-playing.md#perform) · [GRIDS](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/09-modulation.md#grids) · [FX](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/08-effects.md)

## Use GRIND in the USB web editor

### Connect the FM-1

You need an FM-1 with GRIND-compatible firmware, a USB data cable and a browser with Web MIDI and SysEx. Chrome or Edge on a computer is the simplest choice. With the [editor demo](https://dafum.github.io/grind-machine/webapp/editor/?mock) you can try the interface without a device first. The FM-1 shown there is a simulation.

1. Connect the FM-1 to the computer over USB.
2. Open the [GRIND MACHINE Editor](https://dafum.github.io/grind-machine/webapp/editor/).
3. Click **Connect**.
4. Allow MIDI with SysEx if the browser asks.
5. Open the **GRIND** tab.

The tab shows seven generator settings and the eight tracks in the **Keep steps** area. With older compatible firmware only the supported tabs appear. The demo is for testing the controls. Use the simulator for audible firmware playback.

### Edit a track in the Sound tab

1. Open **Sound** and choose a track under **Track**. Check that the FM-1 shows the same track.
2. Change a sound value in the browser and listen to the track. Then turn the corresponding knob on the FM-1. The value in the browser follows.

### Load a preset and write the user list

1. Select the target track and open **Presets**.
2. Choose a factory preset and click **Load onto track N**. Play a hit on the target track. The factory preset changes the sound of the track. With user presets marked `+FX`, the stored effects are loaded too.
3. For your own preset, choose a slot in the user list and click its **Save Tn** for the selected track. Confirm the overwrite if asked.
4. Stop playback and click **Write to FM-1**. Wait for it to finish and check the saved slot with **Read FM-1**.

[Web editor](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md)

### Generate and vary a rhythm

Work in a test project or back up your current pattern first. A new style can replace the grid and the steps of all eight tracks.

1. Stop playback on the FM-1.
2. Open **GRIND**.
3. In **Style**, choose the style **D-Beat**.
4. Click **Apply role kit** if you want to load the eight matching instrument sounds.
5. Confirm the change of sounds in the dialog.
6. Start playback on the FM-1.
7. In **Apply at**, choose between **Next step** and **Pattern end**.
8. Click **New variation**.

On a live switch, the editor first reports `Waiting for the selected playback boundary.` while the change is still waiting. After it is applied, it shows `Pattern applied.`. **Pattern end** refers to the longest track. On the switch, all tracks start again at step 1.

| Goal | Control in the GRIND tab |
| --- | --- |
| Change density, character and timing | **Aggression (%)**, **Density (%)**, **Chaos (%)**, **Humanize (%)** and **Mutation**. |
| Protect a single hit or a rest | Choose the track under **Track** and click the step number. Clicking again removes the protection. |
| Manage several marks | **Keep track** protects the steps of the selected track. **Free track** releases this protection. **Free all tracks** clears all marks. |
| Undo the last GRIND change | Choose **Undo** and confirm. **Redo** restores the generated pattern. Later step changes can be overwritten in the process. |

### Save the browser pattern on the FM-1

In the browser you save into the loaded project. If no project is loaded on the device yet, choose a slot with **SAVE** on the FM-1 and save there first.

1. Stop playback on the FM-1.
2. Open **Patterns** in the editor.
3. Click **Save on FM-1**.
4. Check that `Saved slot A on the FM-1.` appears. The letter matches the slot actually saved.

Then open **Projects** if you also want to create a backup file. The backup takes the saved state of the slot. [GRIND tab in the source code](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/web/editor/tab_grind.mjs) · [Saving in the Patterns tab](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/web/editor/tab_patterns.mjs)

The **Sound**, **Presets**, **Projects**, **Patterns** and **Samples** tabs complement GRIND. **Projects** backs up and restores saved slots. Stop the transport before a restore or a sample upload. An aborted sample upload can leave the target slot empty. Keep the original file. You operate `VARY`, the LIVE knobs, the style preview and the layer locks on the FM-1 panel or in the simulator. The USB editor needs a USB connection.

### Back up a project and check it in another slot

1. Stop playback and save the edited project on the FM-1. In the USB web editor, open **Projects** and choose **Back up** on the source slot. Check that the file is in the downloads folder.
2. Choose a free target slot. If you use an occupied slot, back up its content first as well. Click **Restore here…** on the target slot and open the project file you downloaded. Check the target slot in the confirmation prompt before you confirm the overwrite.
3. Wait for the **Restored into** message with the target slot. Click **Read again**, load the target slot on the FM-1 and play a known pattern.

**Back up several slots.** **Back up all** backs up the saved projects, including variations and parameter locks, and the 96 user presets with their effects. Back up your own samples separately as `.fsmp`. With **Restore all…** the editor writes the presets first and then the included projects. If the process aborts, **Already restored** shows the entries already written. Check them with **Read again** before you continue.

### Copy a variation from a slot or a file

1. Stop playback and load the target slot on the FM-1. Back it up first if you want to keep its content.
2. Open **Patterns** and choose **Copy variation…**.
3. Under **From**, choose either **the FM-1** and the source slot, or **a file…** and **Choose a file…**. For a full backup, also choose the source project.
4. Choose the source variation and, under **into … (loaded) VAR**, the target variation.
5. Choose **Copy** and check the mapping in the confirmation prompt. Copying replaces the steps and timing of the target variation. If you turn on the option for the locks, the editor replaces the parameter locks of the whole target slot. That affects all of its variations. No `MOTION` events are copied from a file.
6. Confirm the copy. After the `Copied …` message, check the target variation in the grid and listen to it. Then stop playback and choose **Save on FM-1** if you want to keep the result. [Patterns](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/14-web-editor.md#patterns)

### Back up and restore a sample set

1. Connect the FM-1 to the web editor and open **Samples**. The **USR1**, **USR2** and **USR3** cards show the stored sets. Note the name and number of samples in the source slot.
2. Choose **Back up** on its card. Check that the file with the `.fsmp` extension is in the downloads folder.
3. Stop the FM-1. Choose an empty target slot or back up its content first. **Restore…** replaces the whole set in the target slot.
4. On the target card, click **Restore…** and choose the backed-up file. Keep the FM-1 connected until the editor confirms the restore.
5. Compare name and number on the target card. Listen to a known sample with **Play**.

### Import a single WAV file

1. Stop playback and open **Samples**. Choose **Load a sound file…** and open a WAV file.
2. Drag **Start** and **End** in the waveform to the section you need.
3. At **Set**, choose the target slot, and at **Into**, the action for adding. Check that there is room. A lower **Rate** needs less memory.
4. Click **Preview** and listen to the section. Click **Add to USR1** if USR1 is your target. Wait for it to finish and check the new entry with **Play**.

### Chop a loop and write it to the FM-1

1. Back up a target set that is already occupied. Stop playback and open **Chop a sound…** on its card. Choose a WAV file.
2. Choose **Auto** to detect onsets, **Beats** for a musical grid, or **Equal** for parts of equal length. With **Auto**, **Sensitivity** controls the number of cuts. With **Beats**, enter the tempo or choose **Detect**.
3. Click a cut marker and drag it to the position you want. A click in the waveform adds a marker, a double-click removes it. To preview, click a slice number.
4. Before writing, check how many parts fit into the target slot. A set holds at most 16 samples. To write, click **Add 4 slices to USR1** if four slices fit into USR1. The button shows the actual number and the target slot. Wait for it to finish and listen to a new entry with **Play**.

**When is it written?** Adding, replacing and chopping transfer the whole set as soon as you confirm. After moving, renaming or deleting a sample, choose **Write USR1** (for slot 1) on the card. **Undo changes** reloads the device state. If an upload aborts, the target slot can be empty. Keep the editor open and write the set it holds again, or back it up with **Save as file**.

### Play and record the slices on the FM-1

1. Select the track with **ALGORITHM**. Use **EDIT** to open the sound pages and choose the `SAMPL` model with **KNOB 1** on the first **SOUND** page.
2. On **SOUND 2/5**, choose the set with your slices under **SET**, for example `USR1`.
3. On **SOUND 4/5**, set the **PLAY** knob to `CHOP`.
4. Turn on **KEYS** with **SEL** on the FM-1. Play the first white keys. They pick samples 1–16 in the order of the set. For slice 5 of 12 the display shows `CHOP 5/12`. Black keys and white keys without an assigned sample stay silent.
5. Arm the track for live recording and play the slices in as described in the recording section. Then play the pattern back without recording. Each recorded step plays the slice you played in.

With `PLAY KEY` the keys play the sample chosen under **SLOT** at different pitches. In `CHOP`, MIDI note 60 (C4) picks sample 1, note 61 sample 2 and so on. The selection repeats after 16 notes.

| Setting | Effect |
| --- | --- |
| **LOOP** → `LOOPI` on **SOUND 5/5** | Repeats the range from **START** to **END** even after the key is released. The track's next hit, a choke or **STOP** ends the loop. |
| **LOOP** → `ONE` on **SOUND 5/5** | Plays from **START** to **END**, regardless of the note length. |
| **CUT** → `ON` on **SOUND 4/5** | A new hit ends the still sounding sample of the same track. At `OFF` hits can overlap. The **CUT** knob on the GRIND live page stops playback. |

[Sample model](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/07-sounds.md#samples)

## Connect MIDI and USB audio

The standard preview without Bluetooth offers USB MIDI and USB audio. On the device, choose the channel layout for your DAW in the **USB AUDIO** menu.

| Mode | Input channels in the DAW |
| --- | --- |
| `2 CH` | Stereo master on 1-2 |
| `10 CH MIX` | Eight mono tracks on 1-8 and stereo master on 9-10 |
| `10 CH FX` | Eight mono tracks on 1-8 and effect returns for chorus, delay and reverb on 9-10 |

When switching between 2 and 10 channels, the device re-enumerates after the menu is closed. Switching between `10 CH MIX` and `10 CH FX` happens directly. Reselect the inputs in the DAW if needed. [USB audio](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/11-usb-audio.md) · [MIDI](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/docs/manual/10-midi.md)

### Assign a MIDI controller and choose the clock

1. Connect a MIDI controller that sends CC data. On the FM-1, select the track you want and open the page of the target knob.
2. Hold **GLO**, press the **G4** key and release **GLO**. At `LEARN: TURN OR PRESS`, turn the target knob.
3. Move the knob on the controller. Check that the display names its CC number and the track parameter you want. Finish with **OCT+**. Move the controller again and check the value change.

| Task | Setting | Check |
| --- | --- | --- |
| Follow the DAW | On **GLOBAL 1/7**, choose the source **USB** under **CLK**. In the DAW, turn on MIDI clock output to the FM-1. | Start the DAW. The steps run at the DAW tempo; the tempo knob shows `CLK USB`. |
| Clock the DAW from the FM-1 | Choose **CLK INT** and, on **SYSTEM 2/7**, **SYNC USB**. Set the DAW to external MIDI clock. | **PLAY** on the FM-1 starts the receiver, **STOP** stops it. |
| Route incoming notes | **SYSTEM 2/7 → ROUT**: **NOTE** uses the drum notes on **CH**, **SEL** plays the selected track chromatically on **CH**, **TRACK** maps channels 1–8 to tracks 1–8. | With **TRACK**, send note 60 on channel 2. Track 2 sounds at its base tuning. |
| Pass controller data through | For a controller on the TRS input, choose **GLOBAL 3/7 → THRU ON** and watch the USB MIDI input in the DAW. | A played note or a CC appears at the FM-1's USB output. |

### Set knob speed and key lighting

Hold **HOME** for about 0.7 seconds. In the GRIND build the menu has 13 rows, among them **MOTION** for PIXEL FORGE, and scrolls after the twelfth. Choose the **ACCEL** row with **SELECT** and the value **OFF** with **KNOB 1** for exactly one value step per detent. For orientation in the dark, choose **BACKLIGHT → DIM LO**. The idle keys glow faintly. For the display colours, use **COLOR**. Hold **HOME** again to close the menu and save.

## Reset device settings and cancel calibration

### Reset device settings

The reset restores, among other things, the colour theme, USB audio, backlight, key mapping, and the GRIND style and switch point. **MOTION** is back at `FULL` afterwards. Saved projects, presets and samples are kept.

1. Hold **HOME** to open the device menu.
2. Choose the **RESET TO DEFAULT** row with **SELECT**.
3. Press **OCT+**. The row shows `SURE?`.
4. Press **OCT+** again within about 1.5 seconds.

`DEFAULTS SET` confirms the reset.

### Cancel a calibration in progress

1. At a key prompt, hold a key for about 1.5 seconds. At a knob prompt, briefly press a key.
2. Check that `SETUP CANCELLED` appears.

The previous key and knob mapping is kept. After about 30 seconds without input, the calibration also cancels. [Device menu](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/ui_menu.c) · [Calibration](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/firmware/src/ui_input.c)

## Examine song excerpts in the terminal

Start Python 3 in the repository directory. **list** shows the available titles. **compare** compares four-bar windows with the 22 GRIND styles. Both commands read data locally.

```sh
python3 tools/songs_pattern.py list assets/songs/rhythm_songs.json
python3 tools/songs_pattern.py compare assets/songs/rhythm_songs.json
```

With `show` and a title from the list you display a single window. `--bar` sets its starting bar, `--shift` moves the hits by whole sixteenths. For a transfer, `python3 tools/songs_pattern.py send --help` shows the options. `send` needs `mido` and `python-rtmidi`, a stopped FM-1 and a loaded project. Back up the target pattern first. `--save` saves after writing. [Tool and reference data](https://github.com/DaFum/grind-machine/tree/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/assets/songs)

## Install or recover firmware

### Prepare a preview installation

> **Caution:** According to the project, the GRIND previews are not qualified for physical FM-1 devices. A firmware change can make the device temporarily unusable. If the device variant is unknown or recovery is unclear, start in the [browser simulator](https://dafum.github.io/grind-machine/#play).

1. Determine the exact device variant and the previous firmware. Back up projects, presets, samples and settings as far as your starting system supports it.
2. Charge the FM-1. Use a USB data cable known to work.
3. Have the official updater, the matching original firmware and the recovery route ready. Before step 4, make sure every condition in section 3 of the [GRIND installation guide](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md) is true (known firmware version, backup of saved data, charged unit, known-good data cable, recovery route reached beforehand). The older upstream device guide is a historical document and is not the procedure for GRIND previews.
4. Compare the package with **Preview .21** (`grind-machine-ce2b278.fwsc`), source revision `ce2b278`, and the checksums of the same release (`SHA256SUMS.txt`). Published GRIND packages are the `GRIND_NATIVE=1` variant (**Native1**; it starts with BLAST IGNITION). A `GRIND_NATIVE=0` build (**Native0**) is not published here and shows the HORTATOR title. Do not install from Preview .20: its tag and assets name different commits. GRIND packages carry the identity `FM-1_984`. A USB port name alone does not identify the firmware package. The full procedure with abort conditions is in the [GRIND installation guide](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md).
5. Install the file you verified with `python3 tools/fm1_install.py grind-machine-<commit>.fwsc` (read-only `--info` first; the tool needs a checkout of the repository and `mido` with `python-rtmidi`, see the installation guide). Keep the device connected while writing and stop at unexpected messages. The [GRIND web installer](https://dafum.github.io/grind-machine/webapp/installer/) is not equivalent: it fetches its own package (shown as `drum-X.Y.Z+<Commit>`) and does not write the file you checksummed; a matching commit does not prove identical bytes.

[Preview package](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.21) · [GRIND installation guide](https://github.com/DaFum/grind-machine/blob/main/docs/GRIND_INSTALL.md) · [Compatibility](https://github.com/DaFum/grind-machine/blob/main/docs/grind/compatibility.md)

### SAFE START and return to the original firmware

1. Switch the FM-1 off. Hold **SEQ** while switching on until `SAFE START` and `NO AUDIO - USB UPDATE READY` appear.
2. Release **SEQ**. In this state the USB update function stays available. The drum engine does not start. Switch off to leave.
3. For the regular return, use **M-UPGRADE** and the matching official FM-1 package. On 28 November 2026 M-VAVE listed **V16**. Before writing, check which firmware is intended for your device and your procedure.
4. If the normal update paths fail, check the project's macOS guide for USB boot mode. This path explicitly expects the verified **V15** package with SHA-256 prefix `db1642b2`. It requires a detected `WL80UBOOT1.00`, the documented flash helper and a complete backup.

A detected USB MIDI device, a loaded firmware container or `Resuming OTA recovery` is an intermediate state. At `Timed out waiting for a MIDI device response` during the transfer, the write is not confirmed as complete. Close other MIDI programs, check the connection and follow the documented recovery path. Save the error log for diagnosis.

[M-VAVE Downloads](https://www.m-vave.com/download) · [macOS recovery](https://github.com/DaFum/grind-machine/blob/main/docs/RECOVERY.md)

## Troubleshooting

### Device and firmware

| Symptom or message | Likely cause | Check | Remedy |
| --- | --- | --- | --- |
| No sound | Transport stopped, volume low or tracks muted. | Check the running light, **MASTER**, track levels and solo/mute. | Start **PLAY**, check the audio output and clear the relevant mutes. |
| `LOAD FAILED: SLOT …` at power-on | The last saved slot cannot be loaded. | Check whether `START NEW PROJECT?` appears. | Press **OCT+** to forget the startup choice, or **OCT-** to try it again at the next startup. In both cases the factory kit starts. |
| `SAVED (RAM)` on the FM-1 | No supported flash memory is available to the firmware. | Check the flash type and its compatibility with the installed firmware. | Back up accessible data before switching off. Changes in RAM are lost when you do. |
| MIDI timeout during update | The updater did not receive an expected MIDI response. | Check the phase, device message and USB data connection. | Follow the recovery section and save the log. |
| `NO CHANGE` at `MUT` | The mutation produced no change. | Check `KEEP` and, for a track mutation, the layer locks. | Try another variation, or release specific steps or layers. |
| `TRACK DIFFERS` at `MUT` | The track configuration is not supported. | Under **PATTERN**, check the source `SRC` and the division `DIV`. | Choose a supported source and division for the track in question, for example `STEP` and `1/16` instead of `16T`. |
| `KEEP DOES NOT FIT` | Protected steps do not fit into the target grid. | Compare the protected positions with the new track lengths. | Release only the affected marks, or choose a suitable style. |
| `NOT APPLIED` | Steps, timing or `KEEP` changed after preparation. | Check the latest changes on the panel or in the browser. | Trigger the generation again. |
| `STOP THE SONG` | A song chain is running. | Check the `SONG` page. | Stop playback and repeat the action. |
| `STOP FIRST` at `KIT` | The transport is running. | Check the transport display. | Stop with **PLAY** and confirm `ROLE` again with two turns. |
| `AGAIN: ROLE KIT` appears again | The confirmation window has expired. | Watch the time between the two turns. | Turn twice quickly to the right. |
| `NOTHING TO UNDO` | The current state contains no available GRIND change. | Check whether a generation was applied. | If needed, load the saved project version. Note the prompt when discarding changes. |
| `PREVIEW WAITS` | A GRIND change is waiting to be applied. | Check `WHEN` and the transport. | Wait for the switch boundary, or stop to discard the waiting change. |
| `PENDING END` | A track mutation is waiting for the pattern end. | Check whether the longest pattern is still running. | Wait until the end. |
| `LOCKED` at `MUT` on `LOCKS` | All layers of the track are locked. | Check `RHY`, `TIME` and `TMBR`. | Release at least one layer with `FREE`. |
| `FM ONLY` | TIMBRE, BRUTAL or a pure timbre mutation affects a track that is not on the `FM` model. | Check the model on the first **SOUND** page. | Choose the `FM` model for the track, or release `RHY` or `TIME` on `LOCKS`. |

### USB web editor

| Symptom or message | Likely cause | Check | Remedy |
| --- | --- | --- | --- |
| **GRIND** tab missing | The firmware does not provide the GRIND commands for the editor. | Compare the FM-1's build with the preview in the installer. | For a device test, use matching firmware. For a test without a device, open the editor demo. |
| Backup contains the old pattern | **Projects** reads the saved slot. | Check the save message under **Patterns**. | Stop the FM-1, save with **Save on FM-1** and create the backup again. |

### Simulator and browser storage

| Symptom or message | Likely cause | Check | Remedy |
| --- | --- | --- | --- |
| **ARP** shows only `GRIDS` | GRIND was not enabled in the build. | Check the build switch and whether you went through the full page sequence. | Build the simulator with `GRIND_NATIVE=1` and load the newly built page. |
| The simulator reports `This browser blocks storage here` or `Saving to this browser failed`. | The browser could not open or write the IndexedDB storage. | Check whether the website may store data in the current browser profile. | Keep the page open. As soon as storage is available again, save again before you close the page. |

## SOUND MORPH and the session file

> **Status:** SOUND MORPH and the session transfer (BE05, merged in #62, #64 and #65) are in Preview .21. They are derived from source code, host tests and CI, not measured on a device. The page numbers below count the ARP family in Preview .21 (`3/12` to `12/12`); Preview .19 shows `3/11` to `11/11` and has no MORPH page.

### Morph an FM track between two sounds

The ninth GRIND page, `MORPH` (footer `11/12`, after `BRUTAL`; `PIXEL FORGE` is the tenth, `12/12`), plays the selected track on the `FM` model between two sounds you capture.

1. Select a track with the `FM` model with **ALGORITHM** and set its sound.
2. Use **ARP** to open the page with `POS`, `CAP A`, `CAP B` and `MORPH`. Turn **KNOB 2** (`CAP A`) to the right detent: the track's current FM sound becomes end A. The knob rests at `--`.
3. Change the sound, then turn **KNOB 3** (`CAP B`) to the right detent for end B.
4. Set `POS` (0–100) with **KNOB 1**: 0 is A, 100 is B. Switch `MORPH` on with **KNOB 4**.
5. Play the track. Each hit sounds at `POS` between A and B. A voice that is already sounding keeps the values it started with. A `POS` turn is heard from the next step or roll on; a roll under way keeps its latched `POS` only while the two captures stay compatible. A later hit of the roll can use new endpoints or automation, and if a new capture makes the pair incompatible the rest of the roll is no longer morphed (the `TIMBRE` contour, automation, parameter locks and LFOs still apply as usual).

The graph says in words what is missing: `EMPTY: CAP A AND CAP B`, `A CAPTURED: CAP B`, `B CAPTURED: CAP A`, `READY: MORPH ON`, `ON: NEXT HIT AT POS`. A track on another model says `FM ONLY`, and changing a track to another model clears both captures (back on `FM` the page says `EMPTY: CAP A AND CAP B`). The two captures must also agree on `RATIO` and on the `BRUTAL` `MODE`: if either differs, the page says `MODEL MISMATCH: CAP AGAIN` and `MORPH` cannot be switched on. Continuous knobs such as `INDEX` may differ.

The morph sits below **MOTION** and parameter locks: a locked or recorded value wins. It ends (`MORPH` off) on a manual edit of the base sound, **INIT SOUND**, a committed preset load, a `BRUTAL` `MODE` or `BRUT` edit or a model change. A **PRESETS** audition suspends it. The state is session state and is not saved with a project.

### Save and restore the session in the web editor

The **GRIND** tab of the editor shows a **Session (BRUTAL EVOLUTION)** panel when the FM-1 firmware offers session transfer (editor protocol minor 6, capability 0x400). The session is what lives only in RAM: the eight tracks' `TIMBRE` recipes, the `MORPH` endpoints with `POS` and `MORPH` on or off, and the `KEEP` mask.

| Button | What it does |
| --- | --- |
| **Read session** | Reads one consistent state from the FM-1. If the FM-1 changes during the read, the editor says so and you read again. |
| **Save package** | Saves a JSON file (`grind-be-session`) with the session and the patterns it was read against. |
| **Save bare record** | Saves only the 576-byte `.bev1` record. It cannot be checked against the FM-1's patterns. |
| **Session file**, **Apply file** | Choose a file, then apply it. Nothing is sent to the FM-1 before you confirm. |

Applying a session replaces the recipes, endpoints and `KEEP` on the FM-1. An import that changes something drops the FM-1's **UNDO**; applying a session the FM-1 already has changes nothing and leaves **UNDO** alone (the panel says "The FM-1 already had this session: nothing changed."). The FM-1 takes it in one step or not at all. Reading and applying are both refused while a song chain runs, an external clock leads, a restore, sample upload or update is under way, or a preset is auditioned. Applying is also refused while the transport plays or a PLAY is queued, while a slot or variation cue, or a GRIND pattern, is waiting or being made, and, for a record that switches `MORPH` on, when a track with `MORPH` on is not an `FM` voice (`MORPH NEEDS AN FM VOICE`); reading is not blocked by these. A read or an import is also refused if the exported state changes while it runs (an edit on the panel) or the connection changes: the token is stale. An import in progress additionally ends on **STOP**, **CUT**, five seconds without a request, or when a GRIND pattern is admitted; a read has no such owner or deadline, and a **STOP** that changes no exported byte does not spoil it. A refusal before the commit writes nothing; read the session again. The check covers only the transfer in progress and, for a package, that the FM-1's patterns and knobs still equal the ones the package was saved with; **a file saved earlier replaces newer KEEP, recipe, morph or layer-lock settings** after your confirmation, and a bare record has no such check at all. A refusal before the FM-1 acknowledges the commit leaves the live state unchanged; a lost reply is not a refusal, so if the commit gets no answer, reconnect and read the session to see whether it was applied. Once the commit is acknowledged the import stands, whatever happens next. After applying, the editor reads the session back: "Applied and verified" means it matches what was sent; if the read-back fails or differs the panel says the import is applied but unverified and you read it again (an error during that read-back does not mean nothing was written). Samples and presets the sound refers to are not part of the file and are never verified.

**Save the session before you replace the context.** The recipes, endpoints, `POS`, `MORPH` and `KEEP` are lost when the FM-1 loads a project or a cue switches the pattern or variation, even while it stays powered on; going back to the former slot or variation does not bring them back. The layer locks (`RHY`, `TIME`, `TMBR`) are your setting and stay. A package checks that the FM-1's current patterns and knobs match the ones it was saved with but does not restore them: restore the matching project separately first.

### MOVE: how far the LFOs move all tracks

> **Status:** `MOVE` is BRUTAL EVOLUTION BE06 (T15 to T17, merged in #67) and is in Preview .21. It is derived from source code, host tests and CI, not heard or measured on a device; the target cost of a non-neutral `MOVE` is not measured.

The `LIVE` page (fourth GRIND page, footer `6/12`: `SINK`, `SWELL`, `CUT`) has a fourth knob, **KNOB 4** `MOVE`, 0–200 %. The graph shows `MOVE ALL` and the value, for example `MOVE ALL 100%`: one value for all eight tracks.

`MOVE` scales only how far the LFOs move a destination, not the sound you set. At 100 % everything is exactly as before. At 0 % the scaled LFO routes leave their destination at its set value; at 200 % they move it twice as far, still within the knob's range. The knob values, `MORPH` `POS` and on/off, the captured endpoints and the LFO settings (depth, rate, phase, random) are not changed. At 0 % the LFOs keep running in the background, so turning `MOVE` back up continues where they are; the sound source itself is not muted.

`MOVE` scales the LFO movement of these destinations only:

- on a track with the generic `FM` model: `TUNE`, `DECAY`, `INDEX`, `MDEC`, `SWEEP`, `FBK` (not `RATIO`, not `VEL`), and the `TIMBRE` contour on `INDEX`, `MDEC` or `FBK`;
- `LEVEL`, `PAN`;
- the resonator: `DECAY`, `MIX`, `TONE`, `POS`, the fine pitch of the `R.TUN` LFO route, and `STRCT` only with the `STRNG`, `PIPE` or `MODAL` model (not `CHORD`);
- the filter `CUT` and `RESO`, `SRR`, and `DST`, `CHO`, `DLY` and `REV`;
- the INSERT's `MIX`, and its A, B and C for the type it is running: the drives (`SOFT`, `HARD`, `FOLD`, `FUZZ`), the swept types (`PHASR`, `FLANG`, `CHOR`) and `SINE`; with `CRUSH` only C (the low-pass), not `BITS` and `RATE`. While the INSERT is `OFF`, or while a previous type is still fading out after a type change, A, B and C are not scaled.

Everything else moves as before, also at 0 %: other models' knobs, selections and step-like values, `VARY`, `SINK`, `SWELL`, `CUT`, gate and velocity, clock, micro timing and swing, and the LFO's own speed and phase.

`MOVE` is a live control: it is **not saved** with a project. A project saved at any `MOVE` is the same file as one saved at 100 %, and projects saved before `MOVE` existed load at 100 %. It returns to 100 % on a project load, a cue's pattern switch, **INIT ALL** and power-on.

**MOVE in the session file.** A session file carries `MOVE` (header byte 10 of the `.bev1` record; the layout is unchanged). Reading the session takes the current `MOVE` with it; if `MOVE` changes during the read, the read is stale and you read again. Applying a file sets its `MOVE` in the same single step as the rest. A file that differs only in `MOVE` is applied once; an identical file changes nothing. Firmware with `MOVE` offers editor protocol minor 7 and capability 0x800 next to 0x400. On older firmware with session transfer but without `MOVE` (0x400 without 0x800), the editor refuses a file whose `MOVE` is not 100 % before it sends anything, says to update the FM-1, and disables **Apply file**; such a file is never applied with `MOVE` silently dropped.

## Verification status

This edition documents the firmware baseline [Preview .21](https://github.com/DaFum/grind-machine/releases/tag/grind-v0.1.0-preview.21) (`grind-v0.1.0-preview.21`, commit `ce2b278`, firmware tree `92ec554`). It does not name the commit that contains it; the identity of a published build comes from its release notes. Compared with Preview .19 (`b926606`) it adds BE04 SINE FOLDER, BE05 SOUND MORPH with the session file, BE06 MOVE, the MORPH page (so PIXEL FORGE moves from `11/11` to `12/12`) and internal simplifications that change no control. The firmware shows `1.0.1`; the preview tag identifies the GRIND build. The control procedures were checked against the firmware source code, the web editor and the simulator's page list. The illustrations use LCD captures from the host test's firmware renderer. The captures in `docs/manual-lcd/` still show the state of Preview .10. Page footers, colours and the LOCKS matrix therefore differ from the current display. There are no illustrations yet for TIMBRE, BRUTAL, MORPH, MOVE and PIXEL FORGE.

Automated browser checks in the release workflow do not replace a check on a physical FM-1. No firmware package was installed on hardware for this edition. The behaviour of TIMBRE, BRUTAL, SINE FOLDER, MORPH, MOVE and PIXEL FORGE is derived from source code, host tests and CI, not measured or heard on the device. [Release workflow](https://github.com/DaFum/grind-machine/blob/ac8741f1213029554ed4d4eb77b40f4f9dc307e2/.github/workflows/grind-preview.yml)

## Glossary

| Term | Meaning |
| --- | --- |
| Bank | Group of 16 steps, reachable via the white keys. |
| BRUTAL | Percussion mode of an FM track (`METAL`, `GROWL`, `CHAOS`, `NOISE`) with intensity `BRUT`. |
| Cue | Queued switch to another project or variant. |
| GRIDS | Inherited rhythm generator in the same page family as GRIND. |
| KEEP | Temporary protection for hits and rests during GRIND generation. |
| Morph | Hit-wise blend of an FM track between two captured sounds A and B (`POS`). |
| MOVE | Live knob on the `LIVE` page, 0–200 %: scales how far the LFOs move approved destinations on all tracks; 100 % is unchanged, not saved in a project. |
| Session | The RAM-only BRUTAL EVOLUTION state (recipes, morph endpoints, KEEP, and MOVE on firmware that supports it) that the web editor can read and apply. |
| Parameter lock | Sound or effect value that the sequencer uses for a specific step. |
| Pattern | Sequence of steps of one or more tracks. |
| PIXEL FORGE | Graphics page at the end of the ARP family, driven by style, transport and track levels. |
| Ratchet | Several fast hits within one step. |
| Role | Instrument function of a GRIND track, for example kick or snare. |
| TIMBRE | Timbre contour of an FM track across its steps, a recipe of curve, amount, length and target knob. |
| Transport | Start and stop of the sequencer. |
| Variation | Alternative step sequence of a project. The `MUT` knob generates a new draft. |
