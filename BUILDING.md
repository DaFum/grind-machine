# Building Felucca

This file says how to build and test. [docs/VERSIONING.md](docs/VERSIONING.md) says what the numbers and tags mean and how
each kind of release is made. Four processes share this tree; do not mix their commands:

| Process | Build | Published | Verified by |
| --- | --- | --- | --- |
| **Upstream** Felucca / Hortator | `./build.sh` in the upstream repository (`DRUM_PACKAGE=1` for the package) | by upstream, with `tools/publish.sh` (not used by this fork) | upstream's tests; `tools/check_untouched.py` keeps the frozen files equal to upstream |
| **Native0** (`GRIND_NATIVE=0`, the default) | `./build.sh` | **not published here**; start screen HORTATOR | host tests and the CI lane *Native0 image identity* (the image stays equal to the pinned reference) |
| **Native1** (`GRIND_NATIVE=1`) | `GRIND_NATIVE=1 ./build.sh` (`DRUM_PACKAGE=1` for the package and `build/site`) | only as a GRIND preview (next row); start screen BLAST IGNITION | `sh tests/run_grind_tests.sh`, the CI lanes *Host Core*, *WASM and web*, *Native firmware and packages* |
| **GRIND preview** | the workflow `.github/workflows/grind-preview.yml` builds Native1 on a runner | GitHub pre-release `grind-v0.1.0-preview.N` plus the installer on GitHub Pages | `tools/grind/preview_guard.py` (tag = commit, one set of assets), then the guide [docs/GRIND_INSTALL.md](docs/GRIND_INSTALL.md) |

The commands below build and test the tree itself (Native0 unless `GRIND_NATIVE=1` is set). They do not publish anything.

A plain `./build.sh` makes the app and the loader and skips the package. The build makes these files in `build/`:

| File | What |
| --- | --- |
| `felucca.bin` | the firmware app |
| `loader/ota.bin` | the update loader |
| `felucca-UNTESTED.fwsc` | the installable package (app + loader); **only with `DRUM_PACKAGE=1`**, and the build always appends `-UNTESTED` |

## Prerequisites (macOS)

- Python 3 with Pillow: `pip3 install Pillow`
- Docker Desktop. The JieLi toolchain is Linux x86-64 only; the build runs each tool in a
  `linux/amd64` `debian:bookworm-slim` container (Rosetta on Apple silicon). Keep the source
  tree in a folder Docker can share, e.g. under `/Users`.
- The JieLi Linux toolchain (clang 4.0.1 for pi32v2, from JieLi's package server):

  ```
  tools/get_toolchain.sh            # installs to ~/.jieli/toolchain
  ```

- The JieLi AC79 SDK (Apache-2.0). The package uses three of its files
  (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); they are not part of this tree.

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

- Node.js (optional, for the web tests).

On Linux x86-64 the toolchain runs natively and Docker is not needed.

## Build

```
./build.sh
```

`JIELI_TOOLCHAIN` and `AC79_SDK` override the default locations
(`~/.jieli/toolchain`, `~/fw-AC79_AIoT_SDK`).

`./build.sh --release 0.9-beta` makes a release build: the version string becomes `0.9-BETA`; the package is
`build/felucca-0.9-beta-UNTESTED.fwsc` (with `DRUM_PACKAGE=1`). The package identity is `FM-1_984` in every build: it is this firmware's own, so
The Firmware Hub can tell it from Felucca and Hortator (`FM-1_900`). The update loader keeps its pinned `ota-FM-1_900`.

Build options (environment, `0` or `1`; defaults in `firmware/src/felucca.c`):

| Flag | Default | |
| --- | --- | --- |
| `FELUCCA_FLASH` | 1 | settings, presets and projects in flash |
| `FELUCCA_OTA` | 1 | update entry (needs `FELUCCA_FLASH`) |
| `FELUCCA_CDC` | 1 | USB serial console |
| `FELUCCA_UART` | 0 | TRS MIDI IN (not tested on hardware) |

## Samples

The CC0 instrument samples that the SAMPLE engine uses are in `assets/samples-cc0/`
(Versilian Studios, see `ATTRIBUTION.txt` there). `tools/fetch_cc0.py` downloads them
again from the source repositories. Without that folder the build still works and the
SAMPLE engine has only the generated drum kit.

## Tests

```
tests/run_tests.sh
```

Runs the host tests (flash storage, user presets, MIDI parser, update entry, update
loader, a DSP render, the 4-track mix, project formats, the SLICER, the regression suite,
the command-line installer) and, with Node.js, the web page tests. Run it after `./build.sh`
(it uses `build/` and needs `AC79_SDK` set as for the build).

The regression suite (`tests/regress.c`) renders every engine and preset and compares a
hash of each render with `tests/golden.txt`; it also checks levels, voices and the CPU
cost (`tests/cpu_baseline.txt`, `tests/target_budget.txt`). After an intended change of
the sound, `GOLDEN_UPDATE=1 sh tests/run_tests.sh` rewrites the hashes; `BUDGET_UPDATE=1`
does the same for the cost files.

## Install

Installing a **GRIND preview** (Native1): follow [docs/GRIND_INSTALL.md](docs/GRIND_INSTALL.md). The rest of this
section is the upstream and local-build route; it does not replace that guide and its web installer URL is upstream's,
not this fork's.

Upstream's web installer, for upstream's released package, in Chrome or Edge:
<https://hugelton.github.io/Felucca/webapp/installer/>.

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/felucca-UNTESTED.fwsc          # after DRUM_PACKAGE=1 ./build.sh
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Or, to install your own build from the web installer, make a local copy of the site and open it from `localhost`
(Web MIDI needs a secure context):

```
python3 web/make_site.py build/felucca-UNTESTED.fwsc dev /tmp/felucca-site
cd /tmp/felucca-site && python3 -m http.server 8000
# open http://localhost:8000/webapp/installer/
```

Installing firmware is at your own risk. If an install fails and the FM-1 no longer
starts, recovery may need [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter). No recovery path is
guaranteed; see section 6 of [docs/GRIND_INSTALL.md](docs/GRIND_INSTALL.md).
