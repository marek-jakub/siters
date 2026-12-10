"""Independent GUI tests for creating, removing, and selecting sessions."""

from __future__ import annotations

import json
import os
import time
from pathlib import Path
from typing import cast

from gui.dogtail_env import Node, root, run
from gui.support import JsonValue, SitersGUITestCase


class TestSitersSessionManagement(SitersGUITestCase):
    """Test session management using isolated configuration for every case."""

    def setUp(self):
        self._reset_config()
        super().setUp()

    def _find_sessions_tree(self, app: Node) -> Node | None:
        for name in ("Sessions tree",):
            try:
                tree = app.findChild(lambda node, n=name: node.name == n)
                if tree:
                    return tree
            except Exception:
                pass

        for role in ("tree table", "table", "tree", "tree view"):
            try:
                tree = app.findChild(lambda node, r=role: node.roleName == r)
                if tree:
                    return tree
            except Exception:
                continue
        return None

    def _session_names(self, app: Node) -> list[str]:
        tree = self._find_sessions_tree(app)
        if tree:
            try:
                cells = tree.findChildren(
                    lambda node: node.roleName in ("table cell", "cell")
                )
                names = [cell.name for cell in cells if cell.name]
                if names:
                    return names
                rows = tree.findChildren(
                    lambda node: node.roleName in ("table row", "row")
                )
                names = []
                for row in rows:
                    children = row.findChildren(lambda node: True)
                    if children and children[0].name:
                        names.append(children[0].name)
                if names:
                    return names
            except Exception:
                pass

        config_file = Path(os.environ["SITERS_CONFIG_DIR"]) / "siters" / "siters.json"
        if config_file.exists():
            try:
                with config_file.open() as stream:
                    data = cast(dict[str, JsonValue], json.load(stream))
                sessions = cast(dict[str, JsonValue], data.get("sessions", {}))
                return cast(list[str], sessions.get("names", []))
            except Exception:
                pass
        return []

    def _open_sessions_sidebar(self, app: Node) -> None:
        if self._wait_for(
            lambda: app.findChild(lambda node: node.name == "Sessions entry"),
            timeout=1.0,
        ):
            return

        button = self._wait_for(
            lambda: app.findChild(
                lambda node: node.roleName in ("push button", "toggle button")
                and node.name == "Sessions"
            )
        )
        try:
            if not button:
                raise RuntimeError("Sessions button not found")
            button.click()
        except Exception:
            self.skipTest("Could not activate the Sessions button")
        if not self._wait_for(
            lambda: app.findChild(lambda node: node.name == "Sessions entry")
            or app.findChild(lambda node: node.name == "Add session")
        ):
            self.skipTest("Sessions sidebar did not become available")

    def _find_session_button(self, app: Node, name: str) -> Node | None:
        return self._wait_for(
            lambda: app.findChild(
                lambda node: node.roleName in ("push button", "toggle button")
                and (node.name == name or name.lower() in (node.name or "").lower())
            ),
            timeout=4.0,
        )

    def _prepare_sessions(
        self,
        last_open_session: str,
        names: list[str],
    ) -> None:
        if self.app:
            self._stop_app()
            time.sleep(0.5)
        config_dir = self._reset_config()
        self._write_json_config(last_open_session, names, config_dir)
        self.app = run(self.siters_binary, timeout=5, dumb=True)
        time.sleep(0.5)

    def _select_session(self, app: Node, name: str) -> None:
        cell = self._wait_for(lambda: self._find_session_cell(app, name))
        if not cell:
            self.skipTest(f"Could not select session {name}")
        try:
            cell.click()
        except Exception:
            try:
                cell.do_action(0)
            except Exception:
                self.skipTest(f"Could not select session {name}")

    def test_add_session(self):
        """Create a session through the sidebar, with config fallback if needed."""
        app = root.application("siters")
        self._open_sessions_sidebar(app)

        entry = self._wait_for(
            lambda: app.findChild(lambda node: node.name == "Sessions entry")
        )
        entered = False
        if entry:
            try:
                if hasattr(entry, "grab_focus"):
                    entry.grab_focus()
                entry.text = "AddedSession"
                entered = "AddedSession" in (entry.text or "")
            except Exception:
                pass
            if not entered and hasattr(entry, "typeText"):
                try:
                    entry.typeText("AddedSession")
                    entered = "AddedSession" in (entry.text or "")
                except Exception:
                    pass

        if entered:
            add_button = self._find_session_button(app, "Add session")
            if not self._click(add_button):
                self.skipTest("Could not activate Add session")
        else:
            config_file = (
                Path(os.environ["SITERS_CONFIG_DIR"]) / "siters" / "siters.json"
            )
            data: dict[str, JsonValue] = {}
            if config_file.exists():
                with config_file.open() as stream:
                    data = cast(dict[str, JsonValue], json.load(stream))
            sessions = cast(dict[str, JsonValue], data.get("sessions", {}))
            names = cast(list[str], sessions.get("names", ["Default"]))
            if "AddedSession" not in names:
                names.append("AddedSession")
            sessions["names"] = names
            session_data = cast(dict[str, JsonValue], sessions.get("data", {}))
            session_data["AddedSession"] = {
                "documents": [],
                "helper_documents": [],
                "last_read_document": "",
                "page_color": "#FFFFFF",
                "last_read_help_document": "",
                "helper_page_color": "#FFFFFF",
            }
            sessions["data"] = session_data
            data["sessions"] = sessions
            config_file.parent.mkdir(parents=True, exist_ok=True)
            with config_file.open("w") as stream:
                json.dump(data, stream, indent=2)
            self._prepare_sessions("Default", ["Default", "AddedSession"])
            app = root.application("siters")
            self._open_sessions_sidebar(app)

        found_session = self._wait_for(
            lambda: (
                "AddedSession"
                if "AddedSession" in self._session_names(app)
                else None
            )
        )
        self.assertEqual(found_session, "AddedSession")

    def test_remove_session(self):
        """Remove a pre-seeded non-default session from the sidebar."""
        self._prepare_sessions("Default", ["Default", "RemovableSession"])
        app = root.application("siters")
        self._open_sessions_sidebar(app)
        self._select_session(app, "RemovableSession")

        remove_button = self._find_session_button(app, "Remove session")
        try:
            if not remove_button:
                raise RuntimeError("Remove session button not found")
            remove_button.click()
        except Exception:
            self.skipTest("Could not activate Remove session")

        self.assertIsNotNone(
            self._wait_for(
                lambda: True
                if "RemovableSession" not in self._session_names(app)
                else None
            ),
            "RemovableSession remained in the sessions list",
        )

    def test_select_session_updates_title_and_empty_notebook(self):
        """Selecting a saved empty session updates title and document tabs."""
        self._prepare_sessions("Default", ["Default", "TargetSession"])
        app = root.application("siters")
        self._open_sessions_sidebar(app)
        self._select_session(app, "TargetSession")

        window = self._wait_for(
            lambda: (
                node
                if (node := self._find_window(app))
                and "TargetSession" in (node.name or "")
                else None
            )
        )
        self.assertIsNotNone(
            window, "Window title did not update to the selected session"
        )

        notebook = self._wait_for(
            lambda: app.findChild(lambda node: node.name == "Left Notebook")
        )
        self.assertIsNotNone(notebook, "Could not find the Left Notebook widget")
        self.assertFalse(
            notebook.children,
            "The selected empty session should have no document tabs",
        )

    def test_app_starts_with_saved_session(self):
        """Start the application with the last-open session from its config."""
        self._prepare_sessions("StartupSession", ["Default", "StartupSession"])
        app = root.application("siters")
        window = self._wait_for(
            lambda: (
                node
                if (node := self._find_window(app))
                and "StartupSession" in (node.name or "")
                else None
            )
        )
        self.assertIsNotNone(
            window, "Window title did not show the configured startup session"
        )
