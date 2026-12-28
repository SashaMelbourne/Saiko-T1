"""Native Qt Widgets font matrix under disposable offline user profiles."""
import argparse
import csv
from itertools import combinations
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
SAIKOT1 = HERE.parents[2]
PROJECT = SAIKOT1.parent
sys.path.insert(0, str(SAIKOT1))
from windows import widgets
from windows.decoration import PLUGIN_ROOT

BUS = """<busconfig>
<type>session</type><listen>unix:tmpdir=/tmp</listen>
<policy context="default"><allow send_destination="*"/><allow receive_sender="*"/><allow own="*"/></policy>
</busconfig>"""


def build_capture(root):
    moc = Path(subprocess.check_output(
        ["pkg-config", "--variable=libexecdir", "Qt6Core"], text=True).strip()) / "moc"
    flags = shlex.split(subprocess.check_output(
        ["pkg-config", "--cflags", "--libs", "Qt6Widgets"], text=True))
    (root / "generic").mkdir()
    (root / "capture.json").write_text('{"Keys":["capture"]}')
    shutil.copyfile(HERE / "capture.cpp", root / "capture.cpp")
    subprocess.run([moc, "capture.cpp", "-o", "capture.moc"], cwd=root, check=True)
    subprocess.run(["g++", "-std=c++20", "-fPIC", "-shared", "capture.cpp", "-o",
                    "generic/capture.so", *flags], cwd=root, check=True)


def prepare(plugins, variant):
    tokens = json.loads((SAIKOT1 / ("light" if variant == "light" else "") / "tokens.json").read_text())
    style = "SaikoT1" + ("Light" if variant == "light" else "")
    widgets.compile_style(tokens, plugins / "styles" / (style + ".so"), style)
    return tokens, style


def profile(root, tokens, style, variant, family, size):
    data = root / "data"
    inter = Path.home() / ".local/share/fonts/Inter"
    if family == "Inter" and inter.is_dir():
        shutil.copytree(inter, data / "fonts/Inter")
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
    for key in ("font", "menuFont", "toolBarFont"):
        prefs["General"][key] = f"{family},{size},-1,5,400,0,0,0,0,0,0,0,0,0,0,1,,0,0"
    prefs["KFileDialog Settings"] = {"View Style": "DetailTree", "Places Icons Auto-resize": "false",
                                       "Places Icons Static Size": "20"}
    with (config / "kdeglobals").open("w") as stream:
        prefs.write(stream, space_around_delimiters=False)
    (config / "user-dirs.dirs").write_text("".join(f'XDG_{key}_DIR="$HOME/{folder}"\n'
        for key, folder in {"DESKTOP":"Рабочий стол", "DOCUMENTS":"Документы", "DOWNLOAD":"Загрузки",
                            "PICTURES":"Изображения", "MUSIC":"Музыка", "VIDEOS":"Видео"}.items()))
    docs = root / "Документы"
    docs.mkdir()
    for name in FILES:
        path = docs / name
        if "." in name:
            path.write_text("Файлы")
        else:
            path.mkdir()
        os.utime(path, (1780000000, 1780000000))
    (root / "run").mkdir(mode=0o700)
    (root / "bus.xml").write_text(BUS)
    (root / "passwd").write_text(f"tester:x:{os.getuid()}:{os.getgid()}:Test:/test:/usr/bin/false\n")
    (root / "group").write_text(f"tester:x:{os.getgid()}:\n")


FILES = ["Макеты", "Исходные материалы", "Материалы к презентации рабочей группы",
         "План работ.txt", "Таблица согласований.csv",
         "Предварительное согласование изменений в техническом задании на следующий квартал.txt"]


def capture(root, plugins, tokens, app):
    # Private IPC, no shared display, no network namespace shared with the host.
    # The private bus has no service directories, so it cannot start host services.
    options = ["bwrap", "--unshare-all", "--die-with-parent", "--new-session", "--clearenv",
               "--ro-bind", "/usr", "/usr", "--symlink", "usr/lib", "/lib",
               "--symlink", "usr/lib", "/lib64", "--symlink", "usr/bin", "/bin",
               "--ro-bind", "/etc/fonts", "/etc/fonts", "--dev", "/dev", "--proc", "/proc",
               "--tmpfs", "/tmp", "--bind", root, "/test", "--chdir", "/test",
               "--ro-bind", root / "passwd", "/etc/passwd", "--ro-bind", root / "group", "/etc/group",
               "--ro-bind", plugins, "/plugins", "--ro-bind", PROJECT / tokens["icons"],
               "/test/data/icons/" + tokens["icons"]]
    env = {"PATH": "/usr/bin", "LANG": "ru_RU.UTF-8", "HOME": "/test", "TZ": "UTC",
           "XDG_RUNTIME_DIR": "/test/run", "XDG_CONFIG_HOME": "/test/conf",
           "XDG_CACHE_HOME": "/test/cache", "XDG_STATE_HOME": "/test/state",
           "XDG_DATA_HOME": "/test/data", "QT_PLUGIN_PATH": "/plugins:" + str(PLUGIN_ROOT),
           "QT_QPA_PLATFORM": "offscreen", "QT_QPA_PLATFORMTHEME": "kde",
           "QT_SCALE_FACTOR": "1.25", "QT_QUICK_BACKEND": "software",
           "DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/no-system", "XDG_CURRENT_DESKTOP": "KDE"}
    for key, value in env.items():
        options.extend(["--setenv", key, value])
    args = (["dolphin", "--new-window", "/test/Документы"] if app == "dolphin" else
            ["kdialog", "--title", "Открыть файл", "--getopenfilename", "/test/Документы/" + FILES[-1]])
    cmd = options + ["--", "/usr/bin/dbus-run-session", "--config-file=/test/bus.xml", "--",
                     "env", "QT_QPA_GENERIC_PLUGINS=capture", *args]
    subprocess.run(cmd, check=True, timeout=12, stdout=subprocess.DEVNULL, cwd=root)
    return json.loads((root / "probe.json").read_text())


CASES = [(font, size) for font in ("Inter", "Noto Sans", "Adwaita Sans", "Cantarell",
                                  "DejaVu Sans", "Liberation Sans") for size in (10, 12)]
CASES.extend([("Inter", 14), ("DejaVu Sans", 14)])
VARIANTS = ("dark", "light")
MATRIX = [(app, v, f, s) for f, s in CASES for app in ("dolphin", "dialog") for v in VARIANTS]


def sample(base, themes, case):
    app, variant, family, size = case
    root = base / f"{app}-{variant}-{family.replace(' ', '').lower()}{size}"
    root.mkdir()
    tokens, style = themes[variant]
    profile(root, tokens, style, variant, family, size)
    r = capture(root, base / 'plugins', tokens, app)
    return root, r


def analyse(case, r):
    app, variant, family, size = case
    is_dialog = app == "dialog"
    style = "saikot1" + ("light" if variant == "light" else "")
    target = "KDEPlatformFileDialog" if is_dialog else "DolphinMainWindow"
    if (r["style"] != style or r["class"] != target or r["dpr"] != 1.25 or
            (r["width"], r["height"], r["pixels"]) != (896, 560, [1120, 700])):
        raise RuntimeError(f"Wrong window or scale in {case}")
    if (r["family"] != family or r["pt"] != size or set(r["cyrillic"]) != {family} or
            {(row[5], row[6]) for row in r["rows"]} != {(family, size)}):
        raise RuntimeError(f"Unexpected font in {case}")
    names = {row[0] for row in r["rows"]}
    buttons = {"Открыть", "Отмена"} if is_dialog else {"Две панели"}
    required = buttons | {"Документы", "Макеты", "txt", "csv"}
    if is_dialog:
        required |= {"Имя", "Размер", "Дата", "Имя:", "Тип файла:", "Все файлы"}
    if required - names:
        raise RuntimeError(f"Missing labels in {case}: {required - names}")
    # Logical coordinates. Qt rounds integer clip widths independently of advances.
    epsilon = 0.6
    visible, clipped, position = set(), [], 0
    sidebar, files, btn_y = [], [], []
    for label, x, y, w, h, _, _, left, top, cw, ch in r["rows"]:
        right, bottom = left + cw, top + ch
        visible.add((label, max(x, left), max(y, top), min(x+w, right), min(y+h, bottom)))
        # The selected line edit is painted twice. Its own viewport scrolls to the end.
        edit = is_dialog and any(
            t == "KLineEdit" and text == FILES[-1] and py <= y < py + height
            for t, text, _, py, _, height, *_ in r["controls"])
        if edit:
            position = max(position, left - x)
        if max(0 if edit else left-x, top-y, x+w-right, y+h-bottom) > epsilon:
            clipped.append(label)
        if label in buttons:
            btn_y.append(min(y-top, bottom-y-h))
        if "…" in label:
            (sidebar if x < 200 else files).append(label.replace("\u200b", ""))
    conflicts = [(a[0], b[0]) for a, b in combinations(visible, 2)
                 if min(a[3], b[3]) - max(a[1], b[1]) > epsilon and
                    min(a[4], b[4]) - max(a[2], b[2]) > epsilon]
    btn_x = [w-need for _, text, _, _, w, _, need, *_ in r["controls"] if text in buttons]
    if len(btn_x) != len(buttons) or not files:
        raise RuntimeError(f"Incomplete stress sample in {case}")
    first_line = "" if is_dialog else next(label for label in names if label.startswith("Пред"))
    return dict(theme=variant, window=app, style=r["style"], scale=r["dpr"],
                font=r["family"], pt=r["pt"], cyrillic=r["cyrillic"][0],
                runs=len(r["rows"]), clipped=len(clipped), overlaps=len(conflicts),
                button_spare_x=min(btn_x), button_edge_y=round(min(btn_y), 2),
                edit_scroll=round(position), sidebar=" | ".join(sidebar), file_elisions=len(files),
                first_line=first_line)


def report(results, output, keep_all=False):
    output.mkdir(parents=True, exist_ok=True)
    rows, seen = [], {}
    for case, (root, probe) in zip(MATRIX, results, strict=True):
        app, variant, family, size = case
        metrics = analyse(case, probe)
        rows.append(metrics)
        key = app, family, size
        geometry = (probe["rows"], probe["controls"])
        if seen.setdefault(key, geometry) != geometry:
            raise RuntimeError(f"Theme-dependent geometry in {case}")
        if keep_all or (variant, family, size) in {("dark", "Inter", 10), ("light", "DejaVu Sans", 14)}:
            shutil.copyfile(root / "sample.png", output / (root.name + ".png"))
    with (output / "results.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    print(f"{len(rows)} windows, {sum(r['runs'] for r in rows)} paint runs, "
          f"{sum(r['clipped'] for r in rows)} clipped, {sum(r['overlaps'] for r in rows)} overlaps")
    if any(r["clipped"] or r["overlaps"] or r["button_spare_x"] < 0 for r in rows):
        raise SystemExit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=HERE / "examples")
    parser.add_argument("--all", action="store_true", help="save all 56 images")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="saikot1-qtfonts-") as work, ThreadPoolExecutor(4) as pool:
        base = Path(work)
        plugins = base / "plugins"
        plugins.mkdir()
        plugin = pool.submit(build_capture, plugins)
        themes = dict(zip(VARIANTS, pool.map(lambda v: prepare(plugins, v), VARIANTS)))
        plugin.result()
        results = pool.map(lambda case: sample(base, themes, case), MATRIX)
        report(results, args.output, args.all)


if __name__ == "__main__":
    main()
