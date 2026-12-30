"""Generate Plasma's widget artwork using the IDs preferred by WidgetExplorer."""
import base64
from configparser import ConfigParser
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
from tempfile import TemporaryDirectory

HERE=Path(__file__).resolve().parent
CATALOG=json.loads((HERE/'catalog.json').read_text())
# Keep logical sizes up through 64 px in the outline set, including panels.
RANGES={128:(112,159),256:(160,319),512:(320,1024)}
GROUPS=[f'widgets/{n}' for n in RANGES]+['widgets/panel']
SCALED=['widgets/panel@2x','widgets/panel@3x']

def configure(cfg):
    main=cfg['Icon Theme']
    others=[k for k in main['Directories'].split(',') if k not in GROUPS]
    # The first matching scalable directory wins in KIconLoader.
    main['Directories']=','.join(GROUPS+others)
    for size,(lo,hi) in RANGES.items():
        cfg[f'widgets/{size}']=dict(Size=str(size),Type='Scalable',MinSize=str(lo),MaxSize=str(hi),Context='Applications')
    cfg['widgets/panel']=dict(Size='22',Type='Scalable',MinSize='8',MaxSize='111',Context='Status')
    for scale,group in enumerate(SCALED,2):
        cfg[group]=dict(Size='24',Scale=str(scale),Type='Scalable',MinSize='8',MaxSize='64',Context='Status')
    main['ScaledDirectories']=','.join(SCALED+[g for g in main.get('ScaledDirectories','').split(',') if g and g not in SCALED])

def index(root):
    cfg=ConfigParser(interpolation=None)
    cfg.optionxform=str
    cfg.read(root/'index.theme')
    return cfg

def frame(size,data):
    png=base64.b64encode(data).decode()
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
            f'width="{size}" height="{size}" viewBox="0 0 {size} {size}">'
            f'<image width="{size}" height="{size}" xlink:href="data:image/png;base64,{png}"/></svg>\n').encode()

def assemble(root,art,work):
    root=root.absolute()
    cfg=index(root)
    configure(cfg)
    for group in GROUPS:(work/group).mkdir(parents=True)
    for group in SCALED:(work/group).symlink_to('panel',target_is_directory=True)
    symbols={p.stem:p for sub in ('actions','panel','status','places','devices')
             for p in (root/'symbolic'/sub).glob('*.svg')}
    colors=json.loads((root/'saikot1-palette.json').read_text())
    layers=json.loads(art.with_suffix('.json').read_text())
    assert set(layers)=={v['drawing'] for v in CATALOG.values() if '/' not in v['drawing']}
    palette={}
    for name,item in CATALOG.items():
        key=item['drawing']
        if item.get('native'):continue
        if 'small' in item:
            sub=symbols[item['small']]
            (work/'widgets/panel'/(name+'.svg')).symlink_to(os.path.relpath(sub,root/'widgets/panel'))
        for size in RANGES:
            variant=f'widgets/{size}/{name}.svg'
            if '/' in key:
                src=f'{size}x{size}/{key}.png'
                png=(root/src).read_bytes()
                tint=src in colors['files']
            else:
                png=(art/str(size)/(key+'.png')).read_bytes()
                tint=any(o.get('a') in ('39aa9e','86e7d9','5cc9bf','82e3d3') for o in layers[key])
            contents=frame(size,png)
            (work/variant).write_bytes(contents)
            if tint:palette[variant]=hashlib.sha256(contents).hexdigest()
    (work/'widgets/palette.json').write_text(json.dumps(palette,indent=2)+'\n')
    with (work/'index.theme').open('w') as stream:cfg.write(stream,space_around_delimiters=False)
    swap(root,work)
    print(root.name,len(CATALOG),'widget IDs,',len(layers),'custom drawings,',len(palette)//len(RANGES),'adaptive')

def swap(root,work):
    dest=root/'widgets'
    if dest.exists() or dest.is_symlink():
        if dest.is_symlink() or not (dest/'palette.json').is_file():raise ValueError(dest)
        subprocess.run(['mv','--exchange','--no-copy','-T',work/'widgets',dest],check=True)
    else:(work/'widgets').rename(dest)
    (work/'index.theme').replace(root/'index.theme')

def render(root,work):
    flags=shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','Qt6Gui','Qt6Svg'],text=True))
    for src in (root/'sources/paint.cpp',HERE/'bake.cpp'):
        subprocess.run(['g++','-std=c++20','-O3','-fPIC',src,'-o',work/src.stem,*flags],check=True)
    light=index(root)['Icon Theme']['Name'].endswith('Light')
    with (work/'models.json').open('wb') as stream:
        subprocess.run(['node',HERE/'models.mjs','--light' if light else '--dark'],stdout=stream,check=True)
    subprocess.run([work/'paint',work/'models.json',work/'models'],check=True,env=dict(os.environ,QT_QPA_PLATFORM='offscreen'))
    subprocess.run([work/'bake',work/'models'],check=True)
    return work/'models'

def build(root,art=None):
    root=Path(root).absolute()
    with TemporaryDirectory(dir=root.parent,prefix='.widget-build.') as tmp:
        work=Path(tmp)
        assemble(root,art or render(root,work),work)
    validate(root)

def validate(root,live=False):
    cfg=index(root)
    assert cfg['Icon Theme']['Directories'].split(',')[:len(GROUPS)]==GROUPS
    for g in SCALED:assert (root/g).resolve()==(root/'widgets/panel').resolve()
    expected=set()
    digests=json.loads((root/'widgets/palette.json').read_text())
    for name,item in CATALOG.items():
        if item.get('native'):
            assert (root/'128x128/apps'/(name+'.png')).is_file()
            continue
        if 'small' in item:
            f=root/'widgets/panel'/(name+'.svg')
            assert f.is_symlink() and f.resolve().is_relative_to((root/'symbolic').resolve()) and f.is_file(),f
            expected.add(f)
        for size in RANGES:
            rel=f'widgets/{size}/{name}.svg'
            f=root/rel
            data=f.read_bytes()
            raw=base64.b64decode(data.split(b'base64,')[1].split(b'"')[0],validate=True)
            assert raw[:8]==b'\x89PNG\r\n\x1a\n' and raw[16:24]==size.to_bytes(4,'big')*2,f
            # A packaged widget that reuses an icon must track its current master.
            # Installed copies can already carry a separately applied wallpaper tint.
            if not live and '/' in item['drawing']:
                source=root/f'{size}x{size}'/(item['drawing']+'.png')
                assert raw==source.read_bytes(),f'Stale widget artwork: {f} differs from {source}'
            if rel in digests and hashlib.sha256(data).hexdigest()!=digests[rel]:
                assert live and b'SaikoT1Original='+digests[rel].encode() in data,f
            expected.add(f)
    assert expected=={p for g in GROUPS for p in (root/g).iterdir()}
    return expected

def install(source,root):
    """Update just the widget set, leaving user customizations and active accents intact."""
    if not (source/'widgets/palette.json').is_file():return
    validate(source)
    cfg=index(root)
    assert cfg['Icon Theme']['Name']==index(source)['Icon Theme']['Name']
    configure(cfg)
    with TemporaryDirectory(dir=root.parent,prefix='.saikot1-widgets.') as tmp:
        work=Path(tmp)
        shutil.copytree(source/'widgets',work/'widgets',symlinks=True)
        # Keep the original icon index byte-for-byte when no widget
        # directory changed. Serializing it would discard user comments.
        if cfg == index(root):
            shutil.copy2(root/'index.theme', work/'index.theme')
        else:
            with (work/'index.theme').open('w') as stream:cfg.write(stream,space_around_delimiters=False)
            shutil.copymode(root/'index.theme', work/'index.theme')
        swap(root,work)
    validate(root,live=True)

if __name__=='__main__':
    import sys
    for theme in sys.argv[1:]:build(Path(theme))
