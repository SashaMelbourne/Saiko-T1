"""Generate new Steam launcher icons from the user's local originals, offline."""
from pathlib import Path
from tempfile import TemporaryDirectory, NamedTemporaryFile
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
SIZES = (16,22,24,32,36,40,44,48,50,56,60,64,72,80,96,128,160,192,256,512)
THEMES = ("Saiko-T1-Dark", "Saiko-T1-Light")
KEY = re.compile(r"(?:steam_icon_|steam-|steam_app_|com\.valvesoftware\.Steam\.App)([1-9][0-9]{0,9})")
WATCH = "saiko-t1-games.path"
SERVICE = "saiko-t1-games.service"


def originals(data, home):
    """Prefer the largest installed application image. Never read arbitrary paths from .desktop."""
    flatpak = home/".var/app/com.valvesoftware.Steam/data"
    found = {}
    for folder in (data/"icons/hicolor",home/".icons/hicolor",flatpak/"icons/hicolor"):
        for path in folder.glob("*x*/apps/*"):
            match = KEY.fullmatch(path.stem)
            size = path.parents[1].name.partition("x")[0]
            if not match or not size.isdecimal() or path.suffix.lower() not in (".png",".ico",".jpg"):
                continue
            if path.is_file() and path.stat().st_size <= 16*1024*1024:
                found.setdefault(match[1],[]).append((int(size),path))
    # Steam may create the launcher before creating its hicolor entry.
    # Only use a cached square icon for a game with a matching launcher.
    for folder in (data/"applications",flatpak/"applications"):
        for path in folder.glob("*.desktop"):
            if not path.is_file() or path.stat().st_size>512*1024:continue
            for line in path.read_text(errors="replace").splitlines():
                if line.startswith("Icon="):
                    match = KEY.fullmatch(line[5:].strip())
                    if match:found.setdefault(match[1],[])
                    break
    for appid, images in found.items():
        if not images:
            for steam in (data/"Steam",home/".steam/steam",flatpak/"Steam"):
                cache=steam/"appcache/librarycache"/appid
                for path in cache.glob("*.jpg"):
                    if re.fullmatch(r"[a-fA-F0-9]{40}",path.stem) and path.is_file():
                        images.append((32,path))
        if images:yield appid,max(images)[1]


def digest(contents):
    return hashlib.sha256(contents).hexdigest()


def write(path, data):
    with NamedTemporaryFile(dir=path.parent,delete=False) as tmp:
        tmp.write(data)
    os.replace(tmp.name,path)


def variants(appid):
    return (f"steam_icon_{appid}",f"steam-{appid}",f"steam_app_{appid}",
            f"com.valvesoftware.Steam.App{appid}")


def remove_legacy(theme):
    """Migrate the original top 100 only when all 20 renders and the master match."""
    inventory=HERE/"retired-steam.json"
    if not inventory.is_file() or theme.is_symlink():return 0
    removed=0
    for appid,expected in json.loads(inventory.read_text()).items():
        if not re.fullmatch(r"[1-9][0-9]{0,9}",appid):continue
        primary,*aliases=variants(appid)
        name=primary+".png"
        master=theme/"sources/artwork/Steam"/name
        if not master.is_file():continue
        files=[master]+[theme/f"{size}x{size}/apps"/name for size in SIZES]
        if any(not p.is_file() or p.resolve()!=p.absolute() for p in files):continue
        group=hashlib.sha256()
        for path in files:group.update(path.read_bytes())
        if group.hexdigest()!=expected:continue
        for path in files[1:]:
            for alias in aliases:
                link=path.with_name(alias+".png")
                if link.is_symlink() and link.readlink()==Path(name):link.unlink()
            path.unlink()
        master.unlink()
        removed+=1
    return removed


def prune(theme, keep):
    """Drop only unmodified cache entries whose local Steam images disappeared."""
    state=theme/".saikot1-games"
    if state.is_symlink():return False
    changed=False
    for record in state.glob("*.json"):
        appid=record.stem
        if appid in keep or not re.fullmatch(r"[1-9][0-9]{0,9}",appid):continue
        if record.is_symlink() or not record.is_file():continue
        try:
            files=json.loads(record.read_text())["files"]
        except (OSError,ValueError,TypeError,KeyError):
            continue
        if not isinstance(files,dict):continue
        primary,*aliases=variants(appid)
        for size in SIZES:
            if str(size) not in files:continue
            path=theme/f"{size}x{size}/apps"/(primary+".png")
            if path.resolve()!=path.absolute() or not path.is_file():continue
            if digest(path.read_bytes())!=files[str(size)]:continue
            for alias in aliases:
                link=path.with_name(alias+".png")
                if link.is_symlink() and link.readlink()==Path(path.name):link.unlink()
            path.unlink()
            changed=True
        record.unlink()
    return changed


def update(theme, appid, key, render):
    """Update only files whose last generated digest still matches. Leave custom art alone."""
    names=variants(appid)
    primary=names[0]+".png"
    state=theme/".saikot1-games"
    if state.is_symlink():return False
    record=state/(appid+".json")
    old=json.loads(record.read_text()) if record.is_file() else {}
    hashes=old.get("files",{})
    changed=False
    for side in SIZES:
        folder=theme/f"{side}x{side}"/"apps"
        if not folder.is_dir() or folder.is_symlink() or folder.parent.is_symlink():continue
        path=folder/primary
        if path.is_symlink():continue
        if path.exists():
            if not path.is_file() or digest(path.read_bytes())!=hashes.get(str(side)):continue
            if old.get("source")==key:continue
        data=render(side)
        write(path,data)
        hashes[str(side)]=digest(data)
        for name in names[1:]:
            alias=folder/(name+".png")
            if not alias.exists() and not alias.is_symlink():alias.symlink_to(primary)
        changed=True
    if changed:
        state.mkdir(exist_ok=True)
        write(record,json.dumps(dict(source=key,files=hashes)).encode())
    return changed


def sync(data, home, renderer):
    themes={}
    for name in THEMES:
        folder=data/"icons"/name
        index=folder/"index.theme"
        if folder.is_symlink() or not index.is_file() or index.is_symlink():continue
        catalog=folder/"sources/artwork/Steam/chart.json"
        themes[folder]={str(item["appid"]) for item in json.loads(catalog.read_text())["games"]} if catalog.is_file() else set()
    changed=set()
    if not themes:return changed
    images=dict(originals(data,home))
    for theme,known in themes.items():
        if prune(theme,known | images.keys()):changed.add(theme)
    for appid, image in images.items():
        targets=[theme for theme,known in themes.items() if appid not in known]
        if not targets:continue
        try:
            key=digest(image.read_bytes())
            with TemporaryDirectory() as tmp:
                def render(side):
                    path=Path(tmp)/f"{side}.png"
                    if not path.is_file():
                        subprocess.run([renderer,image,tmp,*map(str,SIZES)],check=True,timeout=30)
                    return path.read_bytes()
                for theme in targets:
                    if update(theme,appid,key,render):changed.add(theme)
        except (OSError,ValueError,subprocess.SubprocessError) as error:
            print(f"Steam {appid}: {error}",file=sys.stderr)
    for folder in changed:(folder/"index.theme").touch()
    return changed


def install(data, config, home):
    dest=data/"saiko-t1"
    dest.mkdir(parents=True,exist_ok=True)
    source=HERE.parent/THEMES[0]/"sources"
    flags=subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Gui"],text=True)
    with TemporaryDirectory(dir=dest) as tmp:
        binary=Path(tmp)/"game-render"
        subprocess.run(["g++","-std=c++20","-O2","-fPIC","-I",source,HERE/"game.cpp",
                        "-o",binary,*shlex.split(flags)],check=True)
        binary.replace(dest/binary.name)
    shutil.copy2(HERE/"game_icons.py",dest/"game_icons.py")
    units=config/"systemd/user"
    units.mkdir(parents=True,exist_ok=True)
    roots=(data,home/".var/app/com.valvesoftware.Steam/data")
    dirs=[root/"applications" for root in roots]
    for base in [*(root/"icons/hicolor" for root in roots),home/".icons/hicolor"]:
        dirs.extend(base/f"{n}x{n}/apps" for n in (16,24,32,48,64,96,128,256,512))
    (units/WATCH).write_text("[Unit]\nDescription=Watch for Steam launchers for Saiko T1\n"
        "PartOf=graphical-session.target\n\n[Path]\n"+"".join(f"PathChanged={p}\n" for p in dirs)
        +"\n[Install]\nWantedBy=graphical-session.target\n")
    (units/SERVICE).write_text("[Unit]\nDescription=Render local Steam icons for Saiko T1\n"
        "PartOf=graphical-session.target\n\n[Service]\nType=oneshot\nNice=10\nNoNewPrivileges=true\n"
        "ExecStartPre=/usr/bin/sleep 1\n"+f'ExecStart=/usr/bin/python3 -B "{dest}/game_icons.py"\n'
        "\n[Install]\nWantedBy=graphical-session.target\n")


def enable():
    system=["systemctl","--user"]
    subprocess.run([*system,"daemon-reload"],check=True)
    subprocess.run([*system,"enable",WATCH,SERVICE],check=True)
    subprocess.run([*system,"restart",WATCH],check=True)
    subprocess.run([*system,"start",SERVICE],check=True)


if __name__=="__main__":
    data=Path(os.environ.get("XDG_DATA_HOME") or Path.home()/".local/share")
    if sync(data,Path.home(),HERE/"game-render"):
        for group in range(6):
            subprocess.run(["dbus-send","--session","--type=signal","/KIconLoader",
                            "org.kde.KIconLoader.iconChanged",f"int32:{group}"],check=False)
