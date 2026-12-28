"""Render the fixed offline sample set using installed plasmawindowed, with no desktop access."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from configparser import ConfigParser
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
SAIKOT1 = HERE.parents[1]
PROJECT = SAIKOT1.parent
sys.path.insert(0, str(SAIKOT1))
from windows import widgets
from windows.decoration import PLUGIN_ROOT

# Only passive initial states. No network content, queries or user actions.
SAMPLES = {
    "webbrowser": 472, "comic": 356, "org.kde.plasma_applet_dict": 396,
    "org.kde.kdeconnect": 396, "kickerdash": 680,
    "analogclock": 312, "calendar": 312, "calculator": 312,
    "timer": 112, "binaryclock": 216, "fuzzyclock": 132,
    "digitalclock": 164, "fifteenpuzzle": 384, "colorpicker": 112,
    "notes": 248, "windowlist": 180, "showdesktop": 110,
    "minimizeall": 110, "showActivityManager": 110, "folder": 352,
    "lock_logout": 110, "konsoleprofiles": 288, "userswitcher": 320,
    "quicklaunch": 200, "kickoff": 540, "kicker": 490,
    "appmenu": 132, "org.kde.milou": 180, "grouping": 320,
    "mediaframe": 320, "trash": 110, "addons.katesessions": 320,
    "notifications": 356, "mediacontroller": 342, "diskquota": 310,
    "manage-inputmethod": 192, "keyboardindicator": 110, "battery": 330,
    "brightness": 330, "volume": 365, "devicenotifier": 336,
    "dwellclicker": 318, "cameraindicator": 200, "bluetooth": 320,
    "org.kde.kscreen": 340, "networkmanagement": 390, "systemmonitor": 262,
    "systemmonitor.cpu": 262, "systemmonitor.memory": 262, "systemmonitor.cpucore": 262,
    "systemmonitor.diskactivity": 262, "systemmonitor.diskusage": 262, "systemmonitor.net": 262,
}
BUS = """<busconfig>
<type>session</type><listen>unix:tmpdir=/tmp</listen>
<policy context="default"><allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/></policy>
</busconfig>"""


def build_capture(root, source="capture.cpp"):
    moc = Path(subprocess.check_output(
        ["pkg-config", "--variable=libexecdir", "Qt6Core"], text=True).strip()) / "moc"
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "Qt6Quick"], text=True))
    (root / "generic").mkdir()
    (root / "capture.json").write_text('{"Keys":["capture"]}')
    shutil.copyfile(HERE / source, root / "capture.cpp")
    subprocess.run([moc, "capture.cpp", "-o", "capture.moc"], cwd=root, check=True)
    subprocess.run(["g++", "-std=c++20", "-fPIC", "-shared", "capture.cpp", "-o",
                    "generic/capture.so", *flags], cwd=root, check=True)


def prepare(root, plugins, variant):
    tokens = json.loads((SAIKOT1 / ("light" if variant == "light" else "") / "tokens.json").read_text())
    style = "SaikoT1" + ("Light" if variant == "light" else "")
    widgets.compile_style(tokens, plugins / "styles" / (style + ".so"), style)
    data = root / "data"
    shell = tokens["shell"]
    shutil.copytree(PROJECT / shell, data / "plasma/desktoptheme" / shell)
    union = data / "union/styles/saiko-t1"
    shutil.copytree("/usr/share/union/styles/breeze", union)
    css = union / "contents/css/style.css"
    css.write_text("\n".join(f.read_text() for f in (css, SAIKOT1 / "dolphin.css",
                                SAIKOT1 / "menus.css", SAIKOT1 / "windows/indicators.css")))
    config = root / "conf"
    config.mkdir()
    prefs = ConfigParser(interpolation=None)
    prefs.optionxform = str
    prefs.read(PROJECT / ("SaikoT1" + variant.title() + ".colors"))
    prefs["KDE"] = {"widgetStyle": style, "unionStyle": "saiko-t1"}
    prefs["Icons"] = {"Theme": tokens["icons"]}
    prefs["General"]["font"] = tokens["type"]["label"] + ",10,-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0"
    with (config / "kdeglobals").open("w") as stream:
        prefs.write(stream, space_around_delimiters=False)
    (config / "plasmarc").write_text(f"[Theme]\nname={shell}\n")
    (config / "user-dirs.dirs").write_text('XDG_DESKTOP_DIR="$HOME/Desktop"\n')
    (root / "Desktop/Проекты").mkdir(parents=True)
    (root / "Desktop/Пример.txt").write_text("Plasma")
    (root / "apps").mkdir()
    for app, title, icon in (("kate", "Редактор", "accessories-text-editor"),
                             ("dolphin", "Файлы", "system-file-manager"),
                             ("systemsettings", "Параметры", "preferences-system")):
        (root / "apps" / f"org.kde.{app}.desktop").write_text(
            f"[Desktop Entry]\nType=Application\nName={title}\nIcon={icon}\nExec=/usr/bin/false\nCategories=Utility;\n")
    (root / "bus.xml").write_text(BUS)
    (root / "passwd").write_text(f"tester:x:{os.getuid()}:{os.getgid()}:Test:/test:/usr/bin/false\n")
    (root / "group").write_text(f"tester:x:{os.getgid()}:\n")
    return tokens


def capture(root, plugins, tokens, name):
    plugin = name if name.startswith("org.kde.") else "org.kde.plasma." + name
    # Private IPC, no shared display, no network namespace shared with the host.
    # The private bus has no service directories, so it cannot start host services.
    options = ["bwrap", "--unshare-all", "--die-with-parent", "--new-session", "--clearenv",
               "--ro-bind", "/usr", "/usr", "--symlink", "usr/lib", "/lib",
               "--symlink", "usr/lib", "/lib64", "--symlink", "usr/bin", "/bin",
               "--ro-bind", "/etc/fonts", "/etc/fonts", "--dev", "/dev", "--proc", "/proc",
               "--tmpfs", "/tmp", "--bind", root, "/test", "--chdir", "/test",
               "--ro-bind", root / "passwd", "/etc/passwd", "--ro-bind", root / "group", "/etc/group",
               "--ro-bind", root / "apps", "/usr/share/applications",
               "--ro-bind", plugins, "/plugins", "--ro-bind", PROJECT / tokens["icons"],
               "/test/data/icons/" + tokens["icons"]]
    env = {"PATH": "/usr/bin", "LANG": "ru_RU.UTF-8", "HOME": "/test", "TZ": "UTC",
           "XDG_RUNTIME_DIR": "/test/run", "XDG_CONFIG_HOME": "/test/conf",
           "XDG_CACHE_HOME": "/test/cache", "XDG_STATE_HOME": "/test/state",
           "XDG_DATA_HOME": "/test/data", "QT_PLUGIN_PATH": "/plugins:" + str(PLUGIN_ROOT),
           "QT_QPA_PLATFORM": "offscreen", "QT_QPA_PLATFORMTHEME": "kde",
           "QT_SCALE_FACTOR": "1.25", "QT_QUICK_BACKEND": "software",
           "DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/no-system", "SAMPLE_ID": plugin,
           "SAMPLE_WIDTH": "760" if name == "kickoff" else "384",
           "SAMPLE_HEIGHT": str(SAMPLES[name]), "SAMPLE_BG": tokens["color"]["window"],
           "SAMPLE_FG": tokens["color"]["text"]}
    for key, value in env.items():
        options.extend(["--setenv", key, value])
    cmd = options + ["--", "/usr/bin/dbus-run-session", "--config-file=/test/bus.xml", "--",
                     "/usr/bin/plasmawindowed", "-plugin", "capture", plugin]
    subprocess.run(cmd, check=True, timeout=12, stdout=subprocess.DEVNULL)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--theme", choices=("dark", "light", "both"), default="both")
    parser.add_argument("--widget", choices=tuple(SAMPLES), action="append")
    parser.add_argument("--output", type=Path, default=HERE / "examples")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="saikot1-widgets-") as work:
        root = Path(work)
        build_capture(root)
        for variant in (("dark", "light") if args.theme == "both" else (args.theme,)):
            template = root / variant
            tokens = prepare(template, root, variant)
            failures = []

            def sample(name):
                with tempfile.TemporaryDirectory(dir=root) as profile:
                    folder = Path(profile)
                    shutil.copytree(template, folder, dirs_exist_ok=True)
                    (folder / "run").mkdir(mode=0o700)
                    try:
                        capture(folder, root, tokens, name)
                    except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
                        print(name, variant, getattr(error, "returncode", "timeout"), flush=True)
                        failures.append(name)
                        return
                    dest = args.output / f"{name}-{variant}.png"
                    shutil.copyfile(folder / "sample.png", dest)
                    print(dest.name, flush=True)
            with ThreadPoolExecutor(max_workers=6) as pool:
                list(pool.map(sample, args.widget or SAMPLES))
            if failures:
                raise SystemExit(", ".join(failures))


if __name__ == "__main__":
    main()
