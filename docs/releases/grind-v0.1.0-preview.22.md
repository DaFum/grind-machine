# GRIND MACHINE Preview .22 – Documentation & Reliability

**Documentation and release-integrity release. No new firmware features.**

- Consolidated GRIND installation and recovery documentation (`docs/GRIND_INSTALL.md`, `BUILDING.md`, `docs/VERSIONING.md`).
- Updated English and German user manuals and reproducible PDFs (`tools/build_manual_pdf.py --check`).
- Corrected interactive playbook and localized manual navigation.
- Improved firmware page and control contract verification (`docs/grind/product-contract.json`).
- Improved backup guidance and release integrity.
- No new firmware features. The firmware sources are the ones documented as the baseline of the manuals (Preview .21); the firmware tree above is the proof to compare, and the package itself is built again, so its bytes are not claimed to be identical to Preview .21 unless someone compares the artifacts.
- **Not qualified on physical FM-1 hardware.** Nothing was installed on a device for this release.
