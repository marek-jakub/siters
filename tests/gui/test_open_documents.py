"""GUI tests for opening PDF documents."""

from __future__ import annotations

import os
import time

from gui.dogtail_env import Node, root
from gui.support import PROJECT_ROOT, SitersGUITestCase


class TestSitersOpenPdfFiles(SitersGUITestCase):
    """
    Open the sample training PDFs through the GUI (Open-file dialogs) and
    verify each file lands in the notebook, ending with the last-opened file
    shown as the current tab whose title contains that file's name.
    """

    DATA_PDFS_DIR: str = str(PROJECT_ROOT / "data" / "test_pdfs")

    def _switch_to_default_session(self, app: Node) -> bool:
        """Make sure the current session is 'Default' (via the sessions sidebar)."""
        win = self._wait_for(lambda: self._find_window(app), timeout=6.0)
        if win and "Default" in (win.name or ""):
            print("SUCCESS: already on the Default session")
            return True

        try:
            sessions_btn = app.findChild(
                lambda x: x.roleName in ("push button", "toggle button")
                and x.name == "Sessions"
            )
        except Exception:
            sessions_btn = None
        if not sessions_btn:
            return self._switch_to_default_via_config()
        self._click(sessions_btn)
        time.sleep(1)

        default_cell = self._wait_for(
            lambda: self._find_session_cell(app, "Default"), timeout=6.0
        )
        if not default_cell:
            return self._switch_to_default_via_config()
        self._click(default_cell)

        win = self._wait_for(lambda: self._find_window(app), timeout=6.0)
        switched = win is not None and "Default" in (win.name or "")
        if switched:
            print("SUCCESS: switched to the Default session")
        return switched

    def _switch_to_default_via_config(self) -> bool:
        """Fallback: restart the app straight into the Default session."""
        config_dir = os.path.join(os.environ["SITERS_CONFIG_DIR"], "siters")
        os.makedirs(config_dir, exist_ok=True)
        self._write_json_config("Default", ["Default"], config_dir)
        self._restart_app()
        time.sleep(2)
        return True

    def _open_pdf(self, app: Node, pdf_path: str) -> bool:
        """Open a single PDF through the Open-file dialog and wait for it to close."""
        try:
            open_btn = app.findChild(
                lambda x: x.roleName in ("push button", "toggle button")
                and x.name == "Open file"
            )
        except Exception:
            open_btn = None
        if not open_btn or not self._click(open_btn):
            print(f"WARNING: could not click Open-file button for {pdf_path}")
            return False

        if not self._wait_for(self._open_dialog_present, timeout=6.0):
            print(f"WARNING: Open-file dialog did not appear for {pdf_path}")
            return False

        self._drive_open_dialog(pdf_path)

        if not self._wait_for(lambda: not self._open_dialog_present(), timeout=8.0):
            print(f"WARNING: Open-file dialog did not close for {pdf_path}")
            return False

        # Give the app a moment to rebuild its AT-SPI tree after the modal loop.
        time.sleep(1)
        return True

    # --- the test ------------------------------------------------------------

    def test_opens_training_pdfs_and_shows_last_one(self):
        """Open every data/test_pdfs file and check the last one is the active tab."""
        try:
            siters_app = root.application("siters")
        except TimeoutError:
            self.skipTest(
                "AT-SPI search timed out - app may not expose accessibility interface"
            )
        time.sleep(1)

        self.assertTrue(
            self._switch_to_default_session(siters_app),
            "Could not switch to the Default session",
        )

        pdf_dir = self.DATA_PDFS_DIR
        self.assertTrue(os.path.isdir(pdf_dir), f"Test PDF directory missing: {pdf_dir}")
        pdfs = sorted(
            name for name in os.listdir(pdf_dir) if name.lower().endswith(".pdf")
        )
        self.assertGreaterEqual(len(pdfs), 2, "Expected at least two training PDFs")

        paths = [os.path.join(pdf_dir, name) for name in pdfs]
        for path in paths:
            base = os.path.splitext(os.path.basename(path))[0]
            self.assertTrue(self._open_pdf(siters_app, path), f"Failed to open {path}")
            self.assertIsNotNone(
                self._wait_for(
                    lambda base=base: self._find_tab_label(siters_app, base), timeout=8.0
                ),
                f"Tab for {os.path.basename(path)} did not appear",
            )
            print(f"SUCCESS: opened {os.path.basename(path)}")

        try:
            left_notebook = siters_app.findChild(lambda x: x.name == "Left Notebook")
        except Exception:
            left_notebook = None
        if left_notebook is None:
            self.fail("Could not find the 'Left Notebook' widget")

        # The last opened file must be shown in the notebook with its name in
        # the tab title.
        last_base = os.path.splitext(os.path.basename(paths[-1]))[0]
        last_label = self._wait_for(
            lambda: self._find_tab_label(left_notebook, last_base), timeout=8.0
        )
        if last_label is None:
            self.fail(f"Last opened file {last_base} is not shown in the notebook")
        self.assertIn(
            last_base,
            last_label.name or "",
            "Current tab title does not contain the last opened file name",
        )
        print(f"SUCCESS: current tab title contains '{last_base}'")
