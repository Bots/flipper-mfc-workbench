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

## Current integration boundary

Version 0.1 uses Flipper's deferred loader queue:

- Stock `NFC` app for source read, reader capture, and final verification
- `/ext/apps/NFC/mfkey.fap` for on-device recovery
- MFC Workbench is queued after either app and resumes automatically

The dashboard inspects these official file contracts:

- `/ext/nfc/.mfkey32.log`
- `/ext/nfc/.nested.log`
- `/ext/nfc/assets/mf_classic_dict_user.nfc`
- Saved `.nfc` files under `/ext/nfc`

## Desktop handoff

`desktop/mfcw.py` constructs an argument vector for `mfkey_desktop_cli --auto`. It does not invoke a shell, download binaries, or silently accept upstream legal terms. The upstream CLI uses the Flipper RPC storage protocol to download nonce logs and upload recovered dictionaries.

## Planned direct integrations

The next slices replace stock-app navigation while preserving the same file formats:

1. Direct protocol scan and explicit MIFARE Classic classification.
2. In-app source read with sector coverage reporting.
3. In-app MIFARE Classic listener using `MfClassicListenerEventTypeAuthContextPartCollected`.
4. Local logger compatible with the official `.mfkey32.log` format.
5. Embedded MFKey recovery as a separately attributed GPL module.
6. Verification based on actual sector/key coverage rather than file presence.

Keeping these as vertical slices allows each NFC hardware path to be verified on a real Flipper and reader before the next one lands.

## Trust and safety model

- The authorization reminder is explicit and cannot be confused with permission from the credential owner.
- No cloud service receives nonce logs or recovered keys.
- Desktop processing is local and explicit.
- No solver binary is downloaded or executed without the user installing it or supplying its exact path.
- The app does not attempt to bypass DESFire or Seos cryptography.
