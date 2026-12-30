"""Install both Saiko T1 global themes in the user's Plasma 6 profile."""
import argparse
import fcntl
import hashlib
import game_icons
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from accent import QDBUS, CONFIG, DATA, HERE, SCHEME, TOKENS, load_config, sync_blur
from gtk_accent import sync_gtk
from distribution.language import ui
from windows import window_settings
from windows import decoration, widgets
from motion import install_effects, motion_settings, refresh as refresh_motion

ROOT = HERE.parent
HOME = Path.home()
STATE = Path(os.environ.get("XDG_STATE_HOME", HOME/".local/state"))/"saiko-t1-desktop"
BACKUP = STATE/"before.json"
LOCAL = DATA/"saiko-t1"
PACKAGE = "org.saiko.t1.dark"
PREFIX = Path(os.environ.get("SAIKOT1_NIX_TOOLS", "/usr"))
UNION_BASE = PREFIX/"share/union/styles/breeze"
STYLES = decoration.PLUGIN_ROOT/"styles"
HAS_UNION = (STYLES/"UnionWidgetsStyle.so").is_file() and all(
    (UNION_BASE/p).is_file() for p in ("metadata.json", "contents/css/style.css"))
WATCH = "saiko-t1-accent.path"
PLASMOIDS = DATA/"plasma/plasmoids"
SHELL = TOKENS["shell"]
PLACES_DEFAULTS = {
    ("kdeglobals", "KFileDialog Settings", "Places Icons Auto-resize"): "false",
    ("kdeglobals", "KFileDialog Settings", "Places Icons Static Size"): "20",
}


def run(*args):
    return subprocess.run(args, cwd=HOME, text=True, check=True, stdout=subprocess.PIPE).stdout.strip()


def plasma(script):
    return run(QDBUS, "org.kde.plasmashell", "/PlasmaShell",
               "org.kde.PlasmaShell.evaluateScript", script)


def release_old_styles():
    # Upgrades from 1.4 only. Never assign a style in an application rc file.
    if not BACKUP.is_file():
        return
    old = {}
    for filename, group, key, initial in json.loads(BACKUP.read_text())["settings"]:
        if key != "widgetStyle" or group != "KDE" or filename.endswith("kdeglobals"):
            continue
        current = load_config(CONFIG/filename).get(group, key, fallback=None)
        if current in ("Union", "SaikoT1Dolphin") and initial != current:
            old[filename,group,key] = initial
    set_values(old)


def file_dialog_defaults(config=CONFIG):
    # KFilePlacesView persists changes made via its setters in the host
    # application's rc file. Supply one shared fallback instead. Treat a
    # preference for either sizing mode or size as an explicit choice.
    for path in (config/"kdeglobals", config/"kdedefaults/kdeglobals"):
        cfg = load_config(path)
        if any(cfg.has_option(group, key) for _, group, key in PLACES_DEFAULTS):
            return {}
    return PLACES_DEFAULTS.copy()


def keep_custom_places(saved, config=CONFIG):
    """Keep the pair together if the user changed it since installation."""
    cfg = load_config(config/"kdeglobals")
    if any(cfg.get(group, key, fallback=None) != value
           for (_, group, key), value in PLACES_DEFAULTS.items()):
        for key in PLACES_DEFAULTS:
            saved.pop(key, None)


def keys(config=CONFIG, tokens=TOKENS):
    settings = window_settings(tokens)
    settings.update(file_dialog_defaults(config))
    settings["kdeglobals","KDE","frameContrast"] = str(tokens["window"]["frameContrast"])
    settings.update({
        ("kwinrc","Effect-blur","Saturation"): str(tokens["window"]["saturation"]),
        ("kwinrc","Effect-blur","BlurStrength"): str(tokens["window"]["blurStrength"]),
        ("kwinrc","Plugins","blurEnabled"): "true",
        ("breezerc","Style","SidePanelDrawFrame"): "false",
        ("breezerc","Style","DockWidgetDrawFrame"): "false",
    })
    if HAS_UNION:
        settings["kdeglobals","KDE","unionStyle"] = "saiko-t1"
    if managed_corners() and load_config(config/"kwinrc").get(
            "Plugins", "saikot1cornersEnabled", fallback="true") in ("true", "1", "yes", "on"):
        settings["kwinrc","Plugins","saikot1cornersEnabled"] = "true"
    settings.update(motion_settings(tokens))
    return settings


def set_values(settings):
    # Write only the selected keys via KConfig. Never replace a live .rc file.
    docs = {}
    for (name, section, key), value in settings.items():
        if name not in docs:
            docs[name] = load_config(CONFIG/name)
        if docs[name].get(section, key, fallback=None) == value:
            continue
        groups = [part for group in section.split("][") for part in ("--group",group)]
        # KConfigWatcher listens on /plasmanotifyrc. An absolute filename
        # writes the correct config but sends the signal on a different path.
        notify = ["--notify"] if name == "plasmanotifyrc" else []
        filename = name if notify else str(CONFIG/name)
        run("kwriteconfig6",*notify,"--file",filename,*groups,"--key",key,
            *(["--delete"] if value is None else [value]))


def palette_keys():
    target = load_config(ROOT/(SCHEME+".colors"))
    return {("kdeglobals",g,k): v for g in target.sections()
            if g.startswith("Color") or g == "WM" for k,v in target[g].items()}


def snapshot(config=CONFIG, temps=PLASMOIDS/"org.saiko.temps"):
    STATE.mkdir(parents=True, mode=0o700, exist_ok=True)
    track = list(keys(config)) + list(palette_keys()) + [
        ("kdeglobals","General","ColorSchemeHash"), ("kdeglobals","KDE","LookAndFeelPackage"),
        ("ksplashrc","KSplash","Theme"), ("ksplashrc","KSplash","Engine")]
    for name in ("", "kdedefaults/"):
        track.extend([(name+"kdeglobals","KDE","widgetStyle"),
                      (name+"kdeglobals","General","ColorScheme"),
                      (name+"kdeglobals","Icons","Theme"), (name+"plasmarc","Theme","name"),
                      (name+"kwinrc","org.kde.kdecoration2","theme"),
                      (name+"kwinrc","org.kde.kdecoration2","library")])
    track.extend([("kdedefaults/ksplashrc","KSplash",k) for k in ("Theme","Engine")])
    # On upgrades, add baselines only for newly supported applications.
    # Preserve the first pre-theme values and original panel layout.
    previous = json.loads(BACKUP.read_text()) if BACKUP.is_file() else None
    known = {tuple(row[:3]) for row in previous["settings"]} if previous else set()
    track = [key for key in dict.fromkeys(track) if key not in known]
    if previous and not track:
        return
    docs = {f: load_config(config/f) for f in {key[0] for key in track}}
    original = [[f,g,k,docs[f].get(g,k,fallback=None)] for f,g,k in track]
    package = config/"kdedefaults/package"
    # Record only visual values and panel IDs. Never save wallpaper paths or the applet model.
    if previous:
        data = previous
        data["settings"].extend(original)
    else:
        if temps.is_dir():
            shutil.copytree(temps, STATE/"temps",dirs_exist_ok=True)
        data = {"settings":original,"package":package.read_text() if package.exists() else None,
                "panels":panel_plan(config),"temps":temps.is_dir()}
    tmp = BACKUP.with_suffix(".tmp")
    tmp.write_text(json.dumps(data,ensure_ascii=False,indent=2))
    tmp.replace(BACKUP)


def panel_plan(config):
    applets = load_config(config/"plasma-org.kde.plasma.desktop-appletsrc")
    shell = load_config(config/"plasmashellrc")
    plan = []
    for group in applets.sections():
        if applets[group].get("plugin") != "org.kde.panel":
            continue
        ident = int(group.split("[")[-1])
        order = applets.get(group+"][General", "AppletOrder",fallback="")
        widgets = {}
        for wid in order.split(";"):
            if wid.isdigit():
                section = group+"][Applets]["+wid
                widgets[wid] = applets.get(section,"plugin",fallback="")
        types = set(widgets.values())
        kde = "org.kde.plasma."
        weather = kde+"digitalclock" in types and bool({kde+"weather", "org.saiko.weather"} & types)
        tray = kde+"systemtray" in types
        sensors = bool(types & {"org.saiko.temps", "org.saiko.gaming", "org.saiko.player", "org.saiko.weather"})
        dock = {kde+"kickoff",kde+"icontasks"} <= types
        if not (sensors or any(plugin.startswith(kde) for plugin in types)):
            continue
        height = shell.getint(f"PlasmaViews][Panel {ident}][Defaults","thickness",fallback=0)
        record = {"id":ident,"types":widgets,"values":[],"add":"org.saiko.paneltype" not in types,"height":height,"top":not dock and (weather or tray or sensors)}
        spaces = iter(TOKENS["space"]["weatherSpacers"])
        for wid,kind in widgets.items():
            origin = group+"][Applets]["+wid
            def prop(sub,key,value):
                section = origin+"][Configuration"+("]["+sub if sub else "")
                old = applets.get(section,key,fallback=None)
                if old is not None:
                    record["values"].append([int(wid),sub,key,old,value])
            if kind==kde+"digitalclock" and weather:
                prop("Appearance","fontFamily",TOKENS["type"]["digits"])
                prop("Appearance","fontSize",TOKENS["type"]["size"])
                prop("Appearance","fontWeight",TOKENS["type"]["weight"])
                for key in ("popupWidth","popupHeight"):
                    prop("",key,None)
            if kind==kde+"panelspacer" and weather:
                length = next(spaces,None)
                if length is not None:
                    prop("General","length",length)
            if kind==kde+"kickoff" and dock:
                # Plasma 6 writes 560x400 for a new applet even before its
                # first visit. A different pair may be a deliberate resize.
                base = origin+"][Configuration"
                size = tuple(applets.get(base,k,fallback=None) for k in ("popupWidth","popupHeight"))
                if "autoLauncher" not in record:
                    if size in (("560","400"), (None,None)):
                        record["autoLauncher"] = int(wid)
                        prop("","popupWidth",TOKENS["space"]["launcherWidth"])
                        prop("","popupHeight",TOKENS["space"]["launcherHeight"])
                    else:
                        record["autoLauncher"] = -2
                        if all(v and v.isdigit() for v in size):
                            record["savedLauncher"] = [int(wid), *size]
            if kind==kde+"systemtray":
                for key in ("popupWidth","popupHeight"):
                    old = applets.get(origin,key,fallback=None)
                    if old is not None:
                        record["values"].append([int(wid),"",key,old,None])
        plan.append(record)
    return plan


def style_panels(plan, restore=False, *, layout=False, legacy=False, managed=None):
    request = dict(plan=plan, restore=restore, layout=layout, legacy=legacy,
                   managed=managed, height=2*TOKENS["radius"]["top"],
                   type=TOKENS["type"], spacers=TOKENS["space"]["weatherSpacers"])
    script = (HERE/"panels.js").read_text().replace("SAIKOT1_REQUEST", json.dumps(request))
    result = json.loads(plasma(script))
    if result is None:
        raise RuntimeError(ui("Plasma panels are not yet available", "Панели Plasma ещё недоступны"))
    return result


def install_union():
    # The KDE integration reads each program's rc before the global widget style.
    if not HAS_UNION:
        print(ui("Union is unavailable. Qt menus keep the standard style.", "Union недоступен. Меню Qt сохранят стандартный стиль."))
        return
    base = UNION_BASE
    target = DATA/"union/styles/saiko-t1"
    # Do not inherit the Nix store's read-only modes. A failed earlier install
    # may also have left the private CSS tree unwritable.
    for folder, dirs, filenames in os.walk(base, followlinks=True):
        dest = target / Path(folder).relative_to(base)
        if dest.is_symlink():
            raise ValueError(ui(f"Existing style link preserved: {dest}", f"Сохранена существующая ссылка на стиль — {dest}"))
        dest.mkdir(parents=True, exist_ok=True)
        if not dest.stat().st_mode & 0o200:
            dest.chmod(dest.stat().st_mode | 0o200)
        for filename in filenames:
            path = dest/filename
            if path.is_symlink():
                raise ValueError(ui(f"Existing style link preserved: {path}", f"Сохранена существующая ссылка на стиль — {path}"))
            with tempfile.NamedTemporaryFile(dir=dest, delete=False) as copy:
                with (Path(folder)/filename).open("rb") as source:
                    shutil.copyfileobj(source, copy)
            os.replace(copy.name, path)
    # Remove just Breeze's extra stripe fill in our private copy. A matching
    # solid colour still obscures glass on list delegates with no normal fill.
    for filename in ("delegate.css", "tables.css"):
        sheet = target/"contents/css"/filename
        if sheet.is_file():
            sheet.write_text(without_row_stripes(sheet.read_text()))
    meta = target/"metadata.json"
    values = json.loads(meta.read_text())
    values.update(name="Saiko T1",description="Unified dark window and toolbar")
    meta.write_text(json.dumps(values,indent=2,ensure_ascii=False)+"\n")
    css = target/"contents/css/style.css"
    css.write_text("\n".join(path.read_text() for path in
        (base/"contents/css/style.css", HERE/"dolphin.css", HERE/"menus.css",
         HERE/"windows/indicators.css")))


def without_row_stripes(css):
    return re.sub(r"&\.alternating-colors\s*\{\s*background-color:\s*"
                  r"var\(--view-background-alternate-color\);?\s*\}", "", css)


def corners_path():
    plugin_root = widgets.plugin_path(HOME).parent.parent
    return plugin_root / "kwin/effects/plugins/saikot1corners.so"


def kwin_build():
    """Track the installed KWin library even if development files are removed."""
    from desktop.optics import kwin_build as identify
    return identify()


def managed_corners(*, require_current=True):
    """A matching digest gives ownership. Loading also requires the same KWin build."""
    plugin = corners_path()
    stamp = LOCAL / "corners.sha256"
    if not (plugin.is_file() and stamp.is_file()) or plugin.is_symlink() or stamp.is_symlink():
        return False
    fields = stamp.read_bytes().split()
    if not fields or fields[0] != hashlib.sha256(plugin.read_bytes()).hexdigest().encode():
        return False
    if not require_current:
        return True
    version = kwin_build()
    return bool(version and fields[1:] == [version.encode()])


def install_corners():
    # KWin headers are optional. Never ship a shared object from another ABI
    # or replace a standalone, locally managed installation.
    dest = corners_path()
    stamp = LOCAL / "corners.sha256"
    if dest.is_symlink() or stamp.is_symlink() or (dest.exists() and not managed_corners(require_current=False)):
        return
    version = kwin_build()
    if not version or not decoration.PLUGIN.is_file() or not (PREFIX/"include/kwin/config-kwin.h").is_file():
        return
    if subprocess.call(["pkg-config", "--exists", "Qt6Quick", "Qt6DBus", "Qt6Widgets",
                        "epoxy", "libdrm", "wayland-server"]):
        return
    try:
        from windows.corners.build import build
        plugin = build(widgets.plugin_path(HOME).parent.parent)
        LOCAL.mkdir(parents=True, exist_ok=True)
        stamp.write_text(hashlib.sha256(plugin.read_bytes()).hexdigest()+" "+version+"\n")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(ui(f"Optional KWin rounding unavailable. Keeping native window corners. {error}", f"Скругление KWin недоступно. Сохранены стандартные углы окон. {error}"))


def install_window_theme():
    # KDE applies these defaults when selecting the global theme and replaces
    # them when switching away. Keep the system style if a component is absent.
    defaults = DATA/"plasma/look-and-feel"/PACKAGE/"contents/defaults"
    contents = (ROOT/PACKAGE/"contents/defaults").read_text()
    if not decoration.install(TOKENS, DATA):
        contents = contents.replace(decoration.LIBRARY, "org.kde.breeze").replace(decoration.THEME, "Breeze")
    ready = False
    try:
        widgets.compile_style(TOKENS, widgets.plugin_path(HOME))
        widgets.install_label(DATA, TOKENS)
        widgets.plugin_environment(CONFIG, True)
        path = str(widgets.plugin_path(HOME).parent.parent)
        parts = os.environ.get("QT_PLUGIN_PATH", "").split(os.pathsep)
        if path not in parts:
            os.environ["QT_PLUGIN_PATH"] = os.pathsep.join([path, *filter(None,parts)])
        ready = True
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(ui(f"Qt glass unavailable, keeping the KDE base. {error}", f"Стекло Qt недоступно. Сохранён базовый стиль KDE. {error}"))
    if not ready:
        contents = contents.replace("widgetStyle="+widgets.KEY, "widgetStyle=Breeze")
    defaults.write_text(contents)
    release_old_styles()
    return ready


def refresh(*, reload_custom=False):
    run(QDBUS,"org.kde.KWin","/KWin","reconfigure")
    refresh_motion(reload_custom=reload_custom)
    if managed_corners():
        # A KWin reconfigure alone need not load a newly installed plugin.
        bus = (QDBUS, "org.kde.KWin", "/Effects")
        api = "org.kde.kwin.Effects."
        plugin = "saikot1corners"
        if plugin in run(*bus, api+"listOfEffects").split():
            enabled = load_config(CONFIG/"kwinrc").getboolean("Plugins", plugin+"Enabled", fallback=False)
            loaded = run(*bus, api+"isEffectLoaded", plugin) == "true"
            if loaded != enabled:
                run(*bus, api+("loadEffect" if enabled else "unloadEffect"), plugin)
    run(QDBUS,"org.kde.KWin","/Effects","org.kde.kwin.Effects.reconfigureEffect","blur")
    run("dbus-send","--session","--type=signal","/KGlobalSettings",
        "org.kde.KGlobalSettings.notifyChange","int32:0","int32:0")


def install_gaming():
    """Only the game button starts these units. The optional card ID stays local."""
    dest = LOCAL / "gaming"
    dest.mkdir(parents=True, exist_ok=True)
    user = CONFIG / "systemd/user"
    user.mkdir(parents=True, exist_ok=True)
    for file in ("boost.py", "cores.py", "gpu_guard.py"):
        shutil.copy2(HERE / "gaming" / file, dest / file)
    (dest / "gpu_guard.py").chmod(0o755)
    worker = str(dest / "boost.py").replace("%", "%%").replace("$", "$$").replace('"', r'\"')
    opt_in = str(CONFIG / "saiko-t1/gpu").replace("%", "%%")
    for name in ("saiko-t1-boost.service", "saiko-t1-gpu.service"):
        unit = (HERE / "gaming" / name).read_text()
        (user / name).write_text(unit.replace("@WORKER@", worker).replace("@OPTIN@", opt_in))


def progress(percent, message):
    if os.environ.get("SAIKOT1_SETUP") == "1":
        print(f"::saikot1::{percent} {message}", flush=True)
    else:
        print(message, flush=True)


def install_runtime():
    """Install a self-contained worker. Never refer back to the checkout."""
    LOCAL.mkdir(parents=True,exist_ok=True)
    from runner.install import install as install_runner
    import profile_switch as profile
    with profile.locked():
        install_runner(DATA, CONFIG)
    import desktop, surfaces, preview
    progress(63, ui("Building the KDE settings module", "Собираю модуль настроек KDE"))
    desktop.install(DATA, CONFIG, HOME)
    progress(76, ui("Installing the lock screen and Quick Look", "Устанавливаю экран блокировки и быстрый просмотр"))
    surfaces.install(DATA, CONFIG)
    if not preview.install(DATA):
        print(ui("Quick Look unavailable. Check KF6 KIO and Qt Quick headers.", "Быстрый просмотр недоступен. Проверьте заголовочные файлы KF6 KIO и Qt Quick."))
    install_gaming()
    game_icons.install(DATA, CONFIG, HOME)
    for name in ("icon_accent.py","gtk_accent.py","accent.py","tokens.json","install.py","launchers.json","launchers.py",
                 "distribution/language.py","runner/__init__.py","profile_switch.py","panel_material.py","widget_palette.py","panels.js","light/tokens.json","windows/__init__.py",
                 "windows/decoration.py","windows/terminal.py","windows/widgets/__init__.py","motion/__init__.py"):
        (LOCAL/name).parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(HERE/name,LOCAL/name)
    shutil.copy2(HERE/"light/tokens.json", LOCAL/"light.json")
    # Release archives have reproducible timestamps. A second installation
    # must still refresh the accent after replacing the palette or icons.
    runtime = Path(os.environ.get("XDG_RUNTIME_DIR", HOME/".cache"))
    (runtime/"saiko-t1-accent.json").unlink(missing_ok=True)
    user = CONFIG/"systemd/user"
    user.mkdir(parents=True,exist_ok=True)
    for unit in HERE.glob("saiko-t1-accent.*"):
        text=unit.read_text().replace("%h/.config/", str(CONFIG)+"/").replace(
            "%h/.local/share/",str(DATA)+"/")
        (user/unit.name).write_text(text)
    if "SAIKOT1_NIX_TOOLS" in os.environ:
        # KDE starts these outside the original shell. Use the GC-rooted Python
        # wrapper rather than inheriting the caller's PATH or virtualenv.
        for service in (WATCH.replace(".path", ".service"), desktop.UNIT, game_icons.SERVICE,
                        "saiko-t1-boost.service", "saiko-t1-gpu.service"):
            unit = user/service
            unit.write_text(unit.read_text().replace("/usr/bin/python3", str(PREFIX/"bin/saiko-t1-python"))
                            .replace("/usr/bin/sleep", str(PREFIX/"bin/sleep")))


def watch():
    run("systemctl","--user","daemon-reload")
    worker = WATCH.removesuffix(".path")+".service"
    for unit in (worker, WATCH):
        if subprocess.run(["systemctl","--user","is-failed","--quiet",unit]).returncode == 0:
            run("systemctl","--user","reset-failed",unit)
    run("systemctl","--user","enable",WATCH,worker)
    run("systemctl","--user","restart",WATCH)
    run("systemctl","--user","start",worker)
    game_icons.enable()
    import desktop
    run("systemctl","--user","enable",desktop.UNIT)
    run("systemctl","--user","restart",desktop.UNIT)
    run("kbuildsycoca6")


def installed_palette():
    """Snapshot only an active Saiko T1 scheme before replacing its files."""
    import profile_switch as profile
    package = profile.selected()
    if package not in profile.THEMES:
        return None
    scheme = "SaikoT1Light" if package == profile.LIGHT else SCHEME
    path = DATA/"color-schemes"/(scheme+".colors")
    if not path.is_file():
        return None
    return package, scheme, load_config(path)


def upgrade_palette(snapshot):
    """Refresh copied colour roles without reapplying a global theme."""
    if not snapshot:
        return
    import profile_switch as profile
    package, scheme, old = snapshot
    current = load_config(CONFIG/"kdeglobals")
    selected = current.get("General","ColorScheme",fallback=None)
    if selected is None:
        selected = load_config(CONFIG/"kdedefaults/kdeglobals").get("General","ColorScheme",fallback=None)
    if profile.selected() != package or selected != scheme:
        return
    new = load_config(DATA/"color-schemes"/(scheme+".colors"))
    # The wallpaper worker owns the link, active and visited colours.
    roles = {"ForegroundNormal","ForegroundInactive","DecorationFocus","DecorationHover",
             "activeBlend","inactiveBlend","activeForeground","inactiveForeground"}
    update = {}
    for group in new.sections():
        if not (group.startswith("Colors:") or group in ("ColorEffects:Disabled","WM")):
            continue
        for key, value in new[group].items():
            row_fill = group == "Colors:View" and key == "BackgroundAlternate"
            if group != "ColorEffects:Disabled" and key not in roles and not row_fill:
                continue
            if group == "Colors:Tooltip" and key == "DecorationFocus":
                continue
            previous = old.get(group,key,fallback=None)
            if previous is not None and value != previous and current.get(group,key,fallback=None) == previous:
                update["kdeglobals",group,key] = value
    if update:
        set_values(update)
        run("dbus-send","--session","--type=signal","/KGlobalSettings",
            "org.kde.KGlobalSettings.notifyChange","int32:0","int32:0")


def install_assets(*, updating=False):
    # A ZIP extraction on platforms without symlink support breaks icon aliases.
    if not (ROOT/"Saiko-T1-Dark/48x48/apps/distributor-logo-cachyos.png").is_symlink():
        raise SystemExit(ui("Broken icon links. Extract Desktop.tar.gz on Linux.", "Повреждены ссылки значков. Распакуйте архив Desktop.tar.gz в Linux."))
    index = DATA/"icons"/TOKENS["icons"]/"index.theme"
    if index.parent.is_symlink() or index.is_symlink():
        raise ValueError(ui(f"Custom icon link preserved: {index}", f"Сохранена пользовательская ссылка — {index}"))
    progress(12, ui("Copying icons, panels and widgets", "Копирую значки, панели и виджеты"))
    original = installed_palette()
    install_effects(DATA)
    # Publish the new version only after both variants and the worker succeed.
    def deferred(path, names):
        return ["metadata.json"] if Path(path) == ROOT/PACKAGE else []

    for folder, target in [(SHELL,DATA/"plasma/desktoptheme"),
                            (PACKAGE,DATA/"plasma/look-and-feel"),
                            ("org.saiko.temps",PLASMOIDS),("org.saiko.player",PLASMOIDS),
                            ("org.saiko.weather",PLASMOIDS),
                            ("org.saiko.calendar",PLASMOIDS),
                            ("org.saiko.gaming",PLASMOIDS),("org.saiko.downloads",PLASMOIDS),
                            ("org.saiko.trayicons",PLASMOIDS),("org.saiko.paneltype",PLASMOIDS)]:
        ignore = deferred if updating and folder == PACKAGE else None
        shutil.copytree(ROOT/folder,target/folder,dirs_exist_ok=True,ignore=ignore)
    icons = TOKENS["icons"]
    import launchers
    from icon_accent import migrate_parents, upgrade_name
    for theme in (icons, "Saiko-T1"):
        upgrade_name(DATA/"icons"/theme)
    if not index.exists() and (ROOT/icons).exists():
        shutil.copytree(ROOT/icons,DATA/"icons"/icons,symlinks=True,dirs_exist_ok=True)
    elif (DATA/"icons"/icons/"index.theme").is_file() and (ROOT/icons).is_dir():
        from icon_accent import upgrade_session_icons, upgrade_location_icon, upgrade_symbolic
        upgrade_location_icon(ROOT/icons, DATA/"icons"/icons)
        upgrade_session_icons(ROOT/icons, DATA/"icons"/icons)
        launchers.upgrade(ROOT/icons, DATA/"icons"/icons)
        upgrade_symbolic(ROOT/icons, DATA/"icons"/icons)
        import applets
        applets.install(ROOT/icons, DATA/"icons"/icons)
    migrate_parents(DATA/"icons"/icons)
    migrate_parents(DATA/"icons"/"Saiko-T1", dock_icons=ROOT/icons)
    launchers.configure(DATA/"icons"/icons)
    (DATA/"color-schemes").mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/(SCHEME+".colors"),DATA/"color-schemes")
    install_union()
    import light
    progress(24, ui("Building the Dark window style for your version of Qt", "Собираю стиль окон Dark для вашей версии Qt"))
    if not install_window_theme():
        raise RuntimeError(ui("The Qt style could not be built. Check Qt headers and the compiler.", "Не удалось собрать стиль Qt. Проверьте заголовочные файлы Qt и компилятор."))
    progress(38, ui("Building the Light window style and installing icons", "Собираю стиль окон Light и устанавливаю значки"))
    light.install(DATA, HOME, widgets, updating=updating)
    progress(50, ui("Configuring KWin effects", "Настраиваю эффекты KWin"))
    install_corners()
    progress(57, ui("Installing KRunner search", "Устанавливаю поиск KRunner"))
    install_runtime()
    upgrade_palette(original)


def preflight():
    required = ("kwriteconfig6","kreadconfig6",QDBUS,"dbus-send","systemctl",
                "krunner","qmake6",
                "plasma-apply-lookandfeel","kbuildsycoca6","g++","pkg-config","kcmshell6","notify-send")
    missing = [v for v in required if not shutil.which(v)]
    # Report independent requirements in one pass on a clean desktop.
    if "pkg-config" not in missing:
        libs = ("Qt6Core","Qt6Widgets","Qt6QuickWidgets","KF6WindowSystem","Qt6Qml","Qt6Quick","Qt6DBus")
        absent = [lib for lib in libs if subprocess.call(["pkg-config","--exists",lib])]
        missing.extend(ui(f"{lib} development files", f"файлы разработки {lib}") for lib in absent)
        if "g++" not in missing and not absent:
            import shlex
            flags = shlex.split(run("pkg-config", "--cflags", "Qt6Qml", "KF6WindowSystem"))
            if subprocess.run(["g++", "-std=c++20", "-fPIC", "-x", "c++", *flags, "-",
                               "-lLayerShellQtInterface", "-lQt6Core", "-o", os.devnull],
                              input="#include <LayerShellQt/Window>\nint main() {}\n",
                              text=True, capture_output=True).returncode:
                missing.append(ui("LayerShellQt development files", "файлы разработки LayerShellQt"))
        if "Qt6Core" not in absent:
            libexec = run("pkg-config","--variable=libexecdir","Qt6Core")
            for tool in ("moc", "rcc"):
                if not libexec or not (Path(libexec)/tool).is_file():
                    missing.append("Qt 6 " + tool)
    if "qmake6" not in missing:
        from runner.install import plasma_extras
        try:
            qml = (PREFIX/"lib/qt-6/qml" if "SAIKOT1_NIX_TOOLS" in os.environ else
                   Path(run("qmake6","-query","QT_INSTALL_QML")))
            for folder in ("kirigamiaddons/formcard","kcmutils","plasma/workspace/dbus","plasma/extras","layershell"):
                if not (qml/"org/kde"/folder/"qmldir").is_file():
                    missing.append("org.kde."+folder.replace("/","."))
            if "org.kde.plasma.extras" not in missing:
                plasma_extras(qml)
        except (OSError, RuntimeError, subprocess.CalledProcessError):
            missing.append(ui("Qt 6 QML and compatible Plasma Extras (SearchField)", "Qt 6 QML и совместимый модуль Plasma Extras (SearchField)"))
    try:
        import desktop
        desktop.kf6()
    except FileNotFoundError:
        missing.append("KF6 KCMUtils Quick")
    try:
        from gi.repository import GLib
    except ImportError:
        missing.append("python-gobject")
    if not any(path.is_file() for path in STYLES.glob("*breeze*.so")):
        missing.append(ui("Qt 6 Breeze widget style", "стиль виджетов Breeze для Qt 6"))
    if not decoration.PLUGIN.is_file():
        missing.append("KWin Aurorae v2")
    try:
        import dbus
    except ImportError:
        missing.append("python-dbus")
    if missing:
        raise SystemExit(ui("Install the missing dependencies — ", "Установите недостающие зависимости — ") + ", ".join(missing))
    check_session()
    style = "Union" if HAS_UNION else ui("Breeze (KDE Union unavailable)", "Breeze (KDE Union недоступен)")
    print(ui(f"Qt, {style}, KWin and the Plasma session are available.", f"Qt, {style}, KWin и сеанс Plasma доступны."))


def check_session():
    try:
        run("systemctl", "--user", "show", "-p", "Version")
        run(QDBUS, "org.kde.plasmashell", "/PlasmaShell",
            "org.freedesktop.DBus.Properties.Get", "org.kde.PlasmaShell", "shell")
    except subprocess.CalledProcessError:
        raise SystemExit(ui("Run the installer from a KDE Plasma 6 session with a systemd user manager.", "Запустите установщик из сеанса KDE Plasma 6 с пользовательским systemd."))
    # A running plasmashell can have no compositor. The accent service needs /Effects.
    try:
        run(QDBUS, "org.kde.KWin", "/Effects",
            "org.freedesktop.DBus.Properties.Get", "org.kde.kwin.Effects", "listOfEffects")
    except subprocess.CalledProcessError:
        raise SystemExit(ui("KWin effects are unavailable. Check the compositor and try again.", "Эффекты KWin недоступны. Проверьте работу композитора и повторите установку."))


def check_plasma_dialog():
    """Probe the system QML type without loading the user's theme or session."""
    qml = shutil.which("qml6") or shutil.which("qml-qt6")
    if not qml:
        return ui("libplasma — qml6 or qml-qt6 is required to check Dialog.visible.", "libplasma — для проверки Dialog.visible нужна утилита qml6 или qml-qt6.")
    paths = {}
    if tools := os.environ.get("SAIKOT1_NIX_TOOLS"):
        paths = {"QML_IMPORT_PATH": tools + "/lib/qt-6/qml", "QT_PLUGIN_PATH": tools + "/lib/qt-6/plugins"}
    try:
        with tempfile.TemporaryDirectory(prefix="saikot1-dialog-") as work:
            result = subprocess.run(
                [qml, HERE/"distribution/check-dialog.qml"], cwd=work, timeout=6,
                env=dict(HOME=work, XDG_RUNTIME_DIR=work, PATH="/usr/bin", LANG="C.UTF-8",
                         QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software",
                         QT_FORCE_STDERR_LOGGING="1", QT_LOGGING_RULES="qml.debug=true;qt.qml.propertyCache.append.warning=true",
                         DBUS_SESSION_BUS_ADDRESS="unix:path=/no-session",
                         DBUS_SYSTEM_BUS_ADDRESS="unix:path=/no-system", **paths),
                text=True, errors="replace", stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    except subprocess.TimeoutExpired:
        return ui("libplasma — the Dialog.visible check timed out after 6 seconds.", "libplasma — проверка Dialog.visible не завершилась за 6 секунд.")
    except OSError:
        return ui("libplasma — could not start the Dialog.visible check.", "libplasma — не удалось запустить проверку Dialog.visible.")
    if result.returncode or "SAIKOT1_DIALOG_READY" not in result.stdout:
        return ui("libplasma — could not check Dialog.visible in the KDE test dialog.", "libplasma — не удалось проверить Dialog.visible в тестовом диалоге KDE.")
    if "Member visible of the object PlasmaQuick::Dialog overrides" in result.stdout:
        return (ui("libplasma — Qt reports an override of Dialog.visible. The theme can still be installed. The archive includes a source patch for libplasma 6.8.4 with Qt 6.12.", "libplasma — Qt предупреждает о переопределении Dialog.visible. Это не мешает установке темы. Для libplasma 6.8.4 и Qt 6.12 в архиве есть исходный патч."))
    return ui("libplasma — the KDE test dialog loaded without a Dialog.visible warning.", "libplasma — тестовый диалог KDE загрузился без предупреждения о Dialog.visible.")


def enable(keep_layout=None):
    import profile_switch as profile
    with profile.locked():
        if keep_layout is not None or not profile.PREFERENCES.exists():
            profile.put(profile.PREFERENCES, {"keep":bool(keep_layout)})
        if profile.selected() not in profile.THEMES and not profile.ACTIVE.exists():
            current = profile.selected() or run("kreadconfig6", "--file", "kdeglobals",
                "--group", "KDE", "--key", "LookAndFeelPackage", "--default", "org.kde.breeze.desktop")
            profile.remember(current)
            profile.put(profile.MIGRATED, True)
    watch()


def apply_theme(name):
    import profile_switch as profile
    if profile.selected() != name:
        run("plasma-apply-lookandfeel", "--keep-auto", "--apply", name)
        # Wait for the oneshot worker even if systemd.path already started it.
        run("systemctl", "--user", "start", WATCH.removesuffix(".path")+".service")
    state = profile.read(profile.ACTIVE, {})
    if profile.selected() != name or state.get("variant") != name or state.get("pending"):
        raise SystemExit(ui("Both themes are installed, but Plasma did not confirm the selection. Check the global theme in System Settings.", "Темы установлены, но Plasma не подтвердила выбор. Проверьте глобальную тему в настройках KDE."))


def restore():
    """Explicitly disable integration. Normal switching never calls this."""
    # Stop the trigger before the theme change can queue another worker.
    watch = ["systemctl", "--user"]
    active = subprocess.call([*watch, "is-active", "--quiet", WATCH]) == 0
    if active:
        run(*watch, "stop", WATCH)
    try:
        _restore()
    except BaseException:
        if active and subprocess.call([*watch, "is-enabled", "--quiet", WATCH]) == 0:
            run(*watch, "start", WATCH)
        raise


def _restore():
    import profile_switch as profile
    worker = WATCH.removesuffix(".path")+".service"
    with profile.locked():
        state = profile.read(profile.ACTIVE)
        name = profile.selected()
        icons = ("kdeglobals", "Icons", "Theme")
        chosen = None
        if name in profile.THEMES:
            # Plasma can switch before the delayed worker creates active.json.
            previous = state["previous"] if state else profile.read(profile.OUTSIDE, {})
            target = previous.get("package")
            if not target or target in profile.THEMES:
                target = "org.kde.breeze.desktop"
            # Plasma clears explicit icon overrides on a global switch. Keep a
            # later user choice, including an independently installed icon pack.
            current = profile.values([icons])[icons]
            if current and current not in {profile.palette(t)["icons"] for t in profile.THEMES}:
                chosen = current
            run("plasma-apply-lookandfeel","--keep-auto","--apply",target)
            name = profile.selected()
            if not name or name in profile.THEMES:
                raise RuntimeError(ui("Choose another global theme in KDE before disabling Saiko T1", "Прежде чем отключить Saiko T1, выберите другую глобальную тему в KDE"))
            if not state:
                set_values(profile.previous_overrides(previous, name))
        profile.runner.sync(DATA, CONFIG, False)
        if state:
            profile.leave(state, name)
        if chosen and profile.values([icons])[icons] != chosen:
            set_values({icons: chosen})
            profile.notify_icons()
        # A failed transition must leave the worker and Qt discovery intact.
        run("systemctl","--user","disable","--now",WATCH,worker)
        if (CONFIG/"systemd/user"/game_icons.WATCH).is_file():
            run("systemctl","--user","stop",game_icons.WATCH)
            run("systemctl","--user","disable","--now",game_icons.WATCH,game_icons.SERVICE)
        if (CONFIG/"systemd/user/saiko-t1-boost.service").is_file():
            run("systemctl", "--user", "stop", "saiko-t1-boost.service")
        import desktop, surfaces
        if (CONFIG/"systemd/user"/desktop.UNIT).is_file():
            run("systemctl","--user","disable","--now",desktop.UNIT)
            surfaces.sync(DATA, CONFIG, enabled=False)
            desktop.restore(DATA,CONFIG,HOME)
            run("kbuildsycoca6")
        widgets.plugin_environment(CONFIG, False)
    run("systemctl","--user","daemon-reload")


class InstallerHelp(argparse.HelpFormatter):
    def add_usage(self, usage, actions, groups, prefix=None):
        super().add_usage(usage, actions, groups, prefix or ui("Usage: ", "Запуск: "))


def main(argv=None):
    parser = argparse.ArgumentParser(add_help=False, formatter_class=InstallerHelp,
                                     description=ui(__doc__, "Установка обеих глобальных тем Saiko T1 в профиль Plasma 6."))
    parser._optionals.title = ui("options", "параметры")
    parser.add_argument("-h", "--help", action="help", help=ui("show this help message and exit", "показать эту справку и выйти"))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--restore",action="store_true",help=ui("leave Saiko T1 and disable integration", "отключить интеграцию Saiko T1"))
    mode.add_argument("--check",action="store_true",help=ui("check prerequisites and Plasma Dialog.visible without installing", "проверить зависимости и Dialog.visible в Plasma без установки"))
    mode.add_argument("--update", action="store_true", help=ui("update an installed Desktop without switching themes or changing the layout", "обновить обе темы без переключения темы и изменения раскладки"))
    mode.add_argument("--dark", dest="theme", action="store_const", const=PACKAGE, help=ui("install both themes and apply Dark", "установить обе темы и применить Dark"))
    mode.add_argument("--light", dest="theme", action="store_const", const="org.saiko.t1.light", help=ui("install both themes and apply Light", "установить обе темы и применить Light"))
    mode.add_argument("--install-only", action="store_true", help=ui("install without switching themes", "установить без смены темы"))
    layout = parser.add_mutually_exclusive_group()
    layout.add_argument("--keep-layout", dest="keep", action="store_true", default=None, help=ui("keep a stock Plasma panel", "сохранить стандартную панель Plasma"))
    layout.add_argument("--t1-layout", dest="keep", action="store_false", help=ui("use the Saiko T1 dock on a stock Plasma layout", "заменить стандартную панель Plasma на док Saiko T1"))
    layout.add_argument("--saikot1-layout", dest="keep", action="store_false", help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    if args.update and args.keep is not None:
        parser.error(ui("--update keeps your current layout. Omit the layout option.", "При обновлении с --update сохраняется текущая раскладка. Уберите параметр раскладки."))
    if not args.restore:
        from distribution import update
        try:
            info = update.status(ROOT)
        except (ValueError, KeyError, OSError, TypeError) as error:
            raise SystemExit(ui(f"Cannot read Saiko T1 versions: {error}", f"Не удалось определить версии Saiko T1 — {error}"))
        if args.check or args.update:
            installed = info["installed"] or ui("none", "нет")
            print(ui(f"Saiko T1 — installed: {installed}, package: {info['package']}", f"Saiko T1 — установлено {installed}, в пакете {info['package']}"), flush=True)
        if args.update and not info["installed"]:
            raise SystemExit(ui("Saiko T1 is not installed. Run the installer without --update first.", "Saiko T1 не установлена. Сначала запустите установщик без --update."))
        if info["older"] and not args.check:
            raise SystemExit(ui("This package is older than your installed version. Download the latest release.", "Этот пакет старее установленной версии. Скачайте последний выпуск."))
    if not args.restore and os.environ.get("SAIKOT1_SETUP") != "1":
        from distribution.compatibility import distribution_notice
        if notice := distribution_notice(check=args.check):
            print(notice, flush=True)
    if args.check:
        preflight()
        print(check_plasma_dialog())
        return
    STATE.mkdir(parents=True, exist_ok=True)
    with (STATE/"install.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit(ui("Another Saiko T1 installer is running. Wait for it to finish.", "Другой установщик Saiko T1 уже работает. Дождитесь его завершения."))
        if args.restore:
            restore()
            return
        progress(3, ui("Checking dependencies and the Plasma session", "Проверяю зависимости и сеанс Plasma"))
        preflight()
        if args.update:
            if update.status(ROOT) != info:
                raise SystemExit(ui("The installed version changed. Reopen the installer.", "Установленная версия изменилась. Откройте установщик заново."))
            if (CONFIG/"systemd/user"/WATCH).exists() and subprocess.call(
                    ["systemctl", "--user", "is-enabled", "--quiet", WATCH]):
                raise SystemExit(ui("Saiko T1 integration is disabled. Use --install-only to enable it again.", "Интеграция Saiko T1 отключена. Для повторного включения используйте --install-only."))
        plugin = str(widgets.plugin_path(HOME).parent.parent)
        new_path = plugin not in os.getenv("QT_PLUGIN_PATH","").split(os.pathsep)
        install_assets(updating=args.update)
        progress(88, ui("Enabling user services", "Подключаю пользовательские службы"))
        if args.update:
            import profile_switch as profile
            watch()
            with profile.locked():
                for theme in update.THEMES:
                    dest = DATA/"plasma/look-and-feel"/theme/"metadata.json"
                    profile.put(dest, json.loads((ROOT/theme/"metadata.json").read_text()))
        else:
            enable(args.keep)
        if args.theme:
            progress(96, ui("Applying the selected theme", "Применяю выбранную тему"))
            apply_theme(args.theme)
        print(ui(f"Updated Saiko T1 Dark and Light to {info['package']}.", f"Обновлены Saiko T1 Dark и Light до {info['package']}.") if args.update
              else ui("Installed Saiko T1 Dark and Light.", "Установлены Saiko T1 Dark и Light."))
        if new_path or args.update:
            print(ui("Sign out and back in so Qt can load the new styles.", "Выйдите из сеанса и войдите снова, чтобы Qt обнаружил новые стили."))


if __name__ == "__main__":
    main()
