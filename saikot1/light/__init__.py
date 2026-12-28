"""Generate and register the light companion without switching the desktop."""
import json
from pathlib import Path
import shutil
import subprocess
from . import palette, decoration, shell
from .icon_pack import build as icons

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
TOKENS = json.loads((HERE/"tokens.json").read_text())


def copy_tree(source, dest, preserve_actions=(), *, defer_metadata=False):
    """Keep the upstream icon aliases on repeated builds and installations."""
    def unchanged(folder, names):
        relative = Path(folder).relative_to(source)
        skip = ["metadata.json"] if defer_metadata and relative == Path(".") else []
        for name in names:
            path = dest/relative/name
            # The migration handles stock links before this copy. Preserve any
            # local decision, including regular SVGs in place of stock aliases.
            if (name in preserve_actions and relative == Path("symbolic/actions")
                    and (path.is_symlink() or path.exists())):
                skip.append(name)
                continue
            if not path.is_symlink():
                continue
            original = Path(folder)/name
            if not original.is_symlink() or original.readlink() != path.readlink():
                raise ValueError(f"Unmanaged symbolic link preserved: {path}")
            skip.append(name)
        return skip
    shutil.copytree(source, dest, dirs_exist_ok=True, symlinks=True, ignore=unchanged)


def build(project=PROJECT):
    icons(project, TOKENS)
    palette.build(project, TOKENS)
    shell.build(project, TOKENS)


def install(data, home, widgets, ready=True, *, updating=False):
    """Only add files to XDG_DATA_HOME and the user Qt plugin directory."""
    import launchers
    from icon_accent import (HIBERNATE_ALIASES, OLD_SESSION_PATHS, SESSION_FILE_LINKS,
                             upgrade_session_icons, upgrade_location_icon, upgrade_name)
    upgrade_name(data/"icons"/TOKENS["icons"])
    upgrade_location_icon(PROJECT/TOKENS["icons"], data/"icons"/TOKENS["icons"])
    upgrade_session_icons(PROJECT/TOKENS["icons"], data/"icons"/TOKENS["icons"])
    launchers.upgrade(PROJECT/TOKENS["icons"], data/"icons"/TOKENS["icons"])
    for name, folder in [(TOKENS["shell"], "plasma/desktoptheme"),
                         (palette.PACKAGE, "plasma/look-and-feel"),
                         (TOKENS["icons"], "icons")]:
        preserve = (HIBERNATE_ALIASES + tuple(OLD_SESSION_PATHS) + tuple(SESSION_FILE_LINKS)
                    if folder == "icons" else ())
        copy_tree(PROJECT/name, data/folder/name, preserve,
                  defer_metadata=updating and name == palette.PACKAGE)
    launchers.configure(data/"icons"/TOKENS["icons"])
    (data/"color-schemes").mkdir(parents=True, exist_ok=True)
    shutil.copy2(PROJECT/(palette.SCHEME+".colors"), data/"color-schemes")
    path = data/"plasma/look-and-feel"/palette.PACKAGE/"contents/defaults"
    defaults = path.read_text()
    if not decoration.install(TOKENS, data):
        defaults = defaults.replace(decoration.LIBRARY, "org.kde.breeze").replace(decoration.THEME, "Breeze")
    if ready:
        widgets.compile_style(TOKENS, widgets.plugin_path(home, palette.SCHEME), palette.SCHEME)
        widgets.install_label(data, TOKENS, palette.SCHEME)
    else:
        defaults = defaults.replace("widgetStyle="+palette.SCHEME, "widgetStyle=Breeze")
    path.write_text(defaults)
