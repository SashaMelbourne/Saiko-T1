"""Compare native Plasma ComboBox frames in a disposable software Qt profile."""
import csv
import json
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[3]


def run(tmp, palette, scale, output, inter):
    spec = PROJECT/"saikot1"
    if palette == "Light":
        spec = spec/"light"
    tokens = json.loads((spec/"tokens.json").read_text())
    folder = tmp/(palette + str(scale))
    for name in ("config","runtime","cache","data/icons","captures"):
        (folder/name).mkdir(parents=True, mode=0o700)
    env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", HOME=folder, XDG_CACHE_HOME=folder/"cache",
               XDG_CONFIG_HOME=folder/"config", XDG_RUNTIME_DIR=folder/"runtime",
               XDG_DATA_HOME=folder/"data", DBUS_SESSION_BUS_ADDRESS=f"unix:path={folder}/unused",
               QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde", QT_QUICK_BACKEND="software",
               QSG_RENDER_LOOP="basic", QT_FORCE_STDERR_LOGGING="1", QT_SCALE_FACTOR=str(scale))
    shell, icons = tokens["shell"], tokens["icons"]
    theme = folder/"data/plasma/desktoptheme"/shell
    theme.parent.mkdir(parents=True)
    theme.symlink_to(PROJECT/shell)
    (folder/"data/icons"/icons).symlink_to(PROJECT/icons)
    (folder/"config/plasmarc").write_text(f"[Theme]\nname={shell}\n")
    colors = (PROJECT/f"SaikoT1{palette}.colors").read_text()
    (folder/"config/kdeglobals").write_text(colors + f"\n[Icons]\nTheme={icons}\n")
    shutil.copyfile(HERE.parent/"controls/sample.qml", folder/"sample.qml")
    result = subprocess.run([tmp/"probe", inter, folder/"captures"], cwd=folder, env=env,
                            check=True, stdout=subprocess.PIPE, text=True, timeout=40)
    for pic in (folder/"captures").glob("*.png"):
        shutil.copyfile(pic, output/f"{palette.lower()}-{round(100*scale)}-{pic.name}")
    return [[palette, *row] for row in csv.reader(result.stdout.splitlines())]


def main(output):
    output.mkdir(exist_ok=True, parents=True)
    inter = subprocess.check_output(["fc-match","-f","%{file}","Inter"], text=True)
    with tempfile.TemporaryDirectory() as name:
        tmp = Path(name)
        flags = subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Quick"],text=True)
        subprocess.run(["c++","-std=c++20","-fPIC",HERE/"probe.cpp",*shlex.split(flags),
                        "-o",tmp/"probe"],check=True)
        rows = []
        for palette in ("Dark","Light"):
            for scale in (1.25,1.5):
                rows.extend(run(tmp,palette,scale,output,inter))
    with (output/"coverage.csv").open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(["palette","face","points","scale","open_diff","closed_diff"])
        writer.writerows(rows)
    print(len(rows), "pairs. Maximum channel change with popup:", max(int(r[4]) for r in rows))
    if len(rows) != 56 or any(int(r[4]) > 1 for r in rows):
        raise SystemExit("Dropdown is translucent or matrix is incomplete")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else HERE/"verified")
