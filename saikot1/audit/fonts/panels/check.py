"""Summarise the live Qt Quick item measurements, failing on invalid coverage."""
import csv
import json
import sys
from pathlib import Path

root = Path(sys.argv[1])
writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
writer.writerow(("session", "theme", "scale", "family", "pt", "clock", "px", "HH:MM_min",
                 "HH:MM_max", "left", "middle", "right", "dock", "labels", "elided", "too_wide"))
families = ("Inter", "Noto Sans", "Adwaita Sans", "Cantarell", "DejaVu Sans", "Liberation Sans")
cases = [(family, size) for family in families for size in (10, 12)] + [("Inter", 14), ("DejaVu Sans", 14)]
short = [("Inter", 10), ("DejaVu Sans", 14)]


def read(path):
    data = json.loads(path.read_text())
    panels = data["panels"]
    assert len(panels) == 4, path
    top = sorted((p for p in panels if p["y"] == 0), key=lambda p: p["x"])
    assert len(top) == 3, path
    assert all(a["x"] + a["w"] <= b["x"] for a, b in zip(top, top[1:])), path
    dock, = [p for p in panels if p["y"] > 0]
    assert 0 <= dock["x"] and dock["x"] + dock["w"] <= 1920 / dock["dpr"] + 1, path
    labels = [label for panel in top for label in panel["labels"]]
    assert len(labels) >= 9, path
    time, = [label for label in top[0]["labels"] if "clockMax" in label]
    return data["system"], top, dock, labels, time


for session, scales in [("results", (1, 1.25, 1.5, 2)), ("restart", (1.25,))]:
    for theme in ("light", "dark"):
        for scale in scales:
            for family, size in (short if scale in (1, 2) else cases):
                name = f"{theme}-{scale}-{family.replace(' ', '_')}-{size}.json"
                system, top, dock, labels, time = read(root / session / name)
                assert (system["family"], system["pt"]) == (family, size), name
                assert all(p["dpr"] == scale for p in top + [dock]), name
                if session == "restart":
                    assert time["family"] == family, name
                writer.writerow((session, theme, scale, family, size, time["family"], time["px"],
                                 time["clockMin"], time["clockMax"], *(p["w"] for p in top), dock["w"],
                                 len(labels), sum(label["truncated"] for label in labels),
                                 sum(label["contentW"] > label["w"] + .1 for label in labels)))

for kerning in ("on", "off"):
    for value in ("11:11", "18:08"):
        _, _, _, _, item = read(root / "clock" / f"{kerning}-{value.replace(':', '')}.json")
        assert item["text"] == value and item["family"] == "Liberation Sans"
        assert item["kerning"] == (kerning == "on")
        print(f'{kerning} {value}   text {item["contentW"]}   box {item["w"]}', file=sys.stderr)
