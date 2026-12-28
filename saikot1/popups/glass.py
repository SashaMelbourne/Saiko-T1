"""Inset reflections for KSvg. All paths stay inside the existing blur mask."""
from xml.etree import ElementTree as ET


def reflections(svg, material, prefix="", corner=None, strength=1, *, mirrored_inset=None):
    """Keep illumination continuous where scalable edges meet fixed corners."""
    namespace = svg.tag[:-3]
    defs = svg.find(namespace+"defs")
    for group in svg.findall(namespace+"g"):
        name = group.get("id", "")
        if not name.startswith(prefix):
            continue
        edge = name[len(prefix):]
        if edge not in ("top", "bottom", "left", "right", "topleft", "topright", "bottomleft", "bottomright"):
            continue
        base = group[0]
        x = -1 if "left" in edge else 1 if "right" in edge else 0
        y = -1 if "top" in edge else 1 if "bottom" in edge else 0
        horizontal = material["top" if y < 0 else "bottom"]
        if mirrored_inset is not None:
            # Desktop frames mirror a top-left tile and include a shadow
            # outside the face. Keep the reflection on the face only.
            base = group[-1]
            dx, dy = abs(x) * mirrored_inset, abs(y) * mirrored_inset
            group = ET.SubElement(group, namespace+"g", transform=f"translate({dx},{dy})")
            x, y = -abs(x), -abs(y)
        if x and y:
            r = corner
            # Each arc joins the horizontal rim to the side at the same
            # brightness. Mirrored tiles already have their local y reversed.
            ref = "glint-"+name
            gradient = ET.SubElement(defs, namespace+"linearGradient", id=ref,
                                     x1="0", y1=str(int(y>0)), x2="0", y2=str(int(y<0)))
            for at, level in ((0, horizontal), (1, material["side"])):
                ET.SubElement(gradient, namespace+"stop", offset=str(at),
                              **{"stop-color":"#ffffff", "stop-opacity":str(level)})

            def point(a, b):
                return f"{a if x<0 else r-a:g},{b if y<0 else r-b:g}"
        else:
            width, height = float(base.get("width")), float(base.get("height"))

        layers = [(material["falloff"], .12), (2.4, .21), (.92, .67)]
        if "contour" in material:
            layers = [(material["falloff"],.042),(4.1,.058),(2.6,.107),(1.54,.18),(.86,.613)]
        for depth, weight in layers:
            opacity = strength * weight
            if x and y:
                sweep = int(x != y)
                path = (f"M{point(r,0)} A{r},{r} 0 0 {sweep} {point(0,r)} L{point(depth,r)} "
                        f"A{r-depth:g},{r-depth:g} 0 0 {1-sweep} {point(r,depth)}Z")
                ET.SubElement(group, namespace+"path", d=path, opacity=f"{opacity:.5f}", fill=f"url(#{ref})")
            else:
                level = horizontal if y else material["side"]
                ET.SubElement(group, namespace+"rect", x=f"{width-depth if x>0 else 0:g}",
                              y=f"{height-depth if y>0 else 0:g}", width=f"{depth if x else width:g}",
                              height=f"{depth if y else height:g}", fill="#ffffff", opacity=f"{level*opacity:.6f}")


def banner_glass(panel, margin):
    """Use the dock tiles as a standalone FrameSvg with popup content margins."""
    ET.register_namespace("", "http://www.w3.org/2000/svg")
    svg = ET.fromstring(panel)
    for group in svg.findall("{*}g"):
        name = group.get("id", "")
        if not name.startswith("south-"):
            svg.remove(group)
            continue
        group.set("id", name.removeprefix("south-"))
        if name.startswith("south-hint-"):
            axis = "width" if "left" in name or "right" in name else "height"
            group[0].set(axis, str(margin))
    return ET.tostring(svg, encoding="unicode")


def panel_glass(text, material):
    ET.register_namespace("", "http://www.w3.org/2000/svg")
    svg = ET.fromstring(text)
    # Panel paths are in local coordinates. Their group transform applies
    # the configured end-cap radius to both the body and its reflections.
    for prefix, radius in [("north-", 17), ("south-", 24), ("", 17)]:
        reflections(svg, material, prefix, radius, .93)
    return ET.tostring(svg, encoding="unicode")
