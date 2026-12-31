"""One short-lived transaction per Plasma global theme change, run as the user."""
from contextlib import contextmanager
import fcntl
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

import install as app
import runner
from distribution.language import ui
from accent import CONFIG, DATA, GLASS, HERE, kread, load_config
from gtk_accent import sync_gtk
from motion import OUTLINE

DARK = app.PACKAGE
LIGHT = "org.saiko.t1.light"
THEMES = (DARK, LIGHT)
AUTO_LIGHT = ("kdeglobals", "KDE", "DefaultLightLookAndFeel")
AUTO_DARK = ("kdeglobals", "KDE", "DefaultDarkLookAndFeel")
AUTO_PAIR = {AUTO_LIGHT: LIGHT, AUTO_DARK: DARK}
MENU_OPACITY = ("breezerc", "Style", "MenuOpacity")
OLD_MENU = {DARK: "79", LIGHT: "84"}
ACTIVE = app.STATE / "active.json"
OUTSIDE = app.STATE / "outside.json"
PREFERENCES = app.STATE / "layout.json"
MIGRATED = app.STATE / "profile-v2"
SATURATION = ("kwinrc", "Effect-blur", "Saturation")
FRAME = ("kdeglobals", "KDE", "frameContrast")
ANIMATION_FACTOR = ("kdeglobals", "KDE", "AnimationDurationFactor")
NOTIFICATION_POSITION = ("plasmanotifyrc", "Notifications", "PopupPosition")
# Only remember explicit user choices. KDE owns its kdedefaults directory,
# the new global theme, its palette and any settings outside our scope.
OVERRIDES = [
    ("kdeglobals","KDE","widgetStyle"), ("kdeglobals","Icons","Theme"),
    ("kdeglobals","General","ColorScheme"), ("plasmarc","Theme","name"),
    ("kwinrc","org.kde.kdecoration2","library"), ("kwinrc","org.kde.kdecoration2","theme"),
    ("ksplashrc","KSplash","Theme"),
]


def read(path, default=None):
    if not path.exists():
        return default
    return json.loads(path.read_text())


def put(path, data):
    text = json.dumps(data, sort_keys=True, ensure_ascii=False, indent=2)
    if path.exists() and path.read_text() == text:
        return
    with tempfile.NamedTemporaryFile(mode="w", dir=path.parent, delete=False) as f:
        f.write(text)
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name, path)


@contextmanager
def locked():
    app.STATE.mkdir(mode=0o700, parents=True, exist_ok=True)
    with (app.STATE / "profile.lock").open("a") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        yield f


def settle_writes(lock):
    """Keep the one-second grace period for a global theme transition only."""
    name = selected()
    state = read(ACTIVE, {})
    if name not in THEMES or name != state.get("variant") or state.get("pending"):
        delay = 1.0
    else:
        # Plasma rewrites appletsrc for unrelated panel changes too. Space
        # consecutive starts below the unit's limit of 15 per 10 seconds.
        elapsed = max(0., time.time() - os.fstat(lock.fileno()).st_mtime)
        delay = max(.08, .75 - elapsed)
    time.sleep(delay)
    os.utime(lock.fileno())


def selected():
    # Plasma also writes this marker when LookAndFeelPackage is inherited
    # (notably when returning to the distribution's default theme).
    marker = CONFIG / "kdedefaults/package"
    if marker.is_file() and (name := marker.read_text().strip()):
        return name
    return load_config(CONFIG/"kdeglobals").get("KDE", "LookAndFeelPackage", fallback="")


def values(keys):
    # Keep one snapshot per file for this read, never across writes or switches.
    files, result = {}, {}
    for f, group, key in keys:
        if f not in files:
            files[f] = load_config(CONFIG/f)
        result[f, group, key] = files[f].get(group, key, fallback=None)
    return result


def palette(name):
    return app.TOKENS if name == DARK else read(HERE/"light/tokens.json")


def target(name):
    return app.keys(tokens=palette(name))


def remember(name):
    if name and name not in THEMES:
        explicit = values(OVERRIDES + list(target(DARK)))
        heights = {str(p["id"]):p["height"] for p in app.panel_plan(CONFIG)}
        try:
            heights.update(json.loads(app.plasma("print(JSON.stringify(panels().map(p=>[String(p.id),p.height])))")))
        except (OSError, ValueError, subprocess.CalledProcessError):
            pass
        put(OUTSIDE, {"package":name, "values":[[*k,v] for k,v in explicit.items()], "heights":heights})


def begin(name, legacy=None):
    settings = target(name)
    previous = read(OUTSIDE, {})
    if legacy:
        # 1.5 wrote both values globally, so they no longer look unset.
        baseline = {tuple(row[:3]):row[3] for row in legacy["settings"]}
        # The old installer recorded the baseline but not the applied value.
        if MENU_OPACITY in baseline and values([MENU_OPACITY])[MENU_OPACITY] == OLD_MENU[name]:
            settings[MENU_OPACITY] = OLD_MENU[name]
        settings.update({k:v for k,v in app.PLACES_DEFAULTS.items() if k in baseline})
        previous = {"package":(legacy["package"] or baseline.get(("kdeglobals","KDE","LookAndFeelPackage")) or "").strip(),
                    "values":[[*k, v] for k,v in baseline.items() if k in OVERRIDES]}
        panels = legacy["panels"]
    else:
        baseline = values(settings)
        # Plasma writes the new frame contrast before our file watcher runs.
        before = {tuple(x[:3]): x[3] for x in previous.get("values", [])}
        if FRAME in before:
            baseline[FRAME] = before[FRAME]
        panels = app.panel_plan(CONFIG)
        for panel in panels:
            panel["height"] = previous.get("heights",{}).get(str(panel["id"])) or panel["height"]
    # Leave an explicit request for no animations outside our managed keys.
    # This also keeps Light/Dark transitions from turning motion back on.
    if not legacy:
        try:
            if float(baseline.get(ANIMATION_FACTOR) or "1") == 0:
                settings.pop(ANIMATION_FACTOR, None)
        except ValueError:
            pass
    state = {"previous":previous, "settings":[[*k, baseline.get(k),v] for k,v in settings.items()],
             "panels":panels, "variant":name, "pending":True,
             "layout":not legacy and not read(PREFERENCES, {}).get("keep", False),
             "legacy":bool(legacy)}
    put(ACTIVE, state)
    return state


def run_accent():
    subprocess.run([sys.executable, "-B", HERE/"accent.py", "--auto"], check=True)


def notify_icons():
    app.run("dbus-send", "--session", "--type=signal", "/KGlobalSettings",
            "org.kde.KGlobalSettings.notifyChange", "int32:4", "int32:0")
    for group in (0, 4):
        app.run("dbus-send", "--session", "--type=signal", "/KIconLoader",
                "org.kde.KIconLoader.iconChanged", f"int32:{group}")


def refresh_icon_pack():
    # Switching icons alone leaves the dock's task delegates alive. Give
    # Plasma a turn to load the theme before refreshing KService, then
    # invalidate the textures after its coalesced model change.
    notify_icons()
    app.run(app.QDBUS, "org.kde.plasmashell", "/PlasmaShell", "org.freedesktop.DBus.Peer.Ping")
    app.run("kbuildsycoca6", "--noincremental")
    time.sleep(.2)
    app.run(app.QDBUS, "org.kde.plasmashell", "/PlasmaShell", "org.freedesktop.DBus.Peer.Ping")
    notify_icons()


def refresh_icons(name, panels):
    import icon_accent
    # KConfig caches system defaults by millisecond mtime. Plasma can write
    # the palette and icon theme in that same millisecond. Invalidate this
    # cache once per switch, leaving all values and user overrides intact.
    defaults = CONFIG / "kdedefaults/kdeglobals"
    if defaults.is_file() and not defaults.is_symlink() and os.access(defaults, os.W_OK):
        os.utime(defaults, follow_symlinks=False)
    notify_icons()
    if name in THEMES:
        icon_accent.refresh_panel(DATA / "icons" / palette(name)["icons"])
    else:
        # Refresh task icons without changing another theme's launcher.
        app.run("kbuildsycoca6", "--noincremental")
    # Kirigami can retain the old tray textures, particularly on a
    # light-to-light transition. Repaint only through helpers we installed.
    helpers = [wid for _,wid,kind in panels.get("added",[]) if kind=="org.saiko.paneltype"]
    if helpers:
        app.plasma("""
            const ids = %s;
            for (const p of panels()) {
                for (const w of p.widgets()) {
                    if (w.type !== "org.saiko.paneltype" || !ids.includes(w.id)) continue;
                    w.currentConfigGroup = ["General"];
                    w.writeConfig("iconSet", %s);
                    w.reloadConfig();
                }
            }
        """ % (json.dumps(helpers), json.dumps(name if name in THEMES else "")))


def upgrade_scale(state, name):
    """Adopt the new window effect once on upgrades, only if we still own Scale."""
    stock = ("kwinrc", "Plugins", "scaleEnabled")
    custom = ("kwinrc", "Plugins", "saikot1scaleEnabled")
    rows = {tuple(row[:3]):row for row in state["settings"]}
    if "scalePending" not in state:
        if custom in rows or stock not in rows or state.get("scaleOptOut"):
            return
        motion = app.motion_settings(palette(name))
        if custom not in motion:
            return
        new = {k:v for k,v in motion.items() if k == custom or k[1] == "Effect-saikot1scale"}
        current = values([stock, *new])
        if current[stock] != rows[stock][4] or current[custom] is not None:
            # A manual switch to a different effect takes precedence.
            state["scaleOptOut"] = True
            put(ACTIVE, state)
            return
        for key, value in new.items():
            state["settings"].append([*key, current[key], value])
        rows[stock][4] = motion[stock]
        # Persist the baseline before the first write. This list also allows
        # an interrupted installation to resume without touching other keys.
        state["scalePending"] = [[*k, current[k], motion[k]] for k in current]
        put(ACTIVE, state)
    pending = {tuple(row[:3]):row[3:] for row in state["scalePending"]}
    current = values(pending)
    if all(current[k] in pair for k, pair in pending.items()):
        app.set_values({k:value for k, (_, value) in pending.items()})
        app.refresh(reload_custom=True)
    del state["scalePending"]
    put(ACTIVE, state)


def compact_tray_corner(state):
    """Keep the default notification centred on a short tray inside the screen."""
    for panel in state.get("panels", ()):
        if not panel.get("top") or "org.kde.plasma.systemtray" not in panel.get("types", {}).values():
            continue
        ident = panel["id"]
        group = f"PlasmaViews][Panel {ident}"
        shell = load_config(CONFIG/"plasmashellrc")
        if (shell.get(group, "panelLengthMode", fallback="") != "1" or
                shell.get(group, "floating", fallback="") != "1"):
            continue
        applets = load_config(CONFIG/"plasma-org.kde.plasma.desktop-appletsrc")
        if applets.get(f"Containments][{ident}", "location", fallback="") == "3":
            return {"1":"TopLeft", "2":"TopRight"}.get(shell.get(group, "alignment", fallback=""))
    return None


def place_notifications(state):
    """Avoid a hidden stock tray or a floating tray narrower than its popup.

    Always respect a saved position, including an explicit CloseToWidget.
    """
    if state.get("checkedNotifications"):
        return
    position = "TopRight" if state["panelState"].get("dock") else compact_tray_corner(state)
    if not position:
        return
    key = NOTIFICATION_POSITION
    if values([key])[key] is None and app.run(
            "kreadconfig6", "--file", key[0], "--group", key[1],
            "--key", key[2], "--default", "CloseToWidget") == "CloseToWidget":
        if not any(tuple(row[:3]) == key for row in state["settings"]):
            state["settings"].append([*key, None, position])
            put(ACTIVE, state)
        app.set_values({key:position})
    state["checkedNotifications"] = True
    put(ACTIVE, state)


def apply_outline(state):
    """Include already-active profiles, preserving any custom KWin preview."""
    key = ("kwinrc", "Outline", "QmlPath")
    if not (DATA / OUTLINE).is_file():
        return
    if any(tuple(row[:3]) == key for row in state["settings"]):
        return
    current = values([key])[key]
    if current not in (None, "kwin/outline/plasma/outline.qml"):
        return
    # Store the previous setting before writing the new one. leave() only
    # restores it while our own path is still selected.
    state["settings"].append([*key, current, OUTLINE])
    put(ACTIVE, state)
    app.set_values({key: OUTLINE})


def apply_auto_pair(state):
    """Keep KDE's automatic light and dark themes on Saiko T1 while active.

    KDE uses this pair for its day and night schedule and for the Quick
    Settings dark mode toggle. The saved baseline restores the previous pair
    when another global theme becomes active.
    """
    rows = {tuple(row[:3]): row for row in state["settings"]}
    current = values(AUTO_PAIR)
    todo, added = {}, False
    for key, wanted in AUTO_PAIR.items():
        row = rows.get(key)
        if row is None:
            row = [*key, current[key], wanted]
            state["settings"].append(row)
            rows[key] = row
            added = True
        row[4] = wanted
        if current[key] != wanted:
            todo[key] = wanted
    if added:
        put(ACTIVE, state)
    if todo:
        app.set_values(todo)


def apply_terminal(state, name):
    """Follow the desktop only for Konsole's built-in default."""
    from windows import terminal
    if not shutil.which("konsole"):
        return
    key = terminal.DEFAULT
    row = next((r for r in state["settings"] if tuple(r[:3]) == key), None)
    current = values([key])[key]
    if row is not None and current != row[4]:
        return
    if row is None and (current or kread(*key)) not in ("", "FALLBACK/"):
        return
    if kread(*terminal.SYNC).lower() in ("true", "1", "yes", "on"):
        return
    try:
        profiles = {variant: terminal.prepare(DATA, palette(variant)) for variant in THEMES}
    except OSError as error:
        print(f"Konsole: {error}", file=sys.stderr)
        return
    target_profile = profiles[name]
    if not all(profiles.values()) or current == target_profile:
        return
    if row is None:
        state["settings"].append([*key, current, target_profile])
    else:
        row[4] = target_profile
    put(ACTIVE, state)
    app.set_values({key: target_profile})


def apply(state, name):
    """Keep the original baseline across Dark ↔ Light, even across logins."""
    upgrade_scale(state, name)
    apply_outline(state)
    apply_auto_pair(state)
    switching = state["variant"] != name
    if not switching and not state.get("pending"):
        # Existing sessions can update just the owned menu opacity. Keep
        # the original pre-theme value in row[3] for a later restore.
        row = next((r for r in state["settings"] if tuple(r[:3]) == MENU_OPACITY), None)
        if row and row[4] == OLD_MENU[name]:
            desired_menu = str(palette(name)["window"]["menuOpacity"])
            current_menu = values([MENU_OPACITY])[MENU_OPACITY]
            if current_menu in (row[4], desired_menu) and desired_menu != row[4]:
                if current_menu != desired_menu:
                    app.set_values({MENU_OPACITY: desired_menu})
                row[4] = desired_menu
                put(ACTIVE, state)
    if switching or state.get("pending"):
        desired = target(name)
        current = values([x[:3] for x in state["settings"]])
        todo = {}
        for row in state["settings"]:
            key, last = tuple(row[:3]), row[4]
            new = desired.get(key,last)
            if switching and new == last and not state.get("pending"):
                continue
            if (state["legacy"] or switching) and current[key] not in (last, new):
                continue
            row[4] = new
            todo[key] = new
        state["variant"] = name
        state["pending"] = True
        put(ACTIVE, state)
        app.set_values(todo)
        app.refresh(reload_custom=False)
        state["pending"] = False
        put(ACTIVE, state)
    if "panelState" not in state:
        managed = app.style_panels(state["panels"], layout=state["layout"], legacy=state["legacy"])
        if dock := managed.get("dock"):
            dock["height"] = state["previous"].get("heights",{}).get(str(dock["id"])) or dock["height"]
        state["panelState"] = managed
        put(ACTIVE, state)
    place_notifications(state)
    if selected() != name:
        return
    apply_terminal(state, name)
    import widget_palette
    if not widget_palette.sync(state, palette(name), app.plasma, CONFIG):
        raise RuntimeError(ui("Plasma could not apply the widget palette", "Plasma не смогла применить палитру виджетов"))
    put(ACTIVE, state)
    run_accent()
    pack = kread("kdeglobals", "Icons", "Theme")
    global_change = state.get("iconVariant") != name
    if (global_change or pack != state.get("iconPack")) and selected() == name:
        if global_change:
            refresh_icons(name, state["panelState"])
        else:
            refresh_icon_pack()
        state["iconVariant"] = name
        state["iconPack"] = pack
        put(ACTIVE, state)
    # The accent helper varies saturation with wallpaper. Record its last
    # write so an exit after a logout can restore the pre-theme value.
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", Path.home()/".cache"))
    import panel_material
    key = "SaikoT1Light" if name == LIGHT else "SaikoT1Dark"
    shades = read(runtime/"saiko-t1-material.json", {}).get(key, {})
    if selected()==name:
        panel_material.update(state, CONFIG, app, shades)
        put(ACTIVE, state)
    flag = read(runtime/"saiko-t1-blur.json", {})
    if flag.get("applied"):
        for row in state["settings"]:
            if tuple(row[:3]) == SATURATION:
                row[4] = flag["applied"]
        put(ACTIVE, state)


def scheme_wrote_contrast(value):
    """Recognize the value Plasma copies when it reapplies a colour scheme."""
    if value is None:
        return False
    for path in (CONFIG/"kdeglobals", CONFIG/"kdedefaults/kdeglobals"):
        scheme = load_config(path).get("General", "ColorScheme", fallback="")
        if scheme:
            break
    if not scheme or Path(scheme).name != scheme:
        return False
    roots = os.environ.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share"
    for root in (DATA, *map(Path, roots.split(os.pathsep))):
        source = root/"color-schemes"/(scheme+".colors")
        if root.is_absolute() and source.is_file():
            # Plasma uses 0.2 for schemes without this key, including Breeze.
            expected = load_config(source).get("KDE", "frameContrast", fallback="0.2")
            try:
                return float(value) == float(expected)
            except (TypeError, ValueError):
                return False
    return False


def previous_overrides(previous, name, settings=None):
    """Reinstate custom values only when returning to their original theme."""
    if name != previous.get("package"):
        return {}
    current = values(OVERRIDES + [FRAME])
    saved = {tuple(row[:3]): row[3] for row in previous.get("values", [])}
    restore = {key: saved[key] for key in OVERRIDES
               if current[key] is None and saved.get(key) is not None}
    if settings and FRAME in settings:
        saved[FRAME] = settings[FRAME][0]
    if FRAME in saved and scheme_wrote_contrast(current[FRAME]):
        restore[FRAME] = saved[FRAME]
    return restore


def leave(state, name):
    # Remove temporary mode overrides before comparing the base motion factor
    # and panel layout with their pre-theme values.
    if (CONFIG/"systemd/user/saiko-t1-desktop.service").is_file():
        try:
            subprocess.run([app.QDBUS,"org.saiko.T1","/SaikoT1","org.saiko.T1.Reconcile"],
                           check=False, capture_output=True, timeout=9)
        except subprocess.TimeoutExpired:
            pass
    # Undo owned deltas only. Never invoke a second global theme switch here.
    settings = {tuple(row[:3]):row[3:] for row in state["settings"]}
    current = values(settings)
    restore = {k:old for k,(old,applied) in settings.items() if current[k] == applied}
    app.keep_custom_places(restore)
    restore.update(previous_overrides(state["previous"], name, settings))
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", Path.home()/".cache"))
    flag = runtime/"saiko-t1-blur.json"
    applied = read(flag,{}).get("applied")
    if applied is not None and current.get(SATURATION) == applied and SATURATION in settings:
        restore[SATURATION] = settings[SATURATION][0]
    flag.unlink(missing_ok=True)
    (runtime/"saiko-t1-accent.json").unlink(missing_ok=True)
    (runtime/"saiko-t1-material.json").unlink(missing_ok=True)
    app.set_values(restore)
    sync_gtk(CONFIG, None)
    import widget_palette
    if not widget_palette.sync(state, None, app.plasma, CONFIG):
        raise RuntimeError(ui("Plasma could not restore the widget palette", "Plasma не смогла восстановить палитру виджетов"))
    app.refresh()
    import icon_accent
    for pack in (app.TOKENS["icons"], read(HERE/"light/tokens.json")["icons"], GLASS):
        if (DATA/"icons"/pack/"index.theme").is_file():
            icon_accent.apply(DATA/"icons"/pack, None)
    if selected() == name:
        refresh_icons(name, state.get("panelState",{}))
    if "panelState" in state:
        app.style_panels(state["panels"], restore=True, managed=state["panelState"])
    ACTIVE.unlink()


def reconcile(*, watched=False):
    with locked() as lock:
        if watched:
            settle_writes(lock)
        # PathChanged coalesces notifications while the current job is active.
        # If a second theme was selected mid-transaction, finish it now.
        for _ in range(3):
            name = selected()
            state = read(ACTIVE)
            if not name:
                # Missing/partial KConfig during an atomic update is not a switch.
                return
            runner.sync(DATA, CONFIG, name in THEMES)
            if name in THEMES:
                if not state:
                    legacy = read(app.BACKUP) if not MIGRATED.exists() else None
                    state = begin(name, legacy)
                put(MIGRATED, True)
                apply(state, name)
            else:
                if state:
                    leave(state, name)
                put(MIGRATED, True)
                remember(name)
            if selected() == name:
                return
        raise RuntimeError(ui("Global theme is still changing", "Глобальная тема ещё меняется"))


if __name__ == "__main__":
    reconcile(watched=True)
