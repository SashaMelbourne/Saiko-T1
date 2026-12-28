"""Offline checks for effect settings, reversible activation and ABI stamps."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch
sys.path.insert(0, str(Path(__file__).parent))
import engine
import optics


def desktop_service():
    spec = importlib.util.spec_from_file_location("saikot1_service", engine.HERE/"desktop.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class GlassTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def test_shared_defaults(self):
        defaults = dict(glass=75, glassDepth=80, refraction=90, glassBlur=35, reflections=65)
        with patch.object(engine, "PREFS", self.root/"desktop.json"):
            self.assertEqual({key:engine.preferences()[key] for key in defaults}, defaults)
            engine.put(engine.PREFS, {"glass":95, "refraction":40})
            prefs = engine.preferences()
            self.assertEqual({key:prefs[key] for key in defaults}, dict(defaults, glass=95, refraction=40))

    def test_controls(self):
        for key in ("glassBlur", "windowBlur", "glassDepth", "refraction", "windowRefraction", "reflections"):
            for value in (0, 55, 100):
                self.assertTrue(engine.accepted(key, value))
            for value in (-1, 101, False, 5.5, "25", None):
                self.assertFalse(engine.accepted(key, value))
        self.assertTrue(engine.accepted("opticalGlass", False))
        self.assertFalse(engine.accepted("opticalGlass", 1))

    def test_window_controls(self):
        self.assertTrue(engine.accepted("fullWindowGlass", False))
        self.assertFalse(engine.accepted("fullWindowGlass", 1))
        for value in (0, 100, 160):
            self.assertTrue(engine.accepted("windowSaturation", value))
        for value in (-1, 161, True, 30.5, "80"):
            self.assertFalse(engine.accepted("windowSaturation", value))
        with patch.object(engine, "PREFS", self.root/"desktop.json"):
            prefs = engine.preferences()
            self.assertTrue(prefs["fullWindowGlass"])
            self.assertEqual((prefs["windowBlur"], prefs["windowSaturation"]), (35, 120))
            engine.put(engine.PREFS, {"glassBlur": 0, "refraction": 45})
            saved = engine.preferences()
            self.assertEqual(saved["windowBlur"], 0)
            self.assertEqual(saved["windowRefraction"], 45)
            saved.update(windowBlur=50, windowSaturation=95, windowRefraction=0, fullWindowGlass=False)
            engine.put(engine.PREFS, saved)
            self.assertEqual(engine.preferences(), saved)
            self.assertEqual(saved["glassBlur"], 0)
            self.assertEqual(saved["refraction"], 45)

    def test_preview_is_transient(self):
        app = desktop_service()
        with patch.object(app, "DEMO", True), patch.object(app.dbus.service, "BusName"), \
                patch.object(app.dbus.service.Object, "__init__", return_value=None), \
                patch.object(app.GLib, "timeout_add_seconds"), patch.object(app, "SessionStats"):
            service = app.Desktop(Mock())
        service.stats.last = {}
        service.StateChanged = Mock()
        service.PropertiesChanged = Mock()
        service.send()
        service.PropertiesChanged.reset_mock()
        owner = ":1.11"
        def effect():
            return json.loads(service.StateChanged.call_args.args[0])
        with patch.object(app, "put") as save, patch.object(app, "DEMO", False):
            for key, value in (("motion", "30"), ("windowBlur", "true"), ("windowRefraction", "101")):
                self.assertTrue(service.PreviewGlass(key, value, sender=owner).startswith("error"))
            for value in (0, 40, 100):
                service.PreviewGlass("windowRefraction", str(value), sender=owner)
                self.assertEqual(effect()["windowRefraction"], value)
                self.assertEqual(effect()["refraction"], 90)
                self.assertEqual(json.loads(service.GetState())["windowRefraction"], 90)
            service.PropertiesChanged.assert_not_called()
            save.assert_not_called()
            service.mode = "focus"
            service.send()
            self.assertEqual(effect()["windowRefraction"], 100)
            service.CancelPreview(sender=":1.12")
            self.assertEqual(effect()["windowRefraction"], 100)
            service.bus.watch_name_owner.call_args.args[1]("")
            self.assertEqual(effect()["windowRefraction"], 90)
            service.PreviewGlass("windowBlur", "85", sender=owner)
            service.CancelPreview(sender=owner)
            self.assertEqual(effect()["windowBlur"], 35)
            service.PreviewGlass("windowSaturation", "55", sender=owner)
            service.theme = "light" if service.theme == "dark" else "dark"
            service.send()
            self.assertEqual(effect()["windowSaturation"], 120)
            service.PreviewGlass("windowRefraction", "60", sender=owner)
            save.assert_not_called()
            service.Set("windowRefraction", "65")
            save.assert_called_once_with(app.PREFS, service.pref)
            self.assertIsNone(service.preview)
            self.assertEqual(effect()["windowRefraction"], 65)
            self.assertEqual(json.loads(service.GetState())["windowRefraction"], 65)
            with patch.object(service, "sync_later") as sync:
                service.PreviewGlass("windowSaturation", "0", sender=owner)
                sync.assert_not_called()
                self.assertEqual(service.Set("windowSaturation", "160"), "ok")
                sync.assert_called_once_with("surfaces")

    def test_stamp(self):
        plugin, stamp = optics.paths(self.root, self.root)
        plugin.parent.mkdir(parents=True)
        stamp.parent.mkdir(parents=True)
        plugin.write_bytes(b"test")
        self.assertFalse(optics.install(self.root, self.root))
        stamp.write_text(hashlib.sha256(b"test").hexdigest()+" build1")
        with patch.object(optics, "kwin_build", return_value="build1"):
            self.assertTrue(optics.managed(self.root, self.root))
        with patch.object(optics, "kwin_build", return_value="build2"):
            self.assertFalse(optics.managed(self.root, self.root))
            self.assertTrue(optics.managed(self.root, self.root, current=False))
        plugin.write_bytes(b"replacement")
        self.assertFalse(optics.managed(self.root, self.root, current=False))

    def test_kwin_build_follows_native_qt_directory_and_upgrades(self):
        qt = self.root/"usr/lib64"
        qt.mkdir(parents=True)
        link = qt/"libkwin.so.6"
        self.addCleanup(optics.library_dirs.cache_clear)
        optics.library_dirs.cache_clear()
        with patch.object(optics.subprocess, "check_output", return_value=str(qt)+"\n") as query:
            for name in ("libkwin.so.6.8.1", "libkwin.so.6.8.4"):
                target = qt/name
                target.write_bytes(b"kwin")
                link.unlink(missing_ok=True)
                link.symlink_to(name)
                self.assertEqual(optics.kwin_build(), f"{name}:4:{target.stat().st_mtime_ns}")
            query.assert_called_once()

    def test_kwin_rebuild_in_immutable_image(self):
        lib = self.root/"libkwin.so.6"
        with patch.object(optics, "library_dirs", return_value=(self.root,)):
            stamps = []
            for contents in (b"build1", b"build2"):
                replacement = self.root/"replacement"
                replacement.write_bytes(contents)
                os.utime(replacement, ns=(0, 0))
                replacement.replace(lib)
                stamps.append(optics.kwin_build())
                self.assertEqual(stamps[-1], optics.kwin_build())
            self.assertNotEqual(*stamps)

    def test_kwin_paths_without_qt_tools(self):
        self.addCleanup(optics.library_dirs.cache_clear)
        optics.library_dirs.cache_clear()
        with patch.object(optics.subprocess, "check_output", side_effect=FileNotFoundError):
            self.assertIn(Path("/usr/lib"), optics.library_dirs())
            self.assertIn(Path("/usr/lib64"), optics.library_dirs())
        with patch.object(optics, "library_dirs", return_value=(self.root,)):
            self.assertIsNone(optics.kwin_build())

    def test_discovery_requires_complete_module(self):
        root = self.root/"saiko-t1/discovery"
        (root/"SaikoT1").mkdir(parents=True)
        (root/optics.MODULE).write_bytes(b"test")
        (root/"sha256").write_text(hashlib.sha256(b"test").hexdigest())
        self.assertIsNone(optics.discovery_file(self.root))
        for name, text in optics.QML.items():
            (root/name).write_text(text)
        self.assertEqual(optics.discovery_file(self.root), root/"main.qml")
        (root/optics.MODULE).write_bytes(b"replaced")
        self.assertIsNone(optics.discovery_file(self.root))
        self.assertFalse(optics.install_discovery(self.root))

    def test_discovery_only_for_sessions_missing_the_path(self):
        app = desktop_service()
        for visible in (False, True):
            daemon, effects, props, script = Mock(), Mock(), Mock(), Mock()
            daemon.pref = engine.DEFAULTS.copy()
            daemon.scripting.isScriptLoaded.return_value = False
            daemon.scripting.loadDeclarativeScript.return_value = 5
            props.Get.return_value = [optics.EFFECT] if visible else []
            loaded = {"blur"}
            effects.isEffectLoaded.side_effect = lambda name, **kwargs: name in loaded
            effects.loadEffect.side_effect = lambda name, **kwargs: loaded.add(name)
            effects.unloadEffect.side_effect = lambda name, **kwargs: loaded.discard(name)
            def proxy(bus, name, path, interface):
                return {app.PROP:props, "org.kde.kwin.Script":script, "org.kde.kwin.Effects":effects}[interface]
            with patch.object(app, "proxy", proxy), patch.object(app, "config_get", return_value="true") as config, \
                    patch.object(optics, "discovery_file", return_value=self.root/"main.qml") as helper:
                for _ in range(2):
                    self.assertEqual(app.Desktop.glass(daemon, True, True), "ready")
                effects.loadEffect.assert_called_once_with(optics.EFFECT, timeout=3)
                self.assertEqual(helper.call_count, int(not visible))
                self.assertEqual(script.run.call_count, int(not visible))
                if not visible:
                    daemon.scripting.isScriptLoaded.return_value = True
                    config.return_value = None
                    self.assertEqual(app.Desktop.glass(daemon, False, False), "inactive")
                    daemon.scripting.unloadScript.assert_called_once_with(optics.SCRIPT, timeout=2)
                    self.assertEqual(loaded, {"blur"})

    def test_no_forced_activation(self):
        app = desktop_service()
        daemon, effects = Mock(), Mock()
        daemon.pref = engine.DEFAULTS.copy()
        effects.isEffectLoaded.side_effect = lambda name, **kwargs: name == "blur"
        with patch.object(app, "proxy", return_value=effects), patch.object(app, "config_get", return_value="false"):
            self.assertEqual(app.Desktop.glass(daemon, True, True), "unavailable")
            effects.isEffectLoaded.return_value = False
            effects.isEffectLoaded.side_effect = None
            self.assertEqual(app.Desktop.glass(daemon, True, True), "blur")
            daemon.scripting.loadDeclarativeScript.assert_not_called()
            effects.loadEffect.assert_not_called()

    def test_theme_and_toggle_restore(self):
        key = "kwinrc/Plugins/saikot1glassEnabled"
        for original in (None, "true", "false"):
            config = {key:original}
            changes = engine.Changes(self.root/"session.json")
            with patch.object(engine, "config_get", config.get), \
                 patch.object(engine, "config_set", config.__setitem__), \
                 patch.object(engine, "call"), patch.object(engine.subprocess, "run"):
                for theme, available, checked in ((True,False,True), (True,True,True),
                        (True,True,False), (True,True,True), (False,True,True)):
                    prefs = dict(engine.DEFAULTS, opticalGlass=checked)
                    changes.native(prefs, "normal", theme, optics=available)
                    expected = "true" if theme and available and checked else original
                    self.assertEqual(config, {key:expected})


if __name__ == "__main__":
    unittest.main()
