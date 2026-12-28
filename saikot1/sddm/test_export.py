"""Local export checks, no session or active display manager required."""
from pathlib import Path
import importlib.util
import json
import shutil
import tarfile
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("saikot1_login", Path(__file__).with_name("export.py"))
bundle = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bundle)


class LoginTests(unittest.TestCase):
    def setUp(self):
        td = tempfile.TemporaryDirectory()
        self.addCleanup(td.cleanup)
        self.root = Path(td.name)
        self.photo = self.root/"локальный фон #1.png"
        self.photo.write_bytes(b"isolated fixture")

    def build(self, label):
        return bundle.export(self.root/label, light=self.photo, dark=self.photo, software=True, motion=0)

    def test_isolated_export(self):
        out = self.build("one")
        for palette in ("Light", "Dark"):
            photo = out/"plasma-login"/(palette+".png")
            self.assertEqual(self.photo.read_bytes(), photo.read_bytes())
            folder = out/"sddm"/("saiko-t1-" + palette.lower())
            self.assertIn("QtVersion=6", (folder/"metadata.desktop").read_text())
            self.assertIn(f"Name=Saiko T1 {palette}\n", (folder/"metadata.desktop").read_text())
            self.assertIn("Motion=0", (folder/"theme.conf").read_text())
            self.assertIn("shaderReady = false", (folder/"Features.js").read_text())
            self.assertTrue((folder/"GlassClock.qml").is_file())
            self.assertFalse((folder/"clock.frag.qsb").exists())
            self.assertNotIn(str(self.root), (folder/"theme.conf").read_text())
            with tarfile.open(out/"sddm"/f"Saiko-T1-SDDM-{palette}.tar.gz") as archive:
                self.assertIn(folder.name+"/metadata.desktop", archive.getnames())
                self.assertEqual(archive.extractfile(folder.name+"/LoginGlyph.qml").read(),
                                 (bundle.HERE/"theme/LoginGlyph.qml").read_bytes())
                self.assertTrue(all(x.name.split("/")[0] == folder.name and not x.issym()
                                    and ".." not in x.name.split("/") for x in archive))

    @unittest.skipUnless(any(shutil.which(x) for x in ("qsb6", "/usr/lib/qt6/bin/qsb", "qsb")),
                         "requires Qt Shader Tools")
    def test_optical_clock_in_each_theme(self):
        out = bundle.export(self.root/"glass", light=self.photo, dark=self.photo, defaults=True)
        self.assertTrue(json.loads((out/"manifest.json").read_text())["shaders"])
        for variant in ("light", "dark"):
            name = "saiko-t1-" + variant
            with tarfile.open(out/"sddm"/f"Saiko-T1-SDDM-{variant.title()}.tar.gz") as archive:
                for asset in ("GlassClock.qml", "ClockDate.qml", "Inter-Regular.ttf",
                              "Inter-SemiBold.ttf", "LICENSE.Inter"):
                    self.assertEqual(archive.extractfile(name+"/"+asset).read(),
                                     (bundle.GLASS/asset).read_bytes())
                for shader in ("clock", "crystal", "form"):
                    self.assertGreater(archive.getmember(name+"/"+shader+".frag.qsb").size, 0)
                self.assertGreater(archive.getmember(name+"/glass.vert.qsb").size, 0)
                self.assertIn(b"shaderReady = true", archive.extractfile(name+"/Features.js").read())

    def test_repeatable(self):
        a, b = self.build("a"), self.build("b")
        for artifact in (a/"sddm").glob("*.tar.gz"):
            self.assertEqual(artifact.read_bytes(), (b/"sddm"/artifact.name).read_bytes())

    def test_public_material_snapshot(self):
        prefs = self.root/"desktop.json"
        prefs.write_text(json.dumps(dict(glass=93, opticalGlass=False, glassDepth=41,
                                         refraction=21, glassBlur=82, reflections=12, glint=False,
                                         motion=70, windowSaturation=157, privacy=False, account="private-profile")))
        with patch.object(bundle.engine, "PREFS", prefs):
            out = bundle.export(self.root/"snapshot", light=self.photo, dark=self.photo, software=True)
        expected = dict(Glass=93, OpticalGlass=False, GlassDepth=41, Refraction=21,
                        GlassBlur=82, Reflections=12, Glint=False, Motion=70, WindowSaturation=157)
        self.assertEqual(json.loads((out/"manifest.json").read_text())["material"], expected)
        for folder in (out/"sddm").glob("*/theme.conf"):
            lines = folder.read_text().splitlines()
            for key, value in expected.items():
                self.assertEqual(lines.count(f"{key}={str(value).lower()}"), 1)
            self.assertNotIn("private-profile", folder.read_text())
            self.assertNotIn("privacy", folder.read_text().lower())
            self.assertTrue((folder.parent/"FormGlass.qml").is_file())
            self.assertFalse((folder.parent/"form.frag.qsb").exists())

    def test_invalid_values_and_overrides(self):
        prefs = self.root/"desktop.json"
        prefs.write_text(json.dumps(dict(glass=900, opticalGlass="true", glassDepth=False,
                                         reflections="1\nbackground=file://private", refraction=15, motion=0)))
        with patch.object(bundle.engine, "PREFS", prefs):
            default = bundle.material(defaults=True)
            self.assertEqual(bundle.material(), {**default, "Refraction":15, "Motion":0})
            self.assertEqual(bundle.material(motion=40)["Motion"], 40)
            with self.assertRaises(ValueError):
                bundle.material(motion=True)
            prefs.write_text("invalid json")
            self.assertEqual(bundle.material(), default)

    def test_existing_folder(self):
        self.build("done")
        with self.assertRaises(FileExistsError):
            self.build("done")

    def test_bad_image(self):
        out = self.root/"bad"
        with self.assertRaises(ValueError):
            bundle.export(out, light=self.root/"invalid.html", software=True)
        self.assertFalse(out.exists())

    @unittest.skipUnless(shutil.which("rsvg-convert"), "needs librsvg")
    def test_original_backgrounds(self):
        out = bundle.export(self.root/"original", software=True)
        for label in ("Light", "Dark"):
            with (out/"plasma-login"/(label + ".png")).open("rb") as file:
                self.assertEqual(file.read(8), b"\x89PNG\r\n\x1a\n")


if __name__ == "__main__":
    unittest.main()
