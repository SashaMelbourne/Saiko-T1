#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Build a deterministic opt-in installer from a clean Git ref and public Setup."""
from pathlib import Path
import hashlib
import io
import subprocess as sp
import sys
import tarfile
import tempfile
import shutil

ROOT = Path(__file__).resolve().parents[1]
BASE = "f370d2ec154e7b197f2fc6b0df7e38d2a857df93"
CORE = "ab8e47f3d4a290cdde7450fd9b7a349cb2601b3d8e2a4deecd2b89ac2ff3c515"
NAME = "Saiko-T1-2.0.0-rc.1-Setup.sh"


def git(*args):
    return sp.check_output(["git", "-C", ROOT, *args])


def digest(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def member(tar, name, size, stream):
    info = tarfile.TarInfo(name)
    info.mode, info.size = 0o644, size
    tar.addfile(info, stream)


def build(core, out, ref):
    if digest(core) != CORE:
        raise SystemExit("Expected the public v1.6.5 Setup SHA-256.")
    tree = git("rev-parse", "--verify", ref+"^{tree}").decode().strip()
    if git("diff", "--name-only", BASE, tree, "--", ".", ":(exclude)preview"):
        raise SystemExit("Unrelated changes outside preview/")
    files = git("ls-tree", "-r", "--name-only", tree, "preview/").decode().splitlines()
    out.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as work:
        payload = Path(work)/"payload.tar"
        with tarfile.open(payload, "w", format=tarfile.USTAR_FORMAT) as tar:
            for name in sorted(files):
                data = git("show", tree+":"+name)
                member(tar, name, len(data), io.BytesIO(data))
            for filename in ("desktop.py", "stats.py"):
                data = git("show", BASE+":saikot1/desktop/"+filename)
                member(tar, "stable/"+filename, len(data), io.BytesIO(data))
            data = git("show", BASE+":saikot1/motion/saikot1launcher/COPYING")
            member(tar, "COPYING", len(data), io.BytesIO(data))
            with open(core, "rb") as stream:
                member(tar, "stable/Saiko-T1-Setup.sh", core.stat().st_size, stream)
        header = git("show", tree+":preview/setup.in")
        header = header.replace(b"@SIZE@", str(payload.stat().st_size).encode())
        header = header.replace(b"@SHA@", digest(payload).encode())
        asset = out/NAME
        with asset.open("xb") as target, payload.open("rb") as stream:
            target.write(header)
            shutil.copyfileobj(stream, target, 1024**2)
        line = f"{digest(asset)}  {NAME}\n"
        with (out/(NAME+".sha256")).open("x") as sums:
            sums.write(line)
        print(tree, len(files), asset.stat().st_size, line.strip())


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3] if len(sys.argv)>3 else "HEAD")
