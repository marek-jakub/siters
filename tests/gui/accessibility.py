"""Reusable accessibility-tree polling and interaction helpers."""

from __future__ import annotations

import time
from collections.abc import Callable
from typing import TypeVar

from .dogtail_env import Node

T = TypeVar("T")


class AccessibilityMixin:
    """Common AT-SPI lookup and interaction helpers for GUI test cases."""

    def _wait_for(
        self,
        finder: Callable[[], T | None],
        timeout: float = 8.0,
        interval: float = 0.2,
    ) -> T | None:
        """Poll a (possibly raising) finder until it yields a truthy result."""
        end = time.time() + timeout
        while time.time() < end:
            try:
                result = finder()
                if result:
                    return result
            except Exception:
                pass
            time.sleep(interval)
        return None

    def _click(self, node: Node | None) -> bool:
        if node is None:
            return False
        try:
            if hasattr(node, "do_action"):
                node.do_action(0)
            else:
                node.click()
            return True
        except Exception:
            try:
                node.click()
                return True
            except Exception:
                return False

    def _find_window(self, app: Node) -> Node | None:
        try:
            return app.findChild(
                lambda x: x.roleName in ("frame", "window")
                and "Siters" in (x.name or "")
            )
        except Exception:
            return None

    def _find_session_cell(self, app: Node, name: str) -> Node | None:
        for role in ("table cell", "cell"):
            try:
                result = app.findChild(
                    lambda x, r=role: x.roleName == r and x.name == name
                )
                if result:
                    return result
            except Exception:
                continue
        return None

    def _find_tab_label(self, node: Node, subtitle: str) -> Node | None:
        for role in ("label", "page tab", "view"):
            try:
                result = node.findChild(
                    lambda x, r=role: x.roleName == r and subtitle in (x.name or "")
                )
                if result:
                    return result
            except Exception:
                continue
        return None
