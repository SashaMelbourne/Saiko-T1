"""Portable checks for the generated KDE theme. No access to the live desktop."""
import colorsys
import gzip
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree as ET

from PIL import Image, ImageChops

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import accent
from accent import dominant, accents, load_config, blur_saturation, local_image
import icon_accent

SETTINGS = json.loads((HERE / "tokens.json").read_text())
ASSETS = HERE.parent / SETTINGS["shell"] / "widgets"


class SaikoT1(unittest.TestCase):
    def test_public_names_and_stable_theme_ids(self):
        from windows import widgets
        import desktop
        with tempfile.TemporaryDirectory() as work:
            data = Path(work)
            for variant in ("Dark", "Light"):
                name = "Saiko T1 " + variant
                tokens = json.loads(((HERE if variant == "Dark" else HERE/"light")/"tokens.json").read_text())
                self.assertEqual(tokens["name"], name)
                package = "org.saiko.t1." + variant.lower()
                for path in (package, tokens["shell"]):
                    plugin = json.loads((HERE.parent/path/"metadata.json").read_text())["KPlugin"]
                    self.assertEqual((plugin["Id"], plugin["Name"]), (path, name))
                scheme = load_config(HERE.parent/f"SaikoT1{variant}.colors")
                self.assertEqual(scheme["General"]["Name"], name)
                index = load_config(HERE.parent/tokens["icons"]/"index.theme")
                self.assertEqual(index["Icon Theme"]["Name"], name)
                key = load_config(HERE.parent/package/"contents/defaults")["kdeglobals][KDE"]["widgetStyle"]
                widgets.install_label(data, tokens, key)
                style = load_config(data/"kstyle/themes"/(key.lower()+".themerc"))
                self.assertEqual((style["KDE"]["WidgetStyle"], style["Misc"]["Name"]), (key, name))
            desktop.compile_preview(HERE/"desktop", data)

    def test_runner_search_field_loads(self):
        # Exercise the actual QML signal handlers and the rebuilt motion plug-in.
        import os
        import subprocess
        from runner.install import build
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            module = folder / "qml"
            styles = folder / "data/plasma/desktoptheme"
            styles.mkdir(parents=True)
            for name in ("saiko-t1-dock", "saiko-t1-dock-light"):
                (styles/name).symlink_to(HERE.parent/name, target_is_directory=True)
            build(module)
            main = folder / "main.qml"
            main.write_text("""import QtQuick
import org.kde.plasma.extras as Extras
Item {
    Extras.SearchField { width: 400 }
    Component.onCompleted: Qt.callLater(Qt.quit)
}
""")
            env = dict(os.environ, HOME=work, XDG_DATA_HOME=str(folder/"data"), QT_QPA_PLATFORM="offscreen",
                       QT_QUICK_BACKEND="software", QT_FORCE_STDERR_LOGGING="1",
                       DBUS_SESSION_BUS_ADDRESS="unix:path=" + work + "/no-bus")
            subprocess.run(["/usr/lib/qt6/bin/qml", "-I", module, main],
                           env=env, check=True, timeout=15)

    def test_blur_follows_shared_glass_control(self):
        from desktop import engine
        with tempfile.TemporaryDirectory() as tmp, patch.object(engine, "PREFS", Path(tmp)/"desktop.json"):
            for value in (0, 100, 160, -1, True):
                engine.PREFS.write_text(json.dumps({"windowSaturation":value}))
                self.assertEqual(accent.glass_saturation(23), engine.preferences()["windowSaturation"])
            with patch.object(accent, "HERE", Path(tmp)):
                self.assertEqual(accent.glass_saturation(23), 23)

    def test_uniform_table_rows(self):
        for variant in ("Dark", "Light"):
            with self.subTest(variant=variant):
                palette = load_config(HERE.parent / f"SaikoT1{variant}.colors")
                view = palette["Colors:View"]
                self.assertEqual(view["BackgroundAlternate"], view["BackgroundNormal"])
                self.assertNotEqual(view["BackgroundNormal"], palette["Colors:Selection"]["BackgroundNormal"])

    def test_union_stripe_removal_keeps_interaction_states(self):
        from install import without_row_stripes
        fill = "background-color: var(--view-background-alternate-color);"
        hover = "&:hovered { background-color: var(--highlight-hover-color); }"
        selected = "&.selected { background-color: var(--highlight-color); }"
        for space in (" ", "\n    "):
            css = f"&.alternating-colors{space}{{ {fill} }}{hover}{selected}"
            self.assertEqual(without_row_stripes(css), hover + selected)
        self.assertEqual(without_row_stripes(fill), fill)

    def test_stock_wallpaper(self):
        plugin = {"wallpaperPlugin": "org.kde.image", "Image": ""}
        with tempfile.TemporaryDirectory() as work, patch.object(accent, "DATA", Path(work)/"home"), \
                patch.dict("os.environ", XDG_DATA_DIRS=work):
            folder = Path(work)/"wallpapers/Next/contents"
            for name, directory in (("Light","images"), ("Dark","images_dark")):
                file = folder/directory/"default.png"
                file.parent.mkdir(parents=True)
                file.touch()
                with patch.object(accent, "SCHEME", "SaikoT1"+name):
                    for settings in (plugin, dict(plugin, Image="Next"),
                                     dict(plugin, ImageDefault=folder.parent.as_uri())):
                        self.assertEqual(accent.wallpaper_source(settings), file)
                    for resolution in ("5120x2880", "7680x2160", "1440x2960"):
                        (file.parent/(resolution+".png")).touch()
                    self.assertEqual(accent.wallpaper_source(plugin, screen=(1920,1080)).stem, "5120x2880")
                    self.assertEqual(accent.wallpaper_source(plugin, screen=(3840,1080)).stem, "7680x2160")
            for path in ("../Next", "file:///missing/wallpaper", "https://example.org/a.png"):
                self.assertIsNone(accent.wallpaper_source(dict(plugin, Image=path)))
            self.assertIsNone(accent.wallpaper_source(dict(plugin, wallpaperPlugin="org.kde.color")))

    def test_live_wallpaper(self):
        settings = {"wallpaperPlugin": "org.example.live", "Silk": True}
        with tempfile.TemporaryDirectory() as work, patch.object(accent, "DATA", Path(work)):
            media = Path(work)/"plasma/wallpapers/org.example.live/contents/media"
            media.mkdir(parents=True)
            for name in ("Dark", "Light"):
                Image.new("RGB", (4,4), "red").save(media/(name+".png"))
                (media/(name+".mp4")).touch()
            for name in ("Dark", "Light"):
                with patch.object(accent, "SCHEME", "SaikoT1"+name):
                    self.assertEqual(accent.wallpaper_source(settings), media/(name+".png"))
            with patch("shutil.which", return_value="/usr/bin/ffmpeg"):
                source = media/"Dark.mp4"
                self.assertEqual(accent.wallpaper_source({"Video":source.as_uri()}), source)
                self.assertIsNone(accent.wallpaper_source({"Video":"https://example.org/a.mp4"}))
                with patch("accent.subprocess.run") as run:
                    run.return_value.stdout = bytes([0,255,0]) * (220*124)
                    with accent.open_wallpaper(source) as image:
                        self.assertAlmostEqual(dominant(image), 1/3)
            self.assertIsNone(accent.wallpaper_source({"wallpaperPlugin":"../org.example.live"}))

    def test_icon_hues(self):
        import light
        from test_dock_palette import menu_ink
        for theme, backdrop in ((SETTINGS, 40), (light.TOKENS, 220)):
            pack = HERE.parent/theme["icons"]
            path = pack/"64x64/apps/cachyos.png"
            part = dict(icon_accent.targets(pack))[path]
            source = path.read_bytes()
            with Image.open(path) as original:
                logo = original.convert("RGBA")
            for degree in range(360):
                rgb = tuple(round(c*255) for c in colorsys.hsv_to_rgb(degree/360, 1, 1))
                hue, palette = accent.wallpaper_palette(Image.new("RGB", (1,1), rgb), theme)
                ink, launcher = accent.icon_inks(palette, hue, theme)
                paint = icon_accent.icon_paint(path, ink, launcher)
                self.assertEqual(paint, palette["icon"])
                data = icon_accent.raster(source, part, paint, part[1])
                with Image.open(io.BytesIO(data)) as output:
                    median = menu_ink(logo, output)
                bg = accent._luminance((backdrop,)*3)
                angle = colorsys.rgb_to_hsv(*median)[0] * 360
                self.assertLess(abs((angle-degree+180)%360-180), 2, (degree, median))
                fg = accent._luminance(median)
                self.assertGreaterEqual((max(fg,bg)+.05)/(min(fg,bg)+.05), 3, (degree, median))
                if launcher:
                    canvas = accent._luminance((220,)*3)
                    self.assertGreaterEqual((canvas+.05)/(accent._luminance(ink)+.05), 3)
                if degree == 0:
                    self.assertGreater(colorsys.rgb_to_hsv(*median)[1], .9)
            soft = Image.new("RGB", (8,8), "#ffc0c0")
            _, palette = accent.wallpaper_palette(soft, theme)
            self.assertLess(colorsys.rgb_to_hsv(*palette["icon"])[1], .30)
            self.assertEqual(accent.wallpaper_palette(Image.new("RGB", (4,4), "gray"), theme),
                             (None, accents(None, theme)))

    def test_light_detail_saturation(self):
        import light
        image = Image.new("RGB", (220,124), "#ededed")
        image.paste("#f7b7aa", (100,50,107,57))
        hue, sat = accent.sample_color(image.copy())
        _, palette = accent.wallpaper_palette(image.copy(), light.TOKENS)
        ink, launcher = accent.icon_inks(palette, hue, light.TOKENS)
        h, s, v = colorsys.rgb_to_hsv(*(c/255 for c in ink))
        self.assertAlmostEqual(hue, h, delta=.005)
        self.assertGreater(s, .80)
        self.assertGreater(v, .75)
        self.assertEqual(icon_accent.icon_paint(Path("apps/cachyos.png"), ink, launcher), ink)
        self.assertEqual(icon_accent.icon_paint(Path("apps/archlinux.png"), ink, launcher), launcher)
        self.assertLessEqual(accent._luminance(launcher), .037)
        self.assertLessEqual(accent._luminance(palette["accent"]), .078)
        self.assertLessEqual(accent._luminance(palette["link"]), .037)
        _, dark = accent.wallpaper_palette(image, SETTINGS)
        self.assertEqual(dark["icon"], accent._tone(hue, sat, .97, minimum=.215, maximum=.62))

    def test_paired_wallpaper(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            day, night = [root/"contents"/folder/"3840x2160.png" for folder in ("images","images_dark")]
            for path in (day,night):
                path.parent.mkdir(parents=True)
                path.touch()
            self.assertEqual(local_image(root.as_uri(), light=True), day)
            self.assertEqual(local_image(str(root), light=False), night)
            self.assertEqual(local_image(str(day), light=False), day)
            day.unlink()
            self.assertEqual(local_image(str(root), light=True), night)
            night.rename(day)
            self.assertEqual(local_image(str(root), light=False), day)

    def test_light_scheme(self):
        import light
        t = light.TOKENS
        project = HERE.parent
        package = project/light.palette.PACKAGE
        defaults = load_config(package/"contents/defaults")
        self.assertEqual(defaults["kdeglobals][KDE"]["widgetStyle"],light.palette.SCHEME)
        self.assertEqual(defaults["kdeglobals][Icons"]["Theme"],t["icons"])
        self.assertEqual(defaults["plasmarc][Theme"]["name"],t["shell"])
        self.assertTrue((project/t["icons"]/"64x64/places/folder.png").is_file())
        self.assertTrue((project/t["shell"]/"metadata.json").is_file())
        self.assertEqual(defaults["kwinrc][org.kde.kdecoration2"]["theme"],light.decoration.THEME)
        day = load_config(project / "SaikoT1Light.colors")
        night = load_config(project / "SaikoT1Dark.colors")
        self.assertEqual(day["Colors:Complementary"], night["Colors:Complementary"])
        self.assertNotEqual(day["Colors:Window"]["ForegroundNormal"],
                            day["Colors:Complementary"]["ForegroundNormal"])
        for i in range(36):
            for role, rgb in accents(i/36, t).items():
                luminance = sum(w*((x/255+.055)/1.055)**2.4 for x,w in zip(rgb,(.2126,.7152,.0722)))
                bg = (250*t["alpha"]["panel"]/255+.055)/1.055
                self.assertGreater((bg**2.4+.05)/(luminance+.05), 3 if role=="accent" else 4.5, (i, role))

    def test_blur_saturation(self):
        for rgb in [(25,25,25), (245,245,245), (12,22,44)]:
            self.assertEqual(blur_saturation(Image.new("RGB",(200,140),rgb)), 100)
        vivid = Image.new("RGB",(200,140),(250,75,5))
        hue = dominant(vivid)
        self.assertLessEqual(blur_saturation(vivid), 24)
        self.assertEqual(dominant(vivid), hue)

    def test_dark_foreground_and_bright_sky(self):
        import light
        # A quarter of bright sky, with the meadow partly in deep shadow.
        image = Image.new("RGBA", (100, 100), "#08120e")
        image.paste("#173229", (0, 25, 100, 55))
        image.paste("#365b9f", (0, 0, 100, 25))
        for theme in (SETTINGS, light.TOKENS):
            hue, palette = accent.wallpaper_palette(image.copy(), theme)
            ink, launcher = accent.icon_inks(palette, hue, theme, glass=True)
            for rgb in (palette["accent"], ink, launcher):
                self.assertAlmostEqual(colorsys.rgb_to_hsv(*rgb)[0]*360, 160, delta=5)

        # Transparent and near-black pixels cannot establish a majority.
        for shadow in ((8, 18, 14, 0), (3, 10, 7, 255)):
            image.paste(shadow, (0, 55, 100, 100))
            self.assertAlmostEqual(dominant(image)*360, 219, delta=5)

    def test_focal_accent_on_dark_landscape(self):
        image = Image.new("RGB", (100, 100), "#10241b")
        image.paste("#ffc040", (0, 0, 100, 10))
        self.assertAlmostEqual(dominant(image)*360, 40, delta=2)

    def test_small_coloured_detail(self):
        import light
        # All patches fall below the normal whole-frame score on their own.
        for background, colour, side, expected in (
                ("#121212", "#381113", 18, 0), ("#ededed", "#f7ab98", 7, .03),
                ("#252525", "#186223", 9, 1/3), ("#dedede", "#4957a6", 8, 2/3)):
            image = Image.new("RGB", (220,124), background)
            image.paste(colour, (100,50,100+side,50+side))
            for theme in (SETTINGS, light.TOKENS):
                hue, palette = accent.wallpaper_palette(image.copy(), theme)
                self.assertIsNotNone(hue, colour)
                self.assertLess(abs((hue-expected+.5) % 1 - .5), .04)
                ink, _ = accent.icon_inks(palette, hue, theme)
                self.assertLess(abs((colorsys.rgb_to_hsv(*ink)[0]-expected+.5) % 1 - .5), .04)

    def test_weak_colour_needs_one_visible_patch(self):
        gray = Image.new("RGBA", (220,124), "#202020")
        specks, competing, transparent = (gray.copy() for _ in range(3))
        for i in range(100):
            specks.putpixel((10+4*(i%10), 10+4*(i//10)), (98,32,32,255))
        competing.paste("#622020", (10,10,19,19))
        competing.paste("#206220", (25,25,34,34))
        transparent.paste((255,0,0,10), (40,40,90,90))
        for image in (specks, competing, transparent, Image.new("RGB", gray.size, "#1b1615")):
            self.assertIsNone(dominant(image))

    def test_accent(self):
        for gray in (8, 77, 255):
            self.assertIsNone(dominant(Image.new("RGB", (132,72), (gray,)*3)))
        for colour, hue in [("#ff0020", 0), ("#00ee11", 1/3), ("#2255ff", 2/3)]:
            image = Image.new("RGB", (130,80), "#202020")
            image.paste(colour, (12,12,52,55))
            angle = dominant(image)
            self.assertLess(abs((angle-hue+.5) % 1 - .5), .05)
        for i in range(36):
            for role, rgb in accents(i/36).items():
                luminance = sum(w*((x/255+.055)/1.055)**2.4 for x,w in zip(rgb,(.2126,.7152,.0722)))
                self.assertGreater((luminance+.05)/(.05+.015), 4.5, (i,role))

    def test_control_contrast(self):
        import light
        for theme, backdrop in [(SETTINGS, 255), (light.TOKENS, 0)]:
            alpha = theme["alpha"]["popup"]
            base = int(theme["color"]["popup"][1:3], 16)
            bg = round(base * alpha + backdrop * (1 - alpha))
            luminance = ((bg/255 + .055)/1.055)**2.4
            for i in range(360):
                rgb = accents(i/360, theme)["accent"]
                fg = sum(w*((x/255+.055)/1.055)**2.4 for x,w in zip(rgb,(.2126,.7152,.0722)))
                ratio = (max(fg,luminance)+.05)/(min(fg,luminance)+.05)
                self.assertGreaterEqual(ratio, 3, (i, theme["name"], rgb))

    def test_icon_tint(self):
        source = HERE.parent/SETTINGS["icons"]
        with tempfile.TemporaryDirectory() as work:
            theme = Path(work)
            icons = ["128x128/places/folder.png", "128x128/places/user-home.png",
                     "64x64/apps/preferences-system.png", "64x64/devices/printer.png",
                     "symbolic/panel/notification-active.svg", "symbolic/status/bluetooth-paired.svg"]
            unchanged = ["index.theme", "128x128/places/folder-blue.png", "64x64/mimetypes/application-pdf.png",
                         "64x64/apps/firefox.png", "symbolic/panel/notification-inactive.svg"]
            for name in icons+unchanged:
                (theme/name).parent.mkdir(parents=True, exist_ok=True)
                (theme/name).write_bytes((source/name).read_bytes())
            alias = theme/"128x128/places/folder-alias.png"
            alias.symlink_to("folder.png")
            warm, cool = accents(0)["accent"], accents(.6)["accent"]
            self.assertEqual(icon_accent.apply(theme, warm), len(icons))
            first = [(theme/name).read_bytes() for name in icons]
            for name in icons:
                if name.endswith(".svg"):
                    root = ET.parse(theme/name)
                    self.assertIsNotNone(root.find(".//*[@opacity='0.05']"))
                    continue
                with Image.open(source/name) as a, Image.open(theme/name) as b:
                    diff = ImageChops.difference(a, b)
                    self.assertIsNone(diff.getchannel("A").getbbox())
                    self.assertLessEqual(max(high for low, high in diff.getextrema()), 7)
                    if name.endswith("/folder.png"):
                        self.assertLessEqual(diff.getbbox(alpha_only=False)[3], 34)
            self.assertEqual(icon_accent.apply(theme, cool), len(icons))
            self.assertEqual(icon_accent.apply(theme, cool), 0)
            icon_accent.apply(theme, warm)
            self.assertEqual(first, [(theme/name).read_bytes() for name in icons])
            self.assertTrue(alias.is_symlink())
            for name in unchanged:
                self.assertEqual((theme/name).read_bytes(), (source/name).read_bytes())
            self.assertEqual(icon_accent.apply(theme, None), len(icons))
            for name in icons:
                self.assertEqual((theme/name).read_bytes(), (source/name).read_bytes())

    def test_neutral_surfaces(self):
        scheme = load_config(HERE.parent/"SaikoT1Dark.colors")
        for group in scheme.sections():
            if group.startswith("Colors:"):
                self.assertEqual(len(set(scheme[group]["BackgroundNormal"].split(","))), 1)
        for key in ["Colors:Header", "Colors:Header][Inactive", "Colors:Window"]:
            self.assertEqual(scheme[key]["BackgroundNormal"], scheme["WM"]["activeBackground"])
        self.assertNotIn("glass-bottom", (ASSETS/"panel-background.svg").read_text())

    def test_icon_palette(self):
        source = HERE.parent/SETTINGS["icons"]
        keys = ["64x64/apps/"+s+".png" for s in (
            "preferences-system", "org.kde.dolphin", "plasmadiscover", "accessories-calculator",
            "gnome-tweaks", "utilities-system-monitor", "cachyos", "cachy-update-blue",
            "gnome-system-monitor", "stacer", "krename", "LimineSnapperSync", "nemo",
            "krusader", "cachyos-pi", "org.cachyos.KernelManager", "org.cachyos.scx-manager",
            "utilities-terminal", "tabby", "chatgpt", "EpicGamesLauncher", "haruna")]
        fixed = ["64x64/apps/"+s+".png" for s in (
            "brave-desktop", "firefox", "org.telegram.desktop", "fortnite", "kate",
            "kdeconnect", "thunar", "phpstorm", "youtube", "youtube-music",
            "opera", "megasync", "vivaldi", "spotify-launcher", "discord", "figma", "proton-pass")]
        fixed += ["64x64/places/folder-blue.png", "64x64/mimetypes/text-css.png"]
        with tempfile.TemporaryDirectory() as work:
            theme = Path(work)
            for name in keys+fixed+["saikot1-palette.json", "index.theme"]:
                (theme/name).parent.mkdir(parents=True, exist_ok=True)
                (theme/name).write_bytes((source/name).read_bytes())
            for hue,primary,other in ((0,0,1),(.35,1,2),(.63,2,0),(0,0,1)):
                colour = accents(hue)["accent"]
                self.assertEqual(icon_accent.apply(theme,colour), len(keys))
                self.assertEqual(icon_accent.apply(theme,colour), 0)
                for name in keys:
                    with Image.open(source/name) as a, Image.open(theme/name) as b:
                        self.assertEqual(a.getchannel("A").tobytes(), b.getchannel("A").tobytes())
                        self.assertTrue(ImageChops.difference(a,b).getbbox(alpha_only=False))
                        channels = b.split()
                        diff = ImageChops.subtract(channels[primary],channels[other])
                        self.assertGreater(diff.getextrema()[1], 20)
                for name in fixed:
                    self.assertEqual((theme/name).read_bytes(), (source/name).read_bytes())
            self.assertEqual(icon_accent.apply(theme,None), len(keys))
            for name in keys:
                self.assertEqual((theme/name).read_bytes(), (source/name).read_bytes())
            (theme/keys[0]).write_bytes((source/fixed[0]).read_bytes())
            self.assertEqual(icon_accent.apply(theme, (240,140,110)), len(keys)-1)
            self.assertEqual((theme/keys[0]).read_bytes(), (source/fixed[0]).read_bytes())

    def test_graphite_paper(self):
        source = HERE.parent/SETTINGS["icons"]
        keys = ("application-x-cd-image", "text-x-ini", "text-x-log", "application-x-desktop",
                "application-octet-stream", "text-x-patch", "application-x-trash", "text-x-script",
                "application-x-shellscript", "application-x-executable", "text-markdown")
        for size in (16,22,24,32,40,48,64,96,128,256,512):
            folder=source/f"{size}x{size}/mimetypes"
            for alias in ("application-vnd.efi.iso", "application-x-iso9660-image",
                          "application-iso-image", "application-x-raw-disk-image"):
                self.assertTrue((folder/(alias+".png")).samefile(folder/"application-x-cd-image.png"))
            for key in keys:
                with Image.open(folder/(key+".png")) as im:
                    red,_,blue,alpha=im.split()
                    excess=ImageChops.multiply(ImageChops.subtract(blue,red),alpha)
                    self.assertLessEqual(excess.getextrema()[1], 2, (size,key))

    def test_edges(self):
        stroke = SETTINGS["outline"]
        for file, prefix, state in [("button","normal","normal"), ("lineedit","base","normal"),
                                    ("button","hover","hover"), ("lineedit","hover","hover"),
                                    ("button","focus","focus"), ("lineedit","focusframe","focus"),
                                    ("lineedit","focus","focus")]:
            svg=ET.fromstring(gzip.decompress((ASSETS/(file+".svgz")).read_bytes()))
            for side in ["top","bottom","left","right"]:
                edge=svg.find(f".//*[@id='{prefix}-{side}']")[-1]
                dim = "width" if side in ("left","right") else "height"
                self.assertEqual(float(edge.get(dim)),stroke["width"])
                expected = (SETTINGS["plasmaField"]["focusOutline"]
                            if file == "lineedit" and state == "focus" else stroke[state])
                self.assertEqual(edge.get("fill"), expected)
                self.assertEqual(float(edge.get("fill-opacity")),1)
            amount = {"normal": SETTINGS["alpha"]["divider"], "hover": SETTINGS["alpha"]["pressed"], "focus": .44}[state]
            self.assertIn(f"{stroke['width']}px solid modify-color(var(--window-text-color) set-alpha {amount})",
                          (HERE/"dolphin.css").read_text())


if __name__ == "__main__":
    unittest.main()
