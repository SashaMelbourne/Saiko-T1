"""Register the matte Dark surfaces, after rendering icons and widgets."""
import hashlib
import json
from pathlib import Path
import sys


# Reviewed masters only. Some logos use black as a brand colour (e.g. the
# JetBrains family), so neither the file name nor RGB alone is sufficient.
PLATES = set("""
    Alacritty EpicGamesLauncher LimineSnapperSync accessories-calculator
    accessories-character-map albert anytype audacious authenticator avidemux
    breeze-settings btop calamares calindori cantor chatgpt claude comfyui
    cool-retro-term corectrl deadbeef deepseek deja-dup deltachat digikam
    dconf-editor dragonplayer elisa filelight geminicli gnome-boxes
    gnome-calculator gnome-calendar gnome-clocks gnome-disk-utility gnome-logs
    gnome-music gnome-podcasts gnome-software gnome-sound-recorder
    gnome-system-monitor gnome-terminal gnome-tweaks haruna helvum htop hwinfo
    isoimagewriter jdownloader juk jupyterlab kamoso kcachegrind kcolorchooser
    kgx kipi-expoblending kitty kmenuedit kmix kmplayer kmplot kompare korg-todo
    korganizer kronometer krusader_root krusader_user ksnip kxstitch labplot
    libreoffice-startcenter marktext mixxx nemo notepadqq nvidia-settings
    ollama openrouter org.kde.dolphin org.pulseaudio.pavucontrol partitionmanager
    peek phonon-gstreamer plan planwork plasma-media-center plasmavault plex
    preferences-system putty qemu qjackctl qpwgraph qv4l2 qvidcap retroarch
    rhythmbox sharedlib simple-scan skanlite skanpage skrooge-black smplayer
    spectacle symboleditor tabby tilix ubiquity-kde unreal-engine
    utilities-log-viewer utilities-system-monitor utilities-terminal veracrypt
    wezterm xarchiver xfce4-terminal xreader xterm yakuake yandex-music zed
""".split())
PAPER = set("""
    application-octet-stream application-msword application-pgp-encrypted
    application-x-cd-image application-x-desktop application-x-executable
    application-x-python application-x-shellscript application-x-sqlite3
    application-x-trash application-x-windows-executable text-markdown
    text-x-ini text-x-log text-x-patch text-x-script
""".split())
LABELS = {'folder-'+s for s in 'blue cyan red green violet orange pink grey yellow brown black magenta turquoise'.split()}


def register(root):
    palette = root/'saikot1-palette.json'
    data = json.loads(palette.read_text())
    if 'Name=Saiko T1 Dark' not in (root/'index.theme').read_text().splitlines():
        raise ValueError(root)
    masters = {}
    def add(path):
        if not path.is_symlink() and path.is_file():
            masters[path.relative_to(root).as_posix()] = hashlib.sha256(path.read_bytes()).hexdigest()

    for folder in root.glob('[0-9]*x[0-9]*'):
        for section in ('places', 'devices', 'categories'):
            for path in (folder/section).glob('*.png'):
                if path.stem not in LABELS:
                    add(path)
        for section, names in [('apps', PLATES), ('mimetypes', PAPER)]:
            for name in names:
                add(folder/section/(name+'.png'))
    for path in root.glob('widgets/[0-9]*/org.*.svg'):
        if path.stem not in {'org.saiko.fortnite', 'org.kde.plasma.addons.katesessions', 'org.kde.kdeconnect'}:
            add(path)
    for section, names in [('apps', PLATES), ('mimetypes', PAPER)]:
        missing = {n for n in names if f'64x64/{section}/{n}.png' not in masters}
        if missing:
            raise ValueError(f'Unknown Dark masters: {sorted(missing)}')
    data['graphite'] = dict(sorted(masters.items()))
    palette.write_text(json.dumps(data, indent=4, sort_keys=True)+'\n')
    print(len(masters), 'Dark graphite sizes registered')


if __name__ == '__main__':
    register(Path(sys.argv[1]))
