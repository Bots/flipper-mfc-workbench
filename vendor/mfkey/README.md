# Embedded recovery engine provenance

The source files in this directory are an in-process recovery engine derived from the GPL-3.0 MFKey implementation distributed in `RogueMaster/flipperzero-good-faps` at commit `55328b486971e49078a955a7c086e4463fa6843b`.

MFC Workbench changes:

- removes the standalone application entry point as a runtime dependency;
- exposes recovery through `src/mfkey_embedded.*`;
- runs the solver on a cancellable worker owned by MFC Workbench;
- packages nonce parsing as an embedded `.fal` asset inside the Workbench FAP;
- uses the API-86 `DolphinDeedNfcMfcAdd` symbol;
- zero-initializes solver state before execution.

No separately installed MFKey application is launched or required. These files remain GPL-3.0-or-later and retain their upstream copyright history through the repository history and this provenance notice.
