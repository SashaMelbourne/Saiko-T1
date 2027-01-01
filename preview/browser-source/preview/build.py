#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
from pathlib import Path
import subprocess,re,shlex,tempfile,os
from xml.etree import ElementTree as ET
here=Path(__file__).resolve().parent
lab=here.parent
root=Path(os.environ["FOCUS_PROJECT_ROOT"])
asset_root=Path(os.environ.get("FOCUS_ASSET_ROOT",str(root)))
out=Path(os.environ["FOCUS_OUT"])
out.mkdir(exist_ok=True,parents=True)
version=(here/"VERSION").read_text().strip()
assert re.fullmatch(r"[a-z0-9.-]+", version)
provider_dir=root/"search/src"
sizes=(16,20,22,24,28,32,36,40,44,48,50,56,60,64,72,80,96,128,160,192,256,512)
xml=ET.Element("RCC")
group=ET.SubElement(xml,"qresource",prefix="/assets")
def include(path, alias=None):
    ET.SubElement(group,"file",alias=alias or str(path.relative_to(asset_root))).text=str(path)
for path in ("saikot1/tokens.json","saikot1/light/tokens.json","saikot1/kit/typography.json"):
    include(asset_root/path)
include(here/"focus.svg","focus/focus.svg")
with tempfile.TemporaryDirectory(dir=out) as d:
    d=Path(d)
    for name in ("canvas.vert","canvas.frag"):
        shader=d/(name+".qsb")
        subprocess.run(["/usr/lib/qt6/bin/qsb","--qt6","-o",shader,lab/name],check=True)
        include(shader,shader.name)
    qrc=d/"assets.qrc"
    ET.ElementTree(xml).write(qrc,encoding="utf-8")
    subprocess.run(["/usr/lib/qt6/rcc","-name","focus","-o",d/"assets.cpp",qrc],check=True)
    qt_libexec=subprocess.check_output(["pkg-config","--variable=libexecdir","Qt6Core"],text=True).strip()
    moc=Path(qt_libexec)/"moc"
    if not moc.is_file():
        moc=Path("/usr/lib/qt6/moc")
    moc_flags=shlex.split(subprocess.check_output(["pkg-config","--cflags","Qt6Core","Qt6Network"],text=True))
    subprocess.run([str(moc),*moc_flags,"-I",str(provider_dir),str(provider_dir/"deepseekprovider.h"),
                    "-o",str(d/"moc_deepseekprovider.cpp")],check=True)
    qt_ver=subprocess.check_output(["pkg-config","--modversion","Qt6Gui"],text=True).strip()
    inc=Path(subprocess.check_output(["pkg-config","--variable=includedir","Qt6Gui"],text=True).strip())
    private_flags=["-I"+str(inc/mod/qt_ver)+"" for mod in ("QtGui","QtCore")]+["-I"+str(inc/mod/qt_ver/mod) for mod in ("QtGui","QtCore")]
    glass_moc_flags=shlex.split(subprocess.check_output(["pkg-config","--cflags","Qt6Widgets","Qt6DBus","Qt6QuickWidgets","Qt6WebEngineWidgets"],text=True))
    subprocess.run([str(moc),*glass_moc_flags,*private_flags,str(lab/"engine/glass.h"),"-o",str(d/"moc_focusglass.cpp")],check=True)
    flags=shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Widgets","Qt6Svg","Qt6Network","Qt6WebEngineWidgets","Qt6QuickWidgets","Qt6Quick","Qt6DBus","KF6WindowSystem"],text=True))
    subprocess.run(["g++","-std=c++20","-O1","-g0","-Wall","-Wextra","-fPIC","-pie","-Wl,-z,relro,-z,now","-fstack-protector-strong","-D_FORTIFY_SOURCE=3","-DSAIKO_PREVIEW","-DSAIKO_INLINE",f'-DFOCUS_VERSION="{version}"',"-I/usr/include/KF6/KDBusAddons","-I",str(provider_dir),*private_flags,here/"main.cpp",d/"moc_focusglass.cpp",str(provider_dir/"deepseekprovider.cpp"),d/"moc_deepseekprovider.cpp",d/"assets.cpp","-o",d/"saiko-focus",*flags,"-lKF6DBusAddons","-lwayland-client"],check=True)
    os.replace(d/"saiko-focus",out/"saiko-focus")
subprocess.run([out/"saiko-focus","--version"],check=True)
