#!/usr/bin/env python3
"""Desktop handoff for MFC Workbench.

This wrapper delegates recovery to the open-source mfkey_desktop_cli project.
It never invokes a shell and only operates after an explicit command.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from collections.abc import Sequence


class DesktopHandoffError(RuntimeError):
    """Raised when the desktop recovery handoff cannot be prepared."""


def build_auto_command(
    solver: str | None,
    *,
    port: str | None,
    output_dir: str | None,
    accept_disclaimer: bool = False,
) -> list[str]:
    executable = solver or shutil.which("mfkey_desktop_cli")
    if not executable:
        raise DesktopHandoffError(
            "mfkey_desktop_cli was not found. Install a verified release from "
            "https://github.com/phntm-lab/mfkey_desktop_cli/releases or pass --solver."
        )

    command = [executable, "--auto"]
    if port:
        command.extend(("--port", port))
    if output_dir:
        command.extend(("--out", output_dir))
    if accept_disclaimer:
        command.append("--accept-disclaimer")
    return command


def make_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="mfcw",
        description=(
            "Pull MIFARE Classic nonce logs from a connected Flipper Zero, run "
            "mfkey recovery on this computer, and upload recovered dictionaries."
        ),
    )
    subparsers = parser.add_subparsers(dest="command", required=True)
    auto = subparsers.add_parser("auto", help="run the USB recovery handoff")
    auto.add_argument("--solver", help="path to mfkey_desktop_cli")
    auto.add_argument("--port", help="explicit Flipper serial port")
    auto.add_argument("--out", dest="output_dir", help="directory for local copies")
    auto.add_argument(
        "--accept-disclaimer",
        action="store_true",
        help="accept the upstream solver disclaimer non-interactively",
    )
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    args = make_parser().parse_args(argv)
    if args.command != "auto":
        raise DesktopHandoffError(f"unsupported command: {args.command}")

    try:
        command = build_auto_command(
            args.solver,
            port=args.port,
            output_dir=args.output_dir,
            accept_disclaimer=args.accept_disclaimer,
        )
    except DesktopHandoffError as error:
        print(f"mfcw: {error}", file=sys.stderr)
        return 2

    print("Authorized-use reminder: continue only for credentials and readers you own or may test.")
    return subprocess.run(command, check=False).returncode


if __name__ == "__main__":
    raise SystemExit(main())
