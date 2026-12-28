"""Render isolated Plasma audio controls at 3×. Use --movie for 120 RGBA frames per layer."""
import argparse
import json
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent))
from controls import render


def scene(base, output, palette, movie, scale):
    profile = base / palette
    for folder in ('config', 'cache', 'runtime', 'data/icons'):
        (profile / folder).mkdir(parents=True, mode=0o700)
    env = dict(PATH='/usr/bin:/bin', LANG='C.UTF-8', HOME=profile,
               XDG_CACHE_HOME=profile / 'cache', XDG_CONFIG_HOME=profile / 'config',
               XDG_DATA_HOME=profile / 'data', XDG_RUNTIME_DIR=profile / 'runtime',
               DBUS_SESSION_BUS_ADDRESS=f'unix:path={profile}/no-bus',
               QT_QPA_PLATFORM='offscreen', QT_QPA_PLATFORMTHEME='kde',
               QT_QUICK_BACKEND='software', QSG_RENDER_LOOP='basic', QT_SCALE_FACTOR=str(scale))
    source = HERE.parent if palette == 'Dark' else HERE.parent / 'light'
    tokens = json.loads((source / 'tokens.json').read_text())
    shell = tokens['shell']
    theme = profile / 'data/plasma/desktoptheme' / shell
    render(theme, tokens)
    (theme / 'dialogs').mkdir()
    for file in ('metadata.json', 'widgets/line.svgz', 'dialogs/background.svgz'):
        shutil.copyfile(PROJECT / shell / file, theme / file)
    icons = tokens['icons']
    (profile / 'data/icons' / icons).symlink_to(PROJECT / icons, target_is_directory=True)
    (profile / 'config/plasmarc').write_text(f'[Theme]\nname={shell}\n')
    colors = (PROJECT / f'SaikoT1{palette}.colors').read_text()
    # Extend 100 ms / 200 ms transitions for the 30 fps film, in this temporary profile only.
    colors = colors.replace("[KDE]", "[KDE]\nAnimationDurationFactor=1.6")
    (profile / 'config/kdeglobals').write_text(colors + f'\n[Icons]\nTheme={icons}\n')
    shutil.copyfile(HERE / 'film.qml', profile / 'film.qml')
    subprocess.run([base / 'film', output / palette, 'movie' if movie else 'still'],
                   env=env, cwd=profile, check=True, timeout=180)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--movie', action='store_true')
    parser.add_argument('--scale', type=float, default=3)
    parser.add_argument('--out', type=Path, default=Path('/tmp/saikot1-film-controls'))
    options = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='saikot1-film-qt-') as name:
        base = Path(name)
        flags = subprocess.check_output(['pkg-config', '--cflags', '--libs', 'Qt6Quick'], text=True)
        subprocess.run(['c++', '-std=c++20', '-fPIC', HERE / 'film.cpp', *shlex.split(flags),
                        '-o', base / 'film'], check=True)
        for palette in ('Dark', 'Light'):
            scene(base, options.out.resolve(), palette, options.movie, options.scale)


if __name__ == '__main__':
    main()
