"""Build the optional effect against the local KWin ABI in a supplied Qt plugin root."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
NAME = "saikot1corners"


def build(plugin_root):
    styles = HERE.parents[1]
    radii = [json.loads((folder/"tokens.json").read_text())["radius"]["header"]
             for folder in (styles, styles/"light")]
    if radii[0] != radii[1] or type(radii[0]) is not int or radii[0] <= 0:
        raise ValueError("Both Saiko T1 window frames must share a positive integer radius")

    return build_plugin(plugin_root, HERE, NAME, [f"-DSAIKOT1_RADIUS={radii[0]}"])


def build_plugin(plugin_root, directory, name, defines=(), libraries=()):
    dest = Path(plugin_root).resolve()/"kwin/effects/plugins"/(name+".so")
    pkg = ["Qt6Quick", "Qt6DBus", "Qt6Widgets", "epoxy", "libdrm", "wayland-server"]
    libexec = subprocess.check_output(["pkg-config", "--variable=libexecdir", "Qt6Core"], text=True).strip()
    include = Path(subprocess.check_output(
        ["pkg-config", "--variable=prefix", "Qt6Core"], text=True).strip())/"include"
    if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
        include = Path(tools)/"include"
    headers = ("kwin", "KDecoration3", "KF6", "KF6/KConfig", "KF6/KConfigCore",
               "KF6/KCoreAddons", "KF6/KWindowSystem")
    flags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", *pkg], text=True))
    flags += ["-I"+str(include/folder) for folder in headers]
    libs = shlex.split(subprocess.check_output(["pkg-config", "--libs", *pkg], text=True))
    dest.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=dest.parent) as temp:
        source = directory/(name+".cpp")
        out = Path(temp)/dest.name
        subprocess.run([Path(libexec)/"moc", *flags, source, "-o", Path(temp)/(name+".moc")], check=True)
        subprocess.run(["g++", "-std=c++23", "-O2", "-fPIC", "-shared", "-Wl,-z,defs",
                        *defines, "-I"+temp, *flags, source,
                        "-lkwin", *libraries, "-lKF6ConfigCore", "-lKF6CoreAddons", *libs, "-o", out], check=True)
        os.replace(out, dest)
    return dest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plugin_root", type=Path)
    print(build(parser.parse_args().plugin_root))
