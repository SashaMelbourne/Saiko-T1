"""Generate native KSvg frames. Keep control dimensions independent of interaction state."""
import gzip
from pathlib import Path
from xml.etree import ElementTree as ET

from .indicators import BUTTON_FILL, corner_control, indicators


def _frame(svg, prefix, row, radius, margin, fill, opacity, edge, rim, weight=1, continuous=False, adaptive=False):
    """Nine slices with a fixed-width inset rim, independent of corner radius."""
    r, inner = radius, radius - weight
    y = 2 + 40 * row
    for side in ('top', 'bottom', 'left', 'right'):
        vertical = side in ('top', 'bottom')
        inset = margin + 2 if prefix == 'raised' and side == 'bottom' else margin
        # Extend only text insets. Hover frames and flat icon buttons
        # retain their original margins and hit areas.
        if not vertical and continuous and prefix in ('normal', 'pressed', 'focus-background', 'base'):
            inset = radius
        ET.SubElement(svg, 'rect', id=f'{prefix}-hint-{side}-margin', fill='none',
                      x='48', y=str(y), width=str(1 if vertical else inset),
                      height=str(inset if vertical else 1))
    # Define a quarter circle once, mirrored into all corners. Centre and
    # edge fills have the same opacity, including transparent button overlays.
    for col, sx in [('left', 1), ('', 1), ('right', -1)]:
        for line, sy in [('top', 1), ('', 1), ('bottom', -1)]:
            part = line + col or 'center'
            x0 = 2 + {'left': 0, '': r, 'right': 2*r + 12}[col]
            y0 = y + {'top': 0, '': r, 'bottom': 2*r + 12}[line]
            group = ET.SubElement(svg, 'g', id=f'{prefix}-{part}',
                                  transform=f'translate({x0},{y0}) scale({sx},{sy})')
            face = {'fill': fill, 'fill-opacity': str(opacity)}
            if adaptive:
                # The rim and the mask retain their original contrast.
                face.update({'class': 'ColorScheme-TooltipFocus', 'fill': 'currentColor'})
            stroke = {'fill': edge, 'fill-opacity': str(rim)}
            if line and col:
                if continuous:
                    # CheckIndicator reuses the button frame at just 16 × 16.
                    # Ease into the same endpoints as an 8 px circular corner
                    # so that even a frame with no centre stays a rounded square.
                    p, q = corner_control(r), corner_control(r, weight)
                    outer = f'M0 {r} C0 {p} {p} 0 {r} 0'
                    inset = f'C{q} {weight} {weight} {q} {weight} {r}'
                else:
                    outer = f'M0 {r} A{r} {r} 0 0 1 {r} 0'
                    inset = f'A{inner} {inner} 0 0 0 {weight} {r}'
                ET.SubElement(group, 'path', d=f'{outer} V{r} Z', **face)
                if rim:
                    ET.SubElement(group, 'path', d=f'{outer} V{weight} {inset} Z', **stroke)
            else:
                ET.SubElement(group, 'rect', width=str(r if col else 12),
                              height=str(r if line else 12), **face)
                if rim and (line or col):
                    ET.SubElement(group, 'rect', width=str(weight if col else 12),
                                  height=str(weight if line else 12), **stroke)


def assets(tokens):
    colors, alpha = tokens['color'], tokens['alpha']
    light = colors['highlight']
    field = tokens['plasmaField']
    outline = dict(tokens['outline'], fieldFocus=field['focusOutline'])
    hover, selected = alpha['highlight'], alpha['selected']
    item = tokens['radius']['item']
    # Plasma stacks base, hover and focus. Opaque borders avoid darkening
    # on overlap. A flat button paints hover last, so its focus is outside.
    plain = .001
    states = {
        'button': {
            # A checked button can also be hovered and focused. These
            # tints combine to <17% on dark glass in that worst case.
            'normal': (6, light, BUTTON_FILL, 'normal'),
            'pressed': (6, light, selected * .46, 'hover'),
            'hover': (plain, light, hover * .37, 'hover'),
            'focus': (plain, light, plain, 'focus'),
            # Plasma draws the optional focus-background on top of hover and
            # checked. Keep the same margins as normal to prevent a layout jump.
            'focus-background': (6, light, .001, 'focus'),
            'toolbutton-hover': (4, light, hover * .90, None),
            'toolbutton-pressed': (4, light, selected * .70, None),
            'toolbutton-focus': (outline['width'], light, plain, 'focus'),
            # This layer sits above checkboxes/combos but below push buttons.
            # A second rim produces a bright seam at 125% on curved corners.
            'shadow': (plain, '#000000', 0, None),
            'mask-normal': (plain, '#ffffff', 1, None),
        },
        # GroupBox and Frame use the plain prefix. Keep Breeze's content
        # margins independent of the radius, including the raised bottom inset.
        'frame': {
            'plain': (6, field['fill'], tokens['window']['contentLayer'], 'normal'),
            'sunken': (6, field['fill'], tokens['window']['contentLayer'], 'normal'),
            'raised': (6, field['fill'], tokens['window']['contentLayer'], 'normal'),
        },
        # Use the same silhouette and margins in every state, even transparent
        # normal, so the content cannot jump when the highlight changes.
        'viewitem': {
            'normal': (item, light, 0, None),
            'hover': (item, light, hover, None),
            'selected': (item, light, selected, None),
            'selected+hover': (item, light, alpha['selectedHover'], None),
        },
        # Hover and focus may overlap even on an empty search field. Keep
        # their combined tint small enough to preserve the placeholder.
        'lineedit': {
            'base': (6, field['fill'], field['base'], 'normal'),
            'hover': (plain, light, field['hover'], 'hover'),
            'focus': (plain, light, field['focus'], 'fieldFocus'),
            'focusframe': (plain, light, field['focus'], 'fieldFocus'),
        },
    }
    for name, frames in states.items():
        radius = item if name == 'viewitem' else tokens['radius']['field']
        svg = ET.Element('svg', xmlns='http://www.w3.org/2000/svg', width='56',
                         height=str(40 * len(frames)))
        if name == 'viewitem':
            ET.SubElement(svg, 'style', id='current-color-scheme', type='text/css').text = (
                '.ColorScheme-TooltipFocus { color: ' + colors['accent'] + '; }')
        if name == 'lineedit':
            ET.SubElement(svg, 'rect', id='hint-focus-over-base', width='1',
                          height='1', fill='none')
        for row, (prefix, (margin, ink, opacity, state)) in enumerate(frames.items()):
            outer = radius + margin if prefix == 'toolbutton-focus' else radius
            _frame(svg, prefix, row, outer, margin, ink, round(opacity, 4),
                   outline.get(state, 'none'), 1 if state else 0, outline['width'],
                   continuous=name in ('button', 'lineedit'),
                   adaptive=prefix in ('selected', 'selected+hover'))
        ET.indent(svg)
        yield name, ET.tostring(svg, encoding='utf-8', xml_declaration=True)

    yield from indicators(tokens, _frame)


def render(shell, tokens):
    dest = Path(shell) / 'widgets'
    dest.mkdir(exist_ok=True, parents=True)
    (dest / 'containment-controls.svgz').write_bytes(gzip.compress(_panel_ruler(tokens), mtime=0))
    for name, svg in assets(tokens):
        (dest / f'{name}.svgz').write_bytes(gzip.compress(svg, mtime=0))


def _panel_ruler(tokens):
    """Preserve Breeze ruler metrics and hit areas on all four panel edges."""
    base = Path(__file__).with_name("containment-controls.svgz")
    svg = ET.fromstring(gzip.decompress(base.read_bytes()))
    colors = tokens["color"]
    for item in svg.iter():
        name = item.get("id", "")
        if item.get("class") == "ColorScheme-ButtonText":
            item.attrib.pop("class")
            fill = colors["popup"] if name.endswith("-center") else tokens["outline"]["normal"]
            item.set("style", f"fill:{fill};fill-opacity:{tokens['alpha']['menu']}")
        elif name.endswith("-centerindicator"):
            for part in item.iter():
                if part.get("class") == "ColorScheme-Background":
                    part.attrib.pop("class")
                    part.set("style", f"fill:{colors['highlight']};fill-opacity:{tokens['alpha']['selected']}")
        elif name.endswith("slider"):
            for part in item.iter():
                if part.get("class") == "ColorScheme-Background":
                    # The moving position marker follows the wallpaper accent.
                    if name.endswith("-offsetslider"):
                        part.set("class", "ColorScheme-TooltipFocus")
                        part.set("style", "fill:currentColor")
                    else:
                        part.attrib.pop("class")
                        part.set("style", f"fill:{colors['text']}")
    ET.register_namespace("", "http://www.w3.org/2000/svg")
    return ET.tostring(svg, encoding="utf-8", xml_declaration=True)
