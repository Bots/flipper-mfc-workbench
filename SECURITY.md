# Security policy

## Intended use

MFC Workbench is for credentials and readers the operator owns or has explicit permission to test. Do not use it to obtain access to property, systems, or services without authorization.

## Reporting a vulnerability

Open a private GitHub security advisory for vulnerabilities that could:

- corrupt Flipper storage,
- execute unintended desktop commands,
- leak nonce logs or recovered keys,
- bypass the app's explicit workflow boundaries, or
- cause unsafe NFC behavior.

Do not attach real production credential dumps, nonce logs, or recovered keys. Reproduce with synthetic fixtures where possible.

## Sensitive artifacts

Never commit `.nfc`, `.mfkey32.log`, `.nested.log`, or key dictionary files from real deployments. The repository ignores common build output, but operators are responsible for keeping captures outside source control.
