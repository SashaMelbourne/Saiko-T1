"""Reversible pause gate for the current user's Saiko live wallpapers."""
from pathlib import Path
import os
import re
import stat
import tempfile


HELPER = "SaikoT1Playback.qml"
# Loader lets the original scene run even if an optional KDE module or the
# helper itself is unavailable. Neither the wallpaper nor its settings change.
LOADER = (b'Loader { id: saikoT1Gate; visible: false; source: "SaikoT1Playback.qml"; '
          b'readonly property var listener: item } // Saiko T1 playback v1')
GUARD = b"!saikoT1Gate.listener?.paused && ("
DECLARATION = rb"readonly[ \t]+property[ \t]+bool[ \t]+playing[ \t]*:[ \t]*"
# Match only a complete, single-line boolean declaration. In particular leave
# scripts, mutable properties, comments, and multiline expressions alone.
PLAYING = re.compile(rb"^([ \t]*)(" + DECLARATION +
                     rb")([!\w.()&| \t]+[\w)])([ \t]*;?[ \t]*)(\r?)$", re.M)
INSTALLED = re.compile(rb"^[ \t]*" + re.escape(LOADER) + rb"\r?\n([ \t]*" +
                       DECLARATION + rb")" + re.escape(GUARD) +
                       rb"([^\r\n]*)\)([ \t]*;?[ \t]*\r?)$", re.M)


def _insert(source):
    if b"saikoT1Gate" in source:
        return source
    matches = list(PLAYING.finditer(source))
    if len(matches) != 1:
        return source
    match = matches[0]
    indent, declaration, expression, ending, cr = match.groups()
    if expression.count(b"(") != expression.count(b")"):
        return source
    updated = (indent + LOADER + cr + b"\n" + indent + declaration +
               GUARD + expression + b")" + ending + cr)
    return source[:match.start()] + updated + source[match.end():]


def _remove(source):
    # Remove just our wrapper so local customisations and new wallpaper
    # versions are retained. The original expression always remains in place.
    return INSTALLED.sub(rb"\1\2\3", source)


def _write(path, before, content):
    """Atomic replacement. Preserve mode and skip a concurrently edited scene."""
    mode = stat.S_IMODE(path.stat().st_mode) if before is not None else 0o644
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        temp = Path(out.name)
        out.write(content)
    try:
        temp.chmod(mode)
        if before is None:
            os.link(temp, path)  # exclusive creation
        elif not path.is_symlink() and path.read_bytes() == before:
            temp.replace(path)
        else:
            return False
    finally:
        temp.unlink(missing_ok=True)
    return True


def _sync(data, enable):
    root = Path(data) / "plasma" / "wallpapers"
    if root.is_symlink() or root.parent.is_symlink():
        return []
    template = Path(__file__).with_name(HELPER).read_bytes()
    changed = []
    for package in sorted(root.glob("org.saiko.*")):
        ui = package / "contents" / "ui"
        if not ui.is_dir() or any(p.is_symlink() for p in (package, ui.parent, ui)):
            continue
        helper = ui / HELPER
        owned = not helper.is_symlink() and helper.is_file() and helper.read_bytes() == template
        if enable and (helper.is_symlink() or helper.exists() and not owned):
            continue
        updates = []
        needed = False
        for path in sorted(ui.glob("*.qml")):
            if path == helper or path.is_symlink() or not path.is_file():
                continue
            original = path.read_bytes()
            updated = _insert(original) if enable else _remove(original)
            if updated != original:
                updates.append((path, original, updated))
            needed |= LOADER in updated
        dirty = False
        if enable and needed and not owned:
            dirty = _write(helper, None, template)
        for path, before, after in updates:
            if _write(path, before, after):
                dirty = True
            else:
                needed = True
        if not needed and owned:
            helper.unlink()
            dirty = True
        if dirty:
            changed.append(package.name)
    return changed


def install(data):
    """Attach the gate to compatible, already installed user packages."""
    return _sync(data, True)


def restore(data):
    """Leave other plugins, updated files and custom helpers untouched."""
    return _sync(data, False)
