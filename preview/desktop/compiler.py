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


if __name__ == "__main__":
    compile_module(HERE.parent/"build/kcm")
