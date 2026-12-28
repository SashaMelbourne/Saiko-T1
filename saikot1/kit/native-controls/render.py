"""Render the Saiko T1 sample with native Plasma controls in a temporary profile."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parent.parent
ROOT = SOURCE.parent
tokens = json.loads((SOURCE / "tokens.json").read_text())
target = HERE.parent / "examples/controls.png"
target.parent.mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(prefix="saikot1-kit-") as work:
    base = Path(work)
    env = dict(os.environ, HOME=work, XDG_CACHE_HOME=str(base / "cache"),
               XDG_CONFIG_HOME=str(base / "config"), XDG_DATA_HOME=str(base / "data"),
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={work}/no-bus",
               QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde",
               QT_QUICK_BACKEND="software", QT_SCALE_FACTOR="1.25")
    for folder in ("config", "cache", "data/plasma/desktoptheme", "icons"):
        (base / folder).mkdir(parents=True)
    for folder in (tokens["shell"], "org.saiko.paneltype", "org.saiko.t1.dark"):
        shutil.copytree(ROOT / folder, base / folder)
    shutil.copytree(SOURCE, base / "saikot1", ignore=shutil.ignore_patterns("kit", "audit", "__pycache__"))
    subprocess.run([sys.executable, "-B", "saikot1/build.py"], cwd=base, env=env, check=True)
    (base / "data/plasma/desktoptheme" / tokens["shell"]).symlink_to(base / tokens["shell"])
    (base / "config/plasmarc").write_text(f"[Theme]\nname={tokens['shell']}\n")
    shutil.copyfile(base / "SaikoT1Dark.colors", base / "config/kdeglobals")
    (base / "private").symlink_to("/usr/lib/qt6/qml/org/kde/plasma/components/private")
    for name in ("documents", "pictures", "download", "music"):
        image = f"folder-{name}.png"
        shutil.copyfile(ROOT / tokens["icons"] / "32x32/places" / image, base / "icons" / image)
    shutil.copyfile(HERE / "page.qml", base / "page.qml")
    subprocess.run(["qml6", "--quit-after", "2500", "page.qml"], cwd=base, env=env,
                   check=True, timeout=8)
    shutil.copyfile(base / "controls.png", target)
print(target)
