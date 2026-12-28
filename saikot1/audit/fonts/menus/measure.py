"""Summarize private MenuProbe JSON for the two native Plasma profiles."""
from pathlib import Path
import csv
import json
import gzip
import sys

stored = {}

def rect(item):
    x, y, w, h = item["bounds"]
    return x, y, x + w, y + h

def margins(parent, item):
    a, b, c, d = rect(parent)
    x, y, r, s = rect(item)
    return min(x - a, y - b, c - r, d - s)

def by_type(items, prefix):
    return [t for t in items if t["class"].startswith(prefix)]

def snapshot(base, kind, type_name):
    path = base.with_name(base.name.replace("-menu.json", "-" + kind + ".json"))
    snap = stored[path.name] if stored else json.loads(path.read_text())
    window, = [w for w in snap["windows"] if by_type(w["items"], type_name) and (kind != "tray" or w["geometry"][3] > 120)]
    assert window["dpr"] == 1.25
    return snap, window["items"]

def measure(path):
    snap, menu = snapshot(path, "menu", "LeaveButtons")
    _, tray = snapshot(path, "tray", "PlasmoidItem")
    _, actions = snapshot(path, "leave", "WidgetMenuAction")
    fallback = path.stem.startswith("fallback-")
    if fallback:
        theme, requested, size = path.stem.split("-")[1], "NotoSans", "10"
    else:
        theme, requested, size = path.stem.split("-")[:3]
    label_family = "Noto Sans" if fallback else "Inter"
    family, pt = snap["font"], snap["points"]
    assert family.replace(" ", "") == requested and int(size) == pt
    labels = [i for i in menu if "truncated" in i and i.get("text")]
    body = next(i for i in labels if i["text"] == "Избранное")
    footer = sorted((i for i in menu if i["class"].startswith(("TabButton", "ToolButton", "OverflowMenuButton"))
                     and rect(i)[1] > 420), key=rect)
    footer_text = [i for i in labels if rect(i)[1] >= 441 and i["text"] in {c.get("text") for c in footer}]
    assert len(footer) in (3, 6) and len(footer_text) in (3, 5)
    assert all(t["family"] == label_family and t["points"] == pt for t in footer + footer_text)
    assert not any(t["truncated"] for t in footer_text)
    assert all(margins(next(c for c in footer if c["text"] == t["text"]), t) >= -.5 for t in footer_text)
    gaps = [rect(r)[0] - rect(l)[2] for l, r in zip(footer, footer[1:])]
    assert min(gaps) >= 0 and rect(footer[-1])[2] <= 656
    assert any("Завершение" in i["text"] for i in actions)
    assert all(rect(b)[1] >= rect(a)[3] for a, b in zip(actions, actions[1:]))
    assert all(t["advance"] + 24 <= t["bounds"][2] and t["lineheight"] < t["bounds"][3] for t in actions)
    title, = by_type(tray, "Heading")
    cells = [t for t in by_type(tray, "PlasmoidItem") if t.get("text")]
    cell_text = [t for t in by_type(tray, "Label") if t.get("text")]
    assert len(cells) == len(cell_text) == 5
    assert all(t["family"] == label_family and t["points"] == max(11, pt) for t in cell_text)
    assert all(margins(c, t) >= 0 for c, t in zip(cells, cell_text))
    header_gap = min(rect(t)[0] for t in by_type(tray, "ToolButton")) - rect(title)[2]
    assert all(t["family"] == family for t in [body, title] + actions)
    assert body["points"] == pt and all(t["points"] == pt for t in actions)
    assert header_gap >= 0 and not any(t.get("truncated") for t in [title] + cell_text)
    elided = [t["text"] for t in labels if t["truncated"]]
    return [theme, family, pt, label_family, len(footer), gaps[-1], int(footer[-1]["bounds"][2]),
            len(actions), min(t["bounds"][3] for t in actions), cell_text[0]["points"],
            round(header_gap, 1), " | ".join(elided)]

if __name__ == "__main__":
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["theme", "system_font", "pt", "footer_and_tray_font", "footer_buttons", "gap_before_exit_px",
                  "exit_width_px", "session_rows", "row_height_px", "tray_pt",
                  "tray_title_gap_px", "truncated_in_kickoff"])
    if len(sys.argv) > 1:
        paths = [p for d in sys.argv[1:] for p in sorted(Path(d).glob("*-*-menu.json"))]
    else:
        stored = json.loads(gzip.decompress(Path(__file__).with_name("measurements.json.gz").read_bytes()))
        paths = [Path(name) for name in stored if name.endswith("-menu.json")]
    assert len(paths) == 30
    for path in paths:
        out.writerow(measure(path))
