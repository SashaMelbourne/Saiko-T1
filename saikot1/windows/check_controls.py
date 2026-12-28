"""Test native scrollbars, focus, dropdowns and spin steps offscreen."""
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

import widgets

HERE = Path(__file__).resolve().parent


def check():
    libexec = Path(subprocess.check_output(
        ["pkg-config", "--variable=libexecdir", "Qt6Core"], text=True).strip())
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "Qt6Widgets", "Qt6Quick", "Qt6Test"], text=True))
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        env = dict(PATH=os.environ["PATH"], HOME=tmp, XDG_RUNTIME_DIR=tmp, LANG="C.UTF-8",
                   QT_FORCE_STDERR_LOGGING="1",
                   XDG_CURRENT_DESKTOP="KDE", KDE_SESSION_VERSION="6",
                   QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                   QT_PLUGIN_PATH=str(folder/"qt"), LIBGL_ALWAYS_SOFTWARE="1",
                   DBUS_SESSION_BUS_ADDRESS="unix:path=/no-session",
                   DBUS_SYSTEM_BUS_ADDRESS="unix:path=/no-system")
        source = HERE/"check_controls.cpp"
        subprocess.run([libexec/"moc", source, "-o", folder/"check_controls.moc"], check=True)
        subprocess.run(["g++", "-std=c++20", "-fPIC", "-I"+tmp, source,
                        "-o", folder/"check", *flags], check=True)
        for directory, key in [(HERE.parent, widgets.KEY), (HERE.parent/"light", widgets.KEY+"Light")]:
            tokens = json.loads((directory/"tokens.json").read_text())
            widgets.compile_style(tokens, folder/"qt/styles"/(key+".so"), key)
            subprocess.run([folder/"check", key, "konsole"], env=env, cwd=folder, timeout=15, check=True)
            subprocess.run([folder/"check", key], env=env, cwd=folder, timeout=15, check=True)
            for scale in ("1", "1.25", "1.5", "2"):
                subprocess.run([folder/"check", key, "saikot1-glass-test"],
                               env=dict(env, QT_SCALE_FACTOR=scale), cwd=folder, timeout=15, check=True)
            print(key, "100%, 125%, 150%, 200% OK, scrollbars also at 175%")


if __name__ == "__main__":
    check()
