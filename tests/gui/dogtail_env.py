"""Shared Dogtail imports and logging configuration."""

from __future__ import annotations

import logging
import sys

try:
    from dogtail import config
    from dogtail.tree import Node, root
    from dogtail.utils import run
except ImportError as e:
    print("Error: Dogtail is not installed.")
    print("Install it with: pip install dogtail python3-pyatspi")
    print(f"Import error details: {e}")
    sys.exit(1)

logging.getLogger("dogtail").setLevel(logging.CRITICAL)
logging.getLogger("dogtail.accessible_object").setLevel(logging.CRITICAL)
logging.disable(logging.INFO)

__all__ = ["Node", "config", "root", "run"]
