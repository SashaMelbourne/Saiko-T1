"""Per-output panel material tests. No running Plasma session is required."""
from contextlib import redirect_stdout
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import accent
import panel_material


THEMES = [json.loads((root / "tokens.json").read_text()) for root in (HERE, HERE / "light")]


class ScreenMaterial(unittest.TestCase):
    @patch("dbus.SessionBus")
    def test_explicit_profile_for_desktop_service(self, session):
        shell = session.return_value.get_object.return_value
        with (tempfile.TemporaryDirectory() as work, patch.object(accent, "DATA", Path(work)),
              patch.dict(os.environ, XDG_DATA_DIRS=work), patch.object(accent, "SCHEME", "SaikoT1Dark")):
            pair = Path(work)/"wallpapers/Pair"
            live = Path(work)/"plasma/wallpapers/org.saiko.test"
            default = Path(work)/"plasma/desktoptheme"/THEMES[1]["shell"]/"plasmarc"
            default.parent.mkdir(parents=True)
            default.write_text("[Wallpaper]\ndefaultWallpaperTheme=Pair\n")
            for package in (pair, live):
                for directory in ("images", "images_dark"):
                    image = package/"contents"/directory/"3840x2160.png"
                    image.parent.mkdir(parents=True)
                    image.touch()
            for plugin, settings in (("org.kde.image", {"Image": pair.as_uri()}),
                                     ("org.kde.image", {"Image": "Pair"}),
                                     ("org.kde.image", {"ImageDefault": pair.as_uri()}),
                                     ("org.saiko.test", {})):
                shell.wallpaper.return_value = dict(settings, wallpaperPlugin=plugin)
                for light, directory in ((True, "images"), (False, "images_dark")):
                    self.assertEqual(accent.wallpaper(light=light).parent.name, directory)
            shell.wallpaper.return_value = {"wallpaperPlugin": "org.kde.image"}
            self.assertEqual(accent.wallpaper(light=True), pair/"contents/images/3840x2160.png")
            self.assertEqual(accent.SCHEME, "SaikoT1Dark")

    def test_preview_never_applies_or_reads_session(self):
        with (tempfile.TemporaryDirectory() as work, redirect_stdout(io.StringIO()) as output,
              patch.dict(os.environ, XDG_RUNTIME_DIR=work), patch.object(accent, "kread") as read,
              patch.object(accent, "sync") as sync, patch.object(accent, "sync_gtk") as gtk,
              patch.object(accent, "sync_blur") as blur):
            image = Path(work)/"wallpaper.png"
            Image.new("RGB", (192, 108), "blue").save(image)
            with patch.object(sys, "argv", ["accent.py", "--auto", "--preview", str(image)]):
                accent.main()
            for method in (read, sync, gtk, blur):
                method.assert_not_called()
            self.assertIn("blurSaturation=", output.getvalue())
            self.assertEqual(list(Path(work).iterdir()), [image])

    def test_secondary_changes_only_recompute_affected_crops(self):
        for variant, theme in zip(("Dark", "Light"), THEMES):
            with self.subTest(variant=variant), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                scheme = "SaikoT1" + variant
                settings = {("General", "ColorScheme"): scheme, ("Theme", "name"): theme["shell"],
                            ("Icons", "Theme"): theme["icons"]}
                first, second = root/"a.png", root/"b.png"
                frame = Image.new("RGB", (640, 360), "black")
                frame.paste("white", (200, 0, 440, 360))
                frame.save(first)
                Image.new("RGB", frame.size, "black").save(second)
                wide, tall = (1920, 1080), (1080, 1920)
                sources = {0: (first, wide), 1: (first, tall), 2: (second, wide), 4: (second, tall)}
                material = root/"saiko-t1-material.json"
                with (patch.dict(os.environ, XDG_RUNTIME_DIR=work), redirect_stdout(io.StringIO()),
                      patch.object(sys, "argv", ["accent.py", "--auto"]),
                      patch.multiple(accent, SCHEME=scheme, TOKENS=theme, DATA=root, CONFIG=root),
                      patch.object(accent, "kread", side_effect=lambda _, g, k: settings[g, k]),
                      patch.object(accent, "panel_wallpapers", return_value=sources),
                      patch.object(accent, "open_wallpaper", wraps=accent.open_wallpaper) as loader,
                      patch.object(accent, "sync") as sync):
                    accent.main()
                    accent.main()
                    self.assertEqual(loader.call_count, 2)
                    self.assertEqual(sync.call_count, 1)
                    before = json.loads(material.read_text())[scheme]
                    self.assertEqual(before["1"], panel_material.levels(frame, theme, tall))
                    self.assertNotEqual(before["1"]["top:left"], before["top:left"])

                    # Preserve the timestamp to exercise atomic replacements.
                    replacement = root/"new.png"
                    Image.new("RGB", frame.size, "white").save(replacement)
                    os.utime(replacement, ns=(0, second.stat().st_mtime_ns))
                    replacement.replace(second)
                    loader.reset_mock()
                    accent.main()
                    loader.assert_called_once_with(second)
                    after = json.loads(material.read_text())[scheme]
                    self.assertNotEqual(after["4"], before["4"])
                    self.assertEqual(after["1"], before["1"])
                    del sources[4]
                    accent.main()
                    self.assertNotIn("4", json.loads(material.read_text())[scheme])
                    loader.assert_called_once_with(second)
                    self.assertEqual(sync.call_count, 1)

                    material.unlink()
                    accent.main()
                    self.assertTrue(material.is_file())
                    self.assertEqual(sync.call_count, 2)
                    settings["Icons", "Theme"] = accent.GLASS
                    accent.main()
                    self.assertEqual(sync.call_count, 3)

    def test_portrait_crop(self):
        image = Image.new("RGB", (192, 108), "black")
        image.paste("white", (64, 0, 128, 108))
        for theme in THEMES:
            wide = panel_material.levels(image, theme, (1920, 1080))
            portrait = panel_material.levels(image, theme, (1080, 1920))
            self.assertNotEqual(wide["top:left"], portrait["top:left"])
            self.assertEqual(portrait["top:left"], portrait["top:center"])
            self.assertEqual(portrait["top:right"], portrait["top:center"])

    def test_shared_missing_and_distinct_wallpapers(self):
        size = (1920, 1080)
        with tempfile.TemporaryDirectory() as work:
            secondary = Path(work) / "other.png"
            Image.new("RGB", (64, 36), "white").save(secondary)
            sources = {0: ("wall", size), 1: ("wall", size), 2: (secondary, size),
                       3: (secondary, size), 4: (None, size)}
            for theme in THEMES:
                loader = Mock(side_effect=Image.open)
                levels = panel_material.levels(Image.new("RGB", (64, 36), "black"), theme)
                primary = levels.copy()
                levels.update(panel_material.extra_levels(sources, theme, levels, loader))
                loader.assert_called_once_with(secondary)
                restored = json.loads(json.dumps(levels))
                self.assertEqual(restored["1"], primary)
                self.assertEqual(restored["2"], restored["3"])
                self.assertNotEqual(restored["2"]["top:left"], primary["top:left"])
                self.assertEqual(restored["4"], {})

    @patch("dbus.SessionBus")
    @patch.object(accent, "wallpaper")
    def test_plasma_indices_and_sizes(self, resolve, session):
        shell = session.return_value.get_object.return_value
        shell.evaluateScript.return_value = "[[0,1920,1080],[2,800,1024],[-1,0,0]]"
        resolve.side_effect = lambda i, screen: f"wall-{i}"
        self.assertEqual(accent.panel_wallpapers(), {
            0: ("wall-0", (1920, 1080)), 2: ("wall-2", (800, 1024))})
        shell.evaluateScript.return_value = ""
        self.assertEqual(accent.panel_wallpapers(), {0: ("wall-0", None)})


if __name__ == "__main__":
    unittest.main()
