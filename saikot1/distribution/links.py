"""Preserve Git symlinks even when a ZIP reader extracts them as plain files."""
import json
import os
from pathlib import Path
import shutil
import stat
import sys

if __package__:
    from .language import ui
else:
    from language import ui

INDEX = "saiko-t1-links.json"


def validate(name, target):
    if (not name or os.path.isabs(name) or os.path.normpath(name) != name or
            name in (".", "..") or name.startswith("../") or not target or os.path.isabs(target)):
        raise ValueError(ui(f"Invalid relative link: {name}", f"Неверная относительная ссылка — {name}"))
    dest = os.path.normpath(os.path.join(os.path.dirname(name), target))
    if dest == ".." or dest.startswith("../"):
        raise ValueError(ui(f"Link outside release: {name}", f"Ссылка за пределы пакета — {name}"))


def make_index(root):
    links = {}
    for folder, dirs, files in os.walk(root):
        for entry in dirs + files:
            path = os.path.join(folder, entry)
            if os.path.islink(path):
                name, target = os.path.relpath(path, root), os.readlink(path)
                validate(name, target)
                if not os.path.exists(path):
                    raise ValueError(ui(f"Dangling link: {name}", f"Оборванная ссылка — {name}"))
                links[name] = target
    (root/INDEX).write_text(json.dumps(links, sort_keys=True, ensure_ascii=False, indent=1)+"\n")


def prepare(root, work):
    links = json.loads((root/INDEX).read_text())
    placeholders = {}
    for name, target in links.items():
        validate(name, target)
        path = root/name
        info = path.lstat()
        if stat.S_ISLNK(info.st_mode) and os.readlink(path) == target:
            continue
        if (not stat.S_ISREG(info.st_mode) or info.st_size != len(os.fsencode(target)) or
                path.read_bytes() != os.fsencode(target)):
            raise ValueError(ui(f"Unexpected link contents: {name}", f"Неверное содержимое ссылки — {name}"))
        placeholders[path] = target
    if not placeholders:
        return

    # Never overwrite the extracted tree. Build the disposable copy without
    # following symlinks, including links to entire widget subdirectories.
    def copy(src, dest):
        if target := placeholders.pop(Path(src), None):
            os.symlink(target, dest)
        else:
            shutil.copy2(src, dest)

    shutil.copytree(root, work, symlinks=True, copy_function=copy,
                    ignore=shutil.ignore_patterns(".git", "__pycache__"))
    if placeholders:
        raise ValueError(ui("Incomplete link tree", "Неполное дерево ссылок"))


if __name__ == "__main__":
    if sys.argv[1] == "--index":
        make_index(Path(sys.argv[2]))
    else:
        prepare(Path.cwd(), Path(sys.argv[1]))
