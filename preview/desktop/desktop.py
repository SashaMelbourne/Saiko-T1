"""Saiko T1 session bus API. All hardware and authorization stay in KDE and the game widget."""
import hashlib
import json
from pathlib import Path
import signal
import subprocess
import sys
import time
import traceback

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
try:
    from gi.repository import GLibUnix
    on_signal=GLibUnix.signal_add
except ImportError:
    on_signal=GLib.unix_signal_add

from engine import (DEFAULTS, MATERIAL_ROLE_DEFAULTS, GLASS_SATURATION, MODES, MODE_OPTIONS, HERE, RUNTIME, CONFIG, DATA, PREFS, THEME,
                    Changes, accepted, call, config_get, preferences, put, read, selected, ui)
from stats import SessionStats, latest
import optics
import login_scene

API = "org.saiko.T1"
PROP = "org.freedesktop.DBus.Properties"
SCRIPT = "saiko-t1-desktop"
TIMER = RUNTIME/"saiko-t1-timer.json"
NIGHT = RUNTIME/"saiko-t1-night.json"
PPD = "org.freedesktop.UPower.PowerProfiles"
SHELL = "org.kde.plasmashell"
WINDOW = "org.kde.KWin"
NOTIFICATIONS = "org.freedesktop.Notifications"
BRIGHTNESS = "org.kde.ScreenBrightness"
DEMO = "--demo" in sys.argv
GLASS_SLIDERS = {"glass", "glassDepth", "refraction", "glassBlur", "popupBlur", "reflections",
                 "windowBlur", "windowRefraction"}
GLASS_KEYS = GLASS_SLIDERS | {"opticalGlass", "adaptiveGlass", "glint", "fullWindowGlass"}
SYNC_ALL = frozenset(("native", "panels", "mode", "surfaces", "windows"))
# /PlasmaShell can appear well after its bus name. Keep the existing fast
# path, then cover a slow cold start/restart without waiting for the minute
# recovery probe. Each async Get has its existing 1s timeout; no idle polling.
SHELL_ATTACH_DELAYS = (260, 250, 500, 1000, 2000, 2000, 3000, 3000, 3000, 3000, 3000, 3000)
sys.path.insert(0,str(HERE.parent))


# Keep error recovery keyed by the operation, independently of its translated label.
ERROR_LABELS = {
    "theme": ui("Theme switch", "Смена темы"),
    "notifications": ui("Notifications", "Уведомления"),
    "login": ui("Login screen", "Экран входа"),
    "native": ui("System settings", "Системные настройки"),
    "panels": ui("Panels", "Панели"),
    "mode": ui("Brightness", "Яркость"),
    "surfaces": ui("Appearance", "Оформление"),
    "windows": ui("Window management", "Управление окнами"),
}


def error_message(context):
    if not context:
        return ""
    if context == "game":
        return ui("Could not switch modes. Check that the Game Mode widget is available.",
                  "Не удалось переключить режим. Проверь, доступен ли виджет игрового режима.")
    return ERROR_LABELS[context] + ui(" · Check that this feature is available in Plasma.",
                                      " · проверь доступность функции в Plasma")


def clear_dock(theme):
    # The material belongs to the profile. KWin and Plasma independently
    # check opticalGlass, fullscreen mode and the panel's position.
    return not DEMO and theme in ("light", "dark")


def left_panel_available(data):
    try:
        from rc_panel import verified
        return verified(data)
    except (ImportError, OSError, SyntaxError):
        return False


def single(fn):
    def run():
        try:
            fn()
        except Exception:
            traceback.print_exc()
        return False
    GLib.idle_add(run)


def proxy(bus, name, path, interface=None):
    return dbus.Interface(bus.get_object(name, path, introspect=False, follow_name_owner_changes=True), interface or name)


class Desktop(dbus.service.Object):
    def __init__(self, bus):
        self.bus = bus
        self.owner = dbus.service.BusName(API, bus=bus, do_not_queue=True)
        super().__init__(self.owner, "/SaikoT1")
        self.pref = DEFAULTS.copy() if DEMO else preferences()
        self.timer = 0 if DEMO else read(TIMER,0)
        if type(self.timer) is not int or self.timer < 0:
            self.timer = 0
        self.mode = "normal"
        self.theme = ("light" if "--light" in sys.argv else "dark") if DEMO else selected()
        self.overlay = Changes()
        self.cookie = None
        self.window = None
        self.last = ""
        self.last_glass = ""
        self.preview = None
        self.preview_watch = None
        self.request = ""
        self.lastError = ""
        self.stats = SessionStats(self.collect_frames)
        self.fullscreen = False
        self.tick_source = 0
        self.profile_stamp = None
        self.probes = 0
        self.monitors = None
        self.probe_source = self.probe_interval = self.profile_delay = 0
        self.power_pending = False
        self.mode_trays = set()
        self.shellowner = ""
        self.waiting_shell = ""
        self.shell_probe_source = self.shell_probe_generation = 0
        self.kwinowner = ""
        self.backend = {}
        self.login_available = False
        self.glass_status = "ready" if DEMO else "pending"
        self.left_available = DEMO or left_panel_available(DATA)
        self.delay = 0
        self.pending_parts = set()
        self.next_theme = None
        self.visible = False
        if not DEMO:
            self.system = dbus.SystemBus()
            self.shell = proxy(bus,SHELL,"/PlasmaShell","org.kde.PlasmaShell")
            self.scripting = proxy(bus, WINDOW, "/Scripting", "org.kde.kwin.Scripting")
            self.alerts = proxy(bus,NOTIFICATIONS,"/org/freedesktop/Notifications")
            self.system.add_signal_receiver(self.power_changed, signal_name="PropertiesChanged",
                dbus_interface=PROP, path="/org/freedesktop/UPower/PowerProfiles")
            self.system.add_signal_receiver(self.power_owner_changed, signal_name="NameOwnerChanged",
                dbus_interface="org.freedesktop.DBus", bus_name="org.freedesktop.DBus", arg0=PPD)
            self.bus.add_signal_receiver(self.displays_changed, signal_name="PropertiesChanged",
                dbus_interface=PROP, bus_name=BRIGHTNESS, path="/org/kde/ScreenBrightness", arg0=BRIGHTNESS)
            for name in (SHELL, WINDOW, NOTIFICATIONS, BRIGHTNESS):
                self.bus.add_signal_receiver(self.owner_changed, signal_name="NameOwnerChanged",
                    dbus_interface="org.freedesktop.DBus", bus_name="org.freedesktop.DBus", arg0=name)
            self.bus.add_signal_receiver(self.wallpaper_changed, signal_name="wallpaperChanged",
                                         dbus_interface="org.kde.PlasmaShell")
            single(self.initialize)
            self.watch_profile()
        self.ensure_tick()

    def state(self, **overrides):
        overrides["panelLayout"] = "left" if self.pref["rcLeft"] and self.left_available else "legacy"
        # Already-loaded KWin modules default to 120 if this field is absent.
        return json.dumps({**self.pref, **overrides, "theme":self.theme, "mode":self.mode, "enabled":bool(self.theme),
                           "windowSaturation": GLASS_SATURATION,
                           "glassModified": any(self.pref[k] != DEFAULTS[k] for k in GLASS_KEYS),
                           "modeOptions": MODE_OPTIONS, "modeTray":bool(self.mode_trays),
                           "timerEnd": self.timer, "timerRemaining":max(0,self.timer-int(time.time())),
                           "gameRequest":self.request, "fullscreenGame":self.fullscreen,
                           "pauseActive":bool(self.theme and self.pref["pauseWallpaper"] and self.fullscreen),
                           "errorKey": self.lastError, "error":error_message(self.lastError), "stats":self.stats.last,
                           "loginAvailable":self.login_available, "clearDock":clear_dock(self.theme),
                           "leftAvailable": self.left_available,
                           "glassStatus":self.glass_status, "surfaces":self.backend},ensure_ascii=False, default=str)

    def send(self):
        self.schedule_probe()
        text = self.state()
        # Only the effect sees the drag. Keep D-Bus properties and saved
        # preferences stable, including during unrelated status updates.
        glass = text
        if self.preview:
            owner, key, value, theme = self.preview
            if self.theme != theme or not self.pref["opticalGlass"] or self.fullscreen:
                self.clear_preview()
            else:
                glass = self.state(**{key: value})
        if glass != self.last_glass:
            self.last_glass = glass
            self.StateChanged(glass)
        if text != self.last:
            self.last = text
            self.PropertiesChanged(API, {"State":dbus.String(text, variant_level=1)}, [])

    @dbus.service.signal(API, signature="s")
    def StateChanged(self, value):
        pass

    @dbus.service.signal(PROP, signature="sa{sv}as")
    def PropertiesChanged(self, iface, changed, invalid):
        pass

    @dbus.service.method(PROP, in_signature="s", out_signature="a{sv}")
    def GetAll(self, iface):
        return {"State": dbus.String(self.state(), variant_level=1)} if iface in ("", API) else {}

    @dbus.service.method(PROP, in_signature="ss", out_signature="v")
    def Get(self, iface, name):
        return self.GetAll(iface)[name]

    @dbus.service.method(API, out_signature="s")
    def GetState(self):
        return self.state()

    @dbus.service.method(API, out_signature="s")
    def OpenSettings(self):
        return self.open_settings()

    @dbus.service.method(API, out_signature="s")
    def OpenPanels(self):
        return self.open_settings("--panels")

    @dbus.service.method(API, out_signature="s")
    def OpenModes(self):
        return self.open_settings("--modes")

    @dbus.service.method(API, in_signature="sb", out_signature="", sender_keyword="sender")
    def ModeTray(self, panel, present, sender=None):
        # Only a loaded tray may replace the standalone game button.
        if not DEMO and (not sender or sender != self.bus.get_name_owner(SHELL)):
            return
        if present:
            self.mode_trays.add(str(panel))
        else:
            self.mode_trays.discard(str(panel))
        self.send()

    def open_settings(self, *args):
        try:
            self.window = subprocess.Popen([str(Path.home()/".local/bin/saikot1-settings"), *args])
            self.ensure_tick()
            return "ok"
        except OSError:
            return "error: " + ui("The settings module is not installed", "модуль настроек не установлен")

    def clear_preview(self):
        self.preview = None
        if self.preview_watch:
            self.preview_watch.cancel()
            self.preview_watch = None

    @dbus.service.method(API, out_signature="", sender_keyword="sender")
    def CancelPreview(self, sender=None):
        if self.preview and self.preview[0] == sender:
            self.clear_preview()
            self.send()

    @dbus.service.method(API, in_signature="ss", out_signature="s", sender_keyword="sender")
    def PreviewGlass(self, key, encoded, sender=None):
        try:
            value = json.loads(encoded)
        except ValueError:
            return "error: " + ui("Invalid value", "неверное значение")
        if key not in GLASS_SLIDERS or not accepted(key, value):
            return "error: " + ui("Value out of range", "параметр вне диапазона")
        if not self.theme or not self.pref["opticalGlass"] or self.fullscreen:
            return "ok"
        if not self.preview or self.preview[0] != sender:
            self.clear_preview()
            # A closed/crashed KCM must not leave the compositor in preview.
            self.preview_watch = self.bus.watch_name_owner(
                sender, lambda owner: None if owner else self.CancelPreview(sender=sender))
        self.preview = (sender, str(key), value, self.theme)
        self.send()
        return "ok"

    @dbus.service.method(API, in_signature="ss", out_signature="s")
    def Set(self, key, encoded):
        if key in MATERIAL_ROLE_DEFAULTS:
            return "error: " + ui("Managed material role", "Управляемая роль материала")
        try:
            value = json.loads(encoded)
        except ValueError:
            return "error: " + ui("Invalid value", "неверное значение")
        if not accepted(key, value):
            return "error: " + ui("Value out of range", "параметр вне диапазона")
        if key == "panelLayout" and value == "left" and not self.left_available:
            return "error: " + ui("Left panel unavailable", "Левая панель недоступна")
        if key == "sidePercent":
            value = float(value)
        if self.preview and self.preview[1] == key:
            self.clear_preview()
        if self.pref[key] == value:
            self.lastError = ""
            self.send()
            return "ok"
        if key in ("rcLeft", "rcRegular", "gameStats") and not DEMO:
            if key == "rcLeft" and value and not self.left_available:
                return "error: Left verification failed"
            state = CONFIG/"saiko-t1/rc1-preferences.json"
            if state.is_symlink():
                return "error: Invalid preferences path"
            choices = {k:self.pref[k] for k in ("rcLeft","rcRegular","gameStats")}
            choices[str(key)] = value
            put(state, choices)
            if key == "rcRegular":
                self.pref.update({k:value for k in MATERIAL_ROLE_DEFAULTS})
        if key == "gameStats" and not value and not DEMO:
            self.stats.cancel()
        self.pref[str(key)] = value
        if key == "gameStats" and not DEMO:
            self.ensure_tick()
        self.lastError = ""
        if not DEMO:
            if key not in ("rcLeft","rcRegular","gameStats"):
                put(PREFS,self.pref)
            if key in {"motion","opticalGlass"}:
                self.sync_later("native", "surfaces")
            elif key == "autoTheme":
                self.sync_later("native")
            elif key in {"shortcuts","rememberWindows"}:
                self.sync_later("windows")
            elif key in {"lockScreen","loginScreen","osd","switcher","splash"} or (
                    (self.login_available or self.pref["lockScreen"]) and key in login_scene.FIELDS):
                self.sync_later("surfaces")
        self.send()
        return "ok"

    @dbus.service.method(API, out_signature="s")
    def ResetGlass(self):
        changed = {k for k in GLASS_KEYS if self.pref[k] != DEFAULTS[k]}
        defaults = {k: DEFAULTS[k] for k in GLASS_KEYS}
        if changed and not DEMO:
            # One atomic write, including both window values so an older
            # profile won't inherit them from the panel again on startup.
            saved = read(PREFS, self.pref)
            try:
                put(PREFS, {**(saved if isinstance(saved, dict) else self.pref), **defaults})
            except OSError:
                return "error: " + ui("Could not save glass settings", "не удалось сохранить настройки стекла")
        self.clear_preview()
        self.pref.update(defaults)
        self.lastError = ""
        if not DEMO:
            if "opticalGlass" in changed:
                self.sync_later("native", "surfaces")
            elif (self.login_available or self.pref["lockScreen"]) and changed.intersection(login_scene.FIELDS):
                self.sync_later("surfaces")
        self.send()
        return "ok"

    @dbus.service.method(API, out_signature="s")
    def Reset(self):
        self.clear_preview()
        self.pref = DEFAULTS.copy()
        self.lastError = ""
        if not DEMO:
            put(PREFS,self.pref)
            self.sync_later()
        self.send()
        return "ok"

    @dbus.service.method(API, in_signature="s", out_signature="s")
    def Timer(self, seconds):
        if not seconds.isdecimal() or len(seconds)>6 or int(seconds)>86400:
            return "error: " + ui("Choose a duration of up to 24 hours", "выбери время до 24 часов")
        self.timer = int(time.time())+int(seconds) if int(seconds) else 0
        if not DEMO:
            put(TIMER,self.timer)
        self.ensure_tick()
        self.send()
        return "ok"

    @dbus.service.method(API, in_signature="s", out_signature="s")
    def Theme(self, name):
        if name not in ("light","dark"):
            return "error: " + ui("Unknown theme", "неизвестная тема")
        if DEMO:
            self.theme = str(name)
            self.send()
        else:
            self.lastError = ""
            single(lambda:self.apply_theme(str(name)))
        return "ok"

    def apply_theme(self, name):
        if self.theme == name:
            return
        try:
            call("plasma-apply-lookandfeel","--keep-auto","--apply",THEME+name)
            self.theme = selected()
            self.send()
            self.sync_later()
        except Exception as error:
            self.report("theme",error)

    @dbus.service.method(API, in_signature="s", out_signature="s")
    def Mode(self, name):
        if name not in MODES or not self.theme:
            return "error: " + ui("Enable Saiko T1 first", "сначала включи Saiko T1")
        if DEMO:
            self.mode=str(name)
            self.send()
            return "ok"
        self.lastError = ""
        if self.request:
            return "error: " + ui("Game mode is switching", "идёт переключение игрового режима")
        if self.mode != name:
            self.choose(str(name))
        return "ok"

    def choose(self, name):
        if self.mode == "game" or name=="game":
            self.next_theme = name
            self.request = ("on" if name=="game" else "off")+"-"+str(time.time_ns())
            self.send()
            token=self.request
            def expire():
                if self.request != token:
                    return False
                self.request=""
                if self.next_theme:
                    self.lastError = "game"
                    self.next_theme=None
                self.send()
                return False
            GLib.timeout_add_seconds(9, expire)
        else:
            self.activate(name)

    def activate(self, name):
        if name == self.mode:
            return
        prev = self.mode
        if self.cookie is not None:
            try:
                self.alerts.UnInhibit(dbus.UInt32(self.cookie),timeout=2)
            except dbus.DBusException as error:
                self.report("notifications",error)
            self.cookie=None
        if prev=="night":
            original=read(NIGHT,"")
            NIGHT.unlink(missing_ok=True)
            if self.theme=="dark" and original=="light":
                self.apply_theme("light")
        if name=="night":
            put(NIGHT,self.theme)
            if self.theme=="light":
                self.apply_theme("dark")
        self.mode=name
        if prev=="game":
            self.fullscreen=False
        if name=="game":
            self.ensure_tick()
            self.update_game()
        self.send()
        if "night" in (prev, name):
            self.sync_later()
        elif {prev, name} & {"focus", "cinema"}:
            self.sync_later("panels", "mode")

    def inhibit(self):
        try:
            label = next(row[1] for row in MODE_OPTIONS if row[0] == self.mode)
            self.cookie=self.alerts.Inhibit("org.kde.plasmashell","Saiko T1 · "+label,
                                            dbus.Dictionary({},signature="sv"),timeout=2)
        except dbus.DBusException as error:
            self.report("notifications",error)

    def power_changed(self, iface, changes, invalidated=()):
        if iface==PPD and ("ActiveProfileHolds" in changes or "ActiveProfile" in changes
                          or "ActiveProfileHolds" in invalidated):
            self.queue_power_check()

    def power_owner_changed(self, name, before, after):
        if after:
            self.queue_power_check()

    def queue_power_check(self):
        if not self.power_pending and self.theme:
            self.power_pending = True
            single(self.check_game)

    def check_game(self):
        self.power_pending = False
        if not self.theme:
            return
        try:
            holds=proxy(self.system,PPD,"/org/freedesktop/UPower/PowerProfiles",PROP).Get(PPD,"ActiveProfileHolds",timeout=1)
        except dbus.DBusException:
            return
        active=any(h.get("Reason") in ("Saiko T1 Game Mode", "Игровой режим Saiko T1", "Игровой режим SaikoT1")
                   and h.get("Profile")=="performance"
                   and h.get("ApplicationId")=="org.kde.plasmashell" for h in holds)
        if active != (self.mode=="game"):
            goal=self.next_theme
            self.next_theme=None
            self.request=""
            self.activate("game" if active else (goal if goal and goal!="game" else "normal"))

    @dbus.service.method(API, in_signature="b", out_signature="", sender_keyword="sender")
    def Fullscreen(self, on, sender=None):
        if not DEMO and sender!=self.kwinowner:
            return
        self.visible = bool(on)
        self.update_game()

    def update_game(self):
        # Recording follows actual game execution, not a power-profile hold.
        active = (self.pref["gameStats"] or self.mode=="game") and self.stats.playing()
        fullscreen=bool(self.mode=="game" and active and self.visible)
        if self.fullscreen!=fullscreen:
            self.fullscreen=fullscreen
            self.send()
        if self.pref["gameStats"] and self.stats.tick(active):
            self.send()

    def collect_frames(self, started, result):
        # Parsing up to four large CSVs must not stall D-Bus or mode rollback.
        # Only the main loop may update the saved summary and notify Plasma.
        from threading import Thread
        def finish(metrics):
            if self.stats.attach(result, metrics):
                self.send()
        def worker():
            metrics = latest(started)
            single(lambda: finish(metrics))
        Thread(target=worker, name="MangoHud", daemon=True).start()

    def report(self, context, error):
        print(ERROR_LABELS[context], str(error), file=sys.stderr, flush=True)
        self.lastError = context
        self.send()

    @dbus.service.method(API, out_signature="")
    def Reconcile(self):
        # The profile worker calls this before undoing the base settings.
        if DEMO:
            return
        name=selected()
        if self.theme != name:
            self.theme=name
            if not name:
                self.next_theme=None
                self.request=("off-"+str(time.time_ns())) if self.mode=="game" else ""
                self.activate("normal")
                self.request=""
            elif not self.shellowner:
                self.owners()
            if name:
                self.queue_power_check()
            self.lastError=""
            self.send()
        if self.delay:
            GLib.source_remove(self.delay)
        self.sync()

    def sync_later(self, *parts):
        # A burst can touch independent settings. Merge all requested work
        # and reserve a full pass for startup, restarts and profile changes.
        if self.delay:
            GLib.source_remove(self.delay)
        self.pending_parts.update(parts or SYNC_ALL)
        self.delay=GLib.timeout_add(260, self.sync, frozenset(self.pending_parts))
        return False

    def script(self, enabled):
        if self.scripting.isScriptLoaded(SCRIPT,timeout=2):
            self.scripting.unloadScript(SCRIPT,timeout=2)
        if not enabled:
            return
        path = RUNTIME/"saiko-t1-desktop.js"
        source = (HERE/"windows.js").read_text().replace("__SHORTCUTS__", json.dumps(self.pref["shortcuts"]))
        source = source.replace("__REMEMBER__",json.dumps(self.pref["rememberWindows"]))
        source = source.replace("__LANGUAGE__", ui("en", "ru"))
        path.write_text(source)
        index = self.scripting.loadScript(str(path), SCRIPT, timeout=2)
        if index>=0:
            proxy(self.bus,WINDOW,"/Scripting/Script"+str(index),"org.kde.kwin.Script").run(timeout=3)

    def wallpaper_changed(self,*args):
        if self.theme:
            self.sync_later("surfaces")

    def surfaces(self, enabled):
        import surfaces
        # Migrate an old managed blur value without overwriting a manual edit.
        if enabled and not DEMO:
            flag = read(RUNTIME/"saiko-t1-blur.json", {})
            last = flag.get("applied") if isinstance(flag, dict) else None
            level = GLASS_SATURATION
            if last is not None and last != str(level) and selected() == self.theme:
                import accent
                if accent.kread("kwinrc", "Effect-blur", "Saturation") == last:
                    accent.sync_blur(level)
        # An empty path means we already tried. None would make surfaces.sync
        # query Plasma again without knowing which side of a pair to use.
        media = ""
        login = self.login_available and self.pref["loginScreen"] and not DEMO
        if enabled and self.shellowner and (self.pref["lockScreen"] or self.pref["splash"] or login):
            try:
                import accent
                media = accent.wallpaper(light=self.theme == "light") or ""
            except Exception:
                traceback.print_exc()
        login_wallpaper = False
        join_clock = False
        if enabled and login:
            try:
                join_clock = login_scene.can_join_clock(self.pref, media, DATA)
                login_wallpaper = login_scene.publish(self.theme, self.pref, media, join_clock=join_clock)
            except Exception as error:
                self.report("login",error)
        self.backend=surfaces.sync(DATA, CONFIG, enabled=enabled,wallpaper=media, material=self.pref,
            login_wallpaper=login_wallpaper, join_clock=join_clock,
            **{k:self.pref[k] for k in ("osd","switcher","lockScreen","splash","motion")}) or {}

    def glass(self, enabled, available):
        if not self.kwinowner:
            return "unavailable" if enabled else "inactive"
        api = "org.kde.kwin.Effects"
        effects = proxy(self.bus, WINDOW, "/Effects", api)
        if self.left_available and self.pref["rcLeft"] and available and self.pref["opticalGlass"]:
            try:
                if not effects.isEffectLoaded("saikot1clock", timeout=1):
                    effects.loadEffect("saikot1clock", timeout=2)
            except dbus.DBusException:
                pass  # The approved clock keeps its ordinary glyph fallback.
        if not available or not self.pref["opticalGlass"]:
            # Keep the search directory until KWin has restored the old setting.
            if self.scripting.isScriptLoaded(optics.SCRIPT, timeout=2):
                if config_get(optics.KEY) != "true" and effects.isEffectLoaded(optics.EFFECT, timeout=2):
                    effects.unloadEffect(optics.EFFECT, timeout=2)
                self.scripting.unloadScript(optics.SCRIPT, timeout=2)
            return "inactive" if not enabled else "off" if available else "unavailable"
        if not effects.isEffectLoaded("blur", timeout=2):
            return "blur"
        if effects.isEffectLoaded(optics.EFFECT, timeout=2):
            return "ready"
        # Respect an explicit change made in KWin while Saiko T1 is active.
        if config_get(optics.KEY) != "true":
            return "unavailable"
        known = proxy(self.bus, WINDOW, "/Effects", PROP).Get(api, "listOfEffects", timeout=2)
        if optics.EFFECT not in known:
            path = optics.discovery_file(DATA)
            if not path:
                return "relogin"
            if not self.scripting.isScriptLoaded(optics.SCRIPT, timeout=2):
                index = self.scripting.loadDeclarativeScript(str(path), optics.SCRIPT, timeout=2)
                if index < 0:
                    return "relogin"
                proxy(self.bus, WINDOW, "/Scripting/Script"+str(index), "org.kde.kwin.Script").run(timeout=3)
        # KWin may have processed a reconfigure between discovery and load.
        effects.loadEffect(optics.EFFECT, timeout=3)
        if effects.isEffectLoaded(optics.EFFECT, timeout=2):
            return "ready"
        if self.scripting.isScriptLoaded(optics.SCRIPT, timeout=2):
            self.scripting.unloadScript(optics.SCRIPT, timeout=2)
        return "unavailable"

    def native(self, enabled):
        available = enabled and optics.managed(Path.home(), DATA)
        self.overlay.native(self.pref, self.mode, enabled, optics=available)
        self.glass_status = self.glass(enabled, available)

    def sync(self, parts=SYNC_ALL):
        self.delay=0
        self.pending_parts.clear()
        enabled=bool(self.theme)
        if "surfaces" in parts:
            self.login_available = not DEMO and login_scene.available()
            if self.login_available and (not enabled or not self.pref["loginScreen"]):
                try:
                    login_scene.withdraw()
                except OSError as error:
                    self.report("login",error)
        if "mode" in parts and enabled and self.shellowner and self.mode in ("focus","cinema") and self.cookie is None:
            if self.bus.name_has_owner(NOTIFICATIONS):
                self.inhibit()
                if self.cookie is not None and self.lastError == "notifications":
                    self.lastError=""
        js=lambda s: str(self.shell.evaluateScript(s,timeout=3))
        for part, fn in [
            ("native",lambda:self.native(enabled)),
            ("panels",lambda:self.shellowner and self.overlay.panels(js,self.pref,self.mode,enabled)),
            ("mode",lambda:self.overlay.dim(self.bus,enabled and self.mode=="cinema")),
            ("surfaces",lambda:(self.shellowner or not enabled) and self.surfaces(enabled))]:
            if part not in parts:
                continue
            try:
                fn()
                if self.lastError == part and (part != "panels" or self.shellowner):
                    self.lastError=""
            except Exception as error:
                self.report(part,error)
        opts=(enabled,self.pref["shortcuts"],self.pref["rememberWindows"],self.kwinowner)
        if "windows" in parts and self.kwinowner and getattr(self,"script_opts",None)!=opts:
            try:
                self.script(enabled)
                self.script_opts=opts
            except Exception as error:
                self.report("windows",error)
        self.send()
        return False

    def initialize(self):
        self.check_game()
        if NIGHT.exists():
            previous=read(NIGHT,"")
            NIGHT.unlink(missing_ok=True)
            if previous=="light" and self.theme=="dark":
                self.apply_theme("light")
        self.owners()
        self.sync_later()

    def displays_changed(self, interface, changed, invalidated):
        if interface == BRIGHTNESS and ("DisplaysDBusNames" in changed or "DisplaysDBusNames" in invalidated):
            if self.mode == "cinema" or self.overlay.rows.get("brightness"):
                self.sync_later("mode")

    def owner_changed(self, name, before, after):
        if name == BRIGHTNESS:
            if after and (self.mode == "cinema" or self.overlay.rows.get("brightness")):
                self.sync_later("mode")
            return
        if name==NOTIFICATIONS:
            self.cookie=None
            if after and self.mode in ("focus","cinema"):
                self.sync_later("mode")
            return
        if name == SHELL:
            if before:
                self.mode_trays.clear()
                self.send()
            self.watch_shell(str(after))
            return
        self.owners()

    def watch_shell(self, owner):
        if owner == (self.waiting_shell or self.shellowner):
            return
        self.shell_probe_generation += 1
        if self.shell_probe_source:
            GLib.source_remove(self.shell_probe_source)
            self.shell_probe_source = 0
        self.shellowner = ""
        self.waiting_shell = owner
        if owner:
            self.shell_probe_source = GLib.timeout_add(
                SHELL_ATTACH_DELAYS[0], self.attach_shell, owner, 0, self.shell_probe_generation)

    def attach_shell(self, owner, attempt, generation):
        # The bus name exists before /PlasmaShell. Only the exact current
        # owner/generation may attach; an outstanding async reply never
        # blocks this service's D-Bus loop or configures a replacement.
        def current():
            return self.waiting_shell == owner and self.shell_probe_generation == generation
        if not current():
            return False
        self.shell_probe_source = 0

        def finish(ready):
            if not current():
                return
            if ready:
                # The fast daemon query guards a release/reacquire observed
                # before its NameOwnerChanged callback is processed.
                try:
                    actual = str(self.bus.get_name_owner(SHELL))
                except dbus.DBusException:
                    actual = ""
                if actual != owner:
                    self.watch_shell(actual)
                    return
                self.waiting_shell = ""
                self.shellowner = owner
                self.sync_later("panels", "mode", "surfaces")
            elif attempt + 1 < len(SHELL_ATTACH_DELAYS):
                self.shell_probe_source = GLib.timeout_add(
                    SHELL_ATTACH_DELAYS[attempt + 1], self.attach_shell, owner, attempt + 1, generation)
            else:
                self.waiting_shell = ""  # The existing recovery check can retry.

        try:
            obj = self.bus.get_object(owner, "/PlasmaShell", introspect=False)
            obj.Get("org.kde.PlasmaShell", "shell", dbus_interface=PROP, timeout=1,
                    reply_handler=finish, error_handler=lambda _error: finish(False))
        except dbus.DBusException:
            finish(False)
        return False

    def owners(self):
        for name,attr in [(SHELL,"shellowner"),(WINDOW,"kwinowner")]:
            try:
                owner=str(self.bus.get_name_owner(name))
            except dbus.DBusException:
                owner=""
            if name == SHELL:
                self.watch_shell(owner)
            elif getattr(self,attr)!=owner:
                setattr(self,attr,owner)
                self.script_opts=None
                self.visible=False
                if self.fullscreen:
                    self.fullscreen=False
                    self.send()
                if owner:
                    self.sync_later()

    def watch_profile(self):
        # Track the names across atomic replacements. A login scene is a
        # directory, so ignore our own pixel and material writes inside it.
        self.monitors = []
        try:
            from gi.repository import Gio
            for path in (CONFIG/"kdedefaults/package", CONFIG/"kdeglobals", login_scene.FOLDER):
                file = Gio.File.new_for_path(str(path))
                watch = file.monitor_directory if path == login_scene.FOLDER else file.monitor_file
                monitor = watch(Gio.FileMonitorFlags.NONE, None)
                self.monitors.append(monitor)
                monitor.connect("changed", self.profile_changed, file)
        except (ImportError, GLib.Error, OSError):
            for monitor in self.monitors:
                monitor.cancel()
            self.monitors.clear()
        self.schedule_probe()

    def profile_changed(self, monitor, file, other, event, watched):
        if not file.equal(watched) and not (other and other.equal(watched)):
            return
        if not self.profile_delay:
            self.profile_delay = GLib.timeout_add(200, self.refresh_profile)

    def refresh_profile(self):
        self.profile_delay = 0
        self.probe(event=True)
        return False

    def schedule_probe(self):
        if self.monitors is None:
            return
        interval = 3 if not self.left_available or not self.monitors or self.mode == "game" or self.request else 60
        if interval == self.probe_interval:
            return
        if self.probe_source:
            GLib.source_remove(self.probe_source)
        self.probe_interval = interval
        self.probe_source = GLib.timeout_add_seconds(interval, self.probe)

    def retry_left_manifest(self):
        # Drop ownership when the receipt disappears (including rollback).
        # Avoid re-hashing the release on every unrelated filesystem event.
        stamp = Path.home()/".local/state/saiko-t1-desktop/rc1.json"
        if self.left_available and stamp.is_file() and not stamp.is_symlink() and not (CONFIG/"saiko-t1/left-recovery").exists():
            return False
        valid = left_panel_available(DATA)
        if self.left_available != valid:
            self.left_available = valid
            self.send()
            return True
        return False

    def probe(self, event=False):
        # A file event must not advance the game or D-Bus recovery timers.
        try:
            self.retry_left_manifest()
            if not event:
                self.probes += 1
            recovery = not event and (self.probe_interval == 60 or self.probes >= 20)
            if recovery:
                self.probes = 0
            marker = CONFIG/"kdedefaults/package"
            stamp = []
            for path in (marker, CONFIG/"kdeglobals"):
                try:
                    info = path.stat()
                    stamp.append((info.st_ino, info.st_size, info.st_mtime_ns))
                except OSError:
                    stamp.append(None)
            login_changed = self.login_available != login_scene.available()
            if recovery or stamp != self.profile_stamp or login_changed:
                if login_changed or self.theme != selected():
                    self.Reconcile()
                self.profile_stamp = stamp
            if recovery:
                self.owners()
            if recovery or (not event and (self.mode=="game" or self.request) and self.probes % 3 == 0):
                self.queue_power_check()
        except Exception:
            traceback.print_exc()
        return True

    def needs_tick(self):
        return bool(self.timer or self.window is not None or (not DEMO and (self.mode=="game" or self.pref["gameStats"])))

    def ensure_tick(self):
        if not self.tick_source and self.needs_tick():
            self.tick_source = GLib.timeout_add_seconds(1, self.tock)

    def tock(self):
        try:
            if self.timer and self.timer <= time.time():
                self.timer=0
                if not DEMO:
                    put(TIMER,0)
                self.send()
                if not DEMO:
                    subprocess.Popen(["notify-send","-a","Saiko T1","-i","chronometer",ui("Timer", "Таймер"), ui("Time’s up", "Время вышло")])
            if self.window is not None and self.window.poll() is not None:
                self.window = None
            if not DEMO and (self.mode=="game" or self.pref["gameStats"]):
                self.update_game()
        except Exception:
            traceback.print_exc()
        if not self.needs_tick():
            self.tick_source = 0
            return False
        return True

    def shutdown(self):
        if not DEMO:
            self.stats.collect = None  # The main loop is about to exit.
            self.stats.finish()
            if self.mode=="night":
                self.activate("normal")
            # Keep persistent choices (especially the next login's splash and OSD).
            # Only temporary mode overrides should be removed on logout.
            if not selected():
                self.Reconcile()
            else:
                if self.mode in ("focus","cinema","night") or self.delay:
                    self.mode="normal"
                    self.sync()
                if self.kwinowner:
                    try:
                        self.script(False)
                    except dbus.DBusException:
                        pass
        return False


if __name__=="__main__":
    DBusGMainLoop(set_as_default=True)
    loop=GLib.MainLoop()
    process=Desktop(dbus.SessionBus())
    def quit_app():
        process.shutdown()
        loop.quit()
        return False
    for sig in (signal.SIGTERM,signal.SIGINT):
        on_signal(GLib.PRIORITY_DEFAULT,sig,quit_app)
    loop.run()
