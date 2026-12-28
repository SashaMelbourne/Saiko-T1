"""Install the optional local preview helper and its isolated Dolphin 6 bridge."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent


def install(data):
    dest = Path(data)/"saiko-t1/preview"
    dest.mkdir(parents=True, exist_ok=True)
    if not shutil.which("g++") or not shutil.which("pkg-config"):
        return False
    for root in (Path(os.environ.get("SAIKOT1_NIX_TOOLS", "/usr"))/"include/KF6", Path("/usr/local/include/KF6"), Path("/usr/include/kf6")):
        if (root/"KIOCore/KFileItem").is_file():
            break
    else:
        return False
    with tempfile.TemporaryDirectory(dir=dest.parent) as temp:
        staging = Path(temp)
        for cpp, binary, packages, extras in (
            ("main.cpp", "saikot1-preview", ["Qt6Quick", "KF6WindowSystem"], []),
            ("dolphin.cpp", "saikot1-dolphin.so", ["Qt6Widgets"],
             ["-shared", "-fvisibility=hidden", "-Wl,-z,defs", "-lKF6KIOCore", "-ldl"] +
             ["-I" + str(root/local) for local in ("", "KIO", "KIOCore", "KCoreAddons")]),
        ):
            flags = subprocess.run(["pkg-config", "--cflags", "--libs", *packages],
                                   text=True, capture_output=True)
            if flags.returncode:
                return False
            built = subprocess.run(["g++", "-std=c++20", "-fPIC", "-O2", "-Wno-deprecated-declarations",
                                    str(HERE/cpp), "-o", str(staging/binary),
                                    *shlex.split(flags.stdout), *extras])
            if built.returncode:
                return False
        for source in HERE.glob("*.qml"):
            shutil.copyfile(source, staging/source.name)
        for entry in staging.iterdir():
            os.replace(entry, dest/entry.name)
    return True
