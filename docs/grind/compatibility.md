# Hardware compatibility and recovery - unqualified

## Current status (Preview .21), kept apart from the P01 record below

- **Verified by CI and host tests:** the native firmware builds, the packages are produced, and the Native0 image stays identical to its pinned reference (see the ROADMAP resource table and the CI lanes).
- **Published, unqualified:** `grind-v0.1.0-preview.N` packages are public previews of the Native1 build. Nothing was installed on, or measured on, a physical FM-1 by this project.
- **Still blocked:** a hardware-qualified release. It needs measured hardware evidence, the legal asset manifest and an approved recovery path. This gate is unchanged. How to install a preview despite that is in [GRIND_INSTALL.md](../GRIND_INSTALL.md).

## Historical record: P01 compatibility notes (as written at P01)

User reports M-VAVE FM-1 running Felucca. Exact revision, flash ID, backup status and recovery host are unknown. Upstream `project.c` accepts 1 MiB flash JEDEC IDs 0x856014 (Puya P25Q80) and 0xB36014 (UC25HQ80); other IDs use RAM-only saves according to source. This is not evidence that either variant has been tested with GRIND MACHINE.

- P01 requires no device connection or write. Native build/package and hardware stress tests have not run.
- Preserve Felucca settings/presets via a verified supported backup procedure before any future installation. A stock restoration does not itself guarantee recovery of user presets.
- Upstream [recovery guide](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/docs/RECOVERY.md) describes a macOS boot-mode path with a separate loader and a stock package; it has prerequisites, checks and documented limits. No recovery action has been attempted here.
- Record read-only device identity/JEDEC, validate exact package and rollback route, check the current device and tool versions, then obtain explicit device-write approval at hardware beta. Never flash automatically from CI or preview.
- Standard non-BLE build only in v1.0. Verify USB/MIDI and clock behavior after native integration. Preserve loader/HAL guards and protected regions.

Release is blocked until measured hardware evidence, legal asset manifest and approved recovery path exist.
