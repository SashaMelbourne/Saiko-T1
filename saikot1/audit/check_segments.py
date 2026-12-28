"""Test GTK recolouring of open straight strokes, strictly in a temporary theme."""
from collections import defaultdict
import math
from pathlib import Path
import shutil
import sys
import tempfile
import xml.etree.ElementTree as ET

from fontTools.pens.recordingPen import RecordingPen
from fontTools.svgLib.path import parse_path
import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GdkPixbuf, Gtk

SRC = Path(__file__).resolve().parents[2] / "Saiko-T1-Dark"
ET.register_namespace("", "http://www.w3.org/2000/svg")


def segment(start, end, r):
    """Give each line segment a filled outline with round caps."""
    x, y = start
    u, v = end
    distance = math.hypot(u-x, v-y)
    if not distance:
        return ""
    a, b = (y-v)*r/distance, (u-x)*r/distance
    return (f"M{x+a:g} {y+b:g}L{u+a:g} {v+b:g} A{r:g} {r:g} 0 0 0 {u-a:g} {v-b:g}"
            f"L{x-a:g} {y-b:g} A{r:g} {r:g} 0 0 0 {x+a:g} {y+b:g}Z")


def strokes(element, width=None):
    width = element.get("stroke-width", width)
    if element.tag.endswith("}path"):
        lines = RecordingPen()
        parse_path(element.get("d"), lines)
        path = ""
        for op, pts in lines.value:
            if op == "moveTo":
                last = pts[0]
            elif op == "lineTo":
                path += segment(last, pts[0], float(width)/2)
                last = pts[0]
            elif op != "endPath":
                raise ValueError(f"Only open straight segments are supported, found {op}")
        element.attrib.update({"d": path, "fill": "currentColor", "fill-rule": "nonzero",
                               "stroke": "none"})
    for child in element:
        strokes(child, width)


def check(base, names):
    dest = base / SRC.name
    dest.mkdir()
    shutil.copy2(SRC / "index.theme", dest)
    shutil.copytree(SRC / "symbolic", dest / "symbolic", symlinks=True)
    items = defaultdict(list)
    for alias in (dest / "symbolic").rglob("*-symbolic.svg"):
        target = alias.resolve()
        if target.stem in names and target.is_relative_to(dest / "symbolic"):
            items[target].append(alias.stem)
    assert {p.stem for p in items} == names, "Scan and icon theme differ"
    for p in items:
        tree = ET.parse(p)
        strokes(tree.getroot())
        tree.write(p, encoding="utf-8")
    icons = Gtk.IconTheme.new()
    icons.set_search_path([str(base), *icons.get_search_path()])
    icons.set_custom_theme(SRC.name)
    print("Glyphs", len(items), "Names", sum(map(len, items.values())))
    for size in (16, 20, 24, 32):
        ratios = []
        for p, aliases in items.items():
            ref = GdkPixbuf.Pixbuf.new_from_file_at_scale(
                str(SRC / p.relative_to(dest)), size, size, True).get_pixels()
            for alias in aliases:
                info = icons.lookup_icon(alias, size, Gtk.IconLookupFlags.FORCE_SIZE)
                assert info and Path(info.get_filename()).resolve() == p, alias
                images = []
                for rgb in [(1, .5, .5), (.1, .8, .25)]:
                    pb, symbolic = info.load_symbolic(Gdk.RGBA(*rgb, 1), None, None, None)
                    data = pb.get_pixels()
                    assert symbolic and max(data[3::4]) > 65, (alias, size)
                    images.append(data)
                assert images[0] != images[1], (alias, size)
                ratios.append(sum(images[0][3::4]) / sum(ref[3::4]))
        print(size, round(min(ratios), 3), round(max(ratios), 3))
    print("Names:", ", ".join(sorted(n for aliases in items.values() for n in aliases)))


if __name__ == "__main__":
    log = Path(sys.argv[1]).read_text()
    groups = [line[7:].split(", ") for line in log.splitlines() if line.startswith("Blank:")]
    if not groups:
        raise SystemExit("Pass the output of gtk_masks.py")
    names = {name for group in groups for name in group if name}
    if names:
        with tempfile.TemporaryDirectory(prefix="saikot1-mask-check-") as work:
            check(Path(work), names)
    else:
        print("No blank masks")
