"""Saiko T1 UI surfaces. The Plasma Shell greeter and its authentication stay stock."""
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from urllib.parse import unquote, urlsplit

QDBUS = shutil.which("qdbus6") or shutil.which("qdbus-qt6") or "qdbus6"
HERE = Path(__file__).resolve().parent
SWITCHER = "org.saiko.t1"
GLASS = "org.saiko.t1.glass"
MODULE = Path("org/kde/plasma/workspace/osd")
DROPIN = Path("systemd/user/plasma-plasmashell.service.d/60-saiko-t1-osd.conf")
OWNER = "# Saiko T1 OSD\n"
KEYS = {
    "switcher": ("kwinrc", ("TabBox",), "LayoutName"),
    "wall": ("kscreenlockerrc", ("Greeter",), "WallpaperPlugin"),
    "photo": ("kscreenlockerrc", ("Greeter", "Wallpaper", "org.kde.image", "General"), "Image"),
    "scene": ("kscreenlockerrc", ("Greeter", "Wallpaper", GLASS, "General"), "Image"),
    "motion": ("kscreenlockerrc", ("Greeter", "Wallpaper", GLASS, "General"), "Motion"),
    "unlockDuration": ("kwinrc", ("Effect-saikot1scale",), "UnlockDuration"),
    "loginDuration": ("kwinrc", ("Effect-saikot1scale",), "LoginDuration"),
    "clock": ("kscreenlockerrc", ("Greeter", "LnF", "General"), "alwaysShowClock"),
    "idle": ("kscreenlockerrc", ("Greeter", "LnF", "General"), "hideClockWhenIdle"),
    "media": ("kscreenlockerrc", ("Greeter", "LnF", "General"), "showMediaControls"),
}


def _atomic(path, text):
    if path.is_file() and path.read_text() == text:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False) as tmp:
        tmp.write(text)
    os.replace(tmp.name, path)
    return True


def _native():
    if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
        folder = Path(tools)/"lib/qt-6/qml"/MODULE
        if all((folder/file).is_file() for file in ("libplasmashell_osd.so", "OsdItem.qml", "qmldir")):
            return folder
    for tool in ("qtpaths6", "/usr/lib/qt6/bin/qtpaths", "qtpaths"):
        if shutil.which(tool):
            base = subprocess.run([tool, "--query", "QT_INSTALL_QML"], text=True,
                                  capture_output=True, timeout=5).stdout.strip()
            if base and Path(base).is_absolute():
                folder = Path(base) / MODULE
                if all((folder/file).is_file() for file in ("libplasmashell_osd.so", "OsdItem.qml", "qmldir")):
                    return folder
    return None


def _install_glass(local, data):
    dest = data/"plasma/wallpapers"/GLASS
    shutil.copytree(local/"glass", dest, dirs_exist_ok=True)
    notice = HERE.parent/"optics/LICENSE.cutefish"
    if notice.is_file():
        shutil.copyfile(notice, dest/"LICENSE.cutefish")
    ui = dest/"contents/ui"
    qsb = next((shutil.which(cmd) for cmd in ("qsb6", "qsb-qt6", "/usr/lib/qt6/bin/qsb", "qsb")
                if shutil.which(cmd)), None)
    if not qsb:
        return False
    # Qt shader archives are built for the target installation. The installed
    # theme still has its software renderer if compilation isn't available.
    with tempfile.TemporaryDirectory(dir=ui) as scratch:
        for name in ("glass.vert", "crystal.frag", "lens.frag", "clock.frag"):
            target = Path(scratch)/(name + ".qsb")
            try:
                batchable = ["-b"] if name.endswith(".vert") else []
                subprocess.run([qsb, *batchable, "--glsl", "300 es,330,150", "-o", target, ui/name],
                               timeout=20, check=True)
            except (OSError, subprocess.SubprocessError):
                return False
        # A failed clock build must not leave a mixed set of shader versions.
        for target in Path(scratch).glob("*.qsb"):
            os.replace(target, ui/target.name)
    _atomic(ui/"Features.js", ".pragma library\nvar shaderReady = true\n")
    return True


def install(data, config):
    """Install files without switching the theme, restarting Plasma or touching /usr."""
    data, config = Path(data), Path(config)
    local = data / "saiko-t1/surfaces"
    box = data / "kwin/tabbox" / SWITCHER
    for folder in ("osd", "tabbox", "glass"):
        if HERE != local:
            shutil.copytree(HERE/folder, local/folder, dirs_exist_ok=True)
    if HERE != local:
        # Ship the same vector control with the lock wallpaper as with Plasma Login.
        shutil.copy2(HERE.parent/"sddm/theme/LoginGlyph.qml", local/"glass/contents/ui/LoginGlyph.qml")
        shutil.copy2(HERE/"__init__.py", local/"__init__.py")
    shutil.copytree(local/"tabbox", box, dirs_exist_ok=True)
    shader = _install_glass(local, data)
    result = {"switcher": True, "osd": False, "lockScreen": True, "splash": True, "shader": shader}
    native = _native()
    if native is None:
        return result
    dest = local / "qml" / MODULE
    dest.mkdir(parents=True, exist_ok=True)
    # Share Plasma's own window class. Never copy a binary across Qt updates.
    for file in ("libplasmashell_osd.so", "OsdItem.qml"):
        link = dest / file
        if link.is_symlink() and link.readlink() != native/file:
            link.unlink()
        if not link.exists():
            link.symlink_to(native/file)
    definition = (native/"qmldir").read_text().splitlines()
    exports = [line for line in definition if line.startswith(("module ", "classname ", "depends ", "Osd ", "OsdItem "))]
    if not any(line.startswith("Osd ") for line in exports):
        return result
    exports.insert(1, "plugin plasmashell_osd")
    _atomic(dest/"qmldir", "\n".join(exports) + "\n")
    source = (local/"osd/Osd.qml").read_text()
    source = source.replace("@SETTINGS@", (config/"saiko-t1/osd.ini").as_uri())
    source = source.replace("@NATIVE@", (native/"OsdItem.qml").as_uri())
    _atomic(dest/"Osd.qml", source)
    _atomic(dest/"Capsule.qml", (local/"osd/Capsule.qml").read_text())
    return {**result, "osd": True}


def _call(*args):
    try:
        subprocess.run(args, timeout=4, check=False, capture_output=True)
    except (OSError, subprocess.TimeoutExpired):
        pass


def _live(config):
    return config == Path(os.environ.get("XDG_CONFIG_HOME", Path.home()/".config"))


def _osd(data, config, enabled, osd):
    directory = data / "saiko-t1/surfaces/qml"
    settings = config / "saiko-t1/osd.ini"
    dropin = config / DROPIN
    available = all((directory/MODULE/file).is_file() for file in ("qmldir", "Osd.qml", "libplasmashell_osd.so"))
    owned = not dropin.is_symlink() and dropin.is_file() and dropin.read_text().startswith(OWNER)
    if dropin.is_symlink() or (dropin.exists() and not owned):
        if settings.exists():
            _atomic(settings, "[SaikoT1]\nEnabled=false\n")
        return False
    changed = False
    if enabled and available:
        previous = os.environ.get("QML_IMPORT_PATH", "").split(os.pathsep)
        paths = os.pathsep.join([str(directory)] + [p for p in previous if p and p != str(directory)])
        value = paths.replace("%", "%%").replace("\\", "\\\\").replace('"', '\\"')
        if any(c in value for c in "\n\r") or os.pathsep in str(directory):
            return False
        changed = _atomic(dropin, OWNER + '[Service]\nEnvironment="QML_IMPORT_PATH=' + value + '"\n')
    elif owned:
        dropin.unlink()
        changed = True
    on = bool(enabled and available and osd)
    if on or settings.exists():
        _atomic(settings, "[SaikoT1]\nEnabled=" + ("true" if on else "false") + "\n")
    if changed and _live(config):
        _call("systemctl", "--user", "daemon-reload")
    return on


def _key(config, name):
    file, groups, key = KEYS[name]
    return ["--file", str(config/file), *(part for g in groups for part in ("--group", g)), "--key", key]


def _read(config, name):
    missing = "__saikot1_absent__"
    result = subprocess.check_output(["kreadconfig6", *_key(config, name), "--default", missing],
                                     text=True, timeout=5).rstrip("\n")
    return None if result == missing else result


def _write(config, name, value):
    arg = ["--delete"] if value is None else ["--", value]
    subprocess.run(["kwriteconfig6", *_key(config, name), *arg], check=True, timeout=5)


def _image(wallpaper):
    if wallpaper is None:
        try:
            from accent import wallpaper as current_wallpaper
            wallpaper = current_wallpaper()
        except (ImportError, OSError, RuntimeError):
            return None
    if not wallpaper:
        return None
    raw = str(wallpaper)
    url = urlsplit(raw)
    if url.scheme and (url.scheme != "file" or url.netloc not in ("", "localhost")):
        return None
    path = Path(unquote(url.path) if url.scheme else raw)
    if path.is_absolute() and path.is_file() and path.suffix.lower() in (".png", ".jpg", ".jpeg", ".webp", ".avif", ".jxl"):
        return path.as_uri()
    return None


def _clock_material(material):
    """Keep the lock-screen snapshot numeric and independent of the greeter."""
    prefs = material if isinstance(material, dict) else {}
    values = {}
    if type(prefs.get("opticalGlass")) is bool:
        values["opticalGlass"] = int(prefs["opticalGlass"])
    for key in ("glass", "glassDepth", "refraction", "glassBlur", "reflections"):
        low, high = (60, 140) if key == "glass" else (0, 100)
        value = prefs.get(key)
        if type(value) is int and low <= value <= high:
            values[key] = value
    saturation = prefs.get("windowSaturation")
    if type(saturation) is int and 0 <= saturation <= 160:
        values["windowSaturation"] = saturation
    if type(prefs.get("glint")) is bool:
        values["glint"] = int(prefs["glint"])
    return "\n[Clock]\n" + "".join(f"{key}={value}\n" for key, value in values.items()) if values else ""


def sync(data, config, *, enabled=True, osd=True, switcher=True, lockScreen=True, wallpaper=None,
         splash=True, motion=100, material=None, login_wallpaper=False, join_clock=False):
    """Reconcile both palettes. Preserve subsequent edits and restore previously absent keys."""
    data, config = Path(data), Path(config)
    folder = config / "saiko-t1"
    folder.mkdir(exist_ok=True, parents=True)
    state = folder / "surfaces.json"
    with (folder/"surfaces.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        entries = json.loads(state.read_text()) if state.exists() else {}
        desired = {}
        motion = min(150, max(0, int(motion)))
        glass = (data/"plasma/wallpapers"/GLASS/"contents/ui/Glass.qml").is_file()
        image = None
        if enabled and (lockScreen or splash) and (wallpaper is not None or _live(config)):
            image = _image(wallpaper)
        settings = folder/"glass.ini"
        startup = bool(enabled and splash and glass and image)
        if startup or (enabled and glass):
            source = image if startup else ""
            handoff = bool(startup and login_wallpaper and join_clock and motion)
            if handoff:
                desired["loginDuration"] = str(round(760 * motion / 100))
            clock = _clock_material(material) if lockScreen or handoff else ""
            saturation = material.get("windowSaturation") if isinstance(material, dict) else None
            splash_color = f"WindowSaturation={saturation}\n" if type(saturation) is int and 0 <= saturation <= 160 else ""
            _atomic(settings, "[SaikoT1]\nEnabled=" + str(startup).lower() +
                    "\nLoginWallpaper=" + str(bool(startup and login_wallpaper)).lower() +
                    "\nJoinClock=" + str(handoff).lower() +
                    f"\nMotion={motion}\nImage={source}\n" + splash_color + clock)
        else:
            settings.unlink(missing_ok=True)
        if enabled and switcher and (data/"kwin/tabbox"/SWITCHER/"contents/ui/main.qml").is_file():
            desired["switcher"] = SWITCHER
        if enabled and lockScreen:
            desired.update(clock="true", idle="false", media="true")
            if image and glass:
                desired.update(scene=image, motion=str(motion), wall=GLASS)
            elif image:
                desired.update(photo=image, wall="org.kde.image")
        changed = set()
        for name in KEYS:
            if name == "unlockDuration" and image and enabled and lockScreen and glass and motion:
                # Respect users who switched the lock wallpaper independently.
                if not any(entries.get(k, {}).get("manual") for k in ("wall", "scene", "motion")):
                    desired[name] = str(round(420 * motion / 100))
            if name not in desired and name not in entries:
                continue
            current = _read(config, name)
            record = entries.get(name)
            if name in desired:
                if record and (record.get("manual") or record["set"] != current):
                    record["manual"] = True
                    continue
                # Respect an explicit choice to hide tracks on a locked screen.
                if name == "media" and (current or "").strip().lower() in ("false", "0", "no", "off"):
                    continue
                target = desired[name]
                entries[name] = {"before": record["before"] if record else current, "set": target}
            else:
                target = record["before"] if not record.get("manual") and record["set"] == current else current
            if current != target:
                _atomic(state, json.dumps(entries, sort_keys=True))
                _write(config, name, target)
                changed.add(name)
            if name not in desired:
                entries.pop(name, None)
        if entries:
            _atomic(state, json.dumps(entries, sort_keys=True))
        else:
            state.unlink(missing_ok=True)
        kwin = {"switcher", "unlockDuration", "loginDuration"}
        if _live(config) and changed & kwin:
            _call(QDBUS, "org.kde.KWin", "/KWin", "reconfigure")
        if _live(config) and changed - kwin:
            _call(QDBUS, "org.kde.screensaver", "/ScreenSaver", "configure")
        return {"switcher": "switcher" in desired and not entries["switcher"].get("manual", False),
                "lockScreen": "clock" in desired, "osd": _osd(data, config, enabled, osd), "splash": startup}
