"""Render a native Qt 6 fixture with Breeze decorations in an isolated HOME."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
PROJECT=HERE.parents[2]
sys.path.insert(0,str(PROJECT/"saikot1"))
sys.dont_write_bytecode=True


def render(root):
    os.chdir(root)
    os.environ.update(HOME=str(root),QT_QPA_PLATFORM="offscreen",QT_QPA_PLATFORMTHEME="kde",
                      QT_SCALE_FACTOR="1.25",QT_FORCE_STDERR_LOGGING="1",QT_QUICK_BACKEND="software",
                      DBUS_SESSION_BUS_ADDRESS="unix:path="+str(root/"offline"),
                      DBUS_SYSTEM_BUS_ADDRESS="unix:path="+str(root/"offline"))
    for name in ("CONFIG_HOME","DATA_HOME","CACHE_HOME","STATE_HOME","RUNTIME_DIR"):
        (root/name).mkdir(mode=0o700,exist_ok=True)
        os.environ["XDG_"+name]=str(root/name)
    for var in ("QT_STYLE_OVERRIDE","DISPLAY","WAYLAND_DISPLAY","KDE_SESSION_UID"):
        os.environ.pop(var,None)
    import install as profile
    profile.install_union()
    (profile.DATA/"icons").mkdir(exist_ok=True)
    (profile.DATA/"icons"/profile.TOKENS["icons"]).symlink_to(PROJECT/profile.TOKENS["icons"])
    theme=profile.load_config(PROJECT/(profile.SCHEME+".colors"))
    theme["KDE"]={"widgetStyle":"Union","unionStyle":"saiko-t1"}
    theme["Icons"]={"Theme":profile.TOKENS["icons"]}
    font=profile.TOKENS["type"]["label"]+",10,-1,5,{},0,0,0,0,0,0,0,0,0,0,1,,0,0"
    theme["General"]["font"]=font.format(400)
    theme["WM"]["activeFont"]=font.format(600)
    with (profile.CONFIG/"kdeglobals").open("w") as out:
        theme.write(out,space_around_delimiters=False)
    profile.set_values(profile.window_settings(profile.TOKENS))
    flags=subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Widgets","Qt6Test"],text=True)
    subprocess.run(["g++","-std=c++20","-fPIC",HERE/"sample.cpp","-o","sample",*flags.split()],check=True)
    subprocess.run(["./sample",str(profile.TOKENS["radius"]["item"])],check=True,timeout=10)
    shutil.copyfile(HERE/"window.qml","window.qml")
    subprocess.run(["qml6","--quit-after","2200","window.qml"],check=True,timeout=7)
    output=HERE.parent/"examples"
    output.mkdir(exist_ok=True)
    for image in ("window.png","menu.png"):
        shutil.copyfile(image,output/image)


if __name__=="__main__":
    with tempfile.TemporaryDirectory(prefix="saikot1-kit-") as directory:
        render(Path(directory))
