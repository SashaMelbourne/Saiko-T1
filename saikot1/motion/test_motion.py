"""Offline regression tests. No D-Bus calls or writes to KDE settings."""
import json
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET
from . import EFFECTS, LAUNCHER, MINIMIZE, OUTLINE, SCALE, install_effects, motion_settings, refresh


class MotionTest(unittest.TestCase):
    def test_profile(self):
        root = Path(__file__).resolve().parents[1]
        tokens = json.loads((root/"tokens.json").read_text())
        profile = motion_settings(tokens)
        light = json.loads((root/"light"/"tokens.json").read_text())
        self.assertEqual(profile, motion_settings(light))
        light["motion"]["factor"] = 0
        self.assertEqual(motion_settings(light)["kdeglobals","KDE","AnimationDurationFactor"], "0")
        for group in ((SCALE, "scale", "glide", "fade"), (MINIMIZE, "squash", "magiclamp")):
            self.assertEqual(sum(profile["kwinrc","Plugins",key+"Enabled"] == "true" for key in group), 1)
        self.assertLess(float(profile["kwinrc","Effect-scale","InScale"]), 1)
        for name in ("Duration", "InScale", "OutScale"):
            self.assertEqual(profile["kwinrc","Effect-scale",name], profile["kwinrc","Effect-"+SCALE,name])
        self.assertEqual(float(profile["kdeglobals","KDE","AnimationDurationFactor"]), tokens["motion"]["factor"])
        self.assertLess(tokens["motion"]["minimizeDuration"], tokens["motion"]["windowDuration"])
        with tempfile.TemporaryDirectory() as work:
            install_effects(Path(work))
            install_effects(Path(work))
            self.assertEqual((Path(work)/OUTLINE).read_bytes(), Path(__file__).with_name("outline.qml").read_bytes())
            for name, count in ((MINIMIZE, 4), (LAUNCHER, 4), (SCALE, 6)):
                dest = Path(work)/"kwin"/"effects"/name
                self.assertTrue((dest/"contents/code/main.js").is_file())
                metadata = json.loads((dest/"metadata.json").read_text())
                self.assertFalse(metadata["KPlugin"]["EnabledByDefault"])
                self.assertEqual(metadata["KPlugin"]["Id"], name)
                self.assertTrue((dest/"COPYING").is_file())
                if name == SCALE:
                    self.assertEqual(metadata["X-KWin-Exclusive-Category"], "toplevel-open-close-animation")
                    self.assertTrue((dest/"contents/shaders/unlock.frag").is_file())
                    self.assertTrue((dest/"contents/shaders/login.frag").is_file())
                entries = ET.parse(dest/"contents/config/main.xml").findall(".//{*}entry")
                self.assertEqual(len(entries), count)
                for entry in entries:
                    if name == SCALE and entry.get("name") in {"UnlockDuration", "LoginDuration"}:
                        # Managed by the reversible login and lock profile.
                        self.assertEqual(entry.find("{*}default").text, "0")
                        self.assertNotIn(("kwinrc","Effect-"+name,entry.get("name")), profile)
                        continue
                    self.assertEqual(entry.find("{*}default").text,
                                     profile["kwinrc","Effect-"+name,entry.get("name")])

    @unittest.skipUnless(shutil.which("node"), "requires Node for the KWin JS fixture")
    def test_dock_clearance(self):
        subprocess.run(["node", Path(__file__).with_name("test_dock.cjs")], check=True)

    @unittest.skipUnless(shutil.which("node"), "requires Node for the KWin JS fixture")
    def test_popup_anchors(self):
        subprocess.run(["node", Path(__file__).with_name("test_popup.cjs")], check=True)

    @unittest.skipUnless(Path("/usr/lib/qt6/bin/qmltestrunner").exists() and
                         Path("/usr/lib/qt6/qml/org/kde/plasma/core").exists(),
                         "requires Qt Quick Test and Plasma 6")
    def test_panel_popup_bindings(self):
        # Exercise Plasma's own AppletPopup with no connection to the desktop.
        with tempfile.TemporaryDirectory() as work:
            env = dict(os.environ, HOME=work, XDG_RUNTIME_DIR=work,
                       XDG_CONFIG_HOME=work+"/config", XDG_DATA_HOME=work+"/share",
                       XDG_CACHE_HOME=work+"/cache", QT_QPA_PLATFORM="offscreen",
                       QT_QUICK_BACKEND="software", QT_NO_XDG_DESKTOP_PORTAL="1",
                       DBUS_SESSION_BUS_ADDRESS="unix:path="+work+"/no-bus")
            run = subprocess.run(["/usr/lib/qt6/bin/qmltestrunner", "-input",
                                  Path(__file__).with_name("tst_panel_popup.qml")],
                                 env=env, text=True, capture_output=True, timeout=15)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    @unittest.skipUnless(shutil.which("node"), "requires Node for the KWin JS fixture")
    def test_scale(self):
        subprocess.run(["node", Path(__file__).with_name("test_scale.cjs")], check=True)

    def test_installed_module(self):
        # The installed profile switcher has no asset directories next to it.
        with tempfile.TemporaryDirectory() as work:
            path = Path(work)/"__init__.py"
            shutil.copyfile(Path(__file__).with_name("__init__.py"), path)
            spec = importlib.util.spec_from_file_location("worker_motion", path)
            mod = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(mod)
            with patch.object(mod, "_call", return_value=""):
                for effect in (SCALE, MINIMIZE, LAUNCHER):
                    self.assertIn(effect, mod.CUSTOM)
                    self.assertFalse(mod._configured(effect))

    def test_scale_fallback(self):
        for failure in ("unknown", "rejected", "dbus"):
            with self.subTest(failure=failure):
                live = {"scale"}
                known = set(EFFECTS)
                if failure == "unknown":
                    known.remove(SCALE)
                available = False

                def fake(method, *args):
                    if method == "listOfEffects":
                        return " ".join(known)
                    if method == "loadedEffects":
                        return " ".join(live)
                    name = args[0]
                    if method == "unloadEffect":
                        live.remove(name)
                    elif method == "loadEffect":
                        self.assertIn(name, known)
                        if name == SCALE and not available:
                            if failure == "dbus":
                                raise subprocess.CalledProcessError(1, ["loadEffect"])
                            return "false"
                        live.add(name)
                        self.assertFalse({"scale", SCALE} <= live)
                        return "true"
                    elif method == "isEffectLoaded":
                        return str(name in live).lower()
                    elif method != "reconfigureEffect":
                        self.fail(method)

                with patch(__package__+"._configured", EFFECTS.get), patch(__package__+"._effect", fake), \
                        patch("time.sleep"):
                    with self.assertWarnsRegex(RuntimeWarning, "using KWin scale"):
                        refresh()
                    self.assertEqual(live & {"scale", SCALE}, {"scale"})
                    known.add(SCALE)
                    available = True
                    refresh()
                    refresh(reload_custom=True)
                    self.assertEqual(live & {"scale", SCALE}, {SCALE})

    def test_restore(self):
        initial = {**EFFECTS, "glide":True, "scale":False, "squash":True,
                   SCALE:False, MINIMIZE:False, LAUNCHER:False}
        live = {k for k,v in initial.items() if v}
        configured = dict(EFFECTS)

        def fake(name, *args):
            if name == "listOfEffects":
                return " ".join(EFFECTS)
            if name == "loadedEffects":
                return " ".join(live)
            if name == "unloadEffect":
                live.remove(args[0])
            elif name == "loadEffect":
                live.add(args[0])
                return "true"
            elif name == "reconfigureEffect":
                self.assertIn(args[0],live)
            else:
                self.fail(name)

        with patch(__package__+"._configured", configured.get), patch(__package__+"._effect", fake), patch("time.sleep"):
            refresh()
            refresh(reload_custom=True)
            self.assertEqual(live, {k for k,v in EFFECTS.items() if v})
            configured.update(initial)
            refresh()
            self.assertEqual(live, {k for k,v in initial.items() if v})
