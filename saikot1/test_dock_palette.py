"""Dock ink transitions in a temporary profile, with no Plasma or network access."""
from contextlib import redirect_stdout
import io
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image, ImageChops, ImageStat

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import accent
import icon_accent
import panel_material


def menu_ink(source, rendered):
    """Measure the pigment inside the original, unscaled mark."""
    r, g, _, a = source.convert("RGBA").split()
    mask = ImageChops.multiply(ImageChops.subtract(g, r).point(lambda n: 255 * (n > 30)),
                               a.point(lambda n: 255 * (n > 240)))
    return ImageStat.Stat(rendered, mask).median[:3]


class DockPalette(unittest.TestCase):
    def test_graphite_mask(self):
        image = Image.new("RGBA", (6, 1))
        samples = [(64, 64, 64, 255), (226, 226, 226, 255), (0, 0, 0, 110),
                   (65, 65, 65, 20), (12, 72, 131, 255), (177, 64, 38, 255)]
        image.putdata(samples)
        painted = icon_accent.graphite_surface(image, None, (70, 163, 247))
        # 18% of the approved Northstar offset on a solid graphite pixel.
        self.assertEqual(painted.getpixel((0, 0)), (57, 73, 88, 255))
        for x, pixel in enumerate(samples[1:], 1):
            self.assertEqual(painted.getpixel((x, 0)), pixel)

    def test_graphite_registration(self):
        for name in ("Saiko-T1-Light", accent.GLASS):
            self.assertFalse(any(isinstance(t, icon_accent.GraphiteInk)
                                 for _,t in icon_accent.targets(HERE.parent/name)))
        source = HERE.parent/"Saiko-T1-Dark"
        targets = list(icon_accent.targets(source))
        self.assertEqual(len(targets), len(dict(targets)))
        for n in ("apps/claude", "apps/Alacritty", "apps/deepseek", "places/folder",
                  "places/user-trash", "devices/audio-speakers", "categories/applications-settings",
                  "mimetypes/application-x-cd-image"):
            path = source/"64x64"/(n+".png")
            part = dict(targets)[path]
            self.assertIsInstance(part, icon_accent.GraphiteInk)
            data = icon_accent.raster(path.read_bytes(), part, (247,119,43), part.digest)
            with Image.open(path) as a, Image.open(io.BytesIO(data)) as b:
                self.assertEqual(a.getchannel("A").tobytes(), b.getchannel("A").tobytes())
                self.assertTrue(ImageChops.difference(a,b).getbbox(alpha_only=False))
                if not part.detail:
                    for before, after in zip(a.get_flattened_data(), b.get_flattened_data()):
                        if max(before[:3])-min(before[:3]) >= 28 or max(before[:3]) >= 189:
                            self.assertEqual(before, after)

    def test_wallpaper_burst_keeps_last_choice(self):
        names = ["02-Orange", "05-Blue", "04-Turquoise", "02-Orange", "01-Silver"]
        paths = [HERE.parent/"wallpapers/Still/Dark"/(name+".png") for name in names]
        settings = {("General", "ColorScheme"): accent.SCHEME, ("Theme", "name"): accent.TOKENS["shell"],
                    ("Icons", "Theme"): accent.GLASS}
        with (tempfile.TemporaryDirectory() as work, patch.dict(os.environ, XDG_RUNTIME_DIR=work),
              patch.object(sys, "argv", ["accent.py", "--auto"]),
              patch.object(accent, "kread", side_effect=lambda _, group, key: settings[group, key]),
              patch.object(accent, "panel_wallpapers", side_effect=[
                  {0: (path, None)} for path in [*paths, paths[-1], paths[-1]]]),
              patch.object(accent, "gtk_stamp", return_value=[]),
              patch.object(accent, "sync") as sync, patch.object(accent.time, "sleep"),
              redirect_stdout(io.StringIO())):
            accent.main()
            cached = json.loads((Path(work)/"saiko-t1-accent.json").read_text())
            self.assertEqual(cached[1], str(paths[-1]))
            self.assertEqual(sync.call_count, 2)
            self.assertIsNone(sync.call_args.args[1])

    def test_parallel_matches_serial(self):
        source = HERE.parent/accent.GLASS
        with tempfile.TemporaryDirectory() as work:
            pack = Path(work)
            icons = [p.relative_to(source) for p, _ in icon_accent.targets(source)
                     if p.parts[-3] in ("32x32", "48x48")]
            self.assertGreaterEqual(len(icons), 128)
            files = [*icons, Path("symbolic/ui-48/system-file-manager.svg")]
            for name in [*files, Path("index.theme"), Path("saikot1-palette.json")]:
                (pack/name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source/name, pack/name)
            def snapshot():
                return [(pack/name).read_bytes() for name in files]
            masters = snapshot()
            color = (226, 85, 24)
            count = icon_accent.apply(pack, color)
            expected = snapshot()
            self.assertNotEqual(expected[-1], masters[-1])
            self.assertEqual(icon_accent.apply(pack, None), count)
            self.assertEqual(snapshot(), masters)
            shutil.rmtree(pack/".saikot1-originals")
            self.assertEqual(icon_accent.apply(pack, color, parallel=True), count)
            self.assertEqual(snapshot(), expected)
            self.assertEqual(icon_accent.apply(pack, color, parallel=True), 0)
            self.assertEqual(icon_accent.apply(pack, None), count)
            self.assertEqual(snapshot(), masters)

    def test_cachy_preserves_silhouette(self):
        for config in ("tokens.json", "light/tokens.json"):
            tokens = json.loads((HERE / config).read_text())
            root = HERE.parent / tokens["icons"]
            hue, palette = accent.wallpaper_palette(Image.new("RGB", (4, 4), "#e6ff00"), tokens)
            inks = accent.icon_inks(palette, hue, tokens)
            sizes = set()
            for path, part in icon_accent.targets(root):
                if path.name != "cachyos.png":
                    continue
                pigment = icon_accent.icon_paint(path, *inks)
                self.assertEqual(pigment, palette["icon"])
                data = icon_accent.raster(path.read_bytes(), part, pigment, part[1])
                with Image.open(path) as raw, Image.open(io.BytesIO(data)) as rendered:
                    sizes.add(raw.width)
                    self.assertEqual(rendered.size, raw.size)
                    self.assertEqual(raw.getchannel("A").tobytes(), rendered.getchannel("A").tobytes(), path)
            self.assertTrue({16, 22, 32, 48, 64}.issubset(sizes))

    def test_application_refresh(self):
        with (tempfile.TemporaryDirectory() as work, redirect_stdout(io.StringIO()),
              patch.object(icon_accent, "apply", side_effect=[100, 0]),
              patch("shutil.which", return_value=True),
              patch("subprocess.run") as run):
            pack = Path(work)
            (pack / "saikot1-palette.json").write_text("{}")
            icon_accent.sync(pack, (0, 101, 95))
            icon_accent.sync(pack, (0, 101, 95))
        jobs = [cmd.args[0] for cmd in run.call_args_list]
        self.assertEqual([cmd[0] for cmd in jobs], ["dbus-send", "dbus-send", "qdbus6", "kbuildsycoca6"])
        self.assertEqual([cmd[-1] for cmd in jobs[:2]], ["int32:0", "int32:4"])
        self.assertEqual(jobs[-1], ["kbuildsycoca6", "--noincremental"])

    def test_light_dock_transmission(self):
        light = json.loads((HERE / "light/tokens.json").read_text())
        for color, expected in (("black", -15), ("white", -21), ("#318bdd", -21)):
            levels = panel_material.levels(Image.new("RGB", (64, 36), color), light)
            for section in ("left", "center", "right"):
                self.assertEqual(levels["bottom:" + section], expected)

    def test_automatic_palette(self):
        for theme in ("Dark", "Light"):
            with self.subTest(theme=theme), tempfile.TemporaryDirectory() as work:
                self.exercise(Path(work), theme)

    def exercise(self, root, theme):
        tokens = json.loads((HERE / ("light" if theme == "Light" else "") / "tokens.json").read_text())
        scheme = "SaikoT1" + theme
        source = HERE.parent / tokens["icons"]
        pack = root / "icons" / tokens["icons"]
        apps = pack / "48x48/apps"
        apps.mkdir(parents=True)
        for f in ("index.theme", "saikot1-palette.json"):
            shutil.copyfile(source / f, pack / f)
        originals = source / "48x48/apps"
        protected = {"firefox.png", "spotify-launcher.png", "org.telegram.desktop.png", "code.png"}
        protected.update(p.name for p in originals.glob("steam_icon_*.png") if not p.is_symlink())
        self.assertTrue(any(name.startswith("steam_icon_") for name in protected))
        buttons = {k + ".png" for k in json.loads((HERE / "launchers.json").read_text())}
        for name in protected | buttons | {"org.kde.dolphin.png"}:
            shutil.copyfile(originals / name, apps / name)
        (root / "color-schemes").mkdir()
        for f in (root / "kdeglobals", root / "color-schemes" / (scheme + ".colors")):
            shutil.copyfile(HERE.parent / (scheme + ".colors"), f)
        neutral, warm, cool = root / "neutral.png", root / "warm.png", root / "cool.png"
        Image.new("RGB", (64, 36), "#868686").save(neutral)
        Image.new("RGB", (64, 36), "#ec6412").save(warm)
        Image.new("RGB", (64, 36), "#256eed").save(cool)
        settings = {("General", "ColorScheme"): scheme, ("Theme", "name"): tokens["shell"],
                    ("Icons", "Theme"): tokens["icons"]}
        logo = apps / "cachyos.png"
        original = logo.read_bytes()
        dolphin = apps / "org.kde.dolphin.png"
        with (patch.dict(os.environ, XDG_RUNTIME_DIR=str(root)),
              patch.multiple(accent, CONFIG=root, DATA=root, TOKENS=tokens, SCHEME=scheme),
              patch.object(accent, "kread", side_effect=lambda _, group, key: settings[group, key]),
              patch.object(accent, "wallpaper") as wallpaper, patch.object(accent, "gtk_stamp", return_value=[]),
              patch.object(accent, "sync_gtk"), patch.object(accent, "sync_blur"),
              patch.object(icon_accent, "refresh_panel") as refresh, patch("subprocess.run"),
              redirect_stdout(io.StringIO())):
            def apply(path, option="--auto"):
                wallpaper.return_value = path
                with patch.object(sys, "argv", ["accent.py", option]):
                    accent.main()
                for name in protected:
                    self.assertEqual((apps / name).read_bytes(), (originals / name).read_bytes(), name)
                return logo.read_bytes()

            fallback = apply(None)
            self.assertEqual(fallback != original, theme == "Light")
            self.assertEqual(dolphin.read_bytes(), (originals / dolphin.name).read_bytes())
            self.check_contrast(logo, originals / logo.name, theme)
            refresh.reset_mock()
            self.assertEqual(apply(neutral), fallback)
            self.assertEqual(apply(neutral), fallback)
            refresh.assert_not_called()
            colored = apply(warm)
            self.assertNotEqual(colored, fallback)
            self.check_contrast(logo, originals / logo.name, theme)
            self.assertNotEqual(dolphin.read_bytes(), (originals / dolphin.name).read_bytes())
            for name in buttons:
                self.assertNotEqual((apps / name).read_bytes(), (originals / name).read_bytes())
            refresh.reset_mock()
            self.assertEqual(apply(warm), colored)
            refresh.assert_not_called()
            self.assertNotEqual(apply(cool), colored)
            self.check_contrast(logo, originals / logo.name, theme)
            self.assertEqual(apply(neutral), fallback)
            self.assertEqual(dolphin.read_bytes(), (originals / dolphin.name).read_bytes())
            self.assertEqual(apply(warm), colored)
            self.assertEqual(apply(None), fallback)
            self.assertEqual(apply(None, "--fallback"), original)
            self.assertEqual(apply(warm), colored)
            icon_accent.apply(pack, None)
            for path in apps.glob("*.png"):
                self.assertEqual(path.read_bytes(), (originals / path.name).read_bytes(), path.name)

    def check_contrast(self, logo, source, theme):
        light = theme == "Light"
        with Image.open(source) as raw, Image.open(logo) as rendered:
            self.assertEqual(raw.getchannel("A").tobytes(), rendered.getchannel("A").tobytes())
            ink = menu_ink(raw, rendered)
            # The transparent logo sits directly on the glass. Check contrast
            # on the matching theme surface, independent of wallpaper bleed.
            for gray in ((220, 245) if light else (32, 40)):
                bg = (gray,) * 3
                lo, hi = sorted(map(accent._luminance, (ink, bg)))
                self.assertGreaterEqual((hi+.05)/(lo+.05), 3, (theme, gray, ink, bg))


if __name__ == "__main__":
    unittest.main()
