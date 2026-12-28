#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Install the Saiko T1 search row in KRunner's private QML import path."""
import argparse
import json
import os
from copy import deepcopy
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
MODULE = Path("org/kde/plasma/extras")
if not __package__:
    sys.path.insert(0, str(HERE.parent))
from runner import owned, paths, sync
from distribution.language import ui


def plate(source, out, tokens=None):
    """Use the dock silhouette and the same neutral face as a window."""
    source = Path(source)
    if tokens is None:
        tokens = json.loads((HERE.parent / ("light/tokens.json" if "light" in str(source.parent.parent.name) else "tokens.json")).read_text())
    ns = "http://www.w3.org/2000/svg"
    ET.register_namespace("", ns)
    svg = ET.parse(source)
    root = svg.getroot()
    for element in list(root):
        if element.tag != "{%s}g" % ns:
            continue
        name = element.get("id", "")
        if not name.startswith("south-"):
            root.remove(element)
            continue
        key = name[6:]
        element.set("id", key)
        if key.startswith("hint-"):
            side = key.split("-")[1]
            if side in ("left", "right"):
                element[0].set("width", "17")
            else:
                element[0].set("height", "12")
        else:
            element.set("transform", element.get("transform") + " scale(1.5)")
            # Leave highlights and refraction to KWin, including the short
            # row. Never stretch a static painted rim with the result list.
            for layer in list(element)[1:]:
                element.remove(layer)
            element[0].set("fill", tokens["color"]["window"])
            element[0].set("fill-opacity", str(tokens["window"]["chrome"]))
            mask = deepcopy(element)
            mask.set("id", "mask-" + key)
            mask[0].set("fill", "#000000")
            mask[0].set("fill-opacity", "1")
            root.append(mask)
    if len(root.findall("{%s}g[@id='mask-center']" % ns)) != 1:
        raise ValueError(ui("Unknown dock geometry in {}", "Неизвестная геометрия дока в {}").format(source))
    svg.write(out, encoding="utf-8")


def build_motion(qml):
    module = qml / "SaikoT1/Runner"
    module.mkdir(parents=True)
    tools = Path(subprocess.check_output(["qmake6", "-query", "QT_HOST_LIBEXECS"], text=True).strip())
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "KF6WindowSystem", "Qt6Qml"], text=True))
    with tempfile.TemporaryDirectory() as work:
        source = HERE / "motion.cpp"
        subprocess.run([tools / "moc", *(arg for arg in flags if arg.startswith("-I")),
                        source, "-o", Path(work) / "motion.moc"], check=True)
        subprocess.run(["g++", "-std=c++20", "-O2", "-fPIC", "-shared", "-I", work,
                        source, *flags, "-lLayerShellQtInterface", "-o", module / "librunner.so"], check=True)
    (module / "qmldir").write_text("module SaikoT1.Runner\nplugin runner\n")


def plasma_extras(qt):
    """Validate the native SearchField interface before installing any assets."""
    native = Path(qt) / MODULE
    lines = (native / "qmldir").read_text().splitlines()
    if "prefer :/qt/qml/org/kde/plasma/extras/" not in lines or not any(
            row.startswith("SearchField ") for row in lines):
        raise RuntimeError(ui("Unsupported Plasma Extras module", "Неподдерживаемый модуль Plasma Extras"))
    return native, lines


def build(qml):
    qt = subprocess.check_output(["qmake6", "-query", "QT_INSTALL_QML"], text=True).strip()
    if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
        qt = Path(tools)/"lib/qt-6/qml"
    native, lines = plasma_extras(qt)
    target = qml / MODULE
    target.mkdir(parents=True)
    for entry in native.iterdir():
        if entry.name not in {"qmldir", "SearchField.qml"}:
            (target / entry.name).symlink_to(entry)
    # The wrapper imports the stock SearchField directly from Qt resources.
    (target / "qmldir").write_text("".join(row + "\n" for row in lines if not row.startswith("prefer ")))
    shutil.copyfile(HERE / "SearchField.qml", target / "SearchField.qml")
    build_motion(qml)
    for mode, suffix in (("dark", ""), ("light", "-light")):
        dock = HERE.parents[1] / ("saiko-t1-dock" + suffix)
        tokens = HERE.parent / ("light/tokens.json" if suffix else "tokens.json")
        plate(dock / "widgets/panel-background.svg", target / (mode + ".svg"), json.loads(tokens.read_text()))


def install(data, config):
    """Build both variants once. Only the profile worker connects them."""
    qml, drop, contents = paths(data, config)
    folder = qml.parent
    folder.mkdir(parents=True, exist_ok=True)
    active = owned(drop, contents)
    if qml.is_symlink() or (qml.exists() and not (qml / ".saikot1").is_file() and not active):
        raise RuntimeError(ui("Unmanaged import path {}", "Путь импорта не управляется Saiko T1: {}").format(qml))
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        stage = Path(tmp)
        build(stage / "qml")
        (stage / "qml/.saikot1").touch()
        if qml.exists():
            qml.rename(stage / "old")
        try:
            (stage / "qml").rename(qml)
        except OSError:
            if (stage / "old").exists():
                (stage / "old").rename(qml)
            raise
    if active:
        (folder / ".reload").touch()


def main():
    # Keep the old standalone command for upgrading an existing installation.
    import profile_switch as profile
    from accent import CONFIG, DATA
    parser = argparse.ArgumentParser(description=ui(__doc__, "Установка строки поиска Saiko T1 для KRunner."))
    parser.add_argument("--remove", action="store_true")
    args = parser.parse_args()
    with profile.locked():
        qml, drop, _ = paths(DATA, CONFIG)
        if args.remove:
            sync(DATA, CONFIG, False)
            if not drop.exists() and not drop.is_symlink() and not qml.is_symlink() and (qml / ".saikot1").is_file():
                shutil.rmtree(qml)
        else:
            install(DATA, CONFIG)
            sync(DATA, CONFIG, profile.selected() in profile.THEMES)


if __name__ == "__main__":
    main()
