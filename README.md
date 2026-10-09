# MFC Workbench

A guided Flipper Zero workflow for authorized recovery and duplication of MIFARE Classic credentials, including compatible Schlage 13.56 MHz MIFARE Classic fobs.

MFC Workbench keeps the process in one place:

1. Read and save the source fob.
2. Capture authentication nonce pairs from an authorized reader.
3. Recover sector keys inside MFC Workbench or optionally hand the job to a desktop computer.
4. Re-read the fob with the recovered dictionary and verify that every sector is available.
5. Use the saved NFC file with the standard Flipper NFC app for emulation or an authorized transfer to compatible media.

## Important compatibility note

"Schlage" is the credential brand, not the radio protocol. This project targets Schlage credentials that identify as MIFARE Classic 1K/4K. It does not claim support for Schlage DESFire, Seos, 125 kHz proximity credentials, mobile credentials, or every Schlage product.

## Current state

The current development build includes:

- A buildable Flipper Zero FAP with an authorization gate and step-by-step menu.
- Direct on-device NFC protocol scanning rejects non-MIFARE-Classic credentials before recovery.
- Direct in-app source-card polling uses the Flipper key dictionaries, reports sector/key coverage, and saves `/ext/nfc/MFC_<UID>.nfc` without launching the stock NFC app.
- Direct in-app reader nonce capture writes MFKey32-compatible authentication pairs without launching the stock NFC app.
- Embedded on-device Crypto-1/MFKey recovery runs on a cancellable worker and updates the user dictionary without launching another FAP.
- Artifact detection for saved NFC files, `.mfkey32.log`/`.nested.log`, and the user key dictionary.
- Semantic verification marks the workflow complete only when a saved MIFARE Classic image contains every sector.
- An optional tested desktop handoff wrapper for `mfkey_desktop_cli --auto`.
- Host tests for workflow ordering, capture completion, filenames, recovery status, and desktop command construction.

All required workflow stages now execute inside MFC Workbench. The desktop solver remains an optional accelerator/interoperability path, not a required application dependency.

## Build

Requirements: `uv` or Python 3.8+ with `ufbt` installed.

    uvx --python 3.12 ufbt

The FAP is written to:

    dist/mfc_workbench.fap

Install it under `apps/NFC/` on the Flipper SD card. No separate NFC or MFKey application is required for the workflow.

## Test

    make test
    uvx --python 3.12 ufbt

## Desktop handoff

Install a verified release of `mfkey_desktop_cli`, connect the Flipper over USB, close qFlipper, and run:

    python3 desktop/mfcw.py auto

If the solver is not on `PATH`:

    python3 desktop/mfcw.py auto --solver /path/to/mfkey_desktop_cli

Optional flags:

    --port /dev/ttyACM0
    --out captures
    --accept-disclaimer

The wrapper executes the solver directly without a shell. The upstream solver pulls nonce logs, performs recovery, and uploads merged dictionaries back to `/ext/nfc/assets/`.

## Design

See `docs/architecture.md` for the state machine, file contracts, and planned direct integrations.

## Responsible use

Use this software only with credentials and readers you own or are explicitly authorized to test. It is intended for interoperability, migration, backup, education, and authorized security research. Access-control policy and local law still apply.

## Credits

- Flipper Devices for the firmware, NFC stack, uFBT, and MFKey documentation.
- noproto and contributors for the MFKey Flipper app.
- phntm-lab and contributors for `mfkey_desktop_cli`.
- RfidResearchGroup/Proxmark3 contributors for the underlying public Crypto-1 research.

## License

GPL-3.0-or-later.
