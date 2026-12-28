"""Artwork for Plasma's clock, timer and calendar. Retain the native element IDs."""
import gzip
import json
from pathlib import Path
from xml.etree import ElementTree as ET

if __package__:
    from .controls import _frame
else:
    from controls import _frame


def svg(w, h, content, t):
    css = ('.ColorScheme-Text {color:' + t["color"]["text"] + ';}'
           '.ColorScheme-TooltipFocus {color:' + t["color"]["accent"] + ';}')
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">'
            f'<style id="current-color-scheme" type="text/css">{css}</style>{content}</svg>')


def clock(t):
    c = t["color"]
    alpha = t["alpha"]["popup"]
    parts = ['<g id="ClockFace">',
             '<rect width="200" height="200" fill="none"/>',
             f'<circle cx="100" cy="100" r="95" fill="{c["popup"]}" fill-opacity="{alpha}"/>',
             f'<circle cx="100" cy="100" r="94.5" stroke="{c["highlight"]}" stroke-opacity=".105" fill="none"/>',
             '<g class="ColorScheme-Text" stroke="currentColor" stroke-linecap="round">']
    for i in range(60):
        start, weight, opacity = (13,3,1) if i%15==0 else (16,2.4,.85) if i%5==0 else (19,1,.48)
        parts.append(f'<path d="M100 11V{11+24-start}" transform="rotate({i*6} 100 100)" '
                     f'stroke-width="{weight}" stroke-opacity="{opacity}"/>')
    parts += ['</g></g>', '<rect id="hint-hands-shadow-offset-to-south" width="1" height="1"/>']
    # Plasma rotates each downward-pointing hand around (width/2,width/2).
    # All parts have a symmetric transparent bearing, including their shadows.
    for name,length,width in (("HourHand",49,5.6),("MinuteHand",72,3.4),("SecondHand",80,1.5)):
        for shadow in (False,True):
            role = "TooltipFocus" if name=="SecondHand" else "Text"
            key = name + ("Shadow" if shadow else "")
            ink = '#000000' if shadow else 'currentColor'
            opacity = '.12' if shadow else '1'
            parts.append(f'<g id="{key}" class="ColorScheme-{role}">'
                         f'<rect width="10" height="{length+8}" fill="none"/>'
                         f'<path d="M5 5v{length}" stroke="{ink}" stroke-opacity="{opacity}" '
                         f'stroke-width="{width}" stroke-linecap="round"/></g>')
    parts += ['<g id="HandCenterScrew" class="ColorScheme-TooltipFocus">',
              '<circle cx="5" cy="5" r="5" fill="currentColor"/>',
              f'<circle cx="5" cy="5" r="1.85" fill="{c["popup"]}"/></g>',
              '<g id="Glass"><rect width="200" height="200" fill="none"/>'
              '<path d="M34 34 A93 93 0 0 1 166 34" stroke="white" opacity=".09" fill="none"/></g>']
    return svg(200, 200, ''.join(parts), t)


# Fixed advance outlines keep the countdown stable without relying on a
# specific typeface or changing how Plasma accepts keyboard input.
DIGITS = [
    "M44 34 C27 34 21 51 21 81 S27 128 44 128 S67 111 67 81 S61 34 44 34 Z",
    "M26 50 L47 36 V126 M29 126 H65",
    "M21 54 C26 24 68 29 67 58 C67 77 45 93 20 126 H68",
    "M22 48 C31 26 66 31 66 56 Q66 76 43 79 Q69 80 69 102 C69 129 32 137 19 113",
    "M60 126 V36 L15 100 H74",
    "M65 36 H26 L23 78 C52 61 68 80 68 100 C68 133 31 136 19 115",
    "M64 44 C45 20 20 40 20 86 C20 143 68 136 68 100 C68 71 36 62 20 91",
    "M19 36 H69 L32 126",
    "M44 79 C15 68 18 34 44 34 C70 34 73 68 44 79 C11 91 14 128 44 128 C74 128 77 91 44 79 Z",
    "M24 118 C43 142 68 122 68 76 C68 19 20 26 20 62 C20 91 52 100 68 71",
]


def timer(t):
    parts = []
    for suffix in ("","_1"):
        for i, d in enumerate(DIGITS):
            parts.append(f'<g id="{i}{suffix}" class="ColorScheme-Text">'
                         '<rect width="88" height="162" fill="none"/>'
                         f'<rect x="3" y="6" rx="14" width="82" height="150" fill="currentColor" opacity="{.12 if suffix else .055}"/>'
                         f'<path d="{d}" stroke="currentColor" stroke-width="8" fill="none" stroke-linejoin="round" stroke-linecap="round"/></g>')
        for name in ("separator","separatorB","separatorC"):
            parts.append(f'<g id="{name}{suffix}" class="ColorScheme-Text">'
                         '<rect width="44" height="162" fill="none"/>'
                         '<g fill="currentColor" opacity=".75"><circle cx="22" cy="61" r="5.5"/>'
                         '<circle cx="22" cy="101" r="5.5"/></g></g>')
    return svg(88,162,''.join(parts),t)


def tabs(t):
    # A stretched strip distorts its end caps. A nine-slice fill follows
    # the tab width and has the same corner radius as a selected row.
    svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg", width="60", height="166")
    ink = t["color"]["highlight"]
    for row, edge in enumerate(("north", "south", "east", "west")):
        prefix = edge + "-active-tab"
        _frame(svg, prefix, row, t["radius"]["item"], 6,
               ink, t["alpha"]["selected"], ink, 0)
        # Activity Bar fills the panel height. Pad the nine-slice artwork
        # itself so selection never touches the panel rim. Transparent
        # extents keep corner radii fixed without shrinking the hit target.
        for side in ("left", "right"):
            svg.find(f"./rect[@id='{prefix}-hint-{side}-margin']").set("width", "10")
        for tile in svg.findall("g"):
            name = tile.get("id")
            if not name.startswith(prefix + "-") or name.endswith("-center"):
                continue
            x = -2 if name.endswith(("left", "right")) else 0
            y = -4 if "-top" in name or "-bottom" in name else 0
            ET.SubElement(tile, "rect", x=str(x), y=str(y), width="1", height="1", fill="none")
    return ET.tostring(svg, encoding="unicode")


def render(folder, tokens):
    calendar = svg(30,30,'<g id="event" class="ColorScheme-TooltipFocus">'
                   '<rect width="16" height="16" x="14" y="14" fill="none"/>'
                   '<circle cx="22" cy="22" r="6" fill="currentColor"/></g>',tokens)
    for name, body in (("clock",clock(tokens)),("timer",timer(tokens)),("calendar",calendar),("tabbar",tabs(tokens))):
        ET.fromstring(body)
        (folder/"widgets"/(name+".svgz")).write_bytes(gzip.compress(body.encode(),mtime=0))


if __name__ == "__main__":
    root = Path(__file__).resolve().parent
    for name in ("tokens.json","light/tokens.json"):
        palette = json.loads((root/name).read_text())
        render(root.parent/palette["shell"],palette)
