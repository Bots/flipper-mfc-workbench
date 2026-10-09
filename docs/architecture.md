# Architecture

## Scope

MFC Workbench targets MIFARE Classic 1K/4K credentials. A Schlage logo alone is not enough to establish compatibility; the app must identify the credential protocol before offering recovery steps.

## Workflow state machine

The pure C state machine in `src/workflow_state.c` orders six states:

1. Authorization confirmation
2. Source card read and protocol identification
3. Reader nonce capture
4. Sector-key recovery
5. Full re-read using the recovered dictionary
6. Completion

An unsupported-card state prevents a DESFire, Seos, or unrelated NFC credential from being treated as MIFARE Classic.

## In-process integration boundary

Version 0.5 performs the required workflow inside one installed FAP:

- `NfcScanner` classifies the source credential.
- `NfcPoller` reads MIFARE Classic sectors with the user or system dictionary and saves `MFC_<UID>.nfc`.
- `NfcListener` collects reader authentication pairs and the local logger appends the official `.mfkey32.log` format.
- The embedded Crypto-1 recovery worker parses nonce logs, recovers keys, and updates `mf_classic_dict_user.nfc`.
- Verification semantically loads saved NFC files and requires `mf_classic_is_card_read()` before reporting completion.

The embedded nonce parser is packaged as a hidden `.fal` asset for memory management; it is part of the Workbench package and is not a separately installed or launched application.

The dashboard inspects these official file contracts:

- `/ext/nfc/.mfkey32.log`
- `/ext/nfc/.nested.log`
- `/ext/nfc/assets/mf_classic_dict_user.nfc`
- Saved `.nfc` files under `/ext/nfc`

## Desktop handoff

`desktop/mfcw.py` constructs an argument vector for `mfkey_desktop_cli --auto`. It does not invoke a shell, download binaries, or silently accept upstream legal terms. The upstream CLI uses the Flipper RPC storage protocol to download nonce logs and upload recovered dictionaries.

## Implemented vertical slices

1. Direct protocol scan and explicit MIFARE Classic classification.
2. In-app source read with sector/key coverage reporting and NFC-file saving.
3. In-app MIFARE Classic listener using `MfClassicListenerEventTypeAuthContextPartCollected`.
4. Local logger compatible with the official `.mfkey32.log` format.
5. Embedded, separately attributed GPL recovery engine with progress and cancellation.
6. Verification based on actual full-sector coverage rather than file presence.

Each NFC hardware path is independently testable. Desktop recovery remains optional for acceleration and interoperability.

## Trust and safety model

- The authorization reminder is explicit and cannot be confused with permission from the credential owner.
- No cloud service receives nonce logs or recovered keys.
- Desktop processing is local and explicit.
- No solver binary is downloaded or executed without the user installing it or supplying its exact path.
- The app does not attempt to bypass DESFire or Seos cryptography.
