"""X11/XTEST helpers for driving modal GTK file chooser dialogs."""

from __future__ import annotations

import subprocess
import time


class X11InputMixin:
    """Input helpers used when the modal file chooser blocks the AT-SPI tree."""

    def _open_dialog_present(self) -> bool:
        """Return whether an 'Open PDF' dialog is present in the X window tree."""
        try:
            result = subprocess.run(
                ["xwininfo", "-root", "-tree"],
                capture_output=True,
                text=True,
                timeout=5,
                check=False,
            )
        except Exception:
            return False
        return '"Open PDF"' in (result.stdout or "")

    def _press_ctrl_l(self) -> None:
        """Press Ctrl+L in the currently focused X window."""
        try:
            from Xlib import XK as _XK
            from Xlib import X as _XD
            from Xlib import display as _disp

            dpy = _disp.Display()
            ctrl = dpy.keysym_to_keycode(_XK.XK_Control_L)
            l_key = dpy.keysym_to_keycode(ord("l"))
            dpy.xtest_fake_input(_XD.KeyPress, ctrl)
            dpy.xtest_fake_input(_XD.KeyPress, l_key)
            dpy.xtest_fake_input(_XD.KeyRelease, l_key)
            dpy.xtest_fake_input(_XD.KeyRelease, ctrl)
            dpy.sync()
        except Exception:
            pass

    def _press_return(self) -> None:
        """Press Enter in the currently focused X window."""
        try:
            from Xlib import XK as _XK
            from Xlib import X as _XD
            from Xlib import display as _disp

            dpy = _disp.Display()
            enter = dpy.keysym_to_keycode(_XK.XK_Return)
            dpy.xtest_fake_input(_XD.KeyPress, enter)
            dpy.xtest_fake_input(_XD.KeyRelease, enter)
            dpy.sync()
        except Exception:
            pass

    def _type_chars(self, text: str) -> None:
        """Type text into the focused X window with XTEST key events."""
        shift_pairs = {
            "_": "-",
            "~": "`",
            "!": "1",
            "@": "2",
            "#": "3",
            "$": "4",
            "%": "5",
            "^": "6",
            "&": "7",
            "*": "8",
            "(": "9",
            ")": "0",
            "{": "[",
            "}": "]",
            "|": "\\",
            ":": ";",
            '"': "'",
            "<": ",",
            ">": ".",
            "?": "/",
            "+": "=",
        }
        try:
            from Xlib import XK as _XK
            from Xlib import X as _XD
            from Xlib import display as _disp

            dpy = _disp.Display()
            shift = dpy.keysym_to_keycode(_XK.XK_Shift_L)
            for char in text:
                if char.isalpha():
                    base = ord(char) if char.islower() else ord(char.lower())
                    with_shift = char.isupper()
                elif char in shift_pairs:
                    base = ord(shift_pairs[char])
                    with_shift = True
                else:
                    base = ord(char)
                    with_shift = False
                keycode = dpy.keysym_to_keycode(base)
                if not keycode:
                    continue
                if with_shift:
                    dpy.xtest_fake_input(_XD.KeyPress, shift)
                dpy.xtest_fake_input(_XD.KeyPress, keycode)
                dpy.xtest_fake_input(_XD.KeyRelease, keycode)
                if with_shift:
                    dpy.xtest_fake_input(_XD.KeyRelease, shift)
                dpy.sync()
                time.sleep(0.01)
        except Exception:
            pass

    def _drive_open_dialog(self, pdf_path: str) -> None:
        """Focus the modal dialog and enter a path through its location bar."""
        try:
            subprocess.run(["wmctrl", "-a", "Open PDF"], timeout=5, check=False)
        except Exception:
            pass
        time.sleep(0.3)
        self._press_ctrl_l()
        time.sleep(0.2)
        self._type_chars(pdf_path)
        time.sleep(0.2)
        self._press_return()
