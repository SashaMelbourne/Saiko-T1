"""Run via python3 -B saikot1/surfaces/test_surfaces.py without a live desktop."""
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import surfaces as ui


@unittest.skipUnless(shutil.which("kwriteconfig6") and shutil.which("kreadconfig6"), "KConfig 6 required")
class SurfaceTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        base = Path(work.name) / "Saiko T1 test"
        self.data = base/"data"
        self.config = base/"config"
        self.config.mkdir(parents=True)
        self.settings = self.config/"saiko-t1"
        self.file = base/"Лето #1.png"
        self.file.touch()
        self.calls = self.enterContext(patch.object(ui, "_call"))
        self.available = ui.install(self.data, self.config)

    def sync(self, **kw):
        return ui.sync(self.data, self.config, **kw)

    def read(self, key):
        return ui._read(self.config, key)

    def test_lock_uses_login_glyphs(self):
        source = (ui.HERE.parent / "sddm/theme/LoginGlyph.qml").read_bytes()
        for root in (self.data/"saiko-t1/surfaces/glass",
                     self.data/"plasma/wallpapers"/ui.GLASS):
            folder = root/"contents/ui"
            self.assertEqual((folder/"LoginGlyph.qml").read_bytes(), source)
            self.assertIn("component SessionMark: LoginGlyph", (folder/"LockLayout.qml").read_text())

    def test_roundtrip(self):
        ui._write(self.config, "switcher", "custom")
        ui._write(self.config, "wall", "org.kde.slideshow")
        ui._write(self.config, "media", "false")
        before = {k:self.read(k) for k in ui.KEYS}
        for wallpaper in (self.file.as_uri(), self.file):
            state = self.sync(wallpaper=wallpaper)
            self.assertTrue(state["switcher"])
            self.assertEqual(self.read("switcher"), ui.SWITCHER)
            self.assertEqual(self.read("wall"), ui.GLASS)
            self.assertEqual(self.read("scene"), self.file.as_uri())
            self.assertTrue(state["splash"])
            self.assertIn(self.file.as_uri(), (self.settings/"glass.ini").read_text())
            self.assertEqual(self.read("media"), "false")
            self.assertEqual(self.read("clock"), "true")
            self.assertEqual(self.read("idle"), "false")
        self.sync(enabled=False)
        self.sync(enabled=False)
        self.assertEqual({k:self.read(k) for k in ui.KEYS}, before)
        self.assertFalse((self.settings/"surfaces.json").exists())
        self.assertFalse((self.settings/"glass.ini").exists())
        self.assertFalse((self.config/ui.DROPIN).exists())
        self.calls.assert_not_called()

    def test_manual_changes_survive(self):
        self.sync(wallpaper=self.file)
        ui._write(self.config, "switcher", "user-edit")
        ui._write(self.config, "scene", "file:///new.jpg")
        status = self.sync(wallpaper=self.file)
        self.assertFalse(status["switcher"])
        self.assertTrue(json.loads((self.settings/"surfaces.json").read_text())["scene"]["manual"])
        self.sync(enabled=False)
        self.assertEqual(self.read("scene"), "file:///new.jpg")
        self.assertEqual(self.read("switcher"), "user-edit")

    def test_unlock_uses_saikot1_wallpaper_and_respects_motion(self):
        for motion, ms in [(100, "420"), (0, None), (150, "630")]:
            self.sync(wallpaper=self.file, motion=motion)
            self.assertEqual(self.read("unlockDuration"), ms)
        ui._write(self.config, "wall", "org.kde.slideshow")
        self.sync(wallpaper=self.file)
        self.assertIsNone(self.read("unlockDuration"))

    def test_disabled_settings_and_urls(self):
        for url in ("smb://host/share/photo.jpg", "file://host/a.png", "https://example.org/a.png", "file:///missing.jpg"):
            self.assertIsNone(ui._image(url))
        self.sync(wallpaper=self.file)
        self.sync(switcher=False, lockScreen=False, osd=False)
        self.assertTrue(all(self.read(k) is None for k in ui.KEYS))
        if self.available["osd"]:
            self.assertIn("Enabled=false", (self.settings/"osd.ini").read_text())

    def test_missing_native_osd_does_not_break_other_components(self):
        isolated = self.data/"no-native"
        with patch.object(ui, "_native", return_value=None):
            self.assertFalse(ui.install(isolated, self.config)["osd"])
        self.assertEqual(ui.sync(isolated, self.config), {"lockScreen":True, "switcher":True, "osd":False, "splash":False})
        self.assertFalse((self.config/ui.DROPIN).exists())

    def test_motion_and_independent_surfaces(self):
        state = self.sync(wallpaper=self.file, motion=0)
        settings = self.settings/"glass.ini"
        self.assertTrue(state["splash"])
        self.assertIn("Motion=0", settings.read_text())
        self.assertEqual(self.read("motion"), "0")
        self.sync(lockScreen=False, wallpaper=self.file, motion=120)
        self.assertIn("Motion=120", settings.read_text())
        self.assertIsNone(self.read("wall"))
        self.assertIsNone(self.read("motion"))
        self.sync(splash=False, wallpaper=self.file)
        self.assertIn("Enabled=false", settings.read_text())
        self.assertEqual(self.read("wall"), ui.GLASS)
        self.assertEqual(self.read("motion"), "100")

    def test_splash_continues_only_a_published_login_wallpaper(self):
        path = self.settings/"glass.ini"
        for published, splash in ((True, True), (False, True), (True, False)):
            self.sync(wallpaper=self.file, login_wallpaper=published, splash=splash)
            self.assertIn("LoginWallpaper=" + str(published and splash).lower(), path.read_text())
        self.sync(login_wallpaper=True)
        self.assertIn("LoginWallpaper=false", path.read_text())

    def test_join_clock_respects_disabled_motion_and_independent_lock(self):
        path = self.settings/"glass.ini"
        for motion, published, expected in ((100, True, True), (0, True, False), (100, False, False)):
            self.sync(wallpaper=self.file, join_clock=True, motion=motion,
                      login_wallpaper=published, lockScreen=False, material=dict(glassDepth=47))
            self.assertIn("JoinClock=" + str(expected).lower(), path.read_text())
            self.assertEqual(self.read("loginDuration"), "760" if expected else None)
            self.assertEqual("glassDepth=47" in path.read_text(), expected)

    def test_clock_material_is_independent_of_splash(self):
        path = self.settings/"glass.ini"
        material = dict(glass=116, opticalGlass=False, glassDepth=25, refraction=74,
                        glassBlur=0, reflections=100, shortcuts=True, mode="focus")
        self.sync(splash=False, wallpaper=self.file, material=material)
        self.assertIn("Enabled=false", path.read_text())
        self.assertEqual(path.read_text().split("[Clock]\n")[1],
                         "opticalGlass=0\nglass=116\nglassDepth=25\nrefraction=74\nglassBlur=0\nreflections=100\n")
        material.update(opticalGlass=True, glass=-1, refraction=True, reflections="\n[Injected]")
        self.sync(splash=False, wallpaper=self.file, material=material)
        self.assertEqual(path.read_text().split("[Clock]\n")[1], "opticalGlass=1\nglassDepth=25\nglassBlur=0\n")
        self.sync(lockScreen=False, wallpaper=self.file, material=material)
        self.assertNotIn("[Clock]", path.read_text())
        self.sync(enabled=False)
        self.assertFalse(path.exists())

    def test_clock_resources_match_login_and_studio(self):
        folder = self.data/"plasma/wallpapers"/ui.GLASS/"contents/ui"
        for name in ("LoginBackdrop.qml", "ClockDate.qml", "GlassClock.qml", "Inter-Regular.ttf",
                     "Inter-SemiBold.ttf", "LICENSE.Inter", "clock.frag"):
            self.assertEqual((folder/name).read_bytes(), (ui.HERE/"glass/contents/ui"/name).read_bytes())

    def test_shader_and_software_path(self):
        folder = self.data/"plasma/wallpapers"/ui.GLASS/"contents/ui"
        self.assertTrue((folder/"GlassClock.qml").is_file())
        if self.available["shader"]:
            self.assertTrue((folder/"glass.vert.qsb").is_file())
            self.assertTrue((folder/"crystal.frag.qsb").is_file())
            self.assertTrue((folder/"lens.frag.qsb").is_file())
            self.assertTrue((folder/"clock.frag.qsb").is_file())
            self.assertIn("shaderReady = true", (folder/"Features.js").read_text())
        fallback = self.data/"software"
        with patch.object(shutil, "which", return_value=None):
            self.assertFalse(ui.install(fallback, self.config)["shader"])
        folder = fallback/"plasma/wallpapers"/ui.GLASS/"contents/ui"
        self.assertIn("shaderReady = false", (folder/"Features.js").read_text())
        self.assertFalse((folder/"crystal.frag.qsb").exists())
        self.assertFalse((folder/"clock.frag.qsb").exists())
        self.assertFalse((folder/"glass.vert.qsb").exists())

    def test_clock_glint(self):
        for level in (0, 105, 160):
            self.assertEqual(ui._clock_material({"windowSaturation": level}), f"\n[Clock]\nwindowSaturation={level}\n")
        for invalid in (-1, 161, True, "100"):
            self.assertEqual(ui._clock_material({"windowSaturation": invalid}), "")
        self.assertEqual(ui._clock_material({"glint": False}), "\n[Clock]\nglint=0\n")
        self.assertEqual(ui._clock_material({"glint": True}), "\n[Clock]\nglint=1\n")
        self.assertEqual(ui._clock_material({"glint": "true"}), "")

    def test_incomplete_clock_build_keeps_previous_shaders(self):
        folder = self.data/"plasma/wallpapers"/ui.GLASS/"contents/ui"
        before = {p.name:p.read_bytes() for p in folder.glob("*.qsb")}
        def partial_compile(args, **kwargs):
            if args[-1].name == "clock.frag":
                raise OSError("clock unavailable")
            args[-2].write_bytes(b"partial")
        with patch.object(shutil, "which", return_value="qsb"), patch.object(ui.subprocess, "run", partial_compile):
            self.assertFalse(ui._install_glass(ui.HERE, self.data))
        self.assertIn("shaderReady = false", (folder/"Features.js").read_text())
        self.assertEqual(before, {p.name:p.read_bytes() for p in folder.glob("*.qsb")})

    def test_existing_dropin(self):
        dest = self.config/ui.DROPIN
        dest.parent.mkdir(parents=True)
        dest.write_text("# belongs to someone else")
        self.assertFalse(self.sync()["osd"])
        self.sync(enabled=False)
        self.assertEqual(dest.read_text(), "# belongs to someone else")

    def test_native_paths(self):
        if not self.available["osd"]:
            self.skipTest("Plasma Shell OSD module unavailable")
        self.assertTrue(self.sync()["osd"])
        folder = self.data/"saiko-t1/surfaces/qml"/ui.MODULE
        self.assertTrue((folder/"libplasmashell_osd.so").samefile(ui._native()/"libplasmashell_osd.so"))
        source = (folder/"Osd.qml").read_text()
        self.assertIn((self.settings/"osd.ini").as_uri(), source)
        self.assertIn((ui._native()/"OsdItem.qml").as_uri(), source)
        self.assertIn("QML_IMPORT_PATH", (self.config/ui.DROPIN).read_text())


if __name__ == "__main__":
    unittest.main()
