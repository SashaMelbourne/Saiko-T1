"""Build the light Plasma desktop theme without changing the dark package."""
from pathlib import Path
from copy import deepcopy
import gzip
import json
import re
import shutil
from xml.etree import ElementTree as ET

if __package__ and "." in __package__:
    from ..instruments import render as instruments
    from ..controls import render as build_controls
    from ..popups import build_popups
    from ..popups.glass import banner_glass, panel_glass
else:  # saikot1/build.py imports light.shell directly
    from instruments import render as instruments
    from controls import render as build_controls
    from popups import build_popups
    from popups.glass import banner_glass, panel_glass


def _panel_glass(data, t):
    svg = ET.fromstring(panel_glass(data, t["panelOptics"]))
    # On a white desktop the panel and wallpaper are only a few shades
    # apart. Reuse the narrowest reflection to define the contour without
    # changing any corner bounds, shadows or panel padding.
    for group in svg.findall("{*}g"):
        if not re.fullmatch(r"(north-|south-)?(top|bottom|left|right|(?:top|bottom)(?:left|right))",
                            group.get("id", "")):
            continue
        edge = deepcopy(group[-1])
        edge.set("fill", t["color"]["highlight"])
        edge.set("opacity", str(t["panelOptics"]["contour"]))
        group.insert(1, edge)
    return ET.tostring(svg, encoding="unicode")


def _panels(src, dest, t):
    colors = t["color"]
    values = {f"{section}.{key}": val for section, group in t.items()
              if isinstance(group, dict) for key, val in group.items()}
    shine, panel = (bytes.fromhex(colors[k][1:]) for k in ("shine", "panel"))
    values.update(
        topScale=round(t["radius"]["top"] / 17, 10),
        dockScale=round(t["radius"]["dock"] / 24, 10),
        glassMid="#" + bytes(round(.35*a + .65*b) for a, b in zip(shine, panel)).hex(),
    )
    for name in ("panel-background", "tasks", "line"):
        data = (src / "templates" / f"{name}.svg.in").read_text()
        data = re.sub(r"@([a-zA-Z.]+)@", lambda m: str(values[m[1]]), data)
        if name == "panel-background":
            data = _panel_glass(data, t)
            (dest / "widgets/saikot1-banner.svg").write_text(banner_glass(data, t["space"]["popup"]))
            (dest / "translucent/widgets/panel-background.svg").write_text(data)
        elif name == "tasks":
            # The CSS fallback matters in previews without a KSvg colour set.
            data = data.replace("color:#fcfcfc", "color:" + colors["text"])
        if name == "line":
            (dest / "widgets" / f"{name}.svgz").write_bytes(gzip.compress(data.encode(), mtime=0))
        else:
            (dest / "widgets" / f"{name}.svg").write_text(data)


def build(project: Path, tokens: dict):
    """Regenerate the companion theme. The active KDE palette supplies text and accents."""
    project = Path(project)
    src = Path(__file__).resolve().parents[1]
    dark = json.loads((src / "tokens.json").read_text())
    source = project / dark["shell"]
    dest = project / tokens["shell"]
    if dest.name != "saiko-t1-dock-light" or dest.parent != project or dest.is_symlink():
        raise ValueError(f"Unexpected light Plasma output path: {dest}")
    shutil.copytree(source, dest, dirs_exist_ok=True)
    meta = dest / "metadata.json"
    info = json.loads(meta.read_text())
    info["KPlugin"].update({
        "Id": dest.name, "Name": tokens["name"],
        "Description": "Light glass panels, menus and tooltips for Plasma 6",
        "Description[ru]": "Светлые стеклянные панели, меню и подсказки для Plasma 6",
    })
    meta.write_text(json.dumps(info, ensure_ascii=False, indent=4) + "\n")
    _panels(src, dest, tokens)
    build_popups(src / "base", dest, tokens)
    build_controls(dest, tokens)
    instruments(dest, tokens)
    return dest
