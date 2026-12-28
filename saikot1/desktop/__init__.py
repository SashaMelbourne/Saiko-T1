"""Install one native KDE configuration module, accessible from System Settings and kcmshell6."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
UNIT = "saiko-t1-desktop.service"
APP = "org.saiko.T1Settings"
KCM = "kcm_saikot1"
LOG_COMMAND = "saiko-t1-log"


def kf6():
    for root in (Path(os.environ.get("SAIKOT1_NIX_TOOLS", "/usr"))/"include/KF6", Path("/usr/local/include/KF6"), Path("/usr/include/kf6")):
        if (root/"KCMUtilsQuick/KQuickConfigModule").exists():
            return root
    raise FileNotFoundError("KF6 KCMUtils Quick")


def compile_preview(source, build):
    """Bake the same edge profile as KWin. Keep settings usable without Qt Shader Tools."""
    shader = build/"preview.frag.qsb"
    shader.touch()
    qsb = next((shutil.which(cmd) for cmd in ("qsb6", "qsb-qt6", "/usr/lib/qt6/bin/qsb", "qsb")
                if shutil.which(cmd)), None)
    if not qsb:
        return
    header = (source.parent/"optics/optics.h").read_text()
    start = header.index("vec3 surface(")
    end = header.index("vec3 castRay(", start)
    fragment = (source/"preview.frag").read_text().replace("// @window-optics", header[start:end])
    (build/"preview.frag").write_text(fragment)
    subprocess.run([qsb, "--glsl", "300 es,330,150", "-o", shader, build/"preview.frag"], check=True)


def compile_module(home, source=HERE):
    target = Path(home)/".local/lib/qt6/plugins/plasma/kcms/systemsettings"
    target.mkdir(parents=True, exist_ok=True)
    libexec = Path(subprocess.check_output(["pkg-config","--variable=libexecdir","Qt6Core"],text=True).strip())
    flags = shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Quick","Qt6DBus"],text=True))
    includes = ["-I"+str(kf6()/f) for f in ("KCoreAddons","KCMUtils","KCMUtilsCore","KCMUtilsQuick","KConfigCore","KI18n")]
    with tempfile.TemporaryDirectory(dir=target) as tmp:
        build = Path(tmp)
        compile_preview(source, build)
        for file in ("module.cpp", "settings.qrc", "main.qml", "Dark.jpg", "Light.jpg", KCM+".json"):
            shutil.copyfile(source/file,build/file)
        if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
            source_file = build/"module.cpp"
            source_file.write_text(source_file.read_text().replace("/usr/bin/python3", tools+"/bin/saiko-t1-python")
                                   .replace("/usr/bin/bash", tools+"/bin/bash"))
        subprocess.run([libexec/"moc",*includes,*(s for s in flags if s.startswith(("-I","-D"))),
                        "module.cpp","-o","module.moc"],cwd=build,check=True)
        subprocess.run([libexec/"rcc","--name",KCM,"settings.qrc","-o","resources.cpp"],cwd=build,check=True)
        plugin = KCM+".so"
        subprocess.run(["g++","-std=c++20","-O2","-shared","-fPIC","-Wl,-z,defs",
                        "module.cpp","resources.cpp","-o",plugin,*includes,*flags,
                        "-lKF6KCMUtilsQuick","-lKF6KCMUtilsCore","-lKF6CoreAddons"],cwd=build,check=True)
        os.replace(build/plugin,target/plugin)


def install(data, config, home):
    data, config, home = map(Path,(data,config,home))
    from . import playback, optics
    compile_module(home)
    if optics.install(home, data):
        optics.install_discovery(data)
    local = data/"saiko-t1/desktop"
    local.mkdir(parents=True,exist_ok=True)
    for name in ("engine.py","desktop.py","stats.py","optics.py","login_scene.py","windows.js","SaikoT1.svg"):
        shutil.copy2(HERE/name, local/name)
    shutil.copy2(HERE.parent/"distribution/update.py", local/"update.py")
    shutil.copy2(HERE.parent/"distribution/language.py", local/"language.py")
    units = config/"systemd/user"
    units.mkdir(parents=True,exist_ok=True)
    path = str(local/"desktop.py").replace("%","%%").replace("$","$$").replace('"',r'\"')
    (units/UNIT).write_text(f"""[Unit]
Description=Saiko T1 desktop preferences
PartOf=graphical-session.target
After=plasma-kwin_wayland.service

[Service]
Type=dbus
BusName=org.saiko.T1
ExecStart=/usr/bin/python3 -B "{path}"
Restart=on-failure
RestartSec=3
TimeoutStopSec=15
UMask=0077

[Install]
WantedBy=graphical-session.target
""")
    icons = data/"icons/hicolor/scalable/apps"
    icons.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(HERE/"SaikoT1.svg", icons/(APP+".svg"))
    bindir = home/".local/bin"
    bindir.mkdir(parents=True,exist_ok=True)
    for name in ("saikot1-settings","saikot1-log"):
        dst = bindir/name
        shutil.copy2(HERE/name,dst)
        dst.chmod(0o755)
    # Existing Steam launch options continue to resolve the original command.
    alias = bindir/LOG_COMMAND
    if not alias.is_symlink() and not alias.exists():
        alias.symlink_to("saikot1-log")
    apps=data/"applications"
    apps.mkdir(parents=True,exist_ok=True)
    launcher=str(bindir/"saikot1-settings").replace("%","%%").replace('"',r'\"')
    (apps/(APP+".desktop")).write_text(f"""[Desktop Entry]
Type=Application
Name=Saiko T1 Settings
Name[ru]=Настройки Saiko T1
GenericName=Desktop Appearance
GenericName[ru]=Оформление рабочего стола
Comment=Saiko T1 theme, glass, panels, windows and modes
Comment[ru]=Тема, стекло, панели, окна и режимы Saiko T1
Exec="{launcher}"
Icon={APP}
Categories=Qt;KDE;Settings;DesktopSettings;
Keywords=Saiko;T1;Glass;Panels;Game Mode;
Keywords[ru]=Saiko;T1;Стекло;Панели;Игровой режим;
StartupNotify=true
""")
    playback.install(data)


def restore(data, config, home):
    from . import playback, login_scene
    login_scene.withdraw()
    playback.restore(data)
    for f in (data/"applications"/(APP+".desktop"),
              home/".local/lib/qt6/plugins/plasma/kcms/systemsettings"/(KCM+".so"),
              data/"icons/hicolor/scalable/apps"/(APP+".svg")):
        f.unlink(missing_ok=True)
    alias = home/".local/bin"/LOG_COMMAND
    if alias.is_symlink() and alias.readlink() == Path("saikot1-log"):
        alias.unlink()
    for name in ("saikot1-settings","saikot1-log"):
        f=home/".local/bin"/name
        if f.is_file() and f.read_bytes()==(HERE/name).read_bytes():
            f.unlink()
