# Documentation map: what is current, what is history

Current means: checked against the source at the revision the document names. Historical means: kept as a record of what
was decided or measured at its date; it is **not** updated and its numbers, version labels and page numbers are not
today's. When a historical page and a current page disagree, the current one wins.

## Current

| Document | What it is |
| --- | --- |
| [README.md](../README.md), [ROADMAP.md](../ROADMAP.md), [CHANGELOG.md](../CHANGELOG.md) | Status of main and of the published preview (Preview .21), evidence and open items |
| [GRIND_INSTALL.md](GRIND_INSTALL.md) | Installing a GRIND preview: Native0/Native1, checksums, backup prerequisites, abort conditions, what is not established about recovery |
| [GRIND-MACHINE-User-Manual-EN.md](GRIND-MACHINE-User-Manual-EN.md), [Benutzerhandbuch-DE.md](GRIND-MACHINE-Benutzerhandbuch-DE.md), the PDFs | The GRIND manual in two languages; the PDFs are built by `tools/build_manual_pdf.py`, which records the Markdown and PDF hashes in `docs/manual-pdf-sources.json` (a test fails when a manual changes without a rebuild) |
| [Interactive playbook](<GRIND MACHINE — Interaktives FM-1 Playbook.html>) and the simulator's playbook (`web/sim/playbook_data.js`) | Walk-throughs, tied to the same page list as the manuals (`docs/grind/product-contract.json`) |
| [grind/live-pages.md](grind/live-pages.md) | The ten GRIND pages, exact behaviour |
| [grind/compatibility.md](grind/compatibility.md), [RECOVERY.md](RECOVERY.md), [RECOVERY_WINDOWS.md](RECOVERY_WINDOWS.md) | Hardware compatibility and recovery: unqualified, no guarantee. `compatibility.md` opens with the current status (CI-verified build, published unqualified previews, hardware-qualified release still blocked) and keeps the original P01 notes below it as a historical record |
| [grind/product-contract.json](grind/product-contract.json) | The pages, versions and editor capabilities the documents must agree with; `tests/grind/test_doc_contract.py` derives them from the firmware sources |
| [../BUILDING.md](../BUILDING.md), [VERSIONING.md](VERSIONING.md) | How to build and test, and what the numbers and tags mean; they separate upstream, Native0, Native1 and the GRIND preview process |
| [SIMULATOR.md](SIMULATOR.md), [../web/EDITOR_PROTOCOL.md](../web/EDITOR_PROTOCOL.md) | Simulator, versioning, editor protocol |

## Historical (kept, not maintained)

| Document | Why it is history |
| --- | --- |
| [DEVICE_INSTALL.md](DEVICE_INSTALL.md), [manual/](manual/) | The upstream Hortator/Felucca install guide and manual. Their safety statements were not established for GRIND packages |
| [superpowers/specs/](superpowers/specs/), [superpowers/plans/](superpowers/plans/) | Design and plan documents of the drum-firmware and GRIND work at their dates. Scope and policy sources, not status |
| [m1-baseline.md](m1-baseline.md), [bench/](bench/), [UPSTREAM_1.0.2.md](UPSTREAM_1.0.2.md) | Measurements and surveys of 2026-10 (upstream Felucca, Mac host). Not GRIND figures |
| [grind/baseline.md](grind/baseline.md), [grind/pixel-forge-baseline.md](grind/pixel-forge-baseline.md), [grind/resource-optimization-baseline.md](grind/resource-optimization-baseline.md), [grind/resource-optimization-results.md](grind/resource-optimization-results.md), [grind/pixel-forge-acceptance.md](grind/pixel-forge-acceptance.md) | Start states and acceptance records of finished work packages; the current RAM and image figures are in the ROADMAP resource table |
| [IDEAS.md](IDEAS.md) | Parked ideas, not designs |
| Preview .19 and older labels (`3/11` to `11/11`, nine GRIND pages) | Superseded; the manuals name them only as older previews |
| Preview .20 | Tag at `39958fb` with later assets of `ce2b278`: inconsistent, left as it is, do not use ([ROADMAP.md](../ROADMAP.md)) |
