"""Render native Breeze decoration samples in a disposable, offline KConfig home."""
import configparser
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from windows import apply_palette, window_settings


def config():
    result = configparser.ConfigParser(interpolation=None)
    result.optionxform = str
    return result


def preview(out, tokens):
    with tempfile.TemporaryDirectory(prefix="saikot1-preview-") as directory:
        root = Path(directory)
        env = os.environ.copy()
        for key in ("CONFIG_HOME", "CACHE_HOME", "STATE_HOME", "DATA_HOME"):
            location = root/key
            location.mkdir()
            env["XDG_"+key] = str(location)
        env.update(QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde",
                   QT_QUICK_BACKEND="software", QT_SCALE_FACTOR="1.25",
                   DBUS_SESSION_BUS_ADDRESS="unix:path="+str(root/"no-bus"))
        files = {"kdeglobals": config(), "breezerc": config(), "kwinrc": config()}
        theme = files["kdeglobals"]
        theme.read(HERE.parent.parent/"SaikoT1Dark.colors")
        apply_palette(theme, tokens)
        theme["KDE"] = {"widgetStyle": "Breeze"}
        theme["Icons"] = {"Theme": tokens["icons"]}
        fonts = tokens["type"]["label"] + ",10,-1,5,{},0,0,0,0,0,0,0,0,0,0,1,,0,0"
        theme["General"]["font"] = fonts.format(400)
        theme["WM"]["activeFont"] = fonts.format(600)
        for (filename, group, key), value in window_settings(tokens).items():
            layer = files[filename]
            if not layer.has_section(group):
                layer.add_section(group)
            layer[group][key] = value
        for filename, layer in files.items():
            with (root/"CONFIG_HOME"/filename).open("w") as stream:
                layer.write(stream, space_around_delimiters=False)
        borders = ("None", "NoSides", "Tiny", "Normal", "Large", "VeryLarge",
                   "Huge", "VeryHuge", "Oversized")
        border = files["kwinrc"]["org.kde.kdecoration2"]["BorderSize"]
        subprocess.run(["qml6", "--quit-after", "2000", HERE/"preview.qml",
                        "--", str(borders.index(border))],
                       cwd=root, env=env, check=True, timeout=6)
        shutil.copyfile(root/"windows.png", out)


if __name__ == "__main__":
    preview(Path(sys.argv[1]), json.loads((HERE.parent/"tokens.json").read_text()))
