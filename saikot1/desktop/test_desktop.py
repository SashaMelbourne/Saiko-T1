"""Offline checks for the native settings panel, mode journal and local metrics."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import Mock, patch
import re
import sys
sys.path.insert(0,str(Path(__file__).parent))
import engine as e
import stats
import desktop as app


class DesktopTest(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.changes=e.Changes(self.root/"session.json")
        self.pref=e.DEFAULTS.copy()

    def test_module_covers_shared_preferences(self):
        ui=(e.HERE/"main.qml").read_text()
        self.assertEqual(set(re.findall(r'\bkey:\s*"(\w+)"',ui)),set(self.pref))
        self.assertTrue(all(e.accepted(k,v) for k,v in self.pref.items()))
        for key,value in (("bad",False), ("glass", 10), ("motion", True), ("motion", 151),
                          ("gameStats", "yes"), ("quickLook", 0), ("motion", -1)):
            self.assertFalse(e.accepted(key,value))

    def test_atomic_preferences(self):
        f=self.root/"settings.json"
        with patch.object(e,"PREFS",f):
            for raw in ("",None,[],42):
                e.put(f,raw)
                self.assertEqual(e.preferences(),e.DEFAULTS)
            e.put(f,{"glass":120,"motion":-1,"quickLook":False,"secret":"no"})
            self.assertEqual(e.preferences(),dict(self.pref,glass=120,quickLook=False))

    def test_recover_after_restart_without_clobbering_changes(self):
        actual={"night": "off","speed":"0.8"}
        self.changes.sync("test",{"night":"on","speed":"0.6","pair":"auto"},actual.get,actual.__setitem__)
        self.assertEqual(actual["speed"],"0.6")
        actual["night"]="manual"
        restarted=e.Changes(self.changes.path)
        restarted.sync("test",{},actual.get,actual.__setitem__)
        self.assertEqual(actual,{"night":"manual","speed":"0.8","pair":None})
        self.assertFalse(restarted.rows["test"])
        self.assertFalse(e.Changes(self.changes.path).rows["test"])

    def test_journal_only_writes_changes(self):
        actual = {"one": "old"}
        def write(key, value):
            if value == "new":
                self.assertEqual(e.read(self.changes.path)["test"][key], ["old", "new"])
            actual[key] = value
        config = {}
        with patch.object(e, "put", wraps=e.put) as save, \
             patch.object(e, "config_get", side_effect=config.get), \
             patch.object(e, "config_set", side_effect=lambda k, v: config.__setitem__(k, v)), \
             patch.object(e, "call"), patch.object(e.subprocess, "run"):
            self.changes.native(self.pref, "normal", True)
            save.reset_mock()
            for _ in range(10):
                self.changes.native(self.pref, "normal", True)
                self.changes.panels(lambda _: "[]", self.pref, "normal", True)
            save.assert_not_called()
            for _ in range(2):
                self.changes.sync("test", {"one": "new"}, actual.get, write)
            self.assertEqual(save.call_count, 1)
            actual["one"] = "manual"
            self.assertFalse(self.changes.sync("test", {}, actual.get, write))
            self.assertEqual(save.call_count, 2)
            self.assertEqual(actual["one"], "manual")
            self.assertFalse(e.read(self.changes.path)["test"])

    def test_native_auto_day_night(self):
        self.assertEqual(e.desired_config(self.pref,"normal"),
                         {"kdeglobals/KDE/DefaultLightLookAndFeel": e.THEME+"light",
                          "kdeglobals/KDE/DefaultDarkLookAndFeel": e.THEME+"dark"})
        self.pref["autoTheme"]=True
        night=e.desired_config(self.pref,"night")
        self.assertEqual(night["kwinrc/NightColor/NightTemperature"],"3900")
        self.assertEqual(night["kdeglobals/KDE/AnimationDurationFactor"],"0.75")
        self.assertEqual(night["kdeglobals/KDE/AutomaticLookAndFeel"], "true")
        self.assertEqual(night["kdeglobals/KDE/DefaultLightLookAndFeel"], e.THEME+"light")
        self.assertEqual(night["kdeglobals/KDE/DefaultDarkLookAndFeel"], e.THEME+"dark")
        self.pref["motion"]=0
        self.assertEqual(e.desired_config(self.pref,"night")["kdeglobals/KDE/AnimationDurationFactor"],"0.0")

    def test_panel_transitions(self):
        helper=[50,"org.saiko.paneltype"]
        download=[77,"org.saiko.downloads"]
        panels=[[3,"none","bottom",[[46,"org.kde.plasma.icontasks"],helper]],
                [30,"dodgewindows","top",[helper]],[11,"none","top",[]]]
        def shell(s):
            if s.startswith("print("):
                return json.dumps(panels)
            if "addWidget" in s:
                panels[0][3].append(download)
                return "77"
            if "w.remove()" in s:
                self.assertIn("===77",s)
                panels[0][3].remove(download)
                return ""
            pid,mode=re.match(r'panelById\((\d+)\).hiding="(\w+)"',s).groups()
            next(p for p in panels if p[0]==int(pid))[1]=mode
        self.pref.update(dockHide=True,downloads=True)
        for setting,wanted in (("normal",["dodgewindows","dodgewindows"]),("focus",["autohide","dodgewindows"]),
                               ("cinema",["autohide","autohide"]),("normal",["dodgewindows","dodgewindows"])):
            self.changes.panels(shell,self.pref,setting,True)
            self.assertEqual([p[1] for p in panels],wanted+["none"])
            self.assertEqual(panels[0][3].count(download),1)
        self.changes.panels(shell,self.pref,"normal",False)
        self.assertEqual([p[1] for p in panels],["none","dodgewindows","none"])
        self.assertNotIn(download,panels[0][3])
        panels[0][3].append(download)
        for enabled in (True,False):
            self.changes.panels(shell,self.pref,"normal",enabled)
        self.assertIn(download,panels[0][3])

    def test_brightness_matches_display_and_restores(self):
        values={"first":80,"second":340}
        class Bus:
            def get_object(self,service,path,**options):
                d=path.split("/")[-1]
                class Device:
                    def Get(self,iface,key,**options):
                        if key=="DisplaysDBusNames":
                            return ["second","first"]
                        return {"Brightness":values[d],"Label":"Test "+d,
                                "MaxBrightness":400 if d=="second" else 100}[key]
                    def SetBrightness(self,value,flags,**options):
                        values[d]=int(value)
                return Device()
        raw=json.dumps({"outputs":[{"priority":i,"enabled":True,"name":label} for i,label in enumerate(values)]})
        with patch.object(e,"call",return_value=raw):
            for manual in (False,True):
                self.changes.dim(Bus(),True)
                self.assertEqual(values,{"first":80,"second":56})
                if manual: values["second"]=200
                self.changes.dim(Bus(),False)
                self.assertEqual(values,{"first":80,"second":200 if manual else 340})

    def test_decimal_gpu_temperature(self):
        self.assertEqual(stats.gpu_temperature(b"49.88\n"), 50)
        self.assertEqual(stats.gpu_temperature(b"61\n"), 61)
        self.assertEqual(stats.gpu_temperature(b"N/A\n65.1\n"), 65)
        self.assertEqual(stats.gpu_temperature(b"\nN/A\nnan\n"), 0)

    def test_mangohud_sample(self):
        f=self.root/"game.csv"
        f.write_text("fps,frametime\n100,10\n")
        self.assertFalse(stats.frames(f))
        f.write_text("header,other\nfps,frametime\n"+"100,10\n"*99+"50,20\n")
        self.assertEqual(stats.frames(f),dict(fps=99.0,low=50.0))
        f.write_text("x,FrameTime\n0,NaN\n0,inf\nempty\n0,-3\n"+"0,10\n"*99+"0,20\n0,30\n")
        self.assertEqual(stats.frames(f),dict(fps=97.1,low=40.0))

    def test_summary_does_not_block_or_replace_a_later_game(self):
        self.enterContext(patch.object(stats, "LAST", self.root/"last.json"))
        self.enterContext(patch.object(stats, "throttle", return_value=None))
        collect = Mock()
        session = stats.SessionStats(collect)
        def end(start, duration):
            session.start, session.last_seen = start, start + duration
            session.cpu = session.gpu = 56
            session.gpu_process = None
            return session.finish()
        with patch.object(stats, "latest", side_effect=AssertionError):
            self.assertFalse(end(1, 3))
            collect.assert_not_called()
            self.assertTrue(end(10, 9))
            first = session.last
            collect.assert_called_once_with(10, first)
            self.assertTrue(end(100, 10))
            self.assertFalse(session.attach(first, {"fps": 99}))
            self.assertTrue(session.attach(session.last, {"fps": 85}))
            self.assertEqual(e.read(stats.LAST)["fps"], 85)
            self.assertTrue(end(200, 15))
            session.cancel()
            self.assertFalse(session.attach(session.last, {"fps": 54}))
            self.assertNotIn("fps", e.read(stats.LAST))

    def test_short_session_skips_logs_and_missing_gpu(self):
        self.enterContext(patch.object(stats, "LAST", self.root/"last.json"))
        with (patch.object(stats.shutil, "which", return_value=None) as find,
              patch.object(stats.subprocess, "Popen") as start,
              patch.object(stats, "latest", side_effect=AssertionError),
              patch.object(stats, "throttle", return_value=None),
              patch.object(stats.time, "time", side_effect=[1000, 1004, 1007]),
              patch.object(Path, "glob", return_value=[])):
            session = stats.SessionStats()
            session.tick(True)
            session.tick(True)
            self.assertFalse(session.tick(False))
            self.assertFalse(session.start)
            find.assert_called_once_with("nvidia-smi")
            start.assert_not_called()
            self.assertFalse(stats.LAST.exists())


class ServiceTest(unittest.TestCase):
    def test_icon_switch_with_unchanged_theme(self):
        s = self.service
        marker = self.root/"kdedefaults/package"
        marker.parent.mkdir()
        for theme in ("light", "dark"):
            s.theme = theme
            marker.write_text(e.THEME+theme)
            with self.subTest(theme=theme), patch.object(app, "selected", return_value=theme), \
                    patch.object(app, "config_get") as read:
                for pack in ("Saiko-Liquid-Glass", "Saiko-T1-"+theme.title(), "breeze"):
                    read.return_value = pack
                    (self.root/"kdeglobals").write_text("[Icons]\nTheme="+pack+"\n")
                    s.StateChanged.reset_mock()
                    s.probe(event=True)
                    self.assertTrue(json.loads(s.state())["clearDock"])
                    s.StateChanged.assert_not_called()
                self.assertNotIn(("kdeglobals/Icons/Theme",), [call.args for call in read.call_args_list])

    def test_clear_dock_requires_a_live_saikot1_profile(self):
        with patch.object(app, "config_get", return_value="Saiko-Liquid-Glass") as read:
            self.assertFalse(app.clear_dock(""))
            self.assertFalse(app.clear_dock("breeze"))
            with patch.object(app, "DEMO", True):
                self.assertFalse(app.clear_dock("dark"))
                self.assertFalse(app.clear_dock("light"))
            read.assert_not_called()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(patch.object(app, "CONFIG", self.root))
        self.enterContext(patch.object(app, "put"))
        self.enterContext(patch.object(app, "single"))
        self.enterContext(patch.object(app.login_scene, "available", return_value=False))
        self.timeout = self.enterContext(patch.object(app.GLib, "timeout_add_seconds", return_value=42))
        with (patch.object(app, "DEMO", True), patch.object(app.dbus.service, "BusName"),
              patch.object(app.dbus.service.Object, "__init__", return_value=None),
              patch.object(app, "Changes"), patch.object(app, "SessionStats")):
            self.service = app.Desktop(Mock())
        self.service.stats.last = {}
        self.service.stats.tick.return_value = False
        self.service.StateChanged = Mock()
        self.service.PropertiesChanged = Mock()
        self.service.sync_later = Mock()
        self.service.theme = "dark"

    def test_idle_and_profile_change(self):
        s = self.service
        s.shellowner, s.kwinowner = ":1.1", ":1.2"
        s.bus.get_name_owner.side_effect = {app.SHELL:s.shellowner, app.WINDOW:s.kwinowner}.__getitem__
        self.timeout.assert_not_called()
        marker = self.root/"kdedefaults/package"
        marker.parent.mkdir()
        marker.write_text(e.THEME+"dark")
        with (patch.object(app, "selected", return_value=s.theme) as select,
              patch.object(s, "Reconcile") as reconcile):
            for _ in range(20):
                self.assertTrue(s.probe())
            self.assertEqual(select.call_count, 2)
            self.assertEqual(s.bus.get_name_owner.call_count, 2)
            app.single.assert_called_once_with(s.check_game)
            reconcile.assert_not_called()
            select.return_value = "light"
            marker.write_text(e.THEME+"light")
            s.probe()
            reconcile.assert_called_once()
            s.Set("motion", "100")
            app.put.assert_not_called()
            s.sync_later.assert_not_called()

    def test_profile_events_share_a_check_and_leave_idle_timer_alone(self):
        s = self.service
        s.monitors = [Mock()]
        s.schedule_probe()
        self.timeout.assert_called_once_with(60, s.probe)
        path = Mock()
        path.equal.side_effect = lambda other: other is path
        with (patch.object(app.GLib, "timeout_add", return_value=8) as enqueue,
              patch.object(app.GLib, "source_remove"), patch.object(app, "selected", return_value=s.theme)):
            s.profile_changed(None, path, None, None, Mock())
            enqueue.assert_not_called()
            for _ in range(3):
                s.profile_changed(None, path, None, None, path)
            enqueue.assert_called_once_with(200, s.refresh_profile)
            self.assertFalse(s.refresh_profile())
            self.assertFalse(s.probes or s.profile_delay)
            s.bus.get_name_owner.assert_not_called()
            s.request = "on-1"
            s.send()
            self.timeout.assert_called_with(3, s.probe)
            s.request = ""
            s.send()
            self.timeout.assert_called_with(60, s.probe)
            s.monitors = []
            s.schedule_probe()
            self.timeout.assert_called_with(3, s.probe)

    def test_timer_and_game_share_one_tick(self):
        s = self.service
        self.assertTrue(s.Timer("²").startswith("error"))
        self.assertEqual(s.Timer("20"), "ok")
        self.assertEqual(s.Timer("10"), "ok")
        s.stats.playing.return_value = True
        s.visible = True
        s.activate("game")
        self.assertTrue(s.fullscreen)
        self.timeout.assert_called_once_with(1, s.tock)
        with patch.object(app.time, "time", return_value=s.timer+1), patch.object(app.subprocess,"Popen") as notify:
            self.assertTrue(s.tock())
            notify.assert_called_once()
            self.assertEqual(s.timer, 0)
        s.activate("normal")
        s.sync_later.assert_not_called()
        self.assertFalse(s.tock())
        self.assertFalse(s.tick_source)
        s.Timer("10")
        self.assertEqual(self.timeout.call_count, 2)

    def test_partial_sync_merges_work_without_losing_full_sync(self):
        s = self.service
        del s.sync_later
        s.shellowner = ":1.1"
        s.surfaces, s.native = Mock(), Mock()
        with (patch.object(app.GLib, "timeout_add", return_value=7) as schedule,
              patch.object(app.GLib, "source_remove") as remove):
            def flush():
                delay, callback, parts = schedule.call_args.args
                self.assertEqual(delay, 260)
                self.assertFalse(callback(parts))
                self.assertFalse(s.pending_parts)
            s.Set("dockHide", "true")
            s.wallpaper_changed()
            remove.assert_called_once_with(7)
            flush()
            s.surfaces.assert_called_once_with(True)
            s.overlay.panels.assert_called_once()
            s.native.assert_not_called()
            s.overlay.dim.assert_not_called()
            s.Set("downloads", "true")
            flush()
            self.assertEqual(s.overlay.panels.call_count, 2)
            self.assertEqual(s.surfaces.call_count, 1)
            s.sync_later()
            s.wallpaper_changed()
            flush()
            s.native.assert_called_once_with(True)
            s.overlay.dim.assert_called_once_with(s.bus, False)
            self.assertEqual(s.surfaces.call_count, 2)

    def test_shell_restart_waits_for_object_and_discards_stale_owner(self):
        s = self.service
        s.mode_trays.add("tray")
        query = s.bus.get_object.return_value.Get
        query.side_effect = [app.dbus.DBusException("UnknownObject"), "", "org.kde.plasma.desktop"]
        with patch.object(app.GLib, "timeout_add") as schedule:
            def callback():
                delay, fn, *args = schedule.call_args.args
                self.assertGreater(delay, 0)
                return lambda: fn(*args)
            s.owner_changed(app.SHELL, ":1.1", ":1.2")
            self.assertFalse(s.mode_trays)
            self.assertFalse(callback()())
            stale = callback()
            s.owner_changed(app.SHELL, ":1.2", "")
            s.owner_changed(app.SHELL, "", ":1.3")
            self.assertFalse(stale())
            self.assertEqual(query.call_count, 1)
            self.assertFalse(callback()())
            self.assertFalse(s.shellowner)
            s.sync_later.assert_not_called()
            self.assertFalse(callback()())
            self.assertEqual(s.shellowner, ":1.3")
            s.bus.get_object.assert_called_with(":1.3", "/PlasmaShell", introspect=False)
            s.sync_later.assert_called_once_with("panels", "mode", "surfaces")
            self.assertEqual(schedule.call_count, 4)

    def test_restart_and_power_signal_burst(self):
        s = self.service
        s.kwinowner = ":1.1"
        s.fullscreen = s.visible = True
        s.bus.get_name_owner.return_value = ":1.2"
        s.owner_changed(app.WINDOW, ":1.1", ":1.2")
        self.assertFalse(s.visible or s.fullscreen)
        s.power_changed(app.PPD, {"ActiveProfile":"performance"})
        s.power_changed(app.PPD, {}, ["ActiveProfileHolds"])
        s.power_owner_changed(app.PPD, "", ":1.3")
        app.single.assert_called_once_with(s.check_game)

    def test_light_dark_surface_handoff(self):
        import surfaces
        import accent
        s = self.service
        s.shellowner = ":1.2"
        s.login_available = True
        with (patch.object(app.dbus, "SessionBus") as bus, patch.object(surfaces, "sync") as sync,
              patch.object(app.login_scene, "can_join_clock", return_value=False),
              patch.object(app.login_scene, "publish") as publish):
            shell = bus.return_value.get_object.return_value
            shell.wallpaper.return_value = {"Image": self.root.as_uri()}
            for directory in ("images", "images_dark"):
                image = self.root/"contents"/directory/"3840x2160.png"
                image.parent.mkdir(parents=True)
                image.touch()
            for theme in ("dark", "light", "dark"):
                s.theme = theme
                s.surfaces(True)
                photo = sync.call_args.kwargs["wallpaper"]
                self.assertEqual(photo.parent.name, "images" if theme == "light" else "images_dark")
                self.assertEqual(publish.call_args.args[2], photo)
            with patch.object(accent, "wallpaper", return_value=None) as missing:
                s.surfaces(True)
                missing.assert_called_once_with(light=False)
                self.assertEqual(sync.call_args.kwargs["wallpaper"], "")


if __name__=="__main__":
    unittest.main()
