"""Shared application fixtures and base class for Siters GUI tests."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
import time
import unittest
from pathlib import Path
from typing import cast, override

from .accessibility import AccessibilityMixin
from .dogtail_env import Node, config, root, run
from .x11 import X11InputMixin

type JsonValue = (
    None | bool | int | float | str | list[JsonValue] | dict[str, JsonValue]
)

PROJECT_ROOT = Path(__file__).resolve().parents[2]


class SitersGUITestCase(unittest.TestCase, AccessibilityMixin, X11InputMixin):
    """Base test case with isolated config and application lifecycle handling."""

    app: subprocess.Popen[bytes] | None = None
    siters_binary: str = "siters"
    temp_config_dir: str | None = None

    @classmethod
    @override
    def setUpClass(cls):
        config.config.debug_file = "/tmp/"
        config.config.debug_searching = False

        build_binary = PROJECT_ROOT / "build" / "siters"
        cls.siters_binary = str(build_binary) if build_binary.exists() else "siters"

        cls.temp_config_dir = tempfile.mkdtemp(prefix="siters_test_")
        os.environ["SITERS_CONFIG_DIR"] = cls.temp_config_dir

    @classmethod
    @override
    def tearDownClass(cls):
        if "SITERS_CONFIG_DIR" in os.environ:
            del os.environ["SITERS_CONFIG_DIR"]
        if cls.temp_config_dir:
            shutil.rmtree(cls.temp_config_dir, ignore_errors=True)
            cls.temp_config_dir = None

    @override
    def setUp(self):
        if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
            self.skipTest(
                "No display server (DISPLAY or WAYLAND_DISPLAY) available. "
                "To run GUI tests, use xvfb-run with the GUI test runner."
            )

        try:
            self.app = run(self.siters_binary, timeout=5, dumb=True)
            time.sleep(0.5)
        except Exception as e:
            self.skipTest(f"Could not start Siters application: {e}")

    @override
    def tearDown(self):
        if self.app:
            try:
                self._stop_app()
                time.sleep(0.5)
            except Exception:
                pass

    def _stop_app(self) -> None:
        if self.app and self.app.poll() is None:
            self.app.kill()
            self.app.wait(timeout=2)

    def _restart_app(self) -> None:
        if self.app:
            self._stop_app()
            time.sleep(0.5)
        self.app = run(self.siters_binary, timeout=5, dumb=True)

    def _write_json_config(
        self,
        last_open_session: str,
        session_names: list[str],
        config_dir: str,
    ) -> None:
        config_file = os.path.join(config_dir, "siters.json")
        config_data = cast(
            dict[str, JsonValue],
            {
                "window": {
                    "width": 1000,
                    "height": 800,
                    "x": 0,
                    "y": 0,
                    "maximized": False,
                },
                "sessions": {
                    "names": session_names,
                    "last_open_session": last_open_session,
                    "data": {},
                },
            },
        )
        sessions_section = cast(
            dict[str, JsonValue], config_data["sessions"]
        )
        data_section = cast(dict[str, JsonValue], sessions_section["data"])
        for name in session_names:
            data_section[name] = {
                "documents": [],
                "helper_documents": [],
                "last_read_document": "",
                "page_color": "#FFFFFF",
                "last_read_help_document": "",
                "helper_page_color": "#FFFFFF",
            }

        with open(config_file, "w") as config_file_handle:
            json.dump(config_data, config_file_handle, indent=2)

    def _reset_config(self) -> str:
        """Clear and recreate this test class's isolated application config."""
        if not self.temp_config_dir:
            raise RuntimeError("GUI test config directory was not initialized")
        config_path = Path(self.temp_config_dir) / "siters"
        if config_path.exists():
            shutil.rmtree(config_path)
        config_path.mkdir(parents=True)
        return str(config_path)


__all__ = [
    "JsonValue",
    "Node",
    "PROJECT_ROOT",
    "SitersGUITestCase",
    "config",
    "root",
    "run",
]
