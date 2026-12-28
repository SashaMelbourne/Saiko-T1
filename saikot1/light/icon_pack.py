"""Rebuild the companion icon theme without touching a running Plasma session."""
from configparser import ConfigParser
from pathlib import Path
from tempfile import TemporaryDirectory
import base64
import hashlib
import json
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
MENUS = json.loads((HERE.parent/"launchers.json").read_text())
sys.path.insert(0,str(HERE.parent))
import applets
DOCK = ("org.kde.dolphin", "cachyos", "utilities-terminal", "firefox",
        "EpicGamesLauncher", "fortnite", "chatgpt", "org.telegram.desktop")


def render(dest, source, work):
    """Render native layers at 768px and use optical masters on compact rows."""
    env = dict(os.environ, QT_QPA_PLATFORM="offscreen")
    def run(*cmd, **params):
        subprocess.run(cmd, check=True, env=env, **params)
    def compile_tool(src, out, *libs):
        flags = subprocess.check_output(["pkg-config","--cflags","--libs",*libs],text=True)
        run("g++","-std=c++20","-fPIC","-O3","-fopenmp","-I",source,src,"-o",out,*shlex.split(flags))

    compile_tool(source/"paint.cpp",work/"paint","Qt6Gui","Qt6Svg")
    compile_tool(HERE/"finish.cpp",work/"finish","Qt6Gui")
    with (work/"light.json").open("wb") as stream:
        run("node",HERE/"illustrations.mjs",source,stdout=stream)
    run(work/"paint",work/"light.json",work/"art")
    # Dark already contains the full size range. Keep colours on shared
    # originals, rerender only marks with an explicit daylight design.
    artwork=json.loads((source/"linux.json").read_text())
    clients={k:v for k,v in artwork.items() if v.get("dockSizes")}
    run(work/"finish",dest,work/"art",*MENUS,*clients)
    # Dock clients also ship fractional sizes. Export their daylight vector
    # drawings via the same filter as Dark, before falling back to SVG tint.
    optical={}
    daylight={}
    for key,entry in clients.items():
        if (work/"art"/(key+".png")).is_file():
            optical[key]=dict(entry,section="apps",source="linux")
            continue
        changes={field:entry[override] for field,override in
                 (("ink","lightInk"),("artwork","lightArtwork"),("plate","lightPlate"))
                 if override in entry}
        if changes:
            daylight[key]=dict(entry,section="apps",source="linux",**changes)
    if optical or daylight:
        compile_tool(source/"export.cpp",work/"export","Qt6Svg","Qt6Gui","vips-cpp")
    if optical:
        jobs=work/"optical.json"
        jobs.write_text(json.dumps(optical))
        run(work/"export","--clients",jobs,work/"art",dest)
    if daylight:
        compile_tool(source/"relief.cpp",work/"relief","Qt6Gui","Qt6Xml","librsvg-2.0")
        jobs=work/"clients.json"
        jobs.write_text(json.dumps(daylight))
        run(work/"relief",jobs,source/"artwork",work/"clients")
        run(work/"export","--clients",jobs,work/"clients",dest)


def controls(theme, colors):
    # Large versions of shared names are single-image SVGs because KDE
    # resolves extensions before sizes. Replace each embedded dark master.
    for path in (theme/"symbolic").rglob("*.svg"):
        if path.is_symlink():
            continue
        text=path.read_text()
        if path.parent.name.startswith("ui-"):
            size=int(path.parent.name[3:])
            key=re.search(r'data-saikot1="([\w.-]+/[\w.-]+\.png)"',text)[1]
            graphic=theme/f"{size}x{size}"/key
            encoded=base64.b64encode(graphic.read_bytes()).decode()
            text,count=re.subn(r'(?<=base64,)[A-Za-z0-9+/=]+',encoded,text)
            if count!=1:
                raise ValueError(f"Unknown bitmap wrapper {path}")
        else:
            for old,role in (("#e9e9e9","text"),("#ff827c","danger"),
                             ("#7dd6ac","success"),("#e1ae61","warning")):
                text=text.replace(old,colors[role])
        path.write_text(text)


def palette(theme, dark, colors):
    # Limit tinting to explicitly approved materials. The neutral paper, folders,
    # brand artwork and badges for file formats do not participate.
    base=json.loads((dark/"saikot1-palette.json").read_text())
    adaptive={key.split("/",1)[1] for key in base["files"]}
    # These three light variants use a fixed colour key or a solid gold star.
    adaptive.difference_update({"apps/gnome-software.png","apps/partitionmanager.png",
                                "categories/applications-favorites.png"})
    files={}
    for folder in theme.glob("[0-9]*x[0-9]*"):
        for key in sorted(adaptive):
            path=folder/key
            if path.is_file() and not path.is_symlink():
                files[str(path.relative_to(theme))]=hashlib.sha256(path.read_bytes()).hexdigest()
    # The launcher keeps the same original turquoise as Dark. Other Light
    # symbols use the darker control ink, even when both follow one wallpaper.
    data={"base":colors["accent"],"variant":"light","files":dict(sorted(files.items())),
          "baseOverrides":{f"apps/{key}.png":base["base"] for key in MENUS}}
    (theme/"saikot1-palette.json").write_text(json.dumps(data,indent=2)+"\n")


def validate(dest, dark, dock, tokens):
    cf=ConfigParser(interpolation=None)
    cf.read(dest/"index.theme")
    main=cf["Icon Theme"]
    assert main["Name"]==tokens["name"]
    assert "breeze-dark" not in main["Inherits"]
    applets.validate(dest)
    for group in main["Directories"].split(",")+main["ScaledDirectories"].split(","):
        assert group in cf and (dest/group).is_dir(),group
        if group.startswith("widgets/"):continue
        actual={p.name for p in (dest/group).iterdir()}
        expected={p.name for p in (dark/group).iterdir()}
        assert actual==expected,(group,sorted(actual^expected)[:10])
        for path in (dest/group).iterdir():
            assert path.is_file(),path
            if path.is_symlink():
                assert path.readlink()==(dark/group/path.name).readlink(),path
                assert path.resolve().is_relative_to(dest.resolve()),path
            elif path.suffix==".png":
                size=int(group.split("x")[0])
                with path.open("rb") as stream:
                    header=stream.read(26)
                assert struct.unpack(">IIBB",header[16:26])==(size,size,8,6),path
                if path.stem in DOCK or path.stem in MENUS:
                    master=dark if path.stem in MENUS else dock
                    assert path.read_bytes()==(master/group/path.name).read_bytes(),path
            elif path.parent.name.startswith("ui-"):
                size=path.parent.name[3:]
                data=path.read_text()
                key=re.search(r'data-saikot1="([^"]+)"',data)[1]
                raw=base64.b64decode(data.split("base64,")[1].split('"')[0],validate=True)
                assert raw==(dest/f"{size}x{size}"/key).read_bytes(),path
            else:
                assert tokens["color"]["text"] in path.read_text(),path
    meta=json.loads((dest/"saikot1-palette.json").read_text())
    for name,digest in meta["files"].items():
        assert hashlib.sha256((dest/name).read_bytes()).hexdigest()==digest,name
    print("Light directories, aliases, colour roles, embedded icons and dock sizes verified")


def build(project, tokens):
    project=Path(project).resolve()
    dark=project/"Saiko-T1-Dark"
    dock=project/"Saiko-T1"
    installed=project/tokens["icons"]
    if installed.is_symlink() or (installed.exists() and not (installed/"index.theme").is_file()):
        raise ValueError(f"Unexpected theme directory {installed}")
    with TemporaryDirectory(dir=project,prefix=".light-icons.") as tmp:
        work=Path(tmp)
        stage=work/installed.name
        shutil.copytree(dark,stage,symlinks=True)
        # Keep a portable set of original artwork and the rendering sources.
        source=stage/"sources"
        for name in ("illustrations.mjs","finish.cpp","icon_pack.py"):
            shutil.copyfile(HERE/name,source/name)
        for folder in dock.glob("[0-9]*x[0-9]*"):
            target=stage/folder.name/"apps"
            for name in DOCK:
                file=target/(name+".png")
                assert not file.is_symlink()
                # The launcher's final artwork is already in the Dark copy.
                if name!="cachyos":
                    shutil.copyfile(folder/"apps"/file.name,file)
        render(stage,source,work)
        controls(stage,tokens["color"])
        palette(stage,dark,tokens["color"])
        cfg=ConfigParser(interpolation=None)
        cfg.optionxform=str
        cfg.read(stage/"index.theme")
        cfg["Icon Theme"].update(Name=tokens["name"],Inherits="breeze,hicolor",
            Comment="Neutral white matte icons and symbolic controls for Plasma")
        cfg["Icon Theme"]["Comment[ru]"]="Светлые матовые значки и контурные элементы интерфейса Plasma"
        with (stage/"index.theme").open("w") as stream:
            cfg.write(stream,space_around_delimiters=False)
        applets.build(stage)
        validate(stage,dark,dock,tokens)
        if installed.exists():
            subprocess.run(["mv","--exchange","--no-copy","-T",stage,installed],check=True)
        else:
            stage.rename(installed)


if __name__=="__main__":
    build(HERE.parents[1],json.loads((HERE/"tokens.json").read_text()))
