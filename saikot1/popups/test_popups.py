"""Run from the repository root with python3 -B -m unittest saikot1.popups.test_popups."""
import gzip
import json
import math
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest
from xml.etree import ElementTree as ET

from . import build_popups


class FrameTests(unittest.TestCase):
    def test_banner_reuses_dock_corners_and_popup_padding(self):
        root = Path(__file__).resolve().parents[1]
        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            shell = root.parent / tokens["shell"] / "widgets"
            dock = ET.parse(shell/"panel-background.svg")
            banner = ET.parse(shell/"saikot1-banner.svg")
            with self.subTest(theme=tokens["shell"]):
                for corner in ("topleft", "topright", "bottomleft", "bottomright"):
                    tile = dock.find(f".//*[@id='south-{corner}']")
                    tile.set("id", corner)
                    other = banner.find(f".//*[@id='{corner}']")
                    self.assertEqual(ET.tostring(tile).strip(), ET.tostring(other).strip())
                for side in ("left", "right", "top", "bottom"):
                    hint = banner.find(f".//*[@id='hint-{side}-margin']")[0]
                    axis = "width" if side in ("left", "right") else "height"
                    self.assertEqual(int(hint.get(axis)), tokens["space"]["popup"])

    def test_reflections_join_edges_without_a_corner_peak(self):
        root = Path(__file__).resolve().parents[1]
        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            shell = root.parent / tokens["shell"]
            for file in ("widgets/background.svgz", "widgets/translucentbackground.svgz",
                         "widgets/panel-background.svg"):
                raw = (shell/file).read_bytes()
                svg = ET.fromstring(gzip.decompress(raw) if file.endswith("svgz") else raw)
                panel = file.endswith("panel-background.svg")
                material = tokens["panelOptics" if panel else "glass"]
                prefixes = ("", "north-", "south-") if panel else (
                    ("", "blurred-") if file == "widgets/background.svgz" else ("",))
                for prefix in prefixes:
                    for end in ("top", "bottom"):
                        for side in ("left", "right"):
                            ref = f"glint-{prefix}{end}{side}"
                            with self.subTest(theme=tokens["name"], file=file, ref=ref):
                                ramp = svg.find(f".//*[@id='{ref}']")
                                self.assertIsNotNone(ramp)
                                levels = [float(stop.get("stop-opacity")) for stop in ramp]
                                self.assertEqual(levels[0], material[end])
                                self.assertEqual(levels[-1], material["side"])
                                self.assertEqual(levels, sorted(levels, reverse=levels[0] > levels[-1]))

    def test_popup_rim_is_owned_by_kwin(self):
        root = Path(__file__).resolve().parents[1]
        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            shell = root.parent / tokens["shell"]
            for variant in ("", "translucent", "solid", "opaque"):
                for file in ("dialogs/background.svgz", "widgets/tooltip.svgz"):
                    with self.subTest(theme=tokens["name"], variant=variant, file=file):
                        svg = ET.fromstring(gzip.decompress((shell/variant/file).read_bytes()))
                        ids = {n.get("id", "") for n in svg.iter()}
                        self.assertFalse(any(i.startswith(("soft-top", "glint-")) for i in ids))
                        for edge in ("top", "bottom", "left", "right", "topleft",
                                     "topright", "bottomleft", "bottomright"):
                            tile = svg.find(f".//*[@id='{edge}']")
                            self.assertEqual(len(tile), 1)
                            self.assertEqual(tile[0].get("fill"), "none")
                            self.assertIn("mask-"+edge, ids)
                        if variant != "opaque":
                            self.assertIn("shadow-top", ids)

    def test_note_colors(self):
        root = Path(__file__).resolve().parents[1]
        # main.qml and configAppearance.qml both force their own ink.
        names = ("white", "black", "red", "orange", "yellow", "green", "blue", "pink",
                 "translucent", "translucent-light", "transluscent")

        def luminance(rgb):
            def channel(c):
                return c / 3294.6 if c <= 10 else ((c / 255 + .055) / 1.055) ** 2.4
            return sum(weight * channel(c) for weight, c in zip((.2126, .7152, .0722), rgb))

        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            with self.subTest(palette=tokens["name"]), TemporaryDirectory() as output:
                build_popups(root/"base", Path(output), tokens)
                data = gzip.decompress((Path(output)/"widgets/notes.svgz").read_bytes())
                svg = ET.fromstring(data)
                for name in names:
                    face = svg.find(f".//*[@id='{name}-notes']")[-1]
                    self.assertEqual(int(face.get("rx")), tokens["radius"]["popup"])
                    alpha = float(face.get("fill-opacity"))
                    self.assertTrue(0 < alpha < 1)
                    paper = bytes.fromhex(face.get("fill")[1:])
                    ink = luminance([223 if name in ("black", "translucent-light") else 32] * 3)
                    for backdrop in (0, 255):
                        bg = luminance([round(c*alpha + backdrop*(1-alpha)) for c in paper])
                        contrast = (max(bg, ink) + .05) / (min(bg, ink) + .05)
                        self.assertGreaterEqual(contrast, 4.5, (name, backdrop))

    @unittest.skipUnless(shutil.which("qml6") and Path("/usr/lib/qt6/qml/org/kde/plasma/components").is_dir(),
                         "requires Qt 6 and Plasma")
    def test_native_contrast(self):
        from PIL import Image, ImageStat
        root = Path(__file__).resolve().parents[1]

        def luminance(g):
            return g / 3294.6 if g <= 10 else ((g / 255 + .055) / 1.055) ** 2.4

        # Label interiors, excluding borders and the coloured progress indicator.
        labels = ((26, 18, 180, 39), (30, 74, 212, 30), (30, 118, 212, 30),
                  (30, 162, 212, 30), (30, 265, 215, 34), (30, 326, 215, 28),
                  (25, 380, 215, 28), (30, 528, 215, 32))
        for folder, palette in ((root, "Dark"), (root/"light", "Light")):
            tokens = json.loads((folder/"tokens.json").read_text())
            with self.subTest(palette=palette), TemporaryDirectory() as output:
                work = Path(output)
                for name in ("config", "cache", "runtime"):
                    (work/name).mkdir(mode=0o700)
                theme = work/"data/plasma/desktoptheme"/tokens["shell"]
                build_popups(root/"base", theme, tokens)
                shutil.copyfile(root.parent/theme.name/"metadata.json", theme/"metadata.json")
                shutil.copyfile(root.parent/f"SaikoT1{palette}.colors", work/"config/kdeglobals")
                (work/"config/plasmarc").write_text(f"[Theme]\nname={theme.name}\n")
                shutil.copyfile(root/"popups/widgets.qml", work/"widgets.qml")
                env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", HOME=work, XDG_DATA_HOME=work/"data",
                           XDG_CONFIG_HOME=work/"config", XDG_CACHE_HOME=work/"cache", XDG_RUNTIME_DIR=work/"runtime",
                           DBUS_SESSION_BUS_ADDRESS=f"unix:path={work}/isolated", QT_QPA_PLATFORM="offscreen",
                           QT_QPA_PLATFORMTHEME="kde", QT_QUICK_BACKEND="software")
                for scale in (1, 1.25, 1.5, 2):
                    subprocess.run(["qml6", "--quit-after", "4000", "widgets.qml"], cwd=work, check=True,
                                   env={**env, "QT_SCALE_FACTOR": str(scale)}, timeout=7)
                    with Image.open(work/"widgets.png") as screen:
                        gray = screen.convert("L")
                    (work/"widgets.png").unlink()
                    self.assertEqual(gray.size, (720*scale, 600*scale))
                    for offset in (0, 360):
                        for x, y, w, h in labels:
                            area = (offset+x, y, offset+x+w, y+h)
                            crop = gray.crop(tuple(round(a*scale) for a in area))
                            bg = luminance(ImageStat.Stat(crop).median[0])
                            ink = luminance(crop.getextrema()[palette == "Dark"])
                            contrast = (max(bg, ink) + .05) / (min(bg, ink) + .05)
                            self.assertGreaterEqual(contrast, 4.5, (palette, scale, area))

    def test_widget_faces_shadows_and_masks(self):
        root = Path(__file__).resolve().parents[1]
        tokens = json.loads((root / "tokens.json").read_text())
        radius = tokens["radius"]["popup"]
        with TemporaryDirectory() as output:
            dest = Path(output)
            build_popups(root / "base", dest, tokens)
            for name, margin, inset in (
                ("widgets/background", 14, 8),
                ("translucent/widgets/background", 14, 8),
                ("widgets/translucentbackground", 6, 0),
            ):
                svg = ET.fromstring(gzip.decompress((dest / (name + ".svgz")).read_bytes()))
                nodes = {e.get("id"): e for e in svg.iter() if "id" in e.attrib}
                self.assertEqual(len(nodes), len(svg.findall(".//*[@id]")))
                prefixes = ["", "shadow-"]
                if name.endswith("/background"):
                    prefixes.append("blurred-")
                for prefix in prefixes:
                    with self.subTest(asset=name, prefix=prefix):
                        shadow = prefix == "shadow-"
                        pad = inset if inset or not shadow else 6
                        face = -1 if shadow else -2  # inset reflections follow the face
                        for side in ("left", "right", "top", "bottom"):
                            axis = "width" if side in ("left", "right") else "height"
                            self.assertEqual(int(nodes[prefix+side][face].get(axis)), radius)
                            self.assertEqual(int(nodes[prefix+"hint-"+side+"-margin"].get(axis)), margin)
                            self.assertAlmostEqual(float(nodes[prefix+"hint-"+side+"-inset"].get(axis)), pad, places=5)
                        for corner in ("topleft", "topright", "bottomleft", "bottomright"):
                            tile = nodes[prefix+corner]
                            path = tile[face].get("d")
                            self.assertIn(f"A{radius} {radius} ", path)
                            if shadow:
                                self.assertEqual(tile[-1].get("fill"), "none")
                                self.assertEqual(tile[0].get("fill"), "url(#corner)")
                            else:
                                self.assertEqual(tile[-1].get("transform"), f"translate({pad},{pad})")
                                self.assertEqual(len(tile[-1]), 3)
                                mask = nodes[prefix+"mask-"+corner]
                                self.assertEqual(path, mask[-1].get("d"))
                                self.assertEqual(mask[-1].get("fill"), "#000000")
                                if pad:
                                    self.assertEqual(mask[0].get("fill"), "none")
                        if not shadow:
                            self.assertIn(prefix+"hint-compose-over-border", nodes)
                            if prefix == "blurred-":
                                for part in ("center", "left", "top", "topleft", "topright",
                                             "right", "bottom", "bottomleft", "bottomright"):
                                    # Plasma and KSvg request different names for this same mask.
                                    self.assertEqual(nodes["mask-blurred-"+part][-1].attrib,
                                                     nodes["blurred-mask-"+part][-1].attrib)
                            self.assertEqual(float(nodes[prefix+"center"][-1].get("fill-opacity")),
                                             tokens["alpha"]["popup" if prefix else "popover"])

            pager = ET.fromstring(gzip.decompress((dest / "widgets/pager.svgz").read_bytes()))
            for state in ("normal", "hover", "active"):
                self.assertEqual(pager.find(f".//*[@id='{state}-hint-left-margin']").get("width"), "1")
                self.assertIn("A4 4 ", pager.find(f".//*[@id='{state}-topleft']")[0].get("d"))

    def test_variants(self):
        root = Path(__file__).resolve().parents[1]
        tokens = json.loads((root / "tokens.json").read_text())
        with TemporaryDirectory() as output:
            build_popups(root / "base", Path(output), tokens)
            for variant in ("", "translucent", "solid", "opaque"):
                for key, file in (("popup", "dialogs/background.svgz"), ("tooltip", "widgets/tooltip.svgz")):
                    with self.subTest(variant=variant, file=file):
                        source = Path(output) / variant / file
                        svg = ET.fromstring(gzip.decompress(source.read_bytes()))
                        by_id = {node.get("id"): node for node in svg if "id" in node.attrib}
                        self.assertNotIn("hint-tile-center", by_id)
                        self.assertIn("hint-compose-over-border", by_id)
                        opaque = variant in ("solid", "opaque")
                        expected = 1 if opaque else tokens["alpha"][key]
                        self.assertEqual(float(by_id["center"][0].get("fill-opacity")), expected)
                        self.assertEqual(by_id["center"][0].get("fill"), tokens["color"][key])
                        for edge in ("top", "bottom", "left", "right"):
                            dimension = "width" if edge in ("left", "right") else "height"
                            self.assertEqual(float(by_id[edge][0].get(dimension)), tokens["radius"][key])
                            margin = by_id[f"hint-{edge}-margin"]
                            self.assertEqual(float(margin.get(dimension)), tokens["space"][key])
                        for corner in ("topleft", "topright", "bottomleft", "bottomright"):
                            self.assertEqual(by_id[corner][0].get("d"), by_id["mask-"+corner][0].get("d"))
                            self.assertEqual("shadow-"+corner in by_id, variant != "opaque")

    @unittest.skipUnless(shutil.which("qml6") and Path("/usr/lib/qt6/qml/org/kde/ksvg").is_dir(),
                         "requires Qt 6 and KSvg")
    def test_rendered_corners(self):
        """Check the actual alpha contour of both the surface and its blur mask."""
        from PIL import Image
        root = Path(__file__).resolve().parents[1]
        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            with TemporaryDirectory() as output:
                work = Path(output)
                theme = work/tokens["shell"]
                build_popups(root/"base", theme, tokens)
                frames = []
                for file in sorted(theme.rglob("*.svgz")):
                    if file.stem not in ("background", "tooltip", "translucentbackground"):
                        continue
                    inset = 8 if file.relative_to(theme).as_posix() in (
                        "widgets/background.svgz", "translucent/widgets/background.svgz") else 0
                    role = "tooltip" if file.stem == "tooltip" else "popup"
                    for prefix in (("", "mask", "blurred", "mask-blurred") if inset else ("", "mask")):
                        frames.append((str(file), prefix, inset, tokens["radius"][role]))
                scene = root/"popups/corners.qml"
                self.assertEqual(len(frames), 30)
                env = dict(PATH="/usr/bin:/bin", HOME=work, XDG_RUNTIME_DIR=work,
                           DBUS_SESSION_BUS_ADDRESS=f"unix:path={work}/isolated",
                           QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
                for scale in (1, 1.25, 1.5, 2):
                    subprocess.run(["qml6", "--quit-after", "4000", scene, "--", json.dumps(frames)],
                                   cwd=work, check=True, env={**env, "QT_SCALE_FACTOR": str(scale)}, timeout=7)
                    with Image.open(work/"corners.png") as screen:
                        alpha = screen.getchannel("A")
                    (work/"corners.png").unlink()
                    for i, (file, prefix, inset, radius) in enumerate(frames):
                        with self.subTest(asset=file, prefix=prefix, scale=scale):
                            x, y = (i % 6 * 200 + inset)*scale, (i // 6 * 96 + inset)*scale
                            w, h = (196-2*inset)*scale, (92-2*inset)*scale
                            r = radius * scale
                            for sx, sy in ((1,1), (1,-1), (-1,1), (-1,-1)):
                                ox, oy = int(x if sx > 0 else x+w-1), int(y if sy > 0 else y+h-1)
                                # Allow one physical pixel for antialiasing and fractional scaling.
                                for a in range(math.ceil(r)):
                                    for b in range(math.ceil(r)):
                                        distance = math.hypot(r-a-.5, r-b-.5) - r
                                        if abs(distance) > 1:
                                            pixel = alpha.getpixel((ox + sx*a, oy + sy*b))
                                            self.assertEqual(pixel > 127, distance < 0, (sx, sy, a, b))

    def test_shell_assets(self):
        root = Path(__file__).resolve().parents[1]
        tokens = json.loads((root / "tokens.json").read_text())
        panel = root.parent / tokens["shell"] / "widgets/panel-background.svg"
        task = ET.parse(panel.with_name("tasks.svg"))
        for state in ("focus", "hover", "progress"):
            for part in ("center", "top", "bottom", "left", "right", "topleft", "topright", "bottomleft", "bottomright"):
                self.assertIsNotNone(task.find(f".//*[@id='{state}-{part}']"))
        with TemporaryDirectory() as output:
            dest = Path(output)
            (dest / "widgets").mkdir()
            (dest / "widgets/panel-background.svg").write_bytes(panel.read_bytes())
            build_popups(root / "base", dest, tokens)
            for variant in ("solid", "opaque"):
                fallback = ET.parse(dest / variant / "widgets/panel-background.svg")
                self.assertTrue(all(node.get("fill-opacity", "1") == "1" for node in fallback.iter()))
                self.assertEqual([n.get("id") for n in ET.parse(panel).iter()],
                                 [n.get("id") for n in fallback.iter()])

            def read(name):
                return ET.fromstring(gzip.decompress((dest / "widgets" / (name+".svgz")).read_bytes()))
            for name in ("listitem", "menubaritem"):
                for state, key in (("hover", "highlight"), ("pressed", "selected")):
                    center = read(name).find(f".//*[@id='{state}-center']")[0]
                    if state == "pressed":
                        self.assertEqual(center.get("class"), "ColorScheme-TooltipFocus")
                        self.assertEqual(center.get("fill"), "currentColor")
                    else:
                        self.assertEqual(center.get("fill"), tokens["color"]["highlight"])
                    opacity = float(center.get("fill-opacity"))
                    if name == "listitem":
                        if state == "hover":
                            self.assertGreater(opacity, .035)
                            self.assertLessEqual(opacity, tokens["alpha"]["highlight"])
                            continue
                        hover = float(read(name).find(".//*[@id='hover-center']")[0].get("fill-opacity"))
                        self.assertGreater(opacity, hover)
                        self.assertAlmostEqual(hover + (1-hover)*opacity, tokens["alpha"]["selectedHover"], 4)
                    else:
                        self.assertEqual(opacity, tokens["alpha"][key])
            for name in ("bar_meter_horizontal", "bar_meter_vertical"):
                meter = read(name)
                for frame in meter.iter():
                    if frame.get("id", "").startswith("bar-active-"):
                        self.assertEqual(len(frame), 1)
                        self.assertEqual(frame[0].get("class"), "ColorScheme-TooltipFocus")
                    if frame.get("id", "").startswith("bar-inactive-"):
                        self.assertEqual(frame[0].get("fill"), tokens["color"]["highlight"])
                        self.assertEqual(float(frame[0].get("fill-opacity")), tokens["alpha"]["selected"])

    def test_widget_chrome_both_palettes(self):
        root = Path(__file__).resolve().parents[1]
        for folder in (root, root/"light"):
            tokens = json.loads((folder/"tokens.json").read_text())
            with self.subTest(palette=tokens["name"]), TemporaryDirectory() as output:
                dest = Path(output)
                build_popups(root/"base", dest, tokens)

                def nodes(name):
                    doc = ET.fromstring(gzip.decompress((dest/"widgets"/(name+".svgz")).read_bytes()))
                    return {e.get("id"): e for e in doc if e.get("id")}

                heading, toolbar, item = map(nodes, ("plasmoidheading", "toolbar", "listitem"))
                for data, margin in ((heading, "6"), (toolbar, "4")):
                    self.assertEqual(data["hint-left-margin"].get("width"), margin)
                    self.assertEqual(data["hint-top-margin"].get("height"), margin)
                for base in (heading["header-center"], heading["footer-center"], toolbar["center"]):
                    self.assertEqual(base[0].get("fill"), "none")
                lines = [item["separator"]]
                for part in ("left", "", "right"):
                    lines += [heading["header-bottom"+part][-1], heading["footer-top"+part][-1]]
                for line in lines:
                    self.assertEqual(line.get("height"), "1")
                    self.assertEqual(line.get("fill"), tokens["color"]["highlight"])
                    self.assertEqual(float(line.get("fill-opacity")), tokens["alpha"]["divider"])
                pager = nodes("pager")
                levels = [float(pager[key+"-center"][0].get("fill-opacity"))
                          for key in ("normal", "hover", "active")]
                self.assertLess(levels[0], levels[1])
                self.assertLess(levels[1], levels[2])
