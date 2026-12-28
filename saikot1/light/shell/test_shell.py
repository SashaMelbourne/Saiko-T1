"""From the repository root: python3 -B -m unittest discover -s saikot1/light/shell"""
import gzip
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest
from xml.etree import ElementTree as ET

from saikot1.light.shell import build


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
TOKENS = json.loads((HERE.parent / "tokens.json").read_text())


def files(folder):
    return {f.relative_to(folder): f.read_bytes() for f in folder.rglob("*") if f.is_file()}


def svg(data):
    return ET.fromstring(gzip.decompress(data) if data.startswith(b"\x1f\x8b") else data)


class LightShell(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.project = Path(temp.name)
        self.dark = self.project / "saiko-t1-dock"
        shutil.copytree(ROOT / self.dark.name, self.dark)
        self.source = files(self.dark)
        self.light = build(self.project, TOKENS)

    def test_complete_reproducible_copy(self):
        result = files(self.light)
        self.assertEqual(self.source.keys(), result.keys())
        self.assertEqual(self.source, files(self.dark))
        self.assertEqual(result, files(build(self.project, TOKENS)))
        self.assertEqual(json.loads(result[Path("metadata.json")])["KPlugin"]["Id"], TOKENS["shell"])
        for path, data in result.items():
            if path.suffix not in (".svg", ".svgz"):
                continue
            with self.subTest(path=path):
                def ids(content):
                    return {n.get("id") for n in svg(content).iter() if "id" in n.attrib}
                self.assertEqual(ids(data), ids(self.source[path]))

    def test_surface_roles(self):
        def part(asset, element):
            root = svg((self.light / asset).read_bytes())
            return root.find(f".//*[@id='{element}']")
        for variant in ("", "translucent/", "solid/", "opaque/"):
            for role, name in (("popup", "dialogs/background.svgz"), ("tooltip", "widgets/tooltip.svgz")):
                fill = part(variant+name, "center")[0]
                solid = variant in ("solid/", "opaque/")
                self.assertEqual(fill.get("fill"), TOKENS["color"][role])
                self.assertEqual(float(fill.get("fill-opacity")), 1 if solid else TOKENS["alpha"][role])
            for role, prefix in (("panel", "north-"), ("dock", "south-")):
                path = variant+"widgets/panel-background.svg"
                center = part(path, prefix+"center")[0]
                self.assertEqual(center.get("fill"), TOKENS["color"]["panel"])
                self.assertEqual(float(center.get("fill-opacity")),
                                 1 if variant in ("solid/", "opaque/") else TOKENS["alpha"][role])
                edge = part(path, prefix+"top")
                self.assertEqual(edge[1].get("fill"), TOKENS["color"]["highlight"])
                self.assertEqual(edge[-1].get("fill"), TOKENS["color"]["shine"])
        self.assertEqual(part("widgets/lineedit.svgz", "base-center")[0].get("fill"), TOKENS["color"]["shine"])
        self.assertEqual(part("widgets/switch.svgz", "handle")[1].get("fill"), TOKENS["color"]["text"])
        selected = part("widgets/viewitem.svgz", "selected-center")[0]
        self.assertEqual(selected.get("fill"), "currentColor")
        self.assertEqual(selected.get("class"), "ColorScheme-TooltipFocus")

    @unittest.skipUnless(shutil.which("qml6"), "requires Qt 6 and Plasma")
    def test_native_contrast(self):
        from PIL import Image

        tmp = self.project
        xdg = tmp / "data"
        target = xdg / "plasma/desktoptheme" / self.light.name
        shutil.copytree(self.light, target)
        for name in ("config", "cache", "runtime", "home"):
            (tmp / name).mkdir(mode=0o700)
        (tmp / "config/plasmarc").write_text(f"[Theme]\nname={self.light.name}\n")
        scheme = (ROOT / "SaikoT1Light.colors").read_text()
        icons = ROOT / TOKENS["icons"]
        if icons.is_dir():
            (xdg / "icons").mkdir()
            (xdg / "icons" / icons.name).symlink_to(icons, target_is_directory=True)
        name = icons.name if icons.is_dir() else "breeze"
        (tmp / "config/kdeglobals").write_text(scheme + f"\n[Icons]\nTheme={name}\n")
        shutil.copyfile(HERE / "preview.qml", tmp / "preview.qml")
        env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", HOME=tmp/"home",
                   XDG_DATA_HOME=xdg, XDG_CONFIG_HOME=tmp/"config", XDG_CACHE_HOME=tmp/"cache",
                   XDG_RUNTIME_DIR=tmp/"runtime", DBUS_SESSION_BUS_ADDRESS=f"unix:path={tmp}/isolated",
                   QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde", QT_QUICK_BACKEND="software")

        def luminance(gray):
            return ((gray/255 + .055)/1.055)**2.4

        for scale in (1, 1.25, 1.5, 2):
            subprocess.run(["qml6", "--quit-after", "4000", "preview.qml"], cwd=tmp, check=True,
                           timeout=7, env={**env, "QT_SCALE_FACTOR": str(scale)})
            with Image.open(tmp / "preview.png") as screen:
                self.assertEqual(screen.size, (int(800*scale), int(520*scale)))
                for offset in (0, 400):
                    for x, y, w, h in ((40, 26, 160, 24), (230, 26, 120, 24),
                                       (40, 84, 220, 32), (48, 125, 210, 26),
                                       (64, 174, 124, 32), (32, 381, 175, 23), (32, 405, 245, 23)):
                        rect = ((x+offset)*scale, y*scale, (x+w+offset)*scale, (y+h)*scale)
                        patch = screen.crop(rect).convert("L")
                        bg = max(patch.getcolors())[1]
                        ink = patch.getextrema()[0]
                        contrast = (luminance(bg)+.05) / (luminance(ink)+.05)
                        self.assertGreaterEqual(contrast, 4.5, (scale, offset, rect, bg, ink))
