"""Portable checks for panel contrast, icon colours and helper ownership."""
from pathlib import Path
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock

from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import accent
import panel_material

DARK = json.loads((HERE / "tokens.json").read_text())
LIGHT = json.loads((HERE / "light/tokens.json").read_text())


def contrast(ink, backing):
    a,b = sorted(map(accent._luminance, (ink,backing)))
    return (b+.05)/(a+.05)


class PanelMaterial(unittest.TestCase):
    def test_selection_tracks_wallpaper(self):
        for theme in (DARK, LIGHT):
            colors = theme["color"]
            for degree in range(360):
                hue = degree / 360
                bg = accent.selection_color(hue, accent.accents(hue, theme), theme)
                for role in ("text", "secondary"):
                    ink = bytes.fromhex(colors[role][1:])
                    self.assertGreaterEqual(contrast(ink, bg), 4.5, (degree, role, bg))
            for index in range(3):
                image = Image.new("RGB", (16, 16), tuple(230 if c==index else 35 for c in range(3)))
                hue, palette = accent.wallpaper_palette(image, theme)
                bg = accent.selection_color(hue, palette, theme)
                self.assertEqual(bg.index(max(bg)), index)
            fallback = accent.selection_color(None, {}, theme)
            self.assertEqual(bytes(fallback).hex(), colors["selection"][1:])

    def test_file_details_over_glass(self):
        from itertools import product
        for theme in (DARK, LIGHT):
            light = theme is LIGHT
            canvas = 255 if light else 0
            base = int(theme["color"]["window"][1:3], 16)
            chrome = round(theme["window"]["chrome"] * 255) / 255
            ink = (7 * (16 if light else 255) + 3 * canvas) // 10
            floor = round(255 * theme["window"]["contentLayer"])
            usual = Image.new("RGB", (64, 36), "#497899")
            usual.putpixel((20, 12), (0, 0, 0) if light else (255, 255, 255))
            self.assertEqual(panel_material.content_layer(usual, theme), floor)
            usual.paste("black" if light else "white", (0,0,20,20))
            self.assertGreater(panel_material.content_layer(usual, theme), floor)
            for rgb in product(range(0,256,51), repeat=3):
                layer = panel_material.content_layer(Image.new("RGB", (1, 1), rgb), theme)
                self.assertTrue(floor <= layer <= 102)
                y = sum(c * w for c, w in zip(rgb, (.2126, .7152, .0722)))
                for saturation in (0, 1, 1.6):
                    bg = []
                    for c in rgb:
                        wall = min(255, max(0, y + saturation * (c-y)))
                        glass = round(chrome * base + (1-chrome) * wall)
                        bg.append(round(glass + layer/255 * (canvas-glass)))
                    self.assertGreaterEqual(contrast((ink,)*3, bg), 4.5, (rgb, layer, bg))

    def test_icon_gamut(self):
        # A first binary-search step below the lower bound used to turn cyan black.
        for degree in range(360):
            for saturation in (.20,.35,.55,.72,.91,1):
                rgb = accent._tone(degree/360, saturation, .97, minimum=.18, maximum=.62)
                luminance = accent._luminance(rgb)
                self.assertTrue(.18 <= luminance <= .62, (degree, saturation, rgb))
        _, values = accent.wallpaper_palette(Image.new('RGB',(16,16),'#15e4e9'),DARK)
        self.assertGreater(min(values['icon'][1:]),212)

    def test_poles(self):
        for theme in (DARK, LIGHT):
            ink = bytes.fromhex(theme["color"]["text"][1:])
            base = int(theme["color"]["panel"][1:3],16)
            for red in range(0,256,51):
                for green in range(0,256,51):
                    for blue in range(0,256,51):
                        rgb = (red,green,blue)
                        levels = panel_material.levels(Image.new("RGB",(64,36),rgb),theme)
                        shade = levels["top:center"]/100
                        alpha = theme["alpha"]["panel"]*(1+min(0,shade))
                        bg = [alpha*base + c*(1-alpha) for c in rgb]
                        bg = [round(x+(12-x)*max(0,shade)) for x in bg]
                        self.assertGreaterEqual(contrast(ink,bg),4.5,(rgb,bg,shade))

    def test_optical_panel_contrast(self):
        # Model the KSvg fallback when the clear panel path is unavailable.
        from itertools import product
        for theme in (DARK, LIGHT):
            light = theme is LIGHT
            ink = bytes.fromhex(theme["color"]["text"][1:])
            base = int(theme["color"]["panel"][1:3],16)
            native = theme["alpha"]["panel"]
            for rgb in product(range(0,256,51),repeat=3):
                veil = panel_material.levels(Image.new("RGB",(64,36),rgb),theme)["top:center"]/100
                y = sum(c*w for c,w in zip(rgb,(.2126,.7152,.0722)))
                refracted = [max(0,y+(c-y)*333/256) for c in rgb]
                guard = max(0,1+veil-.48) if light else .23+veil
                for density in (60,75,140):
                    ratio = density/75
                    plate = (.125 if light else .21)*ratio
                    tint = (64 if light else 74)/256*ratio
                    dye = (154 if light else 97)*255/256
                    alpha = min(.89,plate+guard)
                    extra = max(0,(alpha-native)/(1-native))
                    backing = []
                    for c in refracted:
                        lens = ((1-tint)*c+tint*dye-plate*base)/(1-plate)
                        face = min(alpha,native)
                        pixel = (1-face)*max(0,min(255,lens))+face*base
                        backing.append(round((1-extra)*pixel+extra*(250 if light else 12)))
                    self.assertGreaterEqual(contrast(ink,backing),4.5,(rgb,density,backing,veil))

    def _render_swatches(self, args, *options):
        if not (shutil.which("g++") and shutil.which("pkg-config")) or subprocess.run(
                ["pkg-config", "--exists", "egl", "glesv2"]).returncode:
            self.skipTest("C++ and EGL/GLES3 development files are required")

        with tempfile.TemporaryDirectory() as work:
            probe = Path(work)/"contrast"
            subprocess.run(["g++", "-std=c++20", HERE/"optics/test_contrast.cpp",
                            "-o", probe, "-lEGL", "-lGLESv2"], check=True)
            run = subprocess.run([probe, *options], input="".join(args).encode(), stdout=subprocess.PIPE,
                                 env=dict(os.environ, EGL_PLATFORM="surfaceless", LIBGL_ALWAYS_SOFTWARE="1"))
            if run.returncode == 77:
                self.skipTest("Surfaceless EGL with OpenGL ES 3 is unavailable")
            run.check_returncode()
        return Image.frombytes("RGBA", (216,len(args)), run.stdout)

    def test_window_fades_with_its_backdrop(self):
        # Include the old 16% threshold, a reversal and a client without tint.
        frames = [(t, tint) for tint in (DARK["window"]["chrome"], LIGHT["window"]["chrome"], 0)
                  for t in (1, .7, .4, .17, .16, .15, .06, 0, .35, .15, 0)]
        rows = self._render_swatches([f"{t} {a}\n" for t, a in frames], "--window-fade")
        for y, (t, tint) in enumerate(frames):
            for x in range(216):
                original = (x//36*51, x//6%6*51, x%6*51)
                sample = rows.getpixel((x, y))
                self.assertEqual(sample[3], 255)
                for raw, glass in zip(original, sample):
                    # The client's own pigment contributes equally to both sides.
                    self.assertAlmostEqual(glass * (1 - t*tint),
                                           raw * (1 - t) + 127.5 * (1 - tint) * t,
                                           delta=1, msg=(x, t, tint))

    def test_clear_bar_refraction(self):
        # Compare the same line of 16 px swatches with and without the
        # lens. The face must bend both sides towards a stationary centre.
        rows = [f"0 1 {ink/255} 0 0 0 1 40 0 {travel}\n"
                for ink in (40, 250) for travel in (0, 31)]
        samples = self._render_swatches(rows)
        for flat in (0, 2):
            def sample(x, lens=0):
                return samples.getpixel((x, flat + lens))
            self.assertEqual(sample(107, 1), sample(107))
            self.assertEqual(sample(108, 1), sample(108))
            self.assertEqual(sample(50, 1), sample(51))
            self.assertEqual(sample(165, 1), sample(164))
            self.assertGreater(sum(sample(x) != sample(x, 1) for x in range(216)), 108)
        # The contrast guard must preserve detail in low-light greys.
        self.assertGreater(samples.getpixel((43, 2))[0] - samples.getpixel((0, 2))[0], 5)

    def test_clear_bar_reflection(self):
        # Trace the first six pixels at 125% on both free edges, with
        # default reflections. A sharp line followed by a dark trough
        # creates a large single-pixel step even on a flat wallpaper.
        rows = []
        for light in (True, False):
            for side in (0, 80):
                for i in range(6):
                    y = abs(side - (.4 + .8*i))
                    rows.append(f"0 1 {250/255 if light else 40/255} 0 0 0 1.2 {y} {.64 if light else .54} 0\n")
        pixels = self._render_swatches(rows).convert("L")
        for start in range(0, len(rows), 6):
            for x in range(pixels.width):
                values = [pixels.getpixel((x,start+i)) for i in range(6)]
                self.assertLessEqual(max(abs(a-b) for a,b in zip(values, values[1:])), 20,
                                     (rows[start], x, values))
        # A soft reflection should still be visible on a blue sky.
        for start in (0, 12):
            self.assertGreater(pixels.getpixel((51,start)) - pixels.getpixel((51,start+5)), 6)

        # With reflections low, the contrast guard alone must not draw
        # a conspicuous band on white (Dark) or black (Light).
        rows = [f"0 1 {ink/255} 0 0 0 1.6 {y} {gain*.10/.65} 0\n"
                for ink, gain in ((40, .54), (250, .64)) for y in (.4, 8.)]
        pixels = self._render_swatches(rows).convert("L")
        for col, row in ((215, 0), (0, 2)):
            self.assertLessEqual(abs(pixels.getpixel((col,row)) - pixels.getpixel((col,row+1))), 18)

    def test_light_bar_on_white(self):
        # The QML shadow is outside the lens. Avoid an inset grey band
        # along either free edge, even with reflections at full strength.
        depths = [.4 + .8*i for i in range(13)] + [18.]
        rows = [f"0 1 {250/255} 0 0 0 1 {abs(side-z)} {.64*power/.65} 0\n"
                for power in (0, .10, .65, 1.) for side in (0, 80) for z in depths]
        pixels = self._render_swatches(rows)
        for start in range(0, len(rows), len(depths)):
            white = [pixels.getpixel((215, start+i))[:3] for i in range(len(depths))]
            self.assertTrue(all(r == g == b for r, g, b in white), white)
            levels = [rgb[0] for rgb in white]
            self.assertGreaterEqual(min(levels), 251, levels)
            self.assertTrue(all(-1 <= b-a <= 4 for a, b in zip(levels, levels[1:])), levels)
            self.assertEqual(levels[-1], 255)
            # A pale grey backdrop must also pass through the centre.
            self.assertEqual(pixels.getpixel((172, start+len(depths)-1))[:3], (204,)*3)
            if start < 2*len(depths):
                # With no reflections the entire pale field is transmitted.
                self.assertEqual(min(levels), 255)
                self.assertEqual(pixels.getpixel((172, start))[:3], (204,)*3)

    def test_dark_bar_separation(self):
        # With natural saturation and low reflections the bar should still
        # read on a night sky, without a stroke or extra colour.
        rows = [f"0 1 {40/255} 0 0 0 1 {y} {.54*.10/.65} 0\n"
                for y in (.4, 1.2, 3.2, 5.2, 7.2, 9.2, 18.)]
        pixels = self._render_swatches(rows)
        values = [pixels.getpixel((0, i))[0] for i in range(len(rows))]
        self.assertTrue(12 <= values[-1] <= 24, values)
        self.assertTrue(6 <= values[0] - values[-1] <= 18, values)
        self.assertLessEqual(max(abs(a-b) for a,b in zip(values, values[1:])), 6)
        # The second swatch is RGB(0, 0, 51). Preserve that channel spread.
        r, g, b, _ = pixels.getpixel((1, len(rows)-1))
        self.assertEqual(r, g)
        self.assertAlmostEqual(b-r, 51, delta=1)

    def test_panel_and_notification_shader_contrast(self):
        from itertools import product
        # Feed the actual KWin fragment shader saturated backgrounds including
        # black and white. The old unprotected banner is a negative control.
        cases = []
        for theme, mode, density, sat in product((DARK,LIGHT), (0,1,2), (60,75,140), (0,1.2,1.6)):
            light = theme is LIGHT
            base = int(theme["color"]["panel"][1:3], 16)
            plate = (.125 if light else .21) * density/75
            tint = (64 if light else 74)/256 * density/75
            dye = (154 if light else 97)/256
            args = f"{mode} 0 {base/255} {tint} {dye} {plate} {sat} 40 0 0\n"
            cases.append((args, theme, mode, base, plate))
            if mode == 0:
                # The same KWin pass underlies both bars. PanelLight adds
                # the last layer, with slightly more pigment under text.
                cases.append((f"0 1 {base/255} 0 0 0 {sat} 40 0 0\n", theme, "bars", 255 if light else 59,
                              density/75))
        samples = self._render_swatches([case[0] for case in cases])
        for row, (args, theme, mode, base, plate) in enumerate(cases):
            ink = bytes.fromhex(theme["color"]["text"][1:])
            minimum = float("inf")
            for col in range(216):
                *lens, alpha = samples.getpixel((col,row))
                self.assertEqual(alpha, 255)
                if mode == "bars":
                    dock, top = [[round(a*base + (1-a)*v) for v in lens]
                                 for a in (.032*plate, .040*plate)]
                    self.assertLessEqual(max(abs(x-y) for x,y in zip(dock,top)), 10)
                    minimum = min(minimum, contrast(ink,top), contrast(ink,dock))
                    continue
                # Plasma adds the thin face once, then the app name and body.
                bg = [round(plate*base + (1-plate)*c) for c in lens]
                name = [round(.72*i + .28*b) for i,b in zip(ink,bg)]
                minimum = min(minimum, contrast(ink,bg), contrast(name,bg))
            if mode:
                self.assertGreaterEqual(minimum, 4.5, args)
            else:
                self.assertLess(minimum, 4.5, args)

    def test_local_transmission(self):
        self.assertEqual(panel_material.levels(None,DARK),{})
        sample = Image.new("RGB",(64,36),"white")
        sample.paste("black",(0,0,16,3))
        sample.paste("black",(21,33,43,36))
        for theme in (DARK, LIGHT):
            shades = panel_material.levels(sample,theme)
            self.assertEqual(shades["top:left"], 0)
            self.assertEqual(shades["bottom:center"], -15 if theme is LIGHT else 0)
            self.assertNotEqual(shades["top:center"], 0)
            self.assertNotEqual(shades["bottom:right"], 0)
            self.assertEqual(shades["top:right"],shades["top:center"])

    def test_no_repeated_injection(self):
        with tempfile.TemporaryDirectory() as work:
            folder=Path(work)
            (folder/"plasma-org.kde.plasma.desktop-appletsrc").touch()
            owned=[4,8,"org.saiko.paneltype"]
            state={"panelState":{"added":[]}}
            app=Mock()
            app.plasma.side_effect=[json.dumps(dict(added=[owned],seen=[4],managed=[])),
                                    json.dumps(dict(added=[],seen=[4],managed=[]))]
            for level in (0,0,-12,-12):
                panel_material.update(state,folder,app,{"top:left":level})
            self.assertEqual(app.plasma.call_count,2)
            self.assertEqual(state["panelState"]["added"],[owned])
            self.assertIn('"seen": [4]',app.plasma.call_args.args[0])


if __name__ == "__main__":
    unittest.main()
