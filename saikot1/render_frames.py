"""Rebuild shared Plasma frames in both palettes, without writing the live profile."""
import json
from pathlib import Path

from controls import render
from instruments import render as instruments
from popups import build_popups


if __name__ == "__main__":
    root = Path(__file__).resolve().parent
    for name in ("tokens.json","light/tokens.json"):
        palette = json.loads((root/name).read_text())
        folder = root.parent/palette["shell"]
        build_popups(root/"base",folder,palette)
        render(folder,palette)
        instruments(folder,palette)
