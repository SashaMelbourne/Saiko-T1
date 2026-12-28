# SPDX-License-Identifier: GPL-2.0-or-later
"""KRunner activation for the installed, source-independent profile worker."""
import os
import re
import subprocess
import sys
import tempfile

UNIT = "plasma-krunner.service"


def paths(data, config):
    qml = data / "saiko-t1/runner/qml"
    drop = config / "systemd/user" / (UNIT + ".d") / "65-saiko-t1-search.conf"
    path = str(qml).replace("%", "%%").replace("\\", "\\\\").replace('"', '\\"')
    contents = f'[Service]\nEnvironment="QML_IMPORT_PATH={path}"\n'
    if "SAIKOT1_NIX_TOOLS" in os.environ:
        # NixOS loads QML2_IMPORT_PATH ahead of the wrapped Plasma modules.
        contents += f'Environment="QML2_IMPORT_PATH={path}"\n'
    return qml, drop, contents


def owned(drop, contents):
    # Also recognizes the previous standalone installer, without claiming
    # another drop-in, the user's krunnerrc or other systemd environment.
    return not drop.is_symlink() and drop.is_file() and drop.read_bytes() == contents.encode()


def reload_unit():
    subprocess.run(["systemctl", "--user", "daemon-reload"], check=True)
    subprocess.run(["systemctl", "--user", "try-restart", UNIT], check=True)


def sync(data, config, enabled):
    """Called under profile.lock, including on an upgrade of an active theme."""
    qml, drop, contents = paths(data, config)
    managed = owned(drop, contents)
    if not managed and (drop.exists() or drop.is_symlink()):
        # This worker also runs independently of the desktop settings service.
        locale = os.getenv("LC_ALL") or os.getenv("LC_MESSAGES") or os.getenv("LANG") or "C"
        message = ("Пользовательские настройки KRunner сохранены"
                   if re.match(r"^ru(?:[_.@-]|$)", locale, re.I) else "Keeping custom KRunner override")
        print(f"{message}: {drop}", file=sys.stderr)
        return
    ready = not qml.is_symlink() and (qml / ".saikot1").is_file()
    wanted = enabled and ready
    pending = qml.parent / ".reload"
    if wanted == managed and not pending.exists():
        return
    # Keep a retry flag if a running systemd transaction interrupts the reload.
    pending.parent.mkdir(parents=True, exist_ok=True)
    pending.touch()
    if wanted and not managed:
        drop.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=drop.parent, delete=False) as tmp:
            tmp.write(contents.encode())
        try:
            os.link(tmp.name, drop)  # never replace a concurrent user edit
        finally:
            os.unlink(tmp.name)
    elif managed and not wanted:
        drop.unlink()
    reload_unit()
    pending.unlink(missing_ok=True)
