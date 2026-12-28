"""Small Plasma controls. Measurements are in logical px, including transparent hit areas."""
from math import cos, radians, sin
from xml.etree import ElementTree as ET


BUTTON_FILL = .074


def _svg(colors, width, height):
    svg = ET.Element('svg', xmlns='http://www.w3.org/2000/svg', width=str(width),
                     height=str(height), viewBox=f'0 0 {width} {height}')
    # KSvg overrides this CSS when a wallpaper or color scheme changes.
    ET.SubElement(svg, 'style', id='current-color-scheme', type='text/css').text = (
        '.ColorScheme-TooltipFocus { color: ' + colors['accent'] + '; }\n'
        '.ColorScheme-Text { color: ' + colors['text'] + '; }')
    return svg


def _hint(svg, name, w, h):
    ET.SubElement(svg, 'rect', id=name, width=str(w), height=str(h), fill='none')


def _box(svg, name, x, y, size):
    group = ET.SubElement(svg, 'g', id=name, transform=f'translate({x},{y})')
    ET.SubElement(group, 'rect', width=str(size), height=str(size), fill='none')
    return group


def _paint(color, alpha=1, key='fill'):
    if color in ('accent', 'text'):
        role = 'TooltipFocus' if color == 'accent' else 'Text'
        return {'class': 'ColorScheme-' + role, key: 'currentColor', key+'-opacity': str(alpha)}
    return {key: color, key+'-opacity': str(alpha)}


def _disc(group, center, radius, color, alpha=1, ring=0, dy=0):
    attrs = (_paint(color, alpha) if not ring else
             {'fill': 'none', 'stroke-width': str(ring), **_paint(color, alpha, 'stroke')})
    ET.SubElement(group, 'circle', cx=str(center), cy=str(center+dy), r=str(radius-ring/2), **attrs)


def _thumb(svg, name, x, y, size, colors, radius):
    # The outer ring separates a neutral thumb from both the dynamically
    # colored active side and the inactive side, even at full travel.
    knob = _box(svg, name, x, y, size)
    ET.SubElement(knob, 'circle', cx=str(size/2), cy=str(size/2), r=str(radius-.5),
                  fill=colors['text'], stroke=colors['window'], **{'stroke-width': '1'})


def _shadow(svg, name, x, y, size, radius):
    group = _box(svg, name, x, y, size)
    for spread, alpha in ((2, .035), (1, .065)):
        _disc(group, size/2, radius+spread, '#000000', alpha, dy=1)


def _focus(svg, name, x, y, size):
    _disc(_box(svg, name, x, y, size), size/2, size/2, 'text', .85, ring=1.5)


def _switch(colors):
    svg = _svg(colors, 136, 60)
    _hint(svg, 'hint-bar-size', 38, 16)
    _hint(svg, 'hint-stretch-borders', 4, 4)
    for row, (prefix, color, opacity) in enumerate((('inactive', 'text', .26), ('active', 'accent', 1))):
        # SwitchIndicator.qml draws only left, center and right. Its active
        # layer starts 1 px inside the inactive one. An optical inset
        # hides the crescent at the left of the checked track.
        inset = int(prefix == 'inactive')
        for part, x in (('left', 2), ('center', 10+inset), ('right', 16+inset)):
            g = ET.SubElement(svg, 'g', id=f'{prefix}-{part}',
                              transform=f'translate({x},{row*24+2})')
            face = _paint(color, opacity)
            if part == 'center':
                ET.SubElement(g, 'rect', width='6', height='16', **face)
            else:
                d = 'M8 0 A8 8 0 0 0 8 16 Z' if part == 'left' else 'M0 0 A8 8 0 0 1 0 16 Z'
                if inset:
                    ET.SubElement(g, 'rect', width='9', height='16', fill='none')
                ET.SubElement(g, 'path', d=d, transform=f'translate({inset if part == "left" else 0},0)', **face)
    for i, (state, radius) in enumerate((('handle', 10), ('handle-hover', 11), ('handle-pressed', 9))):
        _thumb(svg, state, 32+32*i, 1, 22, colors, radius)
    _focus(svg, 'handle-focus', 32, 30, 26)
    _shadow(svg, 'handle-shadow', 64, 30, 28, 10)
    return svg


def _slider(colors, frame):
    svg = _svg(colors, 192, 80)
    _hint(svg, 'hint-handle-size', 20, 20)
    for row, (prefix, color, opacity) in enumerate((('groove', 'text', .22), ('groove-highlight', 'accent', 1))):
        frame(svg, prefix, row, 3, 3, 'currentColor', opacity, 'none', 0)
        for group in svg:
            if group.get('id', '').startswith(prefix+'-'):
                for path in group:
                    path.attrib.update(_paint(color, opacity))
    for y, axis in ((2, 'horizontal'), (42, 'vertical')):
        name = axis + '-slider-'
        _thumb(svg, name+'handle', 64, y, 20, colors, 10)
        _shadow(svg, name+'shadow', 96, y, 26, 10)
        _focus(svg, name+'focus', 128, y, 24)
        _disc(_box(svg, name+'hover', 160, y, 22), 11, 11, 'text', .42, ring=1)
    return svg


def _radio(tokens):
    colors = tokens['color']
    svg = _svg(colors, 92, 54)
    _hint(svg, 'hint-size', 16, 16)
    normal = _box(svg, 'normal', 2, 2, 16)
    _disc(normal, 8, 8, colors['highlight'], BUTTON_FILL)
    _disc(normal, 8, 8, tokens['outline']['normal'], ring=1)
    _disc(normal, 8, 8, colors['text'], .22, ring=1)
    _disc(_box(svg, 'checked', 26, 2, 16), 8, 8, 'accent')
    # In a selected item delegate Plasma hides the checked surface.
    # Preserve a visible accent ring in that case as well.
    symbol = _box(svg, 'symbol', 50, 2, 10)
    _disc(symbol, 5, 5, 'accent')
    _disc(symbol, 5, 3, colors['window'])
    _disc(_box(svg, 'hover', 74, 2, 16), 8, 8, 'text', .12, ring=2)
    _focus(svg, 'focus', 2, 28, 20)
    _box(svg, 'shadow', 28, 28, 22)
    return svg


def corner_control(radius, inset=0):
    """Cubic corner with a fixed-width inset, including at the diagonal."""
    return round(radius * .235 + inset * .552285, 4)


def _marks(colors):
    svg = _svg(colors, 40, 16)
    box = _box(svg, 'checkbox', 0, 0, 16)
    p = corner_control(8)
    q = round(16-p, 4)
    outline = (f'M0 8 C0 {p} {p} 0 8 0 C{q} 0 16 {p} 16 8 '
               f'C16 {q} {q} 16 8 16 C{p} 16 0 {q} 0 8 Z')
    ET.SubElement(box, 'path', d=outline, **_paint('accent'))
    ET.SubElement(box, 'path', d='M4 8 L7 11 12 5.3', fill='none',
                  **{'stroke': colors['window'], 'stroke-width': '1.85',
                     'stroke-linecap': 'round', 'stroke-linejoin': 'round'})
    _disc(_box(svg, 'radiobutton', 24, 0, 16), 8, 3, 'accent')
    return svg


def _round_button(tokens):
    colors, alpha = tokens['color'], tokens['alpha']
    svg = _svg(colors, 180, 32)
    for i, (name, amount, edge) in enumerate((('normal', BUTTON_FILL, 'normal'),
                                             ('pressed', alpha['selected']*.88, 'hover'))):
        face = _box(svg, name, i*36, 0, 32)
        _disc(face, 16, 16, colors['highlight'], amount)
        _disc(face, 16, 16, tokens['outline'][edge], ring=1)
    _disc(_box(svg, 'hover', 72, 0, 32), 16, 16, colors['highlight'], alpha['highlight']*.55)
    _disc(_box(svg, 'focus', 108, 0, 32), 16, 15, 'text', .85, ring=1.5)
    _disc(_box(svg, 'shadow', 144, 0, 32), 16, 15, '#000000', .05, dy=1)
    return svg


def _scrollbars(tokens, frame):
    svg = _svg(tokens['color'], 56, 160)
    _hint(svg, 'hint-scrollbar-size', 6, 6)
    for row, (prefix, opacity) in enumerate((('slider', .48), ('mouseover-slider', .70),
                                             ('background-vertical', .065), ('background-horizontal', .065))):
        frame(svg, prefix, row, 3, 3, tokens['color']['highlight'], opacity, 'none', 0)
        # 6 visible px, 18 interactive px. Avoid an additional separator
        # alongside the one provided by a surrounding scroll view.
        for side in ('left', 'right', 'top', 'bottom'):
            w, h = (6, 3) if side in ('left', 'right') else (3, 6)
            _hint(svg, f'{prefix}-hint-{side}-inset', w, h)
    return svg


def _arrows(colors):
    svg = _svg(colors, 64, 16)
    for i, direction in enumerate(('down', 'left', 'up', 'right')):
        group = _box(svg, direction+'-arrow', i*16, 0, 14)
        ET.SubElement(group, 'path', d='M2.4 4.8 L7 9.4 11.6 4.8', fill='none',
                      transform=f'rotate({i*90} 7 7)', **_paint('text', key='stroke'),
                      **{'stroke-width': '1.6', 'stroke-linecap': 'round', 'stroke-linejoin': 'round'})
    return svg


def _busy(colors):
    svg = _svg(colors, 76, 36)
    _hint(svg, 'hint-rotation-angle', 4, 4)
    for x, name in ((0, 'busywidget'), (40, 'stopped')):
        group = _box(svg, name, x, 0, 36)
        for i in range(12):
            angle = radians(i*30)
            points = ' '.join(f'{18+r*cos(angle):.3f},{18+r*sin(angle):.3f}' for r in (9, 15))
            alpha = round(.14 + i*.078, 3) if x == 0 else .44
            ET.SubElement(group, 'polyline', points=points, fill='none', **_paint('text', alpha, 'stroke'),
                          **{'stroke-width': '3.2', 'stroke-linecap': 'round'})
    return svg


def _folder_actions(tokens):
    """Folder View draws these at 16–48 px over arbitrary icons and wallpapers."""
    colors = tokens['color']
    svg = _svg(colors, 66, 66)
    shapes = (('add', 'M6.5 11H15.5 M11 6.5V15.5'),
              ('remove', 'M6.5 11H15.5'),
              ('open', 'M6.5 11L11 6.5 15.5 11 M11 6.5V15.5'))
    for row, (action, path) in enumerate(shapes):
        for col, (state, rim, tint) in enumerate((('normal', .22, 0), ('hover', .42, 'highlight'),
                                                  ('pressed', .56, 'selectedHover'))):
            group = _box(svg, action+'-'+state, col*22, row*22, 22)
            rect = dict(x='2', y='2', width='18', height='18', rx='6')
            ET.SubElement(group, 'rect', **rect, **_paint(colors['popup'], tokens['alpha']['popover']))
            if tint:
                ET.SubElement(group, 'rect', **rect, **_paint(colors['highlight'], tokens['alpha'][tint]))
            ET.SubElement(group, 'rect', **rect, fill='none', **_paint(colors['highlight'], rim, 'stroke'))
            # Remove deselects a file, it does not delete it. Keep all glyphs neutral.
            ET.SubElement(group, 'path', d=path, fill='none', **_paint(colors['text'], key='stroke'),
                          **{'stroke-linecap': 'round', 'stroke-linejoin': 'round', 'stroke-width': '2'})
    return svg


def _panel_margins(tokens):
    """The panel editor tiles complementary 4px wedges around its margin areas."""
    svg = _svg(tokens['color'], 20, 4)
    paint = _paint(tokens['color']['highlight'], tokens['alpha']['selectedHover'])
    ET.SubElement(svg, 'rect', id='fill', width='4', height='4', **paint)
    for i, (name, path) in enumerate((('topleft', 'M0 4V0H4Z'), ('topright', 'M0 0H4V4Z'),
                                      ('bottomleft', 'M0 0V4H4Z'), ('bottomright', 'M0 4H4V0Z'))):
        ET.SubElement(svg, 'path', id=name, transform=f'translate({4*i+4},0)', d=path, **paint)
    return svg


def indicators(tokens, frame):
    colors = tokens['color']
    scroll = _svg(colors, 56, 40)
    frame(scroll, 'border', 0, tokens['radius']['field'], 2, colors['canvas'], 0,
          colors['highlight'], tokens['alpha']['divider'])
    for name, svg in (('slider', _slider(colors, frame)), ('switch', _switch(colors)),
                      ('radiobutton', _radio(tokens)), ('checkmarks', _marks(colors)),
                      ('scrollbar', _scrollbars(tokens, frame)), ('scrollwidget', scroll),
                      ('actionbutton', _round_button(tokens)), ('arrows', _arrows(colors)),
                      ('busywidget', _busy(colors)), ('action-overlays', _folder_actions(tokens)),
                      ('margins-highlight', _panel_margins(tokens))):
        ET.indent(svg)
        yield name, ET.tostring(svg, encoding='utf-8', xml_declaration=True)
