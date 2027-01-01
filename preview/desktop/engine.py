"""Saiko T1 session preferences and reversible native KDE settings."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time

# The per-user service carries the same helper next to its executable.
if Path(__file__).with_name("language.py").is_file():
    if __package__:
        from .language import ui
    else:
        from language import ui
else:
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
    try:
        from distribution.language import ui
    finally:
        sys.path.pop(0)


QDBUS = shutil.which("qdbus6") or shutil.which("qdbus-qt6") or "qdbus6"
HOME = Path.home()
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", HOME/".config"))
DATA = Path(os.environ.get("XDG_DATA_HOME", HOME/".local/share"))
RUNTIME = Path(os.environ.get("XDG_RUNTIME_DIR", HOME/".cache"))
LOCAL = DATA/"saiko-t1"
HERE = Path(__file__).resolve().parent
PREFS = CONFIG/"saiko-t1/desktop.json"
SAVED = Path(os.environ.get("XDG_STATE_HOME", HOME/".local/state"))/"saiko-t1-desktop/session.json"
THEME = "org.saiko.t1."
MODE_OPTIONS = [
    ["normal", ui("Normal", "Обычный"), ui("Desktop with your usual settings", "Рабочий стол с твоими настройками"), "sliders-symbolic"],
    ["focus", ui("Focus", "Фокус"), ui("Silence notifications", "Приглушить уведомления"), "notifications-disabled-symbolic"],
    ["cinema", ui("Cinema", "Кино"), ui("Dim the second display and silence notifications", "Приглушить второй экран и уведомления"), "camera-video-symbolic"],
    ["night", ui("Night", "Ночной"), ui("Dark theme, warm light and shorter transitions", "Тёмная тема, тёплый свет и короткие переходы"), "weather-clear-night-symbolic"],
    ["game", ui("Gaming", "Игровой"), ui("Use the performance profile, silence notifications and prevent automatic sleep", "Производительный профиль, без уведомлений и автоматического сна"), "input-gamepad-symbolic"]
]
MODES = tuple(row[0] for row in MODE_OPTIONS)
if __package__:
    from .material_roles import MATERIAL_ROLE_DEFAULTS, MATERIAL_ROLE_PENDING
else:
    from material_roles import MATERIAL_ROLE_DEFAULTS, MATERIAL_ROLE_PENDING
GLASS_SATURATION = 100
DEFAULTS = dict(opticalGlass=True, glassDepth=80, refraction=90, glassBlur=35, popupBlur=50, reflections=65,
                fullWindowGlass=True, windowBlur=35, windowRefraction=90,
                glass=75, glint=True, adaptiveGlass=True, privacy=True,
                panelLayout="left", sidePercent=6.6, leftBrightText=False,
                playerWheel=True, controlCenter=True, quickLook=True, dockWheel=True,
                shortcuts=True,
                rememberWindows=True, pauseWallpaper=True, autoTheme=False,
                osd=True, switcher=True, lockScreen=True, loginScreen=True, splash=True, motion=100, gameStats=False, rcLeft=False, rcRegular=False)
DEFAULTS.update(MATERIAL_ROLE_DEFAULTS)
LIMITS = {"glass": (60, 140), "motion": (0, 150), "glassDepth": (0, 100),
          "popupBlur": (0, 100), "windowBlur": (0, 100), "windowRefraction": (0, 100),
          "refraction": (0, 100), "glassBlur": (0, 100), "reflections": (0, 100)}


def read(path, default=None):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return default


def put(path, data):
    if path == PREFS and isinstance(data,dict):
        original = read(PREFS,{})
        data = dict(data)
        for key in ("rcLeft","rcRegular","gameStats","panelLayout",*MATERIAL_ROLE_DEFAULTS):
            data.pop(key,None)
            if isinstance(original,dict) and key in original:
                data[key]=original[key]
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False) as out:
        json.dump(data, out, ensure_ascii=False, indent=2)
    os.replace(out.name, path)


def accepted(key, value):
    if key in MATERIAL_ROLE_PENDING:
        return type(value) is bool and value is False
    if key not in DEFAULTS:
        return False
    if key == "panelLayout":
        return value == "left"
    if key == "sidePercent":
        # JSON.stringify emits an integer for a whole percentage.
        return type(value) in (int, float) and 6 <= value <= 20 and value == round(value, 1)
    if key in LIMITS:
        low, high = LIMITS[key]
        return type(value) is int and low <= value <= high
    return type(value) is bool


def preferences():
    raw = read(PREFS, {})
    if not isinstance(raw,dict):
        raw={}
    saved = {k:v for k,v in raw.items() if accepted(k,v)}
    if "sidePercent" in saved:
        saved["sidePercent"] = float(saved["sidePercent"])
    # Keep the look of profiles that used shared window and panel settings.
    for shared, window in (("glassBlur", "windowBlur"), ("refraction", "windowRefraction")):
        if shared in saved:
            saved.setdefault(window, saved[shared])
    # Preserve the stable configuration. RC choices are separate, explicit
    # and remain local even if a legacy profile defaulted statistics to on.
    choice = read(CONFIG/"saiko-t1/rc1-preferences.json", {})
    if not isinstance(choice,dict):
        choice = {}
    initial = read(HERE/"rc1-defaults.json", {})
    saved["gameStats"] = choice.get("gameStats") is True
    saved["rcRegular"] = choice.get("rcRegular") is True
    saved["rcLeft"] = choice.get("rcLeft",initial.get("left",False)) is True
    for role in MATERIAL_ROLE_DEFAULTS:
        saved[role] = saved["rcRegular"]
    return {**DEFAULTS, **saved}


def call(*args):
    return subprocess.check_output(args, timeout=6, text=True, stderr=subprocess.PIPE).strip()


def selected():
    try:
        name = (CONFIG/"kdedefaults/package").read_text().strip()
    except OSError:
        name = ""
    if not name:
        name = call("kreadconfig6", "--file", "kdeglobals", "--group", "KDE", "--key", "LookAndFeelPackage")
    return name[len(THEME):] if name in (THEME+"dark", THEME+"light") else ""


def config_args(key):
    file, section, option = key.split("/")
    return ("--file", file, "--group", section, "--key", option)


def config_get(key):
    value = call("kreadconfig6", *config_args(key), "--default", "__saikot1_absent__")
    return None if value == "__saikot1_absent__" else value


def config_set(key, value):
    call("kwriteconfig6", "--notify", *config_args(key), *(["--delete"] if value is None else [value]))


def desired_config(prefs, mode):
    result = {}
    if prefs["autoTheme"]:
        result.update({"kdeglobals/KDE/DefaultLightLookAndFeel": THEME+"light",
                       "kdeglobals/KDE/DefaultDarkLookAndFeel": THEME+"dark",
                       "kdeglobals/KDE/AutomaticLookAndFeel": "true"})
    speed = min(75, prefs["motion"]) if mode == "night" else prefs["motion"]
    if speed != 100:
        result["kdeglobals/KDE/AnimationDurationFactor"] = str(speed/100)
    if mode == "night":
        result.update({"kwinrc/NightColor/Active": "true", "kwinrc/NightColor/Mode": "Constant",
                       "kwinrc/NightColor/DayTemperature": "3900", "kwinrc/NightColor/NightTemperature": "3900"})
    return result


_UNAVAILABLE = object()  # A disconnected device is not a deleted KDE setting.


class Changes:
    """Save before changing a setting. Do not overwrite edits made elsewhere."""
    def __init__(self, path=SAVED):
        self.path = path
        self.rows = read(path, {})

    def sync(self, area, wanted, get, write):
        stored = self.rows.setdefault(area, {})
        modified = False

        def record(key, row):
            # Keep memory and disk consistent even when saving the journal fails.
            nonlocal stored
            updated = stored.copy()
            if row is None:
                del updated[key]
            else:
                updated[key] = row
            put(self.path, {**self.rows, area: updated})
            self.rows[area] = stored = updated

        for key in sorted(stored.keys() | wanted.keys()):
            old = stored.get(key)
            current = get(key)
            if current is _UNAVAILABLE:
                continue
            # Committed rows retain the original two-field format. An interrupted
            # write also records its target, separately from the last observed
            # value. A D-Bus timeout can occur before OR after the actual change.
            pending = old and len(old) == 3
            if pending and current == old[2]:
                old = [old[0], current]
                modified = True
            if old and current != old[1]:
                if key not in wanted:
                    record(key, None)
                continue
            if key not in wanted:
                if current != old[0]:
                    write(key, old[0])
                    modified = True
                record(key, None)
            elif current != wanted[key]:
                original = old[0] if old else current
                intent = [original, current, wanted[key]]
                if stored.get(key) != intent:
                    record(key, intent)
                write(key, wanted[key])
                record(key, [original, wanted[key]])
                modified = True
            elif pending:
                record(key, [old[0], current])
        return modified

    def native(self, prefs, mode, enabled, *, optics=False):
        wanted = desired_config(prefs, mode) if enabled else {}
        if enabled and mode == "night" and prefs["motion"] == 100:
            # At the default speed KDE owns the factor. Check its original
            # value even if an earlier Night override is still in the journal.
            key = "kdeglobals/KDE/AnimationDurationFactor"
            row = self.rows.get("config", {}).get(key)
            original = row[0] if row else config_get(key)
            try:
                if original is not None and float(original) == 0:
                    wanted.pop(key, None)
            except ValueError:
                pass
        if enabled and optics and prefs["opticalGlass"]:
            wanted["kwinrc/Plugins/saikot1glassEnabled"] = "true"
        if self.sync("config", wanted, config_get, config_set):
            call(QDBUS, "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure")
            subprocess.run(["dbus-send", "--session", "--type=signal", "/KGlobalSettings",
                            "org.kde.KGlobalSettings.notifyChange", "int32:3", "int32:0"], check=False)

    def panels(self, plasma, prefs, mode, enabled):
        if not self.rows.get("panels"):
            return
        info = json.loads(plasma('print(JSON.stringify(panels().map(p=>[p.id,p.hiding,p.widgets().some(w=>w.type==="org.saiko.paneltype")])))'))
        seen = {str(pid): hiding for pid,hiding,ours in info if ours}
        wanted = {}
        def change(key, value):
            if key in seen and value in ("autohide","dodgewindows","none","windowsgobelow","windowscover","windowsbelow","windowscanlock","windowsgoover"):
                plasma(f"panelById({int(key)}).hiding={json.dumps(value)}")
        self.sync("panels", wanted, seen.get, change)

    def dim(self, bus, enabled):
        import dbus
        service = "org.kde.ScreenBrightness"
        base = "/org/kde/ScreenBrightness"
        def prop(display, key):
            proxy = bus.get_object(service, base+("/"+display if display else ""), introspect=False)
            return proxy.Get(service+(".Display" if display else ""), key,
                             dbus_interface="org.freedesktop.DBus.Properties", timeout=2)
        def write(display, value):
            bus.get_object(service, base+"/"+display, introspect=False).SetBrightness(
                dbus.Int32(value), dbus.UInt32(1), dbus_interface=service+".Display", timeout=2)
        saved = self.rows.get("brightness", {})
        # A PowerDevil path may have been reassigned while we were offline.
        # Keep the old values for manual recovery without guessing the screen
        # or blocking a new Cinema session. Never archive a verified restore.
        legacy = {key: row for key, row in saved.items() if not key.startswith("screen:")}
        if legacy:
            saved = {key: row for key, row in saved.items() if key not in legacy}
            archive = self.rows.get("brightnessUnverified", [])
            if legacy not in archive:
                archive = [*archive, legacy]
            updated = {**self.rows, "brightness": saved, "brightnessUnverified": archive}
            put(self.path, updated)
            self.rows = updated
        if not enabled and not saved:
            return
        if enabled and saved and all(len(row) == 2 for row in saved.values()):
            return  # Do not keep adjusting a monitor during playback.
        devices = list(map(str, prop("", "DisplaysDBusNames")))
        if not devices or (enabled and len(devices) < 2):
            return
        output = re.sub(r"\x1b\[[0-9;]*m", "", call("kscreen-doctor", "-j"))
        screens = sorted((s for s in json.loads(output)["outputs"] if s.get("enabled")),
                         key=lambda s: s.get("priority", 99))
        labels = {d: str(prop(d, "Label")) for d in devices}
        matches = []
        for index, screen in enumerate(screens):
            names = {screen["name"], screen.get("description", "")}
            uuid = (screen.get("uuid") or "").strip().strip("{}").lower()
            if not uuid.strip("0-"):
                continue
            identity = uuid.encode()
            for edid in Path("/sys/class/drm").glob("card*-" + screen["name"] + "/edid"):
                try:
                    raw = edid.read_bytes()[:128]
                except OSError:
                    continue
                # Reject an empty placeholder or damaged base EDID block.
                if len(raw) != 128 or not raw.startswith(bytes.fromhex("00 ff ff ff ff ff ff 00")) or sum(raw) % 256:
                    continue
                # Identical panels may report byte-for-byte identical EDIDs.
                # Never discard the KScreen UUID in favour of a model match.
                identity = b"kscreen:" + identity + b":" + raw
                names.update(raw[i+5:i+18].decode("ascii","ignore").strip() for i in range(54,126,18)
                             if raw[i:i+4] == bytes((0,0,0,252)))
                break
            candidates = [d for d, label in labels.items() if any(label.endswith(s) for s in names if s)]
            if len(candidates) != 1:
                continue
            device = candidates[0]
            maximum = int(prop(device, "MaxBrightness"))
            # PowerDevil can reuse a path for a different screen on replug.
            # Keep a local fingerprint, never the EDID or its serial number.
            key = "screen:" + hashlib.sha256(identity + b":" + str(maximum).encode()).hexdigest()
            matches.append((index, device, key, maximum))

        routes, wanted = {}, {}
        for index, device, key, maximum in matches:
            if sum(d == device or k == key for _, d, k, _ in matches) != 1:
                continue
            routes[key] = device
            if enabled and index == 1 and (not saved or key in saved):
                wanted[key] = min(int(prop(device, "Brightness")), max(1, round(maximum * .14)))
        if enabled and not wanted:
            return
        self.sync("brightness", wanted,
                  lambda k: int(prop(routes[k], "Brightness")) if k in routes else _UNAVAILABLE,
                  lambda k, value: write(routes[k], value))
