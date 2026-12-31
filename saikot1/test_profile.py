"""Regression tests for the installed worker. Never use the invoking user's HOME."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


class ProfileTest(unittest.TestCase):
    def test_isolated_transitions(self):
        with tempfile.TemporaryDirectory() as root:
            env = dict(os.environ, HOME=root, XDG_CONFIG_DIRS=root+"/defaults",
                       DBUS_SESSION_BUS_ADDRESS="unix:path="+root+"/offline")
            for key in ("CONFIG_HOME","DATA_HOME","RUNTIME_DIR","STATE_HOME","CACHE_HOME"):
                env["XDG_"+key] = str(Path(root)/key)
                Path(root,key).mkdir(mode=0o700)
            subprocess.run([sys.executable,"-B",__file__,"isolated"],env=env,check=True)


def exercise():
    from unittest.mock import patch
    import install as app
    import light
    import profile_switch as s
    from windows import terminal
    assert str(app.STATE).startswith(str(Path.home()/"STATE_HOME"))
    marker = app.CONFIG/"kdedefaults/package"
    marker.parent.mkdir()
    menu = ("breezerc","Style","MenuOpacity")
    auto_light, auto_dark = s.AUTO_LIGHT, s.AUTO_DARK
    breeze = {auto_light:"org.kde.breeze.desktop", auto_dark:"org.kde.breezedark.desktop"}
    icon = ("kdeglobals","Icons","Theme")
    duration = ("kwinrc","Effect-scale","Duration")
    places = ("kdeglobals","KFileDialog Settings","Places Icons Static Size")
    outline = ("kwinrc", "Outline", "QmlPath")
    app.set_values({menu:"61",icon:"personal",duration:"300", **breeze})
    with patch.object(s, "load_config", wraps=s.load_config) as load:
        keys = [menu, icon, duration, s.FRAME]
        assert s.values(iter(keys)) == {menu:"61", icon:"personal", duration:"300", s.FRAME:None}
        assert load.call_count == len({file for file, _, _ in keys})
    def switch(name):
        marker.write_text(name)
        s.reconcile()
        assert marker.read_text() == name
    def get(key):
        return s.values([key])[key]
    qml, drop, unit = s.runner.paths(s.DATA, app.CONFIG)
    qml.mkdir(parents=True)
    (qml / ".saikot1").touch()
    custom = app.CONFIG / "krunnerrc"
    custom.write_text("[General]\nFreeFloating=true\n")
    with patch.object(app,"refresh"),patch.object(app,"plasma",return_value="[]"), \
         patch.object(s.runner,"reload_unit") as reload_runner, \
         patch.object(s.shutil,"which",return_value="/usr/bin/konsole"), \
         patch.object(app,"style_panels",return_value={}) as panels, \
         patch.object(s,"run_accent"),patch("icon_accent.apply"), \
         patch.object(s,"refresh_icons") as icons,patch.object(s,"refresh_icon_pack") as packs:
        switch("previous")
        assert not drop.exists() and not reload_runner.called
        app.set_values({icon:None})  # Ordinary KDE application of a new theme
        switch(s.DARK)
        assert drop.read_text() == unit and reload_runner.call_count == 1
        assert get(menu)==str(app.TOKENS["window"]["menuOpacity"]) and get(places)=="20"
        # KDE's automatic day/night switch uses the Saiko pair, not Breeze.
        assert get(auto_light) == s.LIGHT and get(auto_dark) == s.DARK
        assert get(terminal.DEFAULT) == "Saiko T1 Dark.profile"
        assert "Name=Saiko T1 Dark\n" in (s.DATA/"konsole"/get(terminal.DEFAULT)).read_text()
        # A running worker from the previous release owns the old value.
        old = s.read(s.ACTIVE)
        next(r for r in old["settings"] if tuple(r[:3]) == menu)[4] = "79"
        s.put(s.ACTIVE, old)
        app.set_values({menu:"79"})
        switch(s.DARK)
        assert get(menu) == str(app.TOKENS["window"]["menuOpacity"])
        for tokens, alpha, bg in [(app.TOKENS, .76, "#181818"), (light.TOKENS, .80, "#ffffff")]:
            before = dict(tokens, window=dict(tokens["window"], chrome=alpha),
                          color=dict(tokens["color"], window=bg))
            with tempfile.TemporaryDirectory() as tmp:
                work = Path(tmp)/"konsole"
                work.mkdir()
                legacy = dict(before, name=tokens["name"].replace("Saiko T1", "Saiko Porcelain"))
                for file, value in terminal.resources(legacy).items():
                    (work/file).write_text(value)
                assert terminal.prepare(tmp, tokens)
                assert {file.name: file.read_text() for file in work.iterdir()} == terminal.resources(tokens)
                scheme = next(work.glob("*.colorscheme"))
                assert f'Opacity={tokens["window"]["chrome"]}\n' in scheme.read_text()
                scheme.write_text("# custom")
                assert terminal.prepare(tmp, tokens) is None and scheme.read_text() == "# custom"
        assert get(outline) is None
        # Installing the new asset while Dark is already selected.
        app.install_effects(s.DATA)
        switch(s.DARK)
        assert get(outline) == s.OUTLINE
        first = s.read(s.ACTIVE)
        with s.locked() as lock, patch.object(s.time,"sleep") as pause:
            os.utime(lock.fileno(), (0, 0))
            s.settle_writes(lock)
            pause.assert_called_once_with(.08)
            s.settle_writes(lock)
            assert .6 < pause.call_args.args[0] <= .75
            with patch.object(s,"selected",return_value=s.LIGHT):
                s.settle_writes(lock)
                pause.assert_called_with(1.)
        switch(s.DARK)
        assert first==s.read(s.ACTIVE) and panels.call_count==1
        packs.assert_not_called()
        # A standalone icon theme switch keeps both the global theme and
        # wallpaper unchanged. Only the task textures need to be refreshed.
        app.set_values({icon:s.GLASS})
        switch(s.DARK)
        assert s.read(s.ACTIVE)["iconPack"] == s.GLASS and get(icon) == s.GLASS
        switch(s.DARK)
        packs.assert_called_once_with()
        app.set_values({icon:None})
        switch(s.DARK)
        assert packs.call_count == 2 and panels.call_count == 1
        switch(s.LIGHT)
        assert get(auto_light) == s.LIGHT and get(auto_dark) == s.DARK
        assert get(menu)==str(light.TOKENS["window"]["menuOpacity"]) and panels.call_count==1
        assert drop.read_text() == unit and reload_runner.call_count == 1
        assert get(terminal.DEFAULT) == "Saiko T1 Light.profile"
        assert "Name=Saiko T1 Light\n" in (s.DATA/"konsole"/get(terminal.DEFAULT)).read_text()
        app.set_values({terminal.DEFAULT:"Personal.profile"})
        switch(s.LIGHT)
        assert get(terminal.DEFAULT) == "Personal.profile"
        # An old or manual pair returns to Saiko T1 while the theme is active.
        app.set_values({auto_light:"other.light", auto_dark:"other.dark"})
        switch(s.LIGHT)
        assert get(auto_light) == s.LIGHT and get(auto_dark) == s.DARK
        assert get(outline) == s.OUTLINE
        app.set_values({duration:"411"})
        switch("previous")
        assert not drop.exists() and reload_runner.call_count == 2
        assert custom.read_text() == "[General]\nFreeFloating=true\n"
        # A manual edit transfers ownership to the user on entry and exit.
        drop.write_text("# local override\n")
        for enabled in (True, False):
            s.runner.sync(s.DATA, app.CONFIG, enabled)
            assert drop.read_text() == "# local override\n" and reload_runner.call_count == 2
        drop.unlink()
        assert get(outline) is None
        assert get(terminal.DEFAULT) == "Personal.profile"
        assert [c.args[0] for c in icons.call_args_list] == [s.DARK, s.LIGHT, "previous"]
        assert get(menu)=="61" and get(duration)=="411" and get(icon)=="personal"
        assert get(auto_light)==breeze[auto_light] and get(auto_dark)==breeze[auto_dark]
        assert get(places) is None and not s.ACTIVE.exists() and panels.call_count==2
        app.set_values({menu:"36",places:"32",outline:"kwin/outline/custom.qml"})
        switch("previous")
        switch(s.LIGHT)
        assert drop.read_text() == unit and reload_runner.call_count == 3
        assert get(outline) == "kwin/outline/custom.qml"
        assert get(terminal.DEFAULT) == "Personal.profile"
        assert get(places)=="32"
        switch(s.DARK)
        app.set_values({icon:None})
        switch("another")
        assert get(icon) is None and get(menu)=="36" and get(places)=="32"
        assert get(duration)=="411" and not s.ACTIVE.exists()
        app.set_values({terminal.DEFAULT:None})
        # A previous installation was active before the new worker existed.
        s.MIGRATED.unlink()
        app.set_values({menu:"79"})
        s.put(app.BACKUP,{"package":"legacy", "panels":[], "settings":[[*menu,"72"]]})
        switch(s.DARK)
        switch(s.LIGHT)
        switch("legacy")
        assert get(menu)=="72" and not s.ACTIVE.exists()
        assert get(terminal.DEFAULT) is None
        check_contrast(app, s, switch, get)
        check_early_restore(app, s, marker, switch, get)
        check_palette_upgrade(app, s, marker, get)
        check_motion_upgrade(app, s, switch, get)
        check_notifications(app, s, switch, get)


def check_notifications(app, s, switch, get):
    from unittest.mock import patch
    key = s.NOTIFICATION_POSITION
    for managed, initial, changed in [
        ({}, None, None),
        ({"dock":{"id":2,"height":46}}, None, None),
        ({"dock":{"id":2,"height":46}}, "CloseToWidget", None),
        ({"dock":{"id":2,"height":46}}, "BottomLeft", None),
        ({"dock":{"id":2,"height":46}}, None, "TopLeft"),
    ]:
        with patch.object(app, "style_panels", return_value=managed):
            app.set_values({key:initial})
            switch("previous")
            switch(s.LIGHT)
            expected = "TopRight" if managed and initial is None else initial
            assert get(key) == expected
            if changed:
                app.set_values({key:changed})
            switch(s.DARK)
            assert get(key) == (changed or expected)
            switch("previous")
            assert get(key) == (changed or initial)

    # A short, edge-aligned tray otherwise centres a 344 px toast partly
    # outside the screen. A full-width or centred panel needs no override.
    shell = s.CONFIG/"plasmashellrc"
    applets = s.CONFIG/"plasma-org.kde.plasma.desktop-appletsrc"
    applets.write_text("[Containments][9]\nplugin=org.kde.panel\nlocation=3\n"
                       "[Containments][9][General]\nAppletOrder=10\n"
                       "[Containments][9][Applets][10]\nplugin=org.kde.plasma.systemtray\n")
    for alignment, mode, initial, expected in [
        (2,1,None,"TopRight"), (1,1,None,"TopLeft"), (4,1,None,None),
        (2,0,None,None), (2,1,"CloseToWidget","CloseToWidget"), (2,1,"BottomLeft","BottomLeft")
    ]:
        shell.write_text(f"[PlasmaViews][Panel 9]\nfloating=1\nalignment={alignment}\npanelLengthMode={mode}\n")
        # This fixture has a real panel record but no running Plasma shell.
        with patch("panel_material.update"):
            app.set_values({key:initial})
            switch("previous")
            switch(s.DARK)
            assert get(key) == expected
            switch(s.LIGHT)
            assert get(key) == expected
            switch("previous")
            assert get(key) == initial


def check_motion_upgrade(app, s, switch, get):
    """Keep local timing overrides and undo the exclusive effect on exit."""
    from unittest.mock import patch
    factor = s.ANIMATION_FACTOR
    stock = ("kwinrc","Plugins","scaleEnabled")
    custom = ("kwinrc","Plugins","saikot1scaleEnabled")
    duration = ("kwinrc","Effect-saikot1scale","Duration")
    app.set_values({factor:"0.0", stock:None, custom:None, duration:"249"})
    switch("previous")
    switch(s.LIGHT)
    switch(s.DARK)
    assert get(factor) == "0.0"
    switch("previous")
    assert get(factor) == "0.0" and get(duration) == "249"

    def previous_version():
        switch(s.DARK)
        state = s.read(s.ACTIVE)
        state["settings"] = [row for row in state["settings"]
                             if tuple(row[:3]) != custom and row[1] != duration[1]]
        for row in state["settings"]:
            if tuple(row[:3]) == stock:
                row[4] = "true"
        app.set_values({stock:"true", custom:None, duration:"249"})
        s.put(s.ACTIVE, state)

    previous_version()
    with patch.object(app, "refresh", side_effect=RuntimeError("session ended")):
        try:
            s.reconcile()
        except RuntimeError as err:
            assert str(err) == "session ended"
    assert s.read(s.ACTIVE)["scalePending"]
    s.reconcile()
    assert get(stock) == "false" and get(custom) == "true" and get(duration) == "210"
    assert "scalePending" not in s.read(s.ACTIVE)
    switch(s.LIGHT)
    switch("previous")
    assert get(stock) is None and get(custom) is None and get(duration) == "249"
    previous_version()
    app.set_values({stock:"false"})
    switch(s.DARK)
    assert get(custom) is None and get(duration) == "249"
    switch("previous")
    assert get(stock) == "false" and get(custom) is None


def check_palette_upgrade(app, s, marker, get):
    """Keep local overrides and do nothing when another scheme takes over."""
    from unittest.mock import patch
    import shutil
    color = ("kdeglobals","Colors:Window","ForegroundInactive")
    manual = ("kdeglobals","Colors:View","ForegroundInactive")
    stripe = ("kdeglobals","Colors:View","BackgroundAlternate")
    disabled = ("kdeglobals","ColorEffects:Disabled","ContrastAmount")
    selection = ("kdeglobals","General","ColorScheme")
    for package, scheme in [(s.DARK,"SaikoT1Dark"),(s.LIGHT,"SaikoT1Light")]:
        marker.write_text(package)
        path = app.DATA/"color-schemes"/(scheme+".colors")
        path.write_text("[Colors:Window]\nForegroundInactive=181,181,181\n"
                        "[Colors:View]\nForegroundInactive=181,181,181\nBackgroundAlternate=57,57,57\n"
                        "[ColorEffects:Disabled]\nContrastAmount=0.65\n")
        app.set_values({selection:scheme, color:"181,181,181",manual:"99,99,99",disabled:"0.65",stripe:"57,57,57"})
        if package == s.DARK:
            (app.CONFIG/"kdedefaults/kdeglobals").write_text("[General]\nColorScheme="+scheme+"\n")
            app.set_values({selection:None})
        old = app.installed_palette()
        shutil.copyfile(app.ROOT/path.name,path)
        marker.write_text("outside")
        app.upgrade_palette(old)
        assert get(disabled) == "0.65" and not app.installed_palette()
        marker.write_text(package)
        real_run = app.run
        with patch.object(app, "run", side_effect=lambda command, *args:
                          None if command=="dbus-send" else real_run(command,*args)):
            app.upgrade_palette(old)
        assert get(color)==app.load_config(path)[color[1]][color[2]]
        assert get(stripe)==app.load_config(path)["Colors:View"]["BackgroundNormal"]
        assert get(disabled)==app.load_config(path)[disabled[1]][disabled[2]]
        assert get(manual)=="99,99,99"


def check_contrast(app, s, switch, get):
    """Distinguish a manual change from Plasma applying the previous palette."""
    scheme = app.DATA/"color-schemes/TestPalette.colors"
    scheme.parent.mkdir(parents=True, exist_ok=True)
    scheme.write_text("[KDE]\ncontrast=4\n")
    (app.CONFIG/"kdedefaults/kdeglobals").write_text("[General]\nColorScheme=TestPalette\n")
    app.set_values({s.FRAME:"0.53", s.SATURATION:"65"})
    switch("previous")
    switch(s.DARK)
    app.set_values({s.FRAME:"0.24", s.SATURATION:None})
    switch("previous")
    assert get(s.FRAME)=="0.24" and get(s.SATURATION) is None

    switch(s.LIGHT)
    app.set_values({s.FRAME:"0.2"})  # Default written by Plasma for Breeze.
    switch("previous")
    assert get(s.FRAME)=="0.24"
    scheme.write_text("[KDE]\nframeContrast=0.16\n")
    switch(s.DARK)
    app.set_values({s.FRAME:"0.160"})
    switch("previous")
    assert get(s.FRAME)=="0.24"
    switch(s.LIGHT)
    app.set_values({s.FRAME:"0.16"})
    switch("different")
    assert get(s.FRAME)=="0.16"


def check_early_restore(app, s, marker, switch, get):
    """Exercise --restore before the worker starts, without a real systemd or KDE session."""
    from unittest.mock import patch
    icon = ("kdeglobals","Icons","Theme")
    app.set_values({icon:"personal", s.FRAME:"0.53"})
    switch("previous")
    app.set_values({icon:None, s.FRAME:"0.09"})
    marker.write_text(s.LIGHT)
    assert not s.ACTIVE.exists()
    real_run = app.run
    calls = []

    def simulate(command, *args):
        if command == "plasma-apply-lookandfeel":
            calls.append(args[-1])
            marker.write_text(args[-1])
            app.set_values({s.FRAME:"0.16"})
        elif command == "systemctl":
            calls.append(args[1])
        else:
            return real_run(command, *args)

    with patch.object(app, "run", side_effect=simulate), patch.object(app.widgets, "plugin_environment") as env:
        # A standalone search installation can predate the first worker run.
        _, drop, _ = s.runner.paths(s.DATA, app.CONFIG)
        s.runner.sync(s.DATA, app.CONFIG, True)
        assert drop.is_file()
        app.restore()
        assert not drop.exists()
        assert calls == ["previous", "disable", "daemon-reload"]
        assert get(icon)=="personal" and get(s.FRAME)=="0.53"
        env.assert_called_once_with(app.CONFIG, False)
        marker.write_text(s.DARK)
        s.OUTSIDE.unlink()
        calls.clear()
        app.restore()
        assert calls == ["org.kde.breeze.desktop", "disable", "daemon-reload"]

    marker.write_text(s.LIGHT)
    with patch.object(app, "run") as run, patch.object(app.widgets, "plugin_environment") as env:
        try:
            app.restore()
        except RuntimeError:
            pass
        else:
            raise AssertionError("A failed theme switch must stop the removal")
        env.assert_not_called()
        assert run.call_count == 1 and run.call_args.args[0] == "plasma-apply-lookandfeel"


if __name__ == "__main__":
    if sys.argv[1:]==["isolated"] and os.environ.get("DBUS_SESSION_BUS_ADDRESS")=="unix:path="+str(Path.home()/"offline"):
        exercise()
    else:
        unittest.main()
