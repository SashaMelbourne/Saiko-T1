"""Migrate tray aliases before either installer merges an existing icon theme."""
from configparser import ConfigParser
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory


def _index(root):
    cfg = ConfigParser(interpolation=None)
    cfg.optionxform = str
    cfg.read(root / "index.theme")
    return cfg


def _signature(file):
    if file.is_symlink():
        return str(file.readlink())
    return sha256(file.read_bytes()).hexdigest() if file.is_file() else None


def upgrade_tray(source, theme):
    """Upgrade known originals only. Never write through an old shared link."""
    manifest = source / "sources/tray-previous.json"
    if not manifest.is_file() or not (theme / "index.theme").is_file():
        return 0
    if theme.is_symlink() or (theme / "index.theme").is_symlink():
        raise ValueError(theme)
    src, dst = _index(source), _index(theme)
    name = src["Icon Theme"]["Name"]
    if name != dst["Icon Theme"]["Name"]:
        raise ValueError(theme)
    palette = ("Saiko T1 Dark", "Saiko T1 Light").index(name)
    changes = []
    for path, prior in json.loads(manifest.read_text()).items():
        relative = Path(path)
        if (len(relative.parts) != 3 or relative.parts[0] != "symbolic"
                or relative.parts[1] not in {"panel", "panel-16", "status", "actions", "places"}
                or relative.suffix != ".svg"):
            raise ValueError(path)
        old, new = theme / relative, source / relative
        if old.parent.resolve() != old.parent.absolute():
            raise ValueError(old.parent)
        current = _signature(old)
        previous = prior[palette] if isinstance(prior, list) else prior
        if current == _signature(new) or current not in (None, previous):
            continue
        if new.is_symlink() and (new.readlink().parent != Path(".") or not new.is_file()):
            raise ValueError(new)
        if not new.is_file() and not (old.is_symlink() and old.parent.name == "actions"
                                     and (source / "symbolic/panel" / old.name).is_file()):
            raise ValueError(new)
        changes.append((old, new))

    # Install primary drawings first, then repoint aliases, then retire only
    # the exact previous action links which hid panel states behind view-sync.
    with TemporaryDirectory(dir=theme, prefix=".tray-") as work:
        for old, new in sorted(changes, key=lambda pair: (not pair[1].exists(), pair[1].is_symlink())):
            old.parent.mkdir(parents=True, exist_ok=True)
            tmp = Path(work) / old.name
            if new.is_symlink():
                tmp.symlink_to(new.readlink())
            elif new.is_file():
                tmp.write_bytes(new.read_bytes())
            else:
                old.unlink()
                continue
            tmp.replace(old)
        group = "symbolic/panel-16"
        dirs = dst["Icon Theme"]["Directories"].split(",")
        if group not in dirs:
            dirs.insert(dirs.index("symbolic/panel"), group)
            dst["Icon Theme"]["Directories"] = ",".join(dirs)
            dst[group] = dict(src[group])
            data = StringIO()
            dst.write(data, space_around_delimiters=False)
            path = Path(work) / "index.theme"
            path.write_text(data.getvalue())
            path.replace(theme / path.name)
        elif changes:
            (theme / "index.theme").touch()
    return len(changes)
