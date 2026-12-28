"""Small Plasma indicators and list surfaces shared by applets and OSD."""
import gzip
from pathlib import Path
import re
from xml.etree import ElementTree as ET
from .glass import reflections

BASE = Path(__file__).parent / "base"


def _write(dest, svg):
    dest.parent.mkdir(parents=True, exist_ok=True)
    data = ET.tostring(svg, encoding="utf-8", xml_declaration=True)
    dest.write_bytes(gzip.compress(data, mtime=0))


def _read(asset):
    data = gzip.decompress(asset.read_bytes()).decode()
    for prefix, namespace in re.findall(r'xmlns:([\w-]+)="([^"]+)"', data):
        if not prefix.startswith("ns"):
            ET.register_namespace(prefix, namespace)
    ET.register_namespace("", "http://www.w3.org/2000/svg")
    return ET.fromstring(data)


def _fill(node, color, opacity):
    for attr in ("class", "style", "opacity"):
        node.attrib.pop(attr, None)
    if color == "currentColor":
        # Independent from Plasma's selection colour, follows the wallpaper.
        node.set("class", "ColorScheme-TooltipFocus")
    node.set("fill", color)
    node.set("fill-opacity", str(opacity))


def _rows(theme, tokens, name, margin):
    colors, alpha = tokens["color"], tokens["alpha"]
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width="60", height="180")
    ET.SubElement(svg, "style", id="current-color-scheme", type="text/css").text = (
        ".ColorScheme-TooltipFocus { color: " + colors["accent"] + "; }")
    states = {"normal": 0, "section": .035, "hover": alpha["highlight"], "pressed": alpha["selected"]}
    radius = tokens["radius"]["item"]
    if name == "menubaritem":
        del states["section"]
    elif name == "listitem":
        # DefaultListItemBackground stacks hover over pressed. Budget the
        # two fills together, matching the selected+hover state of viewitem.
        total = alpha["selectedHover"]
        hover = total * alpha["highlight"] / (alpha["highlight"] + alpha["selected"])
        states["hover"] = round(hover, 5)
        states["pressed"] = round((total - hover) / (1 - hover), 5)
        # PlasmaExtras.ListItem and PlasmaComponents.ToolBar both look up
        # this exact, unprefixed id. Only one line should be painted.
        ET.SubElement(svg, "rect", id="separator", x="0", y="176", width="40", height="1",
                      fill=colors["highlight"], **{"fill-opacity": str(alpha["divider"])})
    elif name == "pager":
        # Multi-row pagers can show a desktop in just 9 px. KSvg draws
        # both corner tiles at their full height even on small previews.
        radius = min(radius, 4)
        states = {"normal": .035, "hover": alpha["highlight"], "active": alpha["selected"]}
    for row, (state, opacity) in enumerate(states.items()):
        for side in ("left", "right", "top", "bottom"):
            wide = side in ("left", "right")
            ET.SubElement(svg, "rect", id=f"{state}-hint-{side}-margin", fill="none",
                          width=str(margin) if wide else "1", height="1" if wide else str(margin))
        for col, sx in [("left", 1), ("", 1), ("right", -1)]:
            for line, sy in [("top", 1), ("", 1), ("bottom", -1)]:
                x = {"left":0, "":radius, "right":2*radius+12}[col]
                y = 44*row + {"top":0, "":radius, "bottom":2*radius+12}[line]
                part = line+col or "center"
                group = ET.SubElement(svg, "g", id=f"{state}-{part}", transform=f"translate({x},{y}) scale({sx},{sy})")
                if line and col:
                    node = ET.SubElement(group, "path", d=f"M0 {radius} A{radius} {radius} 0 0 1 {radius} 0 V{radius}Z")
                else:
                    node = ET.SubElement(group, "rect", width=str(radius if col else 12), height=str(radius if line else 12))
                _fill(node, "currentColor" if state in ("pressed", "active") else colors["highlight"], opacity)
    _write(theme/"widgets"/(name+".svgz"), svg)


def _bands(theme, tokens):
    """Keep KDE insets but let the dialog supply the material under its header and footer."""
    for name, margin, prefixes in (("plasmoidheading", 6, ("header-", "footer-")),
                                   ("toolbar", 4, ("",))):
        size = 2 * margin + 32
        svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg",
                         width=str(size), height=str(size * len(prefixes)))
        ET.SubElement(svg, "rect", id="hint-stretch-borders", width="4", height="4", fill="none")
        for side in ("left", "right", "top", "bottom"):
            wide = side in ("left", "right")
            ET.SubElement(svg, "rect", id=f"hint-{side}-margin", fill="none",
                          width=str(margin if wide else 1), height=str(1 if wide else margin))
        for index, prefix in enumerate(prefixes):
            # ToolBar draws listitem/separator itself. PlasmoidHeading
            # needs a line only along the edge facing its content.
            seam = {"header-": "bottom", "footer-": "top"}.get(prefix)
            for row, y in (("top", 0), ("", margin), ("bottom", size-margin)):
                for col, x in (("left", 0), ("", margin), ("right", size-margin)):
                    tile = ET.SubElement(svg, "g", id=prefix+(row+col or "center"),
                                         transform=f"translate({x},{index*size+y})")
                    width = str(margin if col else 32)
                    ET.SubElement(tile, "rect", width=width, height=str(margin if row else 32),
                                  fill="none")
                    if row == seam:
                        line = ET.SubElement(tile, "rect", width=width, height="1",
                                             y=str(margin-1 if row == "bottom" else 0))
                        _fill(line, tokens["color"]["highlight"], tokens["alpha"]["divider"])
        _write(theme/"widgets"/(name+".svgz"), svg)


def _meters(raw, theme, tokens):
    # Keep KDE's native thickness, end caps and minimum-width hints. One fill
    # per segment avoids stacking a coloured edge on the active portion.
    for direction in ("horizontal", "vertical"):
        file = Path("widgets") / f"bar_meter_{direction}.svgz"
        svg = _read(raw/file)
        for group in list(svg.iter()):
            key = group.get("id", "")
            if not key.startswith(("bar-active-", "bar-inactive-")):
                continue
            active = key.startswith("bar-active-")
            for child in list(group):
                if child.get("class") == "ColorScheme-ButtonBackground":
                    _fill(child, "currentColor" if active else tokens["color"]["highlight"],
                          1 if active else tokens["alpha"]["selected"])
                else:
                    group.remove(child)
        _write(theme/file, svg)


def _panels(theme):
    # The opaque fallback must keep the same panel outline, insets and padding.
    panel = theme/"widgets/panel-background.svg"
    if not panel.is_file():
        return  # Standalone popup test build
    opaque = re.sub(r'fill-opacity="[0-9.]+"', 'fill-opacity="1"', panel.read_text())
    opaque = re.sub(r'(?<=;)opacity:[0-9.]+;', 'opacity:1;', opaque)
    for variant in ("solid", "opaque"):
        dest = theme/variant/"widgets/panel-background.svg"
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(opaque)


def _widget_frame(tokens, margin, shadow, *, blurred=False, separate=False):
    # Applet containers draw the shadow inside the frame. The distinct
    # TranslucentBackground asset instead expands a separate shadow frame.
    r = tokens["radius"]["popup"]
    tile = r + shadow
    size = 2 * tile + 32
    prefixes = ["", "mask-", "shadow-"]
    if blurred:
        # Plasma's BasicAppletContainer asks for blurred-mask explicitly.
        # KSvg constructs the companion mask name by prepending mask-.
        prefixes += ["blurred-", "blurred-mask-", "mask-blurred-"]
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg",
                     width=str(size * len(prefixes)), height=str(size))
    defs = ET.SubElement(svg, "defs")
    for kind in ("corner", "horizontal", "vertical"):
        if kind == "corner":
            gradient = ET.SubElement(defs, "radialGradient", id=kind, cx="1", cy="1", r="1")
        else:
            gradient = ET.SubElement(defs, "linearGradient", id=kind, x1="1", y1="1",
                                     x2="0" if kind == "vertical" else "1",
                                     y2="0" if kind == "horizontal" else "1")
        for p, opacity in [(0, .076), (.18, .066), (.42, .042), (.68, .018), (.88, .003), (1, 0)]:
            offset = (r + p * shadow) / tile if kind == "corner" else p
            ET.SubElement(gradient, "stop", offset=f"{offset:.6f}",
                          **{"stop-opacity": str(opacity), "stop-color": "#000000"})
    ET.SubElement(svg, "rect", id="hint-stretch-borders", width="5", height="4", fill="none")
    for index, prefix in enumerate(prefixes):
        mask = prefix in ("mask-", "blurred-mask-", "mask-blurred-")
        only_shadow = prefix == "shadow-"
        if not mask and not only_shadow:
            ET.SubElement(svg, "rect", id=prefix+"hint-compose-over-border",
                          width="1", height="1", fill="none")
        inset = shadow if only_shadow or not separate else 0
        edge = r + inset
        # Popup/Dialog/Drawer use the plain prefix over potentially sharp
        # content. BasicAppletContainer asks for blurred only with GPU blur.
        alpha = tokens["alpha"]["popup" if prefix == "blurred-" else "popover"]
        for side in ("left", "right", "top", "bottom"):
            wide = side in ("left", "right")
            for hint, n in [("margin", shadow if only_shadow and separate else margin), ("inset", inset)]:
                # Even a zero inset needs a measurable KSvg hint.
                length = str(n or .000001)
                ET.SubElement(svg, "rect", id=f"{prefix}hint-{side}-{hint}", fill="none",
                              width=length if wide else "4", height="4" if wide else length)
        # Mirroring entire slices keeps the radial falloff concentric with
        # the same quarter circle used by the visible face and blur mask.
        for row, y, sy in (("top", 0, 1), ("", edge, 1), ("bottom", 2*edge+32, -1)):
            for col, x, sx in (("left", 0, 1), ("", edge, 1), ("right", 2*edge+32, -1)):
                part = row+col or "center"
                group = ET.SubElement(svg, "g", id=prefix+part,
                                      transform=f"translate({index*size+x},{y}) scale({sx},{sy})")
                if row and col:
                    arc = f"M{edge} {inset} A{r} {r} 0 0 0 {inset} {edge}"
                    if inset:
                        ET.SubElement(group, "path", d=arc+f" H0 V0 H{edge}Z",
                                      fill="none" if mask else "url(#corner)")
                    body = ET.SubElement(group, "path", d=arc+f" H{edge}Z")
                else:
                    if inset and (row or col):
                        side = "horizontal" if row else "vertical"
                        ET.SubElement(group, "rect", width=str(inset if col else 32),
                                      height=str(inset if row else 32),
                                      fill="none" if mask else f"url(#{side})")
                    body = ET.SubElement(group, "rect", x=str(inset if col else 0), y=str(inset if row else 0),
                                         width=str(r if col else 32), height=str(r if row else 32))
                # The centre supplies the entire face through its rounded
                # mask. Leave room for the shadow and inner rim only.
                if only_shadow or (not mask and part != "center"):
                    body.set("fill", "none")
                else:
                    _fill(body, "#000000" if mask else tokens["color"]["popup"], 1 if mask else alpha)
    reflections(svg, tokens["glass"], corner=r, strength=.7, mirrored_inset=0 if separate else shadow)
    if blurred:
        reflections(svg, tokens["glass"], "blurred-", corner=r, strength=.7, mirrored_inset=shadow)
    return svg


def _backgrounds(raw, theme, tokens):
    file = Path("widgets/background.svgz")
    for variant in ("", "translucent"):
        original = _read((BASE if variant == "translucent" else raw)/file)
        margin = int(original.find(".//*[@id='hint-left-margin']").get("width"))
        shadow = int(original.find(".//*[@id='hint-left-inset']").get("width"))
        _write(theme/variant/file, _widget_frame(tokens, margin, shadow, blurred=True))
    _write(theme/"widgets/translucentbackground.svgz", _widget_frame(tokens, 6, 6, separate=True))


def _notes(theme, tokens):
    # Notes uses a single SvgItem, scaled to the entire applet, with 7%
    # text margins. The applet forces #202020 or #dfdfdf in BOTH themes.
    # The two transparent panel modes bypass this SVG altogether.
    paper = {
        "white": "#f8f8f8", "black": "#191919",
        "red": "#ffaba4", "orange": "#ffc591", "yellow": "#ffe395",
        "green": "#a5e3ba", "blue": "#a6d6ff", "pink": "#f8badc",
        "translucent": "#f8f8f8", "translucent-light": "#191919",
        "transluscent": "#f8f8f8",  # Legacy spelling in the Breeze resource.
    }
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width="1024", height="768")
    defs = ET.SubElement(svg, "defs")
    edge = ET.SubElement(defs, "linearGradient", id="edge", x1="0", y1="0", x2="0", y2="1")
    for offset, color, strength in ((0, "#ffffff", .24), (.52, "#ffffff", .06), (1, "#000000", .08)):
        ET.SubElement(edge, "stop", offset=str(offset),
                      **{"stop-color": color, "stop-opacity": str(strength)})
    radius = tokens["radius"]["popup"]
    for index, (name, color) in enumerate(paper.items()):
        tile = ET.SubElement(svg, "g", id=name+"-notes",
                             transform=f"translate({index%4*256},{index//4*256})")
        ET.SubElement(tile, "rect", width="256", height="256", fill="none")
        # Thin shadow outside the paper, never underneath the text.
        for inset, strength in ((3, .035), (5, .075)):
            ET.SubElement(tile, "rect", x=str(inset), y=str(inset),
                          width=str(256-inset*2), height=str(256-inset*2), rx=str(radius+6-inset),
                          fill="none", stroke="#000000",
                          **{"stroke-width": "2", "stroke-opacity": str(strength)})
        density = "popup" if name.startswith("transl") else "popover"
        ET.SubElement(tile, "rect", x="6", y="6", width="244", height="244", rx=str(radius),
                      fill=color, stroke="url(#edge)", **{"fill-opacity": str(tokens["alpha"][density])})
    _write(theme/"widgets/notes.svgz", svg)


def _symbols(theme, tokens):
    _rows(theme, tokens, "pager", 1)
    for asset in ("icons/osd", "icons/notification"):
        file = Path(asset+".svgz")
        svg = _read(BASE/file)
        for node in svg.iter():
            if node.get("class") != "ColorScheme-ButtonFocus":
                continue
            node.set("class", "ColorScheme-TooltipFocus")
        _write(theme/file, svg)


def build_shell(raw, theme, tokens):
    _rows(theme, tokens, "listitem", 6)
    _rows(theme, tokens, "menubaritem", 8)
    _bands(theme, tokens)
    _meters(raw, theme, tokens)
    _panels(theme)
    _backgrounds(raw, theme, tokens)
    _notes(theme, tokens)
    _symbols(theme, tokens)
