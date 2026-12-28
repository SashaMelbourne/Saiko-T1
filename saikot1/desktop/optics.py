"""Optional, locally compiled KWin optics for both Saiko T1 variants."""
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

EFFECT = "saikot1glass"
SCRIPT = "saiko-t1-glass-discovery"
KEY = "kwinrc/Plugins/saikot1glassEnabled"
MODULE = "SaikoT1/libsaikot1discovery.so"
QML = {
    "main.qml": 'import QtQml\nimport "SaikoT1" as SaikoT1\nSaikoT1.GlassDirectory {}\n',
    "SaikoT1/qmldir": "module org.saiko.T1Discovery\nplugin saikot1discovery\n",
}


def discovery_file(data):
    """Return only the installer-built Qt extension, never a partial installation."""
    root = Path(data)/"saiko-t1/discovery"
    try:
        if any((root/name).is_symlink() for name in (".", "SaikoT1", MODULE, "sha256", *QML)):
            return None
        if (root/"sha256").read_text().strip() != hashlib.sha256((root/MODULE).read_bytes()).hexdigest():
            return None
        if all((root/name).read_text() == text for name, text in QML.items()):
            return root/"main.qml"
    except (OSError, ValueError):
        pass
    return None


def install_discovery(data):
    """Build the first-session helper separately. Normal logins never need it."""
    root = Path(data)/"saiko-t1/discovery"
    if root.is_symlink() or (root.exists() and not discovery_file(data)):
        return False
    source = Path(__file__).resolve().parents[1]/"optics/discovery.cpp"
    try:
        libexec = Path(subprocess.check_output(["pkg-config","--variable=libexecdir","Qt6Core"],text=True).strip())
        flags = shlex.split(subprocess.check_output(["pkg-config","--cflags","--libs","Qt6Qml"],text=True))
        with tempfile.TemporaryDirectory(dir=root.parent) as tmp:
            stage = Path(tmp)
            subprocess.run([libexec/"moc", *(s for s in flags if s.startswith(("-I","-D"))),
                            source, "-o", stage/"discovery.moc"], check=True)
            subprocess.run(["g++", "-std=c++20", "-O2", "-shared", "-fPIC", "-Wl,-z,defs",
                            "-I"+tmp, source, "-o", stage/"module.so", *flags], check=True)
            (stage/"sha256").write_text(hashlib.sha256((stage/"module.so").read_bytes()).hexdigest()+"\n")
            (root/"SaikoT1").mkdir(parents=True, exist_ok=True)
            for name, text in QML.items():
                (stage/"text").write_text(text)
                os.replace(stage/"text", root/name)
            os.replace(stage/"module.so", root/MODULE)
            os.replace(stage/"sha256", root/"sha256")
        return True
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Saiko T1 Glass will use the normal Qt path at next login. {error}")
        return False


def paths(home, data):
    root = Path(home)/".local/lib/qt6/plugins"
    return root/"kwin/effects/plugins/saikot1glass.so", Path(data)/"saiko-t1/glass.sha256"


def kwin_build():
    lib = Path("/usr/lib/libkwin.so.6")
    if not lib.is_file():
        return None
    target = lib.resolve()
    stat = target.stat()
    return f"{target.name}:{stat.st_size}:{stat.st_mtime_ns}"


def managed(home, data, current=True):
    plugin, stamp = paths(home, data)
    if plugin.is_symlink() or stamp.is_symlink():
        return False
    try:
        fields = stamp.read_text().split()
        return (len(fields) == 2 and (not current or fields[1] == kwin_build())
                and fields[0] == hashlib.sha256(plugin.read_bytes()).hexdigest())
    except (OSError, ValueError):
        return False


def install(home, data):
    plugin, stamp = paths(home, data)
    if (plugin.is_symlink() or stamp.is_symlink() or
            (plugin.exists() and not managed(home, data, current=False))):
        return False
    version = kwin_build()
    if not version or not Path("/usr/include/kwin/config-kwin.h").exists():
        return False
    includes = [Path("/usr/include"), Path("/usr/local/include")]
    for name in ("CPLUS_INCLUDE_PATH", "CPATH"):
        includes.extend(Path(entry) for entry in os.environ.get(name, "").split(os.pathsep) if entry)
    if not any((d/"vulkan/vulkan_core.h").is_file() for d in includes):
        if managed(home, data):
            print("Keeping the current Saiko T1 Glass build. Install vulkan-headers to rebuild.")
            return True
        print("Saiko T1 Glass needs vulkan-headers. Keeping native KWin blur.")
        return False
    try:
        from windows.corners.build import build_plugin
        source = Path(__file__).resolve().parents[1]/"optics"
        notice = source.joinpath("LICENSE.cutefish").read_bytes()
        stamp.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=stamp.parent) as stage:
            license_file = Path(stage)/"LICENSE.cutefish"
            license_file.write_bytes(notice)
            os.replace(license_file, stamp.with_name(license_file.name))
        build_plugin(plugin.parents[3], source, "saikot1glass", libraries=["-lkdecorations3"])
        with tempfile.NamedTemporaryFile("w", dir=stamp.parent, delete=False) as out:
            out.write(hashlib.sha256(plugin.read_bytes()).hexdigest()+" "+version+"\n")
        os.replace(out.name, stamp)
        return True
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Saiko T1 Glass unavailable. Check KWin and Vulkan headers. Keeping native blur. {error}")
        return False
