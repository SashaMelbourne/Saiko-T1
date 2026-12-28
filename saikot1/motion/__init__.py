"""Reversible Saiko T1 motion profile for Plasma 6."""
from pathlib import Path
import json
import shutil
import subprocess
import warnings
import time

QDBUS = shutil.which("qdbus6") or shutil.which("qdbus-qt6") or "qdbus6"
# One effect per exclusive family. Other desktop animations keep their
# existing direction and configuration, and follow the same time factor.
MINIMIZE = "saikot1minimize"
LAUNCHER = "saikot1launcher"
SCALE = "saikot1scale"
OUTLINE = "kwin/outline/saikot1/outline.qml"
# These IDs must also work in the installed, Python-only profile worker.
CUSTOM = (MINIMIZE, LAUNCHER, SCALE)
FALLBACKS = {SCALE: "scale", MINIMIZE: "squash"}
EFFECTS = {
    "glide": False, "fade": False, "scale": False, SCALE: True,
    "magiclamp": False, "squash": False, MINIMIZE: True, LAUNCHER: True,
    "maximize": True, "fullscreen": True,
    "slidingpopups": True, "slidingnotifications": True, "fadingpopups": True,
}
FOLLOW = ("slide", "fadedesktop", "overview", "windowview")


def install_effects(data):
    """Make the opt-in effects discoverable before changing KWin keys."""
    dest = data / OUTLINE
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(Path(__file__).with_name("outline.qml"), dest)
    for name in CUSTOM:
        dest = data/"kwin"/"effects"/name
        shutil.copytree(Path(__file__).parent/name, dest, dirs_exist_ok=True)


def motion_settings(tokens):
    """Return only KConfig keys covered by the installer's first-use snapshot."""
    motion = tokens["motion"]
    return {
        ("kdeglobals", "KDE", "AnimationDurationFactor"): str(motion["factor"]),
        **{("kwinrc", "Effect-"+name, setting): str(motion[token])
           for name in (SCALE, "scale")
           for setting, token in (("Duration", "windowDuration"),
                                  ("InScale", "openScale"), ("OutScale", "closeScale"))},
        ("kwinrc", "Effect-"+SCALE, "CloseDuration"): str(motion["windowClose"]),
        ("kwinrc", "Effect-"+MINIMIZE, "MinimizeDuration"): str(motion["minimizeDuration"]),
        ("kwinrc", "Effect-"+MINIMIZE, "RestoreDuration"): str(motion["restoreDuration"]),
        ("kwinrc", "Effect-"+MINIMIZE, "DockGap"): str(motion["dockGap"]),
        ("kwinrc", "Effect-"+MINIMIZE, "DockScale"): str(motion["dockScale"]),
        ("kwinrc", "Effect-"+LAUNCHER, "OpenDuration"): str(motion["launcherOpen"]),
        ("kwinrc", "Effect-"+LAUNCHER, "CloseDuration"): str(motion["launcherClose"]),
        ("kwinrc", "Effect-"+LAUNCHER, "PopupCloseDuration"): str(motion["popupClose"]),
        ("kwinrc", "Effect-"+LAUNCHER, "MenuScale"): str(motion["launcherScale"]),
        **{("kwinrc", "Plugins", key+"Enabled"): str(value).lower() for key,value in EFFECTS.items()},
    }


def _call(*args):
    return subprocess.check_output(args, text=True, timeout=5).strip()


def _configured(name):
    """A missing key on restore means use the installed effect's own default."""
    value = _call("kreadconfig6", "--file", "kwinrc", "--group", "Plugins", "--key", name+"Enabled")
    if value:
        return value.lower() in ("true", "1", "yes", "on")
    if name in CUSTOM:
        return False
    root = Path("/usr/share/kwin")
    for path in (root/"effects"/name/"metadata.json", root/"builtin-effects"/(name+".json")):
        if path.is_file():
            return json.loads(path.read_text())["KPlugin"].get("EnabledByDefault", False)
    return None


def _effect(method, *args):
    return _call(QDBUS, "org.kde.KWin", "/Effects", "org.kde.kwin.Effects."+method, *args)


def _load(name):
    """A missing or incompatible local effect must not block its fallback."""
    try:
        return (_effect("loadEffect", name) == "true"
                or _effect("isEffectLoaded", name) == "true")
    except subprocess.SubprocessError:
        return False


def refresh(*, reload_custom=False):
    """Call after /KWin reconfigure on install and restore. Avoid toggleEffect."""
    # KWin delays reconfiguration. Loading a script before KConfig is refreshed
    # captures the previous animationTime multiplier until the next login.
    time.sleep(.32)
    known = set(_effect("listOfEffects").split())
    loaded = set(_effect("loadedEffects").split())
    desired = {key: _configured(key) for key in EFFECTS if key in known or key in loaded or key in CUSTOM}
    requested = {name: stock for name, stock in FALLBACKS.items() if desired.get(name)}
    for name, stock in requested.items():
        # A first login may precede KWin's discovery of locally installed
        # effects. Retain the stock choice until the new effect is available.
        desired[name] = name in known
        desired[stock] = name not in known
    # KWin reconfigure alone can leave a previously active exclusive effect
    # loaded. Release it first, then load the current choice without a restart.
    for name, enabled in desired.items():
        reload = reload_custom and enabled and name in CUSTOM
        if name in loaded and (enabled is False or reload):
            _effect("unloadEffect", name)
            loaded.remove(name)
    for name, enabled in desired.items():
        if enabled and name in known and name not in loaded:
            if not _load(name) and name not in requested:
                warnings.warn(f"KWin could not load {name}", RuntimeWarning)
    current = set(_effect("loadedEffects").split())
    for name, stock in requested.items():
        if name in current:
            continue
        if stock in known and stock not in current and _load(stock):
            current.add(stock)
        status = f"using KWin {stock}" if stock in current else f"KWin {stock} unavailable"
        warnings.warn(f"{name} unavailable, {status}", RuntimeWarning)
    for name in (*EFFECTS, *FOLLOW):
        if name in current:
            _effect("reconfigureEffect", name)
