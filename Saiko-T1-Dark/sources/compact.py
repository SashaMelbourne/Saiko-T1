"""Names shared by Plasma configuration dialogs, launchers and KIO file views."""
from configparser import ConfigParser
import base64
import json
from pathlib import Path

SIZES = (16,22,24,32,40,48,64,96,128,256,512)
# These come from ConfigCategory.icon, KPlugin.Icon, and command names.
# Dolphin requests user-trash and user-trash-full even at 16–22 px. Plasma
# has separate -symbolic names for those two states and the trash applet.
SHARED = """
inode-directory folder-image knotes kalarm user-identity
battery drive-removable-media drive-removable-media-usb-pendrive drive-harddisk
hwinfo kwalletmanager smartphone system-file-manager video-display network-wired
kdeconnect preferences-desktop-emoticons input-mouse input-keyboard input-gaming
""".split()
SPRITE = 'symbolic/animations/process-working.svg'
PANEL_SMALL = 'symbolic/panel-16'

def small_panel(cfg):
    # KIconLoader uses the first matching scalable directory. All names
    # without an optical variant continue to resolve to their normal section.
    sections=cfg['Icon Theme']['Directories'].split(',')
    if PANEL_SMALL in sections:
        sections.remove(PANEL_SMALL)
    sections.insert(sections.index('symbolic/actions'),PANEL_SMALL)
    cfg['Icon Theme']['Directories']=','.join(sections)
    cfg[PANEL_SMALL]=dict(Size='16',Type='Scalable',MinSize='8',MaxSize='17',Context='Status')

def groups():
    return [f'symbolic/ui-{s}' for s in SIZES]

def names(color):
    out={n:(d['section'],key) for key,d in color.items() for n in [key,*d['aliases']]}
    return {n:out[n] for n in SHARED}

def png_svg(path):
    # KIconTheme chooses an extension before a size. Provide the same extension
    # at large sizes or it will enlarge the smallest symbolic variant forever.
    raw=base64.b64encode(path.read_bytes()).decode()
    s=path.parent.parent.name.split('x')[0]
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{s}" height="{s}" viewBox="0 0 {s} {s}" data-saikot1="{path.parent.name}/{path.name}">'
            f'<image width="{s}" height="{s}" xlink:href="data:image/png;base64,{raw}"/></svg>\n')

def spinner():
    # A Plasma animation is a vertical sheet of fifteen square frames.
    shapes=[]
    for frame in range(15):
        for i in range(12):
            opacity=.12+.88*((i/12-frame/15)%1)**2
            shapes.append(f'<path d="M12 2.5V6.2" opacity="{opacity:.3f}" transform="translate(0 {24*frame}) rotate({30*i} 12 12)"/>')
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="360" viewBox="0 0 24 360">\n'
            '<style id="current-color-scheme" type="text/css">.ColorScheme-Text { color:#e9e9e9; }</style>\n'
            '<g class="ColorScheme-Text" fill="none" stroke="currentColor" stroke-width="1.85" stroke-linecap="round">\n'
            +'\n'.join(shapes)+'</g></svg>\n')

def build(theme):
    color=names(json.loads(Path('catalog-dark.json').read_text()))
    outline=json.loads(Path('catalog-outline.json').read_text())
    icons={n:(d['section'],key) for key,d in outline.items() for n in [key,*d['aliases']]}
    cfg=ConfigParser(interpolation=None)
    cfg.optionxform=str
    index=theme/'index.theme'
    cfg.read(index)
    main=cfg['Icon Theme']
    main['KDE-Extensions']='.svg,.svgz,.png,.xpm'
    for s,group in zip(SIZES,groups()):
        out=theme/group
        out.mkdir(exist_ok=True)
        cfg[group]=dict(Size=str(s),Type='Fixed',Context='Actions')
        for n,(section,key) in color.items():
            f=out/(n+'.svg')
            if s<=40:
                sub,art=icons[n+'-symbolic']
                f.symlink_to(f'../{sub}/{art}.svg')
            else:
                f.write_text(png_svg(theme/f'{s}x{s}'/section/(key+'.png')))
    # Keep logical sizes separate on integral high-DPI screens.
    scaled=[]
    for scale in [2,3]:
        group=f'symbolic/ui@{scale}x'
        (theme/group).symlink_to('ui-32',target_is_directory=True)
        cfg[group]=dict(Size='24',Scale=str(scale),Type='Scalable',MinSize='8',MaxSize='32',Context='Actions')
        scaled.append(group)
    main['ScaledDirectories']=','.join(scaled)
    sprite=theme/SPRITE
    sprite.parent.mkdir(exist_ok=True)
    sprite.write_text(spinner())
    cfg['symbolic/animations']=dict(Size='24',Type='Scalable',MinSize='8',MaxSize='256',Context='Animations')
    main['Directories']=','.join(groups()+['symbolic/animations',main['Directories']])
    small_panel(cfg)
    with index.open('w') as stream:cfg.write(stream,space_around_delimiters=False)

if __name__=='__main__':build(Path('Saiko-T1-Dark'))
