"""Install themed Kickoff button names without changing the selected menu."""
import base64
import hashlib
import json
from pathlib import Path
import platform
import shutil

BUTTONS = json.loads(Path(__file__).with_suffix('.json').read_text())
OLD_PLASMA = {
    '6abccbea877fe6893c5f87566238ec61de7fc6401ff6769a4eb3d1ac423d879e',
    'f5fc7a5d6f055f572783655719f9cab5517cda57bc7accff251e2e18b06c841b',
}


def generic_names(system=None):
    if system is None:
        try:
            system = platform.freedesktop_os_release()
        except OSError:
            system = {}
    default = {'start-here': 'start-here-kde'}
    for field in ('ID', 'LOGO'):
        key = system.get(field, '').lower()
        for name, row in BUTTONS.items():
            if key == name or key in row['aliases']:
                return {**default, 'distributor-logo': name}
    return default


def configure(theme, system=None):
    """Only add generic names when their target is supported on this machine."""
    names = generic_names(system)
    # KIconLoader prefers the legacy Tela panel SVG over any size of PNG.
    # Retire only fallback links created by the compatibility pass.
    for key in names:
        link = theme/'compat/status'/(key+'.svg')
        if link.is_symlink() and link.readlink() in (
                theme.parent/f'Tela-circle-{variant}'/'22/panel'/link.name
                for variant in ('dark','light')):
            link.unlink()
    for folder in theme.glob('*x*/apps'):
        if folder.is_symlink() or folder.parent.is_symlink():
            continue
        for key, target in names.items():
            path = folder / (key+'.png')
            file = target+'.png'
            if (folder/file).is_file() and not path.exists() and not path.is_symlink():
                path.symlink_to(file)


def retire_trash_overrides(theme):
    """Keep the original PNGs in Places and the explicit symbolic icons in Plasma."""
    for folder in (theme / 'symbolic').glob('ui-*'):
        size = folder.name.removeprefix('ui-')
        if not size.isdecimal() or folder.resolve() != folder.absolute():
            continue
        for key in ('user-trash', 'user-trash-full'):
            png = theme / f'{size}x{size}/places/{key}.png'
            svg = folder / (key + '.svg')
            if not png.is_file():
                continue
            if svg.is_symlink():
                if svg.readlink() == Path(f'../places/{key}-symbolic.svg'):
                    svg.unlink()
            elif svg.is_file():
                # Leaving the old wrappers at 48 px and up makes KIconLoader
                # prefer an oversized SVG over the native small PNG.
                data = svg.read_bytes()
                if (f'data-saikot1="places/{key}.png"'.encode() in data
                        and b'base64,' + base64.b64encode(png.read_bytes()) + b'"' in data):
                    svg.unlink()


def upgrade(source, theme):
    """Migrate older combined Plasma action/menu aliases before a theme upgrade."""
    if not (theme/'index.theme').is_file() or theme.is_symlink():
        return
    retire_trash_overrides(theme)
    if (source/'sources/tray-previous.json').is_file():
        if __package__:
            from .tray_upgrade import upgrade_tray
        else:
            from tray_upgrade import upgrade_tray
        upgrade_tray(source, theme)
    upgrade_apps(source,theme)
    actions = Path('symbolic/actions')
    previous = theme/actions/'start-here-kde.svg'
    if previous.is_file() and not previous.is_symlink():
        if hashlib.sha256(previous.read_bytes()).hexdigest() not in OLD_PLASMA:
            if __package__:
                from .distribution.language import ui
            else:
                from distribution.language import ui
            raise ValueError(ui(f"Custom Plasma icon preserved at {previous}", f"Сохранён пользовательский значок Plasma в {previous}"))
        previous.unlink()
    for path in (theme/actions).glob('*.svg'):
        if path.is_symlink() and path.readlink()==Path('start-here-kde.svg'):
            path.unlink()
    for path in (theme/'widgets/panel').glob('*.svg'):
        if path.is_symlink() and path.readlink()==Path('../../symbolic/actions/start-here-kde.svg'):
            path.unlink()
    # Both the fixed-size artwork and the separate symbolic variants are needed.
    for folder in source.glob('*x*/apps'):
        dst=theme/folder.relative_to(source)
        if dst.is_symlink() or dst.parent.is_symlink():
            raise ValueError(dst)
        dst.mkdir(parents=True,exist_ok=True)
        for key,row in BUTTONS.items():
            original=key+'.png'
            if key!='cachyos' and not (dst/original).exists() and not (dst/original).is_symlink():
                shutil.copyfile(folder/original,dst/original)
            for alias in row['aliases']:
                path=dst/(alias+'.png')
                if alias=='kde' and path.is_symlink() and path.readlink()==Path('kdeapp.png'):
                    path.unlink()
                if not path.exists() and not path.is_symlink():
                    path.symlink_to(original)
    glyphs = {k+'-symbolic.svg' for k in BUTTONS if k!='cachyos'}
    for path in (source/actions).glob('*.svg'):
        target=theme/actions/path.name
        if target.exists() or target.is_symlink():
            continue
        if path.is_symlink() and path.readlink().name in glyphs:
            target.symlink_to(path.readlink())
        elif path.name in glyphs:
            shutil.copyfile(path,target)
    palette=theme/'saikot1-palette.json'
    if palette.is_file() and not palette.is_symlink():
        old=json.loads(palette.read_text())
        new=json.loads((source/palette.name).read_text())
        for rel,digest in new['files'].items():
            if Path(rel).stem in BUTTONS and Path(rel).stem!='cachyos':
                old['files'][rel]=digest
        if 'baseOverrides' in new:
            old.setdefault('baseOverrides',{}).update(new['baseOverrides'])
        if ('graphite' in new and old.get('variant', 'dark') == new.get('variant', 'dark') == 'dark'):
            # The worker checks each installed master against its digest.
            old['graphite'] = new['graphite']
        if old!=json.loads(palette.read_text()):
            from icon_accent import write_atomic
            write_atomic(palette,(json.dumps(old,indent=2)+'\n').encode())

def upgrade_apps(source, theme):
    """Add the new launchers on upgrades. Only retire links from the old ChatGPT group."""
    if __package__:
        from . import game_icons
    else:
        import game_icons
    index=source/"sources/linux.json"
    if not index.is_file():return
    rows={k:v for k,v in json.loads(index.read_text()).items() if v.get("dockSizes")}
    if game_icons.remove_legacy(theme):
        manifest=theme/"sources/linux.json"
        if manifest.is_file() and manifest.resolve()==manifest.absolute():
            old=json.loads(manifest.read_text())
            for k in list(old):
                if k.startswith("steam_icon_") and k not in rows and not (theme/"sources/artwork/Steam"/(k+".png")).exists():
                    del old[k]
            manifest.write_text(json.dumps(old,ensure_ascii=False,indent=2)+"\n")
    def deliver(original):
        dest=theme/original.relative_to(source)
        if dest.parent.is_symlink() or dest.parent.parent.is_symlink():raise ValueError(dest)
        dest.parent.mkdir(parents=True,exist_ok=True)
        if dest.is_symlink():
            if dest.name in ("codex.png","Codex.png","com.openai.codex.png") and dest.readlink()==Path("chatgpt.png"):
                dest.unlink()
            else:return
        if original.is_symlink():
            if not dest.exists():dest.symlink_to(original.readlink())
        elif not dest.exists() or dest.name=="claude.png":
            shutil.copyfile(original,dest)
    for folder in source.glob("*x*/apps"):
        for key,row in rows.items():
            for n in (key,*row["aliases"]):
                deliver(folder/(n+".png"))
    for svg in (source/"symbolic/panel").glob("*.svg"):
        base=svg.readlink() if svg.is_symlink() else svg
        if base.stem.removesuffix("-symbolic") in rows:deliver(svg)
    # The offline worker excludes these bundled games, even on an upgrade.
    chart=source/"sources/artwork/Steam/chart.json"
    if chart.is_file():
        dest=theme/chart.relative_to(source)
        if dest.resolve()!=dest.absolute():raise ValueError(dest)
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(chart,dest)
