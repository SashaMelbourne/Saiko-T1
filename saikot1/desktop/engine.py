"""Saiko T1 session preferences and reversible native KDE settings."""
import json
import os
from pathlib import Path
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
    ["focus", ui("Focus", "Фокус"), ui("Hide the dock and silence notifications", "Скрывать док и приглушить уведомления"), "notifications-disabled-symbolic"],
    ["cinema", ui("Cinema", "Кино"), ui("Hide panels, dim the second display and silence notifications", "Скрывать панели, приглушить второй экран и уведомления"), "camera-video-symbolic"],
    ["night", ui("Night", "Ночной"), ui("Dark theme, warm light and shorter transitions", "Тёмная тема, тёплый свет и короткие переходы"), "weather-clear-night-symbolic"],
    ["game", ui("Gaming", "Игровой"), ui("Use the performance profile, silence notifications and prevent automatic sleep", "Производительный профиль, без уведомлений и автоматического сна"), "input-gamepad-symbolic"]
]
MODES = tuple(row[0] for row in MODE_OPTIONS)
DEFAULTS = dict(opticalGlass=True, glassDepth=80, refraction=90, glassBlur=35, reflections=65,
                fullWindowGlass=True, windowBlur=35, windowSaturation=120, windowRefraction=90,
                glass=75, glint=True, adaptiveGlass=True, smartCenter=True, privacy=True,
                playerWheel=True, controlCenter=True, quickLook=True, dockWheel=True,
                dockHide=False, dockStartup=True, downloads=False, shortcuts=True,
                rememberWindows=True, pauseWallpaper=True, autoTheme=False,
                osd=True, switcher=True, lockScreen=True, loginScreen=True, splash=True, motion=100, gameStats=True)
LIMITS = {"glass": (60, 140), "motion": (0, 150), "glassDepth": (0, 100),
          "windowBlur": (0, 100), "windowSaturation": (0, 160), "windowRefraction": (0, 100),
          "refraction": (0, 100), "glassBlur": (0, 100), "reflections": (0, 100)}


def read(path, default=None):
    try:
        return json.loads(path.read_text())
    except (OSError, ValueError):
        return default


def put(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=path.parent, delete=False) as out:
        json.dump(data, out, ensure_ascii=False, indent=2)
    os.replace(out.name, path)


def accepted(key, value):
    if key not in DEFAULTS:
        return False
    if key in LIMITS:
        low, high = LIMITS[key]
        return type(value) is int and low <= value <= high
    return type(value) is bool


def preferences():
    raw = read(PREFS, {})
    if not isinstance(raw,dict):
        raw={}
    saved = {k:v for k,v in raw.items() if accepted(k,v)}
    # Keep the look of profiles that used shared window and panel settings.
    for shared, window in (("glassBlur", "windowBlur"), ("refraction", "windowRefraction")):
        if shared in saved:
            saved.setdefault(window, saved[shared])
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
    # Own the Saiko Light/Dark pair here. This keeps the engine as the single
    # owner and preserves the saved baseline on upgrades.
    result = {
        "kdeglobals/KDE/DefaultLightLookAndFeel": THEME + "light",
        "kdeglobals/KDE/DefaultDarkLookAndFeel": THEME + "dark",
    }
    if prefs["autoTheme"]:
        result["kdeglobals/KDE/AutomaticLookAndFeel"] = "true"
    speed = min(75, prefs["motion"]) if mode == "night" else prefs["motion"]
    if speed != 100:
        result["kdeglobals/KDE/AnimationDurationFactor"] = str(speed/100)
    if mode == "night":
        result.update({"kwinrc/NightColor/Active": "true", "kwinrc/NightColor/Mode": "Constant",
                       "kwinrc/NightColor/DayTemperature": "3900", "kwinrc/NightColor/NightTemperature": "3900"})
    return result


class Changes:
    """Save before changing a setting. Do not overwrite edits made elsewhere."""
    def __init__(self, path=SAVED):
        self.path = path
        self.rows = read(path, {})

    def sync(self, area, wanted, get, write):
        stored = self.rows.setdefault(area, {})
        modified = False
        removed = False
        for key in sorted(stored.keys() | wanted.keys()):
            old = stored.get(key)
            current = get(key)
            if old and current != old[1]:
                if key not in wanted:
                    del stored[key]
                    removed = True
                continue
            if key not in wanted:
                write(key, old[0])
                del stored[key]
                removed = True
                modified = True
            elif current != wanted[key]:
                stored[key] = [old[0] if old else current, wanted[key]]
                put(self.path, self.rows)
                removed = False  # This snapshot includes any preceding removals.
                write(key, wanted[key])
                modified = True
        if removed:
            put(self.path, self.rows)
        return modified

    def native(self, prefs, mode, enabled, *, optics=False):
        wanted = desired_config(prefs, mode) if enabled else {}
        if enabled and optics and prefs["opticalGlass"]:
            wanted["kwinrc/Plugins/saikot1glassEnabled"] = "true"
        if self.sync("config", wanted, config_get, config_set):
            call(QDBUS, "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure")
            subprocess.run(["dbus-send", "--session", "--type=signal", "/KGlobalSettings",
                            "org.kde.KGlobalSettings.notifyChange", "int32:3", "int32:0"], check=False)

    def panels(self, plasma, prefs, mode, enabled):
        info = json.loads(plasma('print(JSON.stringify(panels().map(p=>[p.id,p.hiding,p.location,p.widgets().map(w=>[w.id,w.type])])) )'))
        seen, wanted, docks = {}, {}, []
        for pid,hiding,location,widgets in info:
            kinds = [t for _,t in widgets]
            seen[str(pid)] = hiding
            if not enabled or "org.saiko.paneltype" not in kinds:
                continue
            if location == "bottom" and "org.kde.plasma.icontasks" in kinds:
                docks.append((pid,widgets))
                if mode in ("focus","cinema"):
                    wanted[str(pid)] = "autohide"
                elif prefs["dockHide"]:
                    wanted[str(pid)] = "dodgewindows"
            elif mode == "cinema" and location == "top":
                wanted[str(pid)] = "autohide"
        def change(key, value):
            if key in seen and value in ("autohide","dodgewindows","none","windowsgobelow","windowscover","windowsbelow","windowscanlock","windowsgoover"):
                plasma(f"panelById({int(key)}).hiding={json.dumps(value)}")
        self.sync("panels", wanted, seen.get, change)
        existing = self.rows.get("downloads")
        if existing and not (enabled and prefs["downloads"]):
            if any(wid == existing and t == "org.saiko.downloads" for _,_,_,ws in info for wid,t in ws):
                plasma(f'panels().forEach(p=>p.widgets().filter(w=>w.id==={int(existing)} && w.type==="org.saiko.downloads").forEach(w=>w.remove()))')
            self.rows.pop("downloads", None)
        if docks and prefs["downloads"]:
            pid,widgets = docks[0]
            if not any(t=="org.saiko.downloads" for _,t in widgets):
                script = f'var w=panelById({int(pid)}).addWidget("org.saiko.downloads"); if(w)print(w.id)'
                wid = plasma(script).strip()
                if wid.isdigit():
                    self.rows["downloads"] = int(wid)
        if self.rows.get("downloads") != existing:
            put(self.path, self.rows)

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
        if not (enabled or self.rows.get("brightness")):
            return
        devices = list(map(str, prop("", "DisplaysDBusNames")))
        if enabled and len(devices)>1 and not self.rows.get("brightness"):
            # Match the secondary screen by its model, never by enumeration order.
            import re
            output = re.sub(r"\x1b\[[0-9;]*m", "", call("kscreen-doctor", "-j"))
            displays = sorted((s for s in json.loads(output)["outputs"] if s.get("enabled")),
                              key=lambda s:s.get("priority", 99))
            if len(displays) > 1:
                wanted = displays[1]
                names = {wanted["name"], wanted.get("description","")}
                for edid in Path("/sys/class/drm").glob("card*-"+wanted["name"]+"/edid"):
                    raw = edid.read_bytes()
                    names.update(raw[i+5:i+18].decode("ascii","ignore").strip() for i in range(54,126,18)
                                 if raw[i:i+4]==bytes((0,0,0,252)))
                matches = [d for d in devices if any(str(prop(d, "Label")).endswith(s) for s in names if s)]
                display = matches[0] if len(matches)==1 else None
                if display:
                    maximum = int(prop(display, "MaxBrightness"))
                    value = min(int(prop(display, "Brightness")), max(1, round(maximum*.14)))
                    self.sync("brightness", {display:value}, lambda d:int(prop(d, "Brightness")), write)
        elif not enabled:
            self.sync("brightness", {}, lambda d:int(prop(d,"Brightness")) if d in devices else None, write)
