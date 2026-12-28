"""Render Russian Plasma widgets without starting a session or changing a theme."""
import argparse
import csv
import json
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[3]


def capture(binary, profile, inter, palette, scale, output):
    for directory in ("config", "cache", "runtime", "data/icons", "data/fonts", "data/plasma/desktoptheme"):
        (profile / directory).mkdir(mode=0o700, parents=True, exist_ok=True)
    env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", HOME=profile,
               XDG_CACHE_HOME=profile / "cache", XDG_CONFIG_HOME=profile / "config",
               XDG_DATA_HOME=profile / "data", XDG_RUNTIME_DIR=profile / "runtime",
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={profile}/no-bus", QT_QPA_PLATFORM="offscreen",
               QT_QPA_PLATFORMTHEME="kde", QT_QUICK_BACKEND="software", QT_SCALE_FACTOR=str(scale),
               QSG_RENDER_LOOP="basic", QT_FORCE_STDERR_LOGGING="1", QT_FONT_DPI="96")
    name = "tokens.json" if palette == "Dark" else "light/tokens.json"
    tokens = json.loads((PROJECT / "saikot1" / name).read_text())
    icons, shell = tokens["icons"], tokens["shell"]
    (profile / "data/fonts/Inter").symlink_to(inter.parent, target_is_directory=True)
    (profile / "data/icons" / icons).symlink_to(PROJECT / icons, target_is_directory=True)
    (profile / "data/plasma/desktoptheme" / shell).symlink_to(PROJECT / shell, target_is_directory=True)
    (profile / "config/plasmarc").write_text(f"[Theme]\nname={shell}\n")
    colors = (PROJECT / f"SaikoT1{palette}.colors").read_text()
    (profile / "config/kdeglobals").write_text(colors + f"\n[Icons]\nTheme={icons}\n")
    shutil.copyfile(HERE / "sample.qml", profile / "sample.qml")
    target = output / f"{palette}-{round(100*scale)}"
    target.mkdir(parents=True, exist_ok=True)
    proc = subprocess.run([binary, inter, target, str(scale)], env=env, cwd=profile, timeout=45,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    (target / "qt.log").write_text(proc.stderr)
    if proc.returncode:
        raise RuntimeError(proc.stderr)
    rows = [dict(palette=palette, scale=round(scale*100), **json.loads(line))
            for line in proc.stdout.splitlines()]
    assert len(rows) == 14 * 20, len(rows)
    return rows


def summarize(rows, output):
    """Describe the fixture without treating stress-test clipping as an infrastructure failure."""
    samples, matrix = {}, {}
    for row in rows:
        key = row["key"]
        face, pt = row["family"], row["points"]
        if not (face == row["actual"] == row["runs"] and pt == row["requestedPt"]):
            raise RuntimeError(f"Unexpected font substitution in {row}")
        frame = (face, pt, row["adaptive"], row["palette"], row["scale"])
        group = samples.setdefault(frame, {})
        group[key] = row
        flags = []
        if row["truncated"]:
            flags.append("elide")
        elif row["firstOffset"] < -.5:
            flags.append("scroll")
        elif row["advance"] > row["available"] + .5:
            flags.append("width")
        if row["lines"] > 1:
            flags.append("wrap")
        if min(row["top"], row["bottom"], row["nodeHeight"] - row["textHeight"]) < -.5:
            flags.append("height")
        if key in {"play","combo","stereo","mono","switch","check"} and row["iconGap"] < 0:
            flags.append("icon")
        row["issues"] = " ".join(flags)
    for (face, pt, adaptive, palette, scale), group in samples.items():
        stats = matrix.setdefault((face, pt), dict(
            family=face, points=pt, resolved=group["field"]["actual"],
            logicalPx=group["field"]["pixels"], samples=0,
            fieldWidth=0, comboWidth=0, promptWidth=0, playWidth=0, maxHeight=0,
            fixed=set(), auto=set()))
        stats["samples"] += 1
        issues = stats["auto" if adaptive else "fixed"]
        for key, row in group.items():
            if row["issues"]:
                issues.add(f"{key}={row['issues']}")
            if key + "Width" in stats:
                stats[key + "Width"] = max(stats[key + "Width"], row["implicitWidth"])
            stats["maxHeight"] = max(stats["maxHeight"], row["implicitHeight"])
        for left, right in (("field","combo"), ("prompt","play"), ("play","save"), ("stereo","mono")):
            if group[right]["x"] < group[left]["x"] + group[left]["width"]:
                issues.add(f"{left}/{right}=overlap")
        if not adaptive and group["option1"]["y"] < group["option0"]["y"] + group["option0"]["height"]:
            issues.add("options=overlap")
    for item in matrix.values():
        for key in ("fixed", "auto"):
            item[key] = " ".join(sorted(item[key])) or "OK"
        assert item["samples"] == 8
    for name, entries in (("measurements", rows), ("results", list(matrix.values()))):
        with (output / (name + ".csv")).open("w", newline="") as data:
            writer = csv.DictWriter(data, fieldnames=entries[0].keys(), lineterminator="\n")
            writer.writeheader()
            writer.writerows(entries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path)
    opt = parser.parse_args()
    output = opt.out.resolve() if opt.out else Path(tempfile.mkdtemp(prefix="saikot1-type-results-"))
    inter = Path(subprocess.check_output(["fc-match", "-f", "%{file}", "Inter:style=Regular"], text=True))
    with tempfile.TemporaryDirectory(prefix="saikot1-type-profile-") as tmp:
        tmp = Path(tmp)
        flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "Qt6Quick"], text=True)
        binary = tmp / "measure"
        subprocess.run(["c++", "-std=c++20", "-fPIC", HERE / "measure.cpp", *shlex.split(flags),
                        "-o", binary], check=True)
        rows = []
        for palette in ("Dark", "Light"):
            for scale in (1.25, 1.5):
                rows += capture(binary, tmp / f"{palette}-{scale}", inter, palette, scale, output)
        summarize(rows, output)
    print(output)


if __name__ == "__main__":
    main()
