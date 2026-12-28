"""Audit the remaining stock applets inside an offline, software-rendered Plasma session."""
import argparse
from configparser import ConfigParser
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image
from render import BUS, HERE, SAIKOT1, PROJECT, build_capture

# Names shared by the sample index and geometry checks. Panel layout probes
# cover the invisible spacer and margin separator, not just their neighbours.
HOSTS = {
    "top": "activitybar activitypager taskmanager panelspacer kimpanel keyboardlayout weather clipboard icon",
    "bottom": "org.kde.panel pager icontasks marginsseparator systemtray",
    "desktop": "org.kde.desktopcontainment",
}
PREFIX = "org.kde.plasma."


def profile(root, variant):
    spec = json.loads((SAIKOT1 / ("light" if variant == "light" else "") / "tokens.json").read_text())
    for name in ("conf", "data", "run", "home", "cache", "state"):
        (root / name).mkdir(mode=0o700)
    (root / "home/Desktop/Проекты").mkdir(parents=True)
    (root / "bus.xml").write_text(BUS)
    (root / "passwd").write_text(f"tester:x:{os.getuid()}:{os.getgid()}:Test:/test/home:/usr/bin/false\n")
    (root / "group").write_text(f"tester:x:{os.getgid()}:\n")
    cfg = root / "conf"
    prefs = ConfigParser(interpolation=None)
    prefs.optionxform = str
    prefs.read(PROJECT / f"SaikoT1{variant.title()}.colors")
    prefs["Icons"] = {"Theme": spec["icons"]}
    prefs["KDE"] = {"AnimationDurationFactor": "0.5"}
    prefs["General"]["font"] = spec["type"]["label"] + ",10,-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0"
    with (cfg / "kdeglobals").open("w") as stream:
        prefs.write(stream, space_around_delimiters=False)
    (cfg / "plasmarc").write_text("[Theme]\nname=" + spec["shell"] + "\n")
    (cfg / "kxkbrc").write_text("[Layout]\nUse=true\nLayoutList=us,ru\nDisplayNames=,\n"
                                 "VariantList=,\nModel=pc105\nShowSingle=true\n")
    (cfg / "kwinrc").write_text("[Desktops]\nNumber=2\nRows=1\nName_1=Наброски\nName_2=Проекты\n")
    (cfg / "plasmashellrc").write_text("[PlasmaViews][Panel 2][Defaults]\nthickness=46\n"
                                       "[PlasmaViews][Panel 3][Defaults]\nthickness=48\n")
    for name in ("shell_client.sh", "shell_fixture.py"):
        shutil.copy(HERE / name, root / name)
    (root / "shell_client.sh").chmod(0o700)
    return spec


def run(root, plugins, spec):
    env = {"PATH": "/usr/bin", "LANG": "ru_RU.UTF-8", "HOME": "/test/home", "USER": "tester", "TZ": "UTC",
           "XDG_CURRENT_DESKTOP": "KDE", "KDE_SESSION_VERSION": "6", "XDG_SESSION_TYPE": "wayland",
           "XDG_RUNTIME_DIR": "/test/run", "XDG_CONFIG_HOME": "/test/conf", "XDG_DATA_HOME": "/test/data",
           "XDG_CACHE_HOME": "/test/cache", "XDG_STATE_HOME": "/test/state",
           "QT_PLUGIN_PATH": "/plugin:/usr/lib/qt6/plugins", "QT_FORCE_STDERR_LOGGING": "1",
           "DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/no-system", "LP_NUM_THREADS": "2",
           "LIBGL_ALWAYS_SOFTWARE": "1", "GALLIUM_DRIVER": "llvmpipe"}
    args = ["bwrap", "--unshare-all", "--die-with-parent", "--new-session", "--clearenv",
            "--ro-bind", "/usr", "/usr", "--symlink", "usr/lib", "/lib", "--symlink", "usr/lib", "/lib64",
            "--symlink", "usr/bin", "/bin", "--ro-bind", "/etc/fonts", "/etc/fonts", "--ro-bind", "/etc/xdg",
            "/etc/xdg", "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp", "--bind", root, "/test",
            "--chdir", "/test", "--ro-bind", root / "passwd", "/etc/passwd", "--ro-bind", root / "group",
            "/etc/group", "--ro-bind", plugins / "generic", "/plugin/generic", "--ro-bind", PROJECT / spec["icons"],
            "/test/data/icons/" + spec["icons"], "--ro-bind", PROJECT / spec["shell"],
            "/test/data/plasma/desktoptheme/" + spec["shell"]]
    for key, value in env.items():
        args.extend(["--setenv", key, value])
    args += ["--", "dbus-run-session", "--config-file=/test/bus.xml", "--", "timeout", "35", "kwin_wayland",
             "--virtual", "--width", "1600", "--height", "950", "--socket", "saikot1-shell-test",
             "--no-lockscreen", "--exit-with-session", "/test/shell_client.sh"]
    with (root / "kwin.log").open("w") as log:
        proc = subprocess.run(args, stdout=log, stderr=subprocess.STDOUT, timeout=40)
    if proc.returncode or not (root / "probe.json").exists():
        for path in ("kwin.log", "plasma.log", "ime.log"):
            if (root / path).exists():
                print((root / path).read_text()[-1600:])
        raise RuntimeError("No complete capture from the private shell")
    return json.loads((root / "probe.json").read_text())


def verify(probe, root, spec, variant):
    assert probe["bg"] == spec["color"]["window"]
    shots = {}
    geometry = {}
    for window in probe["windows"]:
        nodes = window["nodes"]

        def of(name, kind=""):
            return [n for n in nodes if n["owner"].removeprefix(PREFIX) == name and n["class"].startswith(kind)]

        def rect(name):
            return next(n["rect"] for n in nodes if n["app"].removeprefix(PREFIX) == name)

        host = "desktop" if window["class"] == "DesktopView" else "top" if of("activitybar") else "bottom"
        file = root / Path(window["file"]).name
        with Image.open(file) as image:
            scale = image.width / window["width"]
            assert scale == 1.25
            assert abs(image.height - scale * window["height"]) <= 1
            previous = 0
            for name in HOSTS[host].split():
                x, y, w, h = rect(name)
                key = name if name.startswith("org.kde.") else PREFIX + name
                geometry[key] = {"file": f"shell-{host}-{variant}.png",
                                 "rect": [round(n * scale) for n in (x, y, w, h)]}
                assert 0 < w and 0 < h and x >= previous - 1 and y >= -1, name
                assert x + w <= window["width"] + 1 and y + h <= window["height"] + 1, name
                if name != "org.kde.panel":
                    previous = x + w
            if host == "desktop":
                assert of("org.kde.desktopcontainment", "AppletsLayout") and of("analogclock")
            else:
                for n in nodes:
                    if not n.get("label") or n["owner"].removeprefix(PREFIX) not in HOSTS[host].split():
                        continue
                    x, y, w, h = n["rect"]
                    assert w > 2 and not n["truncated"], n
                    assert x >= -1 and x + w <= window["width"] + 1, n
                    assert y >= -1 and y + h <= window["height"] + 1, n
                # Both the wide labelled task and the narrow dock icon must use the
                # same fixed-length accent mark. Count coloured pixels in the top
                # edge only, above the icons, allowing a pixel of antialiasing.
                name = "taskmanager" if host == "top" else "icontasks"
                tasks = of(name, "Task_QML")
                assert len(tasks) == 4, name
                x, y, width, _ = tasks[-1]["rect"]
                assert width > 100 if host == "top" else width < 80
                xs = [px for px in range(round(x * scale), round((x + width) * scale))
                      if any(max(rgb) - min(rgb) > 24 for py in range(round(y * scale), round((y + 6) * scale))
                             for rgb in [image.getpixel((px, py))[:3]])]
                assert 12 <= len(xs) <= 17, (host, len(xs))
                if host == "top":
                    assert {n.get("label") for n in of("activitybar", "QQuickText")} == {"Макеты", "Проекты"}
                    assert any(n.get("label") == "Наброски" for n in of(name))
                    assert len(of("activitypager", "PagerFrame")) == 2
                    assert rect("panelspacer")[2] >= 100
                    assert {"input-keyboard", "input-mouse"} <= {n.get("icon") for n in of("kimpanel")}
                    assert any(n.get("label") == "ru" for n in of("keyboardlayout"))
                    assert any(n.get("icon", "").startswith("weather-") for n in of("weather"))
                    assert any(n.get("icon") == "inode-directory" for n in of("icon"))
                else:
                    assert len(of("pager", "PagerFrame")) == 2
                    assert rect("marginsseparator")[2] <= 2
                    assert rect("systemtray")[3] < rect("icontasks")[3]
                    assert of("systemtray", "ItemLoader") and of("clipboard")
        shots[host] = file
    assert set(shots) == set(HOSTS)
    assert len(geometry) == 15
    return shots, geometry


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=HERE / "examples")
    parser.add_argument("--theme", choices=("dark", "light", "both"), default="both")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    if os.nice(0) < 15:
        os.nice(15 - os.nice(0))
    with tempfile.TemporaryDirectory(prefix="saikot1-shell-") as tmp:
        plugins = Path(tmp)
        build_capture(plugins, "shell_capture.cpp")
        for variant in (("dark", "light") if args.theme == "both" else (args.theme,)):
            root = plugins / variant
            root.mkdir()
            spec = profile(root, variant)
            shots, geometry = verify(run(root, plugins, spec), root, spec, variant)
            for host, path in shots.items():
                shutil.copyfile(path, args.output / f"shell-{host}-{variant}.png")
            index = args.output / "shell-geometry.json"
            previous = json.loads(index.read_text()) if index.exists() else {}
            previous[variant] = geometry
            index.write_text(json.dumps(previous, indent=2) + "\n")
            print(f"{variant}: verified 15 registrations in 3 native shell views")


if __name__ == "__main__":
    main()
