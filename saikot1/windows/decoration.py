"""Generate native Aurorae v2 frame slices for the KWin title bar."""
from pathlib import Path
import math
import os

NAME = "SaikoT1"
LIBRARY = "org.kde.kwin.aurorae.v2"
THEME = "__aurorae__svg__" + NAME
PLUGIN_ROOT = next((p for p in (Path("/usr/lib/qt6/plugins"), Path("/usr/lib64/qt6/plugins"), *Path("/usr/lib").glob("*-linux-gnu/qt6/plugins")) if (p/"styles").is_dir()), Path("/usr/lib/qt6/plugins"))
if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
    PLUGIN_ROOT = Path(tools)/"lib/qt-6/plugins"
PLUGIN = PLUGIN_ROOT / "org.kde.kdecoration3" / (LIBRARY + ".so")
GROUP = "org.kde.kdecoration2"
BUTTONS = {
    "close": "M10 9L20 19 M20 9L10 19",
    "maximize": "M9.5 16.5L15 11L20.5 16.5",
    "minimize": "M9.5 11.5L15 17L20.5 11.5",
    "restore": "M15 8.5L20.5 14L15 19.5L9.5 14Z",
    "alldesktops": "M12 8H18L17.5 12L20 15.5H10L12.5 12Z M15 16V20",
    "keepabove": "M10 14L15 9L20 14 M10 19L15 14L20 19",
    "keepbelow": "M10 9L15 14L20 9 M10 14L15 19L20 14",
    "shade": "M9 10H21 M10.5 18L15 13.5L19.5 18",
    "help": "M11 11.5C11 7 19 7 19 11.5C19 14 15 14 15 16 M15 19.2V19.6",
    "appmenu": "M9.5 10H20.5 M9.5 14H20.5 M9.5 18H20.5",
}


def settings():
    return {("kwinrc", GROUP, "library"): LIBRARY, ("kwinrc", GROUP, "theme"): THEME}


def button(path, tokens):
    colors, alpha = tokens["color"], tokens["alpha"]
    size = tokens["window"]["titleButton"]
    hover = tokens["window"]["titleHover"]
    inset = (size-hover)//2
    lines = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{8*size}" height="{size}">',
             '<rect id="hint-stretch-borders" width="1" height="1" fill-opacity="0"/>']
    for i, state in enumerate(("active", "hover", "pressed", "deactivated", "inactive",
                               "hover-inactive", "pressed-inactive", "deactivated-inactive")):
        ink = colors["secondary" if state == "inactive" else "text"]
        opacity = .34 if state.startswith("deactivated") else 1
        fill = alpha["highlight"] if state.startswith("hover") else alpha["pressed"] if state.startswith("pressed") else 0
        lines += [f'<g id="{state}-center" transform="translate({size*i},0)">',
                  f'<rect width="{size}" height="{size}" fill-opacity="0"/>',
                  f'<rect x="{inset}" y="{inset}" width="{hover}" height="{hover}" rx="{tokens["radius"]["item"]}" fill="white" fill-opacity="{fill}"/>',
                  f'<path transform="translate({size/2-15:g},{size/2-14:g})" d="{path}" stroke="{ink}" stroke-opacity="{opacity}" stroke-width="1.45" stroke-linecap="round" stroke-linejoin="round" fill="none"/>',
                  '</g>']
    return '\n'.join(lines+['</svg>',''])


def frame(tokens, pad):
    """One neutral sheet. Keep the shadow outside it, the blur mask inside."""
    radius = tokens["radius"]["header"]
    c = tokens["color"]["window"]
    alpha = tokens["window"]["chrome"]
    lines = ['<svg xmlns="http://www.w3.org/2000/svg" width="360" height="128">',
             '<rect id="hint-stretch-borders" width="1" height="1" fill-opacity="0"/>']
    # Each corner is drawn from the outer corner towards the frame centre.
    # The lower corners only contribute a shadow, the client retains its bounds.
    for mask in (False, True):
        # KWin insets the non-maximized mask by one pixel on each side.
        p = pad - int(mask)
        prefix = "mask" if mask else "decoration"
        ink = "#ffffff" if mask else c
        opacity = 1 if mask else alpha
        fill = f'fill="{ink}" fill-opacity="{opacity}"'
        for i, (part, sx, sy) in enumerate((
            ("topleft",1,1), ("top",0,1), ("topright",-1,1),
            ("left",1,0), ("center",0,0), ("right",-1,0),
            ("bottomleft",1,-1), ("bottom",0,-1), ("bottomright",-1,-1))):
            # The shadow follows the same arc at both ends. Keep the lower
            # blur mask out of the client area, which belongs to the app.
            r = radius if sy == 1 or (sy == -1 and not mask) else 0
            w, h = (p+radius if sx else 16), (p+r if sy else 16)
            x = (180 if mask else 0) + (i%3)*56 + (w if sx < 0 else 0)
            y = (i//3)*46 + (h if sy < 0 else 0)
            lines += [f'<g id="{prefix}-{part}" transform="translate({x},{y}) scale({sx or 1},{sy or 1})">',
                      f'<rect width="{w}" height="{h}" fill-opacity="0"/>']
            if not mask and (sx or sy):
                # Concentric strokes continue into the adjacent straight slice.
                for j in range(p):
                    # Match the soft corner continuation in optics.h.
                    a = round(.115 * math.exp(-j/13.) * (1-j/p)**1.5, 4)
                    n = p-j
                    if sx and sy:
                        rad = r+j
                        corner = p+r
                        inner = f'A{rad} {rad} 0 0 1 {corner} {n}' if rad else ''
                        edge = (f'M{n} {corner}{inner}H{w}V{n-1}H{corner}'
                                f'A{rad+1} {rad+1} 0 0 0 {n-1} {corner}Z')
                    else:
                        edge = f'M0 {n-1}H{w}v1H0Z' if sy else f'M{n-1} 0V{h}h1V0Z'
                    lines.append(f'<path d="{edge}" fill="#000" fill-opacity="{a}"/>')
            if sy == 1 and sx:
                lines.append(f'<path d="M{p} {h}A{r} {r} 0 0 1 {w} {p}V{h}Z" {fill}/>')
            elif sy != -1:
                x0, y0 = p if sx else 0, p if sy else 0
                lines.append(f'<rect x="{x0}" y="{y0}" width="{w-x0}" height="{h-y0}" {fill}/>')
            lines.append('</g>')
    return '\n'.join(lines+['</svg>',''])


def build(tokens, target):
    target.mkdir(parents=True, exist_ok=True)
    pad = 24
    size = tokens["window"]["titleButton"]
    # The visible hover lies inside a larger pointer target.
    edge = tokens["window"]["titleInset"] - (size - tokens["window"]["titleHover"])//2
    icon = 18
    for name, path in BUTTONS.items():
        (target/(name+".svg")).write_text(button(path,tokens))
    (target/"decoration.svg").write_text(frame(tokens,pad))
    (target/"metadata.desktop").write_text(
        f"[Desktop Entry]\nName={tokens['name']}\nType=Service\nX-KDE-PluginInfo-Name={NAME}\n"
        "X-KDE-PluginInfo-License=GPL-2.0-or-later\n")
    def rgb(key):
        return ",".join(map(str,bytes.fromhex(tokens["color"][key][1:])))
    (target/(NAME+"rc")).write_text(f"""[General]
ActiveTextColor={rgb("text")}
InactiveTextColor={rgb("secondary")}
TitleAlignment=Center
TitleVerticalAlignment=Center
Animation={tokens["motion"]["feedback"]}
ButtonGroupHover=false

[Layout]
BorderLeft=0
BorderRight=0
BorderBottom=0
BorderTop=0
TitleHeight={size}
TitleEdgeTop={edge}
TitleEdgeBottom={edge}
TitleEdgeLeft={edge+(size-icon)//2}
TitleEdgeRight={edge}
TitleEdgeTopMaximized=0
TitleEdgeBottomMaximized=0
TitleEdgeLeftMaximized={(size-icon)//2}
TitleEdgeRightMaximized=0
TitleBorderLeft=8
TitleBorderRight=8
ButtonWidth={size}
ButtonWidthMenu={icon}
ButtonHeight={size}
ButtonSpacing=0
ButtonMarginTop=0
ExplicitButtonSpacer=10
PaddingLeft={pad}
PaddingRight={pad}
PaddingTop={pad}
PaddingBottom={pad}
""")


def install(tokens, data):
    if not PLUGIN.is_file():
        return False
    build(tokens, data/"aurorae/themes"/NAME)
    return True
