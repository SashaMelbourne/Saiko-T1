#!/usr/bin/python3 -I
"""One administrator selects the desktop account allowed to supply a public wallpaper."""
import os
from pathlib import Path
import pwd
import shutil
import stat
import sys
import tempfile

def ui(english, russian):
    locale = os.environ.get("LC_ALL") or os.environ.get("LC_MESSAGES") or os.environ.get("LANG", "")
    language = locale.split(".", 1)[0].split("@", 1)[0].replace("-", "_").split("_", 1)[0]
    return russian if language.lower() == "ru" else english


ROOT=Path("/var/lib/saiko-t1-login")


def configure(root, owner, group):
    if root.exists() or root.is_symlink():
        if (root.is_symlink() or not root.is_dir() or root.stat().st_uid != os.getuid()
                or root.stat().st_mode & 0o022 or (root/"owner").is_symlink()
                or not (root/"owner").is_file() or (root/"owner").read_text().strip()!=str(owner)):
            raise ValueError(ui("Existing configuration belongs to another account. Disable it explicitly first.", "Конфигурация принадлежит другой учётной записи. Сначала отключите её."))
        scene=(root/"scene").lstat()
        if (not stat.S_ISDIR(scene.st_mode) or scene.st_uid!=owner or scene.st_gid!=group
                or stat.S_IMODE(scene.st_mode)!=0o2750):
            raise ValueError(ui("Unexpected permissions on the existing scene directory", "Неожиданные права доступа к каталогу сцены"))
        return
    temp=Path(tempfile.mkdtemp(dir=root.parent, prefix=".saikot1-"))
    try:
        (temp/"owner").write_text(str(owner)+"\n")
        (temp/"owner").chmod(0o644)
        folder=temp/"scene"
        folder.mkdir()
        os.chown(folder,owner,group)
        folder.chmod(0o2750)
        temp.chmod(0o711)
        temp.rename(root)
    except BaseException:
        shutil.rmtree(temp)
        raise


def configure_upgrade(root, owner, group):
    # Both directories are in /var/lib. Only migrate a validated, same-owner
    # installation, without following a link or traversing the public scene.
    old = root.with_name("saiko-porcelain-login")
    if not os.path.lexists(root) and os.path.lexists(old):
        if not old.is_dir() or old.is_symlink():
            raise ValueError(ui("Invalid previous login directory", "Неверный каталог предыдущего экрана входа"))
        configure(old, owner, group)
        old.rename(root)
    else:
        configure(root, owner, group)


def disable(root):
    if not root.exists():
        return
    if root.is_symlink() or root.stat().st_uid!=os.getuid() or root.stat().st_mode & 0o022:
        raise ValueError(ui("Unexpected state directory", "Неверный каталог состояния"))
    owner=int((root/"owner").read_text())
    folder=root/"scene"
    if folder.is_symlink() or not folder.is_dir() or folder.stat().st_uid!=owner:
        raise ValueError(ui("Unexpected scene directory", "Неверный каталог сцены"))
    # Only remove the two generated files. Do not follow links or traverse user data.
    for name in ("active","pixels"):
        (folder/name).unlink(missing_ok=True)
    folder.rmdir()
    (root/"owner").unlink()
    root.rmdir()


if __name__ == "__main__":
    if os.geteuid()!=0 or len(sys.argv)!=2:
        sys.exit(ui("Run as administrator with the desktop UID or --disable", "Запустите от имени администратора с UID пользователя рабочего стола или параметром --disable"))
    if sys.argv[1]=="--disable":
        disable(ROOT)
    else:
        user=pwd.getpwuid(int(sys.argv[1]))
        if user.pw_uid < 1000 or user.pw_uid == 65534:
            sys.exit(ui("Choose a regular desktop account", "Выберите обычную учётную запись пользователя рабочего стола"))
        configure_upgrade(ROOT,user.pw_uid,pwd.getpwnam("plasmalogin").pw_gid)
