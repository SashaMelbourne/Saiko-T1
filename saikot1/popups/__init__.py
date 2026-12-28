"""Generate matching KSvg surfaces, blur masks and outside shadows for Plasma 6."""
from pathlib import Path
import gzip
from .shell import build_shell
from xml.etree import ElementTree as ET


def _frame(source, colour, alpha, radius, margin):
    """Keep KDE's inset and shadow conventions, with one geometry for all variants."""
    template = ET.fromstring(gzip.decompress(source.read_bytes()))
    hints = {el.get("id"): el for el in template.iter() if "hint-" in el.get("id", "")}
    shadow = int(hints["shadow-hint-top-margin"].get("height")) if "shadow-hint-top-margin" in hints else 0
    size = 2 * (radius + shadow) + 32
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width=str(3*size), height=str(size),
                     viewBox=f"0 0 {3*size} {size}")
    # KSvg clips one neutral face to mask-* at the final window size.
    # KWin lights the rim. Without optics this is also the readable fallback.
    ET.SubElement(svg, "rect", id="hint-compose-over-border", width="1", height="1", fill="none")
    defs = ET.SubElement(svg, "defs")

    # Preserve the existing inset and radial join. Small tips need only a
    # contact shadow, not the elevation of a large applet.
    shadow_gain = .48 if radius <= 14 else 1.

    def shadow_fill(name, x, y):
        # The gradient ends at the curve itself. No black veil underneath the glass.
        if x and y:
            grad = ET.SubElement(defs, "radialGradient", id=name, cx=str(int(x<0)), cy=str(int(y<0)), r="1")
        else:
            grad = ET.SubElement(defs, "linearGradient", id=name, x1=str(int(x<0)), y1=str(int(y<0)),
                                 x2=str(int(x>0)), y2=str(int(y>0)))
        for p, opacity in [(0, .076), (.18, .066), (.42, .042), (.68, .018), (.88, .003), (1, 0)]:
            distance = (radius+p*shadow)/(radius+shadow) if x and y else p
            ET.SubElement(grad, "stop", offset=f"{distance:.6f}", **{"stop-opacity": f"{opacity * shadow_gain:.5g}", "stop-color": "#000000"})
        return f"url(#{name})"

    # KDE's opaque theme is also used by renderers without alpha blending.
    for index, prefix in enumerate(("", "mask-", "shadow-")):
        if prefix == "shadow-" and not shadow:
            continue
        outside = prefix == "shadow-"
        r = radius + (shadow if outside else 0)
        for y, vert in [(-1, "top"), (0, ""), (1, "bottom")]:
            for x, horiz in [(-1, "left"), (0, ""), (1, "right")]:
                part = vert+horiz or "center"
                offset_x = index*size + (0 if x == -1 else r if x == 0 else r+32)
                offset_y = 0 if y == -1 else r if y == 0 else r+32
                group = ET.SubElement(svg, "g", id=prefix+part, transform=f"translate({offset_x},{offset_y})")
                attrs = {"fill": "none"}
                if part == "center":
                    attrs = {"fill": colour, "fill-opacity": str(alpha)}
                if prefix == "mask-":
                    attrs = {"fill":"#000000"}
                elif outside:
                    attrs = {"fill": shadow_fill("fade-"+part,x,y)} if x or y else {"fill":"none"}
                if x and y:
                    # Preserve the same quarter circle for the face and its mask.
                    def point(a, b):
                        return f"{a if x<0 else r-a},{b if y<0 else r-b}"
                    sweep = int(x != y)
                    if outside:
                        shape = (f"M{point(0,0)} H{r if x<0 else 0} L{point(r,shadow)} "
                                 f"A{radius},{radius} 0 0 {sweep} {point(shadow,r)} L{point(0,r)}Z")
                    else:
                        shape = (f"M{point(r,r)} L{point(r,0)} A{r},{r} 0 0 {sweep} {point(0,r)}Z")
                    ET.SubElement(group, "path", d=shape, **attrs)
                else:
                    if outside and (x or y):
                        # Make every shadow tile as wide as its rounded corners.
                        ET.SubElement(group, "rect", width=str(r if x else 32),
                                      height=str(r if y else 32), fill="none")
                    n = shadow if outside else radius
                    ET.SubElement(group, "rect", width=str(n if x else 32), height=str(n if y else 32),
                                  x=str(radius if outside and x>0 else 0),
                                  y=str(radius if outside and y>0 else 0), **attrs)

    for name, el in hints.items():
        if name == "hint-tile-center":
            continue
        w, h = el.get("width"), el.get("height")
        if name.startswith("hint-") and name.endswith("-margin"):
            if name in ("hint-top-margin", "hint-bottom-margin"):
                h = str(margin)
            else:
                w = str(margin)
        ET.SubElement(svg, "rect", id=name, width=w, height=h, fill="none")
    return gzip.compress(ET.tostring(svg, encoding="utf-8"), mtime=0)


def build_popups(raw: Path, theme: Path, tokens: dict):
    """Write all 8 assets without changing the source SVGs or global settings."""
    for variant in ("", "translucent", "solid", "opaque"):
        for key, file in (("popup","dialogs/background.svgz"), ("tooltip","widgets/tooltip.svgz")):
            target = theme/variant/file
            target.parent.mkdir(parents=True, exist_ok=True)
            # Plasma ComboBox and Menu share solid/widgets/tooltip with inline
            # tips. They overlay text in the same window, outside KWin's blur.
            # Only standalone popups can safely show the surface behind them.
            solid = variant in ("solid", "opaque")
            alpha = 1 if solid else tokens["alpha"][key]
            target.write_bytes(_frame(raw/variant/file, tokens["color"][key], alpha,
                                      tokens["radius"][key], tokens["space"][key]))
    # The opaque fallback also uses rounded corners, and keeps the original
    # compositor shadow hint only where the compositor is available.
    for variant in ("solid", "opaque"):
        source = (Path(__file__).parent/"base/widgets/solid-background.svgz" if variant == "solid"
                  else raw/"opaque/dialogs/background.svgz")
        (theme/variant/"widgets/background.svgz").write_bytes(
            _frame(source, tokens["color"]["popup"], 1, tokens["radius"]["popup"], 4))
    build_shell(raw, theme, tokens)
