import os
import pathlib
import tempfile
import unittest
from unittest import mock

from desktop.mfcw import DesktopHandoffError, build_auto_command


class BuildAutoCommandTests(unittest.TestCase):
    def test_uses_explicit_solver_path(self) -> None:
        command = build_auto_command("/opt/mfkey_desktop_cli", port=None, output_dir=None)
        self.assertEqual(command, ["/opt/mfkey_desktop_cli", "--auto"])

    def test_passes_port_and_output_directory(self) -> None:
        command = build_auto_command(
            "/opt/mfkey_desktop_cli", port="/dev/ttyACM0", output_dir="captures"
        )
        self.assertEqual(
            command,
            [
                "/opt/mfkey_desktop_cli",
                "--auto",
                "--port",
                "/dev/ttyACM0",
                "--out",
                "captures",
            ],
        )

    def test_finds_solver_on_path(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            executable = pathlib.Path(directory, "mfkey_desktop_cli")
            executable.write_text("#!/bin/sh\n")
            executable.chmod(0o755)
            with mock.patch.dict(os.environ, {"PATH": directory}):
                command = build_auto_command(None, port=None, output_dir=None)
        self.assertEqual(command[0], str(executable))

    def test_reports_missing_solver(self) -> None:
        with mock.patch.dict(os.environ, {"PATH": ""}):
            with self.assertRaises(DesktopHandoffError):
                build_auto_command(None, port=None, output_dir=None)


if __name__ == "__main__":
    unittest.main()
