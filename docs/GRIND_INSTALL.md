# Installing a GRIND MACHINE preview (Native0 and Native1)

**Status: unqualified.** No GRIND package has been installed on, or measured on, a physical FM-1 by this project. Host
tests, the browser simulator and a successful native build do not show that your unit accepts the package. Install only
if you accept that risk. Nothing in this repository flashes a device automatically, and CI never does.

This page covers the GRIND previews of this repository. The older [DEVICE_INSTALL.md](DEVICE_INSTALL.md) and the
Hortator manual's install chapter describe the upstream Hortator/Felucca drum firmware, not GRIND.

## 1. Which variant is it? (Native0 or Native1)

The firmware is built in two variants from the same sources. `GRIND_NATIVE` is a build-time switch; there is no switch
on the device.

| | **Native0** (`GRIND_NATIVE=0`, the default build) | **Native1** (`GRIND_NATIVE=1`) |
| --- | --- | --- |
| What it is | The underlying drum machine without the GRIND engine. Its behaviour is held bit-identical to the pinned reference commit by CI (the *Native0 image identity* lane) for GRIND-only changes. | The drum machine with the GRIND engine linked: ten GRIND pages, STYLE generator, BRUTAL EVOLUTION, PIXEL FORGE, BLAST IGNITION. |
| Published here | **No.** This repository publishes no Native0 package. You can build one yourself ([BUILDING.md](../BUILDING.md)). | **Yes.** Every `grind-v0.1.0-preview.N` release is built with `GRIND_NATIVE=1` by `.github/workflows/grind-preview.yml`; the release notes say so. |
| First screen after power-on | The inherited HORTATOR title. | BLAST IGNITION (the GRIND start screen). |
| ARP, then ARP again after GRIDS | GRIDS pages only. | GRIDS (`1/12`, `2/12`), then the ten GRIND pages (`3/12` to `12/12`). |
| Editor capabilities | No GRIND capability. | GRIND (`0x100`), session transfer (`0x400`), live MOVE (`0x800`); protocol minor 7. |

If a package, a screenshot or a report does not say which variant it is, treat it as unknown and do not install it.
A downloaded preview is Native1 only if its release notes say `GRIND_NATIVE=1` and its file is named
`grind-machine-<commit>.fwsc` and listed in that release's `SHA256SUMS.txt`.

## 2. Pick the release and check it

1. Use the newest `grind-v0.1.0-preview.N` on the [releases page](https://github.com/DaFum/grind-machine/releases) that
   is described there as consistent. Its notes name its commit, package digest and **firmware tree**; the manuals document
   the firmware baseline **Preview .21** (`ce2b278`, firmware tree `92ec554`), built with tag, package, notes and
   `SHA256SUMS.txt` naming that one commit. A newer preview with the same firmware tree has the same firmware sources;
   a different tree means the manuals may not describe it yet. Matching trees say nothing about the package bytes.
2. **Preview .20 is not a clean release.** Its tag points at `39958fb`, but its assets carry two packages
   (`grind-machine-39958fb.fwsc` and `grind-machine-ce2b278.fwsc`) and a `SHA256SUMS.txt` written for `ce2b278`.
   Do not install from it; use .21. It is left as it is on purpose; the history is documented in
   [ROADMAP.md](../ROADMAP.md).
3. Download the package, `SHA256SUMS.txt`, `LICENSING.md` and `LICENSES.zip` from the **same** release, then verify:

   ```bash
   sed 's#publish/files/##' SHA256SUMS.txt | sha256sum --check --ignore-missing
   ```

   macOS has no `sha256sum` by default and its `shasum` has no `--ignore-missing`. There, check the package by its line:

   ```bash
   sed 's#publish/files/##' SHA256SUMS.txt | grep -F "grind-machine-<commit>.fwsc" | shasum -a 256 -c
   ```

   (The sums carry the build's `publish/files/` prefix; the `sed` removes it. Replace `<commit>` with the one in the
   package name, and check each other file you downloaded the same way.) The check must print `OK` for the package and
   for every other file you downloaded. Any other result: stop.
4. Read [LICENSING.md](../LICENSING.md). Some inherited assets have restricted rights.

## 3. Before you write anything to the FM-1 (all must be true)

- You know your unit's firmware version as M-VAVE's updater reports it, and you have the **official M-UPGRADE and the
  matching official stock firmware** (M-VAVE downloads) on your computer.
- You have a backup of what you want to keep. The [USB editor](https://dafum.github.io/grind-machine/webapp/editor/)
  works with this fork's firmware (Hortator/Felucca/GRIND), not with M-VAVE's stock firmware, so: if the unit runs this
  firmware, use **Back up all** in the editor (the 96 user presets and the four projects that were **saved** to the
  device; unsaved edits are not in it) and back up samples **separately** from the Samples tab (`.fsmp`). **Not
  covered by Back up all:** device menu settings and MIDI mapping (note them by hand), and the GRIND session. On
  Preview .21 the session (MORPH endpoints, TIMBRE recipes, KEEP and a MOVE other than 100 %) lives only in RAM and is lost
  when the unit restarts or loads a project: save the matching project first, then **Save package** in the GRIND
  tab's Session panel (see the manual, "SOUND MORPH and the session file"). Anything else that is not saved to the
  device is gone after the update. If the unit
  still runs M-VAVE's stock firmware, this project provides **no** backup tool for it: decide before you continue
  whether you can lose what is on the unit. A return to stock does not bring your data back by itself.
  Restores and sample uploads work while the FM-1 is stopped only.
- The unit is charged, and you use a USB data cable that has worked with this FM-1 before, plugged straight into the
  computer (no hub).
- You can reach the recovery route you would use (section 6) *before* you start, not after.

If one of these is not true, stop. Reading, exploring the simulator and running host tests need none of this.

## 4. Install

1. Get the installer tool. A downloaded release does not contain it: clone this repository at the release's commit
   (`git clone https://github.com/DaFum/grind-machine && git -C grind-machine checkout <commit>`) and install its
   dependencies in a virtual environment (`pip install mido python-rtmidi`). Then run the read-only identity check
   `python3 tools/fm1_install.py --info`. It must find the FM-1 and report the expected product identity.
   **If it does not, or if you cannot run it, stop.**
2. Install **the file you verified in section 2**, and only that route is the supported one:
   `python3 tools/fm1_install.py PACKAGE.fwsc` with that exact `grind-machine-<commit>.fwsc`. Do not bypass the identity
   checks; `--force` is not a fix. The [web installer](https://dafum.github.io/grind-machine/webapp/installer/) (Chrome or
   Edge, USB) is **not** an equivalent: it fetches its own package from GitHub Pages and does not write the file you
   checksummed, and the commit it displays (`drum-X.Y.Z+<commit>`) does not prove the bytes are the same. Use it only if
   you accept that.
3. Do not disconnect during the update. After the restart, leave the unit on for 30 s.

## 5. Check the result, and when to stop

| You see | Meaning | Do |
| --- | --- | --- |
| BLAST IGNITION, then the normal screen | Native1 start | Continue with the checks in the [manual](GRIND-MACHINE-User-Manual-EN.md): ARP, ARP again after GRIDS shows the GRIND pages up to `12/12`. |
| The HORTATOR title | A Native0 (or stock-like) start | Not what a GRIND preview shows. Stop; check which package you installed. |
| `FELUCCA CRASH`, repeated restarts, a blank screen | The firmware crashed | Power off, then use SAFE START (section 6). |
| The installer reports an error, a lost connection or a wrong identity | The update did not complete | Do not start over blindly. Read the installer's message; use SAFE START or the official updater (section 6). |

**Abort conditions** (any one): a checksum that does not match, an identity check that fails, a battery that is not
charged, a cable you have not used before, a connection that drops, a screen you do not recognise.

## 6. Going back, and what is and is not established

- **SAFE START** is inherited from upstream: power off, hold **SEQ**, power on, keep holding until the screen shows
  `SAFE START` (`NO AUDIO - USB UPDATE READY`), then let go. It skips the drum engine and leaves USB update available.
  This has been exercised in host tests and in the simulator only. It has **not** been tried with a GRIND package on a
  real FM-1, and it needs the update loader and start-up code to be intact.
- **Official firmware:** M-VAVE's **M-UPGRADE** with the official stock firmware, or the installer's return to stock.
- **If the unit no longer answers over USB:** [RECOVERY.md](RECOVERY.md) (Mac boot mode, `tools/rescue/fm1_uboot.py`;
  [Windows, German](RECOVERY_WINDOWS.md)) describes a boot-mode route. It has prerequisites (a helper binary from a
  third-party project, a checked stock package) and was recorded once, on 2026-10-08, on one unit with one
  Apple-silicon Mac. A hardware route through an
  [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter) exists for units that cannot enter boot mode.
- **No recovery path is guaranteed for every fault**, and none of them is established for GRIND packages on hardware.
  The project's own gate says the same: release is blocked until measured hardware evidence and an approved recovery
  path exist ([compatibility.md](grind/compatibility.md)).
