# SPDX-License-Identifier: GPL-2.0-or-later
"""Build a private copy of the login clock. Never patch the theme."""
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parent
ui = here.parent / "surfaces/glass/contents/ui"
out = Path(sys.argv[1])


def write(name, data):
    dest = out / name
    if not dest.exists() or dest.read_text() != data:
        tmp = dest.with_suffix(".tmp")
        tmp.write_text(data)
        tmp.replace(dest)


# Use the shipped QML and GLSL verbatim. Preview-only overrides live on the
# GlassClock instance in Studio.qml and do not touch the user's theme.
for name in ("ClockDate.qml", "GlassClock.qml", "clock.frag", "glass.glsl", "glass.vert", "LICENSE.Inter"):
    write(name, (ui / name).read_text())
for name in ("Inter-Regular.ttf", "Inter-SemiBold.ttf"):
    dest = out / name
    data = (ui / name).read_bytes()
    if not dest.exists() or dest.read_bytes() != data:
        tmp = dest.with_suffix(".tmp")
        tmp.write_bytes(data)
        tmp.replace(dest)
write("Features.js", ".pragma library\nvar shaderReady = true\n")
write("Studio.qml", (here / "Studio.qml").read_text())
for name, flags in [("glass.vert", ["-b"]), ("clock.frag", [])]:
    target = out / (name + ".qsb")
    if target.exists() and target.stat().st_mtime_ns >= max(
        (out / item).stat().st_mtime_ns for item in (name, "glass.glsl")
    ):
        continue
    tmp = out / (name + ".qsb.tmp")
    subprocess.run(["/usr/lib/qt6/bin/qsb", *flags, "--glsl", "300 es,330,150",
                    "-o", str(tmp), str(out / name)], check=True)
    tmp.replace(target)
