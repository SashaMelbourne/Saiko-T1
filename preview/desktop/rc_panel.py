# SPDX-License-Identifier: GPL-2.0-or-later
"""Fail open to Plasma, verify the entire release before loading native Left."""
from pathlib import Path
import hashlib
import json
import os
import stat

# SHA-256 of sorted release paths (UTF-8, LF separator, no final LF).
# Independent of both the generated manifest and the transaction receipt.
PATH_SET = "c5a3c107632b018e473b368468e2771c4985bf395c3a78fa499cb1c3b12cbc1f"



def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def verified(data):
    home = Path.home()
    state = home / ".local/state/saiko-t1-desktop/rc1.json"
    panel = data / "plasma/plasmoids/org.saiko.paneltype/contents/ui"
    left = panel / "SaikoLeft"
    manifest = left / "Native/left.json"
    try:
        if (home / ".config/saiko-t1/left-recovery").exists():
            return False
        for path,mode in ((state,0o600),(manifest,0o644)):
            st=path.lstat()
            if not stat.S_ISREG(st.st_mode) or st.st_nlink!=1 or stat.S_IMODE(st.st_mode)!=mode:
                return False
            if path.resolve(strict=True) != path or path.stat().st_uid != os.getuid():
                return False
        receipt = json.loads(state.read_bytes())
        if receipt["phase"] != "ready" or receipt["version"] != "2.0.0-rc.1":
            return False
        files = json.loads(manifest.read_bytes())
        if not isinstance(files, dict) or not files:
            return False
        if hashlib.sha256("\n".join(sorted(files)).encode()).hexdigest() != PATH_SET:
            return False
        required = {str((left / n).relative_to(home)) for n in (
            "Host.qml", "ui/ColumnView.qml", "ui/TaskGrid.qml", "Native/libsaikoleft.so",
            "Native/qmldir", "libsaikodevices.so", "ui/NativeClock/GlassClock.qml",
            "ui/NativeClock/ClockDate.qml", "ui/TrayBinding.qml", "ui/ClockBlock.qml")}
        listed = {key: value[0] for key, value in receipt["files"].items()}
        if listed.pop(str(manifest.relative_to(home))) != digest(manifest):
            return False
        if not required.issubset(files) or listed != files:
            return False
        for name, value in files.items():
            path = home / name
            if (not name.startswith(".local/") or ".." in path.parts or path.resolve(strict=True) != path):
                return False
            st = path.stat()
            if (not stat.S_ISREG(st.st_mode) or st.st_uid != os.getuid() or st.st_nlink != 1
                    or stat.S_IMODE(st.st_mode) != receipt["files"][name][1] or digest(path) != value):
                return False
        import optics
        return optics.managed(home, data)
    except (OSError, ValueError, RuntimeError, TypeError, IndexError, KeyError, AttributeError):
        return False
