"""Generate the KDE files from the Saiko T1 palette. No desktop writes here."""
from configparser import ConfigParser
import gzip
import json
from pathlib import Path
import re
import shutil
from windows import apply_palette, decoration, widgets
from popups import build_popups
from popups.glass import banner_glass, panel_glass
from controls import render as render_controls
from instruments import render as render_instruments
import subprocess
import tarfile
import xml.etree.ElementTree as ET

here=Path(__file__).resolve().parent
project=here.parent
t=json.loads((here/'tokens.json').read_text())
colors=t['color']
shell=project/t['shell']
tokens={section+'.'+key: value for section,group in t.items() if isinstance(group,dict)
        for key,value in group.items()}
tokens['topScale']=round(t['radius']['top']/17,10)

tokens['dockScale']=round(t['radius']['dock']/24,10)

tokens['glassMid']='#'+bytes(round(a*0.35+b*0.65) for a,b in
    zip(bytes.fromhex(colors['shine'][1:]),bytes.fromhex(colors['panel'][1:]))).hex()

def render(name,*paths):
    raw=(here/'templates'/name).read_text()
    out=re.sub(r'@([a-zA-Z.]+)@',lambda m:str(tokens[m[1]]),raw)
    if name == 'panel-background.svg.in':
        out = panel_glass(out, t['panelOptics'])
    for path in paths:
        if path.suffix=='.svgz':
            path.write_bytes(gzip.compress(out.encode(),mtime=0))
        else:
            path.write_text(out)
    return out

def rgb(key):
    return ','.join(map(str,bytes.fromhex(colors[key].lstrip('#'))))

def config():
    parser=ConfigParser(interpolation=None)
    parser.optionxform=str
    return parser

def palette():
    theme=config()
    theme.read(here/'base/BreezeDark.colors')
    # Plasma controls apply their own opacity on top of the palette.
    theme['ColorEffects:Disabled'].update(IntensityEffect='0', IntensityAmount='0',
        ContrastEffect='1', ContrastAmount=str(t['alpha']['disabledContrast']))
    theme['General']={'Name':t['name'],'ColorScheme':'SaikoT1Dark'}
    backgrounds={'Window':('window','header'),'Button':('header','selection'),
        'Header':('header','window'),'Header][Inactive':('window','header'),
        'Complementary':('window','header'),'Tooltip':('tooltip','window'),
        'Selection':('selection','window'),'View':('canvas','canvas')}
    for section,(bg,alt) in backgrounds.items():
        group=theme['Colors:'+section]
        group.update(BackgroundNormal=rgb(bg), BackgroundAlternate=rgb(alt),
            ForegroundNormal=rgb('text'), ForegroundInactive=rgb('secondary'),
            DecorationFocus=rgb('accent' if section=='Tooltip' else 'secondary'),DecorationHover=rgb('secondary'),
            ForegroundActive=rgb('accentText'),ForegroundLink=rgb('link'),
            ForegroundVisited=rgb('visited'),ForegroundPositive=rgb('success'),
            ForegroundNeutral=rgb('warning'),ForegroundNegative=rgb('danger'))
    theme['WM'].update(activeBackground=rgb('header'),inactiveBackground=rgb('window'),
            activeForeground=rgb('text'),inactiveForeground=rgb('secondary'),
            activeBlend=rgb('text'),inactiveBlend=rgb('secondary'))
    apply_palette(theme, t)
    theme['KDE']['frameContrast']=str(t['window']['frameContrast'])
    with (project/'SaikoT1Dark.colors').open('w') as stream:
        stream.write('# Based on KDE Breeze Dark, LGPL-2.0-or-later. See saikot1/base/BreezeDark.colors.\n')
        theme.write(stream,space_around_delimiters=False)

def desktop():
    ident='org.saiko.t1.dark'
    dest=project/ident
    (dest/'contents/splash').mkdir(exist_ok=True,parents=True)
    (dest/'contents/previews').mkdir(exist_ok=True,parents=True)
    shutil.copyfile(here/'kit/examples/desktop-dark.png', dest/'contents/previews/preview.png')
    render('Splash.qml.in', dest/'contents/splash/Splash.qml')
    metadata={'KPackageStructure':'Plasma/LookAndFeel','KPlugin':{
        'Id':ident,'Name':t['name'],'Version':'1.6.5','License':'LGPL-2.0-or-later',
        'Description':'Blurred black surfaces, matte icons and wallpaper accents for Plasma 6',
        'Description[ru]':'Чёрное стекло, матовые значки и акценты в тон обоев для Plasma 6'}}
    (dest/'metadata.json').write_text(json.dumps(metadata,ensure_ascii=False,indent=2)+'\n')
    defaults=config()
    defaults['kdeglobals][KDE']={'widgetStyle':widgets.KEY}
    defaults['kdeglobals][General']={'ColorScheme':'SaikoT1Dark'}
    defaults['kdeglobals][Icons']={'Theme':t['icons']}
    defaults['ksplashrc][KSplash']={'Theme':ident}
    defaults['plasmarc][Theme']={'name':t['shell']}
    defaults['kwinrc][org.kde.kdecoration2']={'library':decoration.LIBRARY,'theme':decoration.THEME}
    with (dest/'contents/defaults').open('w') as fh:
        defaults.write(fh,space_around_delimiters=False)

def build():
    panel = render('panel-background.svg.in',shell/'widgets/panel-background.svg',shell/'translucent/widgets/panel-background.svg')
    (shell/'widgets/saikot1-banner.svg').write_text(banner_glass(panel, t['space']['popup']))
    render('tasks.svg.in',shell/'widgets/tasks.svg')
    tokens['popupRGB']=rgb('popup')
    tokens['tooltipRGB']=rgb('tooltip')
    render('menus.css.in',here/'menus.css')
    render('dolphin.css.in',here/'dolphin.css')
    render('line.svg.in',shell/'widgets/line.svgz')
    # The tray also ships as a standalone plasmoid without widgets/shared.
    (project/'widgets/shared').mkdir(parents=True, exist_ok=True)
    panel = project/'org.saiko.paneltype/contents/ui'
    render('CompactTip.qml.in', panel/'CompactTip.qml', project/'widgets/shared/CompactTip.qml',
           project/'org.saiko.trayicons/contents/ui/CompactTip.qml')
    render('PanelHighlight.qml.in', panel/'PanelHighlight.qml', project/'widgets/shared/PanelHighlight.qml')
    for temp,file in [('paneltype','main'),('PanelLight','PanelLight'),('PopupStyle','PopupStyle'),('DockStartup','DockStartup'),
                      ('PanelCenter','PanelCenter'),('PanelDetails','PanelDetails'),('PanelTips','PanelTips')]:
        render(temp+'.qml.in',panel/(file+'.qml'))
    build_popups(here/'base',shell,t)
    render_controls(shell,t)
    render_instruments(shell,t)
    palette()
    desktop()
    import light
    light.build(project)
    for path in shell.rglob('*.svg*'):
        if path.suffix in ('.svgz','.svg'):
            ET.fromstring(gzip.decompress(path.read_bytes()) if path.suffix=='.svgz' else path.read_bytes())
    lint=Path('/usr/lib/qt6/bin/qmllint')
    if lint.exists():
        subprocess.run([lint,*sorted((project/'org.saiko.paneltype/contents/ui').glob('*.qml'))],check=True)
    with tarfile.open(project/'Saiko-T1-Dock.tar.gz','w:gz') as archive:
        archive.add(shell,arcname=shell.name)

if __name__=='__main__':
    build()
