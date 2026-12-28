"""Render controls from a local build in an isolated offscreen Plasma/Qt profile."""
import gzip
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
from xml.etree import ElementTree as ET

from PIL import Image

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent
sys.path.insert(0, str(HERE.parent))
from controls import render


def contrast(a, b):
    """WCAG contrast of two sRGB colours or monochrome samples."""
    def luminance(rgb):
        def linear(g):
            return g / 3294.6 if g <= 10 else ((g / 255 + .055) / 1.055) ** 2.4
        if isinstance(rgb, int):
            return linear(rgb)
        return sum(weight * linear(v) for weight, v in zip((.2126, .7152, .0722), rgb))

    low, high = sorted((luminance(a), luminance(b)))
    return (high + .05)/(low + .05)


def check_fields(dest, palette):
    """Measure Plasma's own text, placeholder and stacked rims on both extreme backdrops."""
    src = HERE.parent if palette == "Dark" else HERE.parent / "light"
    tokens = json.loads((src / "tokens.json").read_text())
    field, outline = tokens["plasmaField"], tokens["outline"]
    edges = [int(c[1:3], 16) for c in (outline["normal"], outline["hover"], field["focusOutline"])]
    shell = PROJECT / tokens["shell"]
    dest = dest / palette
    for folder in ("config", "cache", "runtime"):
        (dest / folder).mkdir(mode=0o700, parents=True)
    theme = dest / "data/plasma/desktoptheme" / shell.name
    (theme / "widgets").mkdir(parents=True)
    (theme / "dialogs").mkdir()
    for name in ("metadata.json", "dialogs/background.svgz"):
        shutil.copyfile(shell / name, theme / name)
    render(theme, tokens)
    (dest / "config/plasmarc").write_text(f"[Theme]\nname={shell.name}\n")
    shutil.copyfile(PROJECT / f"SaikoT1{palette}.colors", dest / "config/kdeglobals")
    (dest / "private").symlink_to("/usr/lib/qt6/qml/org/kde/plasma/components/private")
    for name in ("fields.qml", "indicators.qml", "interactions.qml", "labels.qml"):
        shutil.copyfile(HERE / name, dest / name)
    env = dict(PATH="/usr/bin:/bin", LANG="C.UTF-8", HOME=dest, XDG_RUNTIME_DIR=dest / "runtime",
               XDG_CACHE_HOME=dest / "cache", XDG_CONFIG_HOME=dest / "config", XDG_DATA_HOME=dest / "data",
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={dest}/no-bus", QT_QPA_PLATFORM="offscreen",
               QT_QUICK_BACKEND="software", QT_QPA_PLATFORMTHEME="kde")

    for scale in (1, 1.25, 1.5, 2):
        def sample(name):
            subprocess.run(["qml6", "--quit-after", "4000", name + ".qml"], cwd=dest, check=True,
                           env={**env, "QT_SCALE_FACTOR": str(scale)}, timeout=7)
            path = (dest / f"{name}.png").rename(dest / f"{name}-{int(scale*100)}.png")
            with Image.open(path) as image:
                return image.convert("RGB")

        gray = sample("fields").convert("L")
        assert gray.size == (720*scale, 464*scale)
        for x in (32, 392):
            for row in range(8):
                y = 32 + row*52
                area = (x + (40 if row < 4 else 10), y + 5, x + 244, y + 31)
                ink = gray.crop(tuple(round(a*scale) for a in area)).getextrema()[palette == "Dark"]
                edge = gray.getpixel((round((x+260)*scale), round(y*scale)))
                fill = gray.getpixel((round((x+260)*scale), round((y+18)*scale)))
                details = (palette, scale, x, row, edge, fill, ink)
                assert edge == edges[min(row % 4, 2)], details
                assert contrast(ink, fill) >= (3 if row < 4 else 4.5), details
                if row % 4 >= 2:
                    assert contrast(edge, fill) >= 3, details
                if row % 4 == 0:
                    backdrop = gray.getpixel((round((x-8)*scale), round((y+18)*scale)))
                    tint = int(field["fill"][1:3], 16)
                    assert abs(fill - backdrop - (tint-backdrop)*field["base"]) < 2, details

        check_indicators(sample("indicators"), scale, tokens)
        check_buttons(sample("interactions").convert("L"), scale, palette)
        check_labels(sample("labels").convert("L"), scale, palette)


def check_labels(image, scale, palette):
    """Check actual Kirigami text roles, including the disabled Label in a live TextArea."""
    names = ("label", "secondary", "disabled label", "disabled check", "disabled radio",
             "disabled switch", "disabled button", "disabled combo", "placeholder",
             "disabled edit", "multiline placeholder", "disabled spin", "disabled menu",
             "menu", "button", "combo")
    values = {}
    for row, name in enumerate(names):
        y = 20 + 40*row
        for x in (24, 360):
            # Leave out checkmarks, arrows, borders and other non-text pixels.
            rect = ((x+52)*scale, (y+4)*scale, (x+228)*scale, (y+28)*scale)
            patch = image.crop(tuple(round(a) for a in rect))
            ink = patch.getextrema()[palette == "Dark"]
            background = max(patch.getcolors())[1]
            score = contrast(ink, background)
            values[name] = min(score, values.get(name, score))
            if name in ("disabled combo", "disabled spin", "disabled edit"):
                # Their own QML caps opacity at .3, .5 and .6 respectively.
                # Report the measured values separately from active text.
                continue
            assert score >= (3 if name.startswith("disabled") else 4.5), (
                palette, scale, name, x, ink, background, score)
    summary = ", ".join(f"{key} {values[key]:.2f}:1" for key in
                        ("secondary", "multiline placeholder", "disabled combo", "disabled spin", "disabled edit"))
    print(f"{palette} {scale:.0%} {summary}")
    return values


def check_buttons(image, scale, palette):
    """Raised and flat buttons must remain readable with all three overlays."""
    values = []
    for x in (24, 216, 440, 632):
        fills = []
        for row in range(6):
            y = 24 + row * 52
            rect = ((x+8)*scale, (y+4)*scale, (x+168)*scale, (y+36)*scale)
            ink = image.crop(rect).getextrema()[palette == "Dark"]
            fill = image.getpixel((round((x+10)*scale), round((y+20)*scale)))
            assert contrast(ink, fill) >= 4.5, (palette, scale, x, row, ink, fill)
            values.append(contrast(ink, fill))
            fills.append(fill if palette == "Dark" else 255-fill)
        assert fills[0] < fills[1] < fills[2] < fills[5], (palette, scale, x, fills)
    print(f"{palette} {scale:.0%} minimum button text contrast {min(values):.2f}:1")


def check_indicators(image, scale, tokens):
    """Measure Plasma Components over white and black, with the real popup SVG."""
    assert image.size == (round(608*scale), round(308*scale))
    accent = tuple(bytes.fromhex(tokens["color"]["accent"][1:]))
    for offset in (0, 304):
        def px(x, y):
            return image.getpixel((round((offset+x)*scale), round(y*scale)))

        base, thumb = px(24, 39), px(39, 39)
        # Horizontal and vertical sliders, checked switch, checkmark and radio.
        for point in ((60, 82), (253, 154), (94, 39), (184, 34), (263, 38)):
            assert px(*point) == accent, (scale, offset, point, px(*point), accent)
        assert thumb == px(113, 39) == px(121, 82)
        assert contrast(thumb, px(58, 39)) >= 3
        assert contrast(thumb, px(166, 82)) >= 3
        assert contrast(accent, base) >= 3
        assert contrast(accent, px(258, 38)) >= 4.5
        assert contrast(accent, px(187, 40)) >= 4.5
        assert contrast(base, px(99, 164)) >= 3

        # On the matching backdrop the two states of a checkbox should
        # start at the same diagonal pixel, one before the round radio.
        if (offset == 0) == (tokens["color"]["highlight"] == "#ffffff"):
            def corner(x):
                x0, y0 = int((offset+x)*scale + .5), int(30*scale + .5)
                for i in range(round(6*scale)):
                    rgb = image.getpixel((x0+i, y0+i))
                    if max(abs(a-b) for a, b in zip(rgb, base)) > 5:
                        return i
                raise AssertionError((scale, offset, x, "missing indicator"))

            shapes = [corner(x) for x in (150, 180, 220, 250)]
            assert shapes[0] == shapes[1] < shapes[2] == shapes[3], (scale, offset, shapes)


def prepare(dest, tokens):
    shell = tokens["shell"]
    config = dest / "config"
    config.mkdir()
    (config / "plasmarc").write_text(f"[Theme]\nname={shell}\n")
    colors = (PROJECT / "SaikoT1Dark.colors").read_text()
    (config / "kdeglobals").write_text(colors.replace("[KDE]", "[KDE]\nunionStyle=saiko-t1"))
    theme = dest / "data/plasma/desktoptheme" / shell
    theme.mkdir(parents=True)
    shutil.copyfile(PROJECT / shell / "metadata.json", theme / "metadata.json")
    render(dest, tokens)
    (theme / "widgets").symlink_to(dest / "widgets")
    shutil.copyfile(PROJECT / shell / "widgets/line.svgz", dest / "widgets/line.svgz")
    for path in (dest / "widgets").glob("*.svgz"):
        doc = ET.fromstring(gzip.decompress(path.read_bytes()))
        ids = {e.attrib["id"] for e in doc.iter() if "id" in e.attrib}
        if path.name in ("button.svgz", "lineedit.svgz"):
            prefixes = ("normal", "pressed", "focus-background") if path.name == "button.svgz" else ("base",)
            for prefix in prefixes:
                for side in ("left", "right"):
                    hint = doc.find(f".//*[@id='{prefix}-hint-{side}-margin']")
                    assert int(hint.get("width")) == tokens["radius"]["field"]
        if path.name == "action-overlays.svgz":
            assert {f"{action}-{state}" for action in ("add", "remove", "open")
                    for state in ("normal", "hover", "pressed")} <= ids
        if path.name == "margins-highlight.svgz":
            assert {"fill", "topleft", "topright", "bottomleft", "bottomright"} <= ids
        if path.name == "containment-controls.svgz":
            for edge in ("north", "south", "west", "east"):
                assert all(f"{edge}-{element}" in ids for element in ("center", "minslider", "offsetslider", "maxslider"))
            continue
        for center in (s for s in ids if s.endswith("-center") and "hint-" not in s):
            prefix = center[:-6]
            parts = ["left", "right"]
            if path.name != "switch.svgz":
                parts.extend(["top", "bottom", "topleft", "topright", "bottomleft", "bottomright"])
            for part in parts:
                assert prefix + part in ids, (path, prefix, part)
    for name in ("preview.qml", "states.qml", "rail.qml", "radii.qml"):
        shutil.copyfile(HERE / name, dest / name)
    for name in ("Language.js", "PopupStyle.qml", "PanelItems.qml", "PanelModes.qml", "PanelHighlight.qml", "CompactTip.qml"):
        shutil.copyfile(PROJECT / "org.saiko.paneltype/contents/ui" / name, dest / name)
    (dest / "private").symlink_to("/usr/lib/qt6/qml/org/kde/plasma/components/private")


def prepare_union(dest, env):
    base = Path("/usr/share/union/styles/breeze")
    if not (base.is_dir() and Path("/usr/lib/qt6/plugins/styles/UnionWidgetsStyle.so").is_file()
            and shutil.which("c++") and shutil.which("pkg-config")
            and subprocess.run(["pkg-config", "--exists", "Qt6Widgets"], env=env).returncode == 0):
        print("Skipping Union preview (requires Union, Qt 6 development files and c++).")
        return False
    theme = dest / "data/union/styles/saiko-t1"
    shutil.copytree(base, theme)
    with (theme / "contents/css/style.css").open("a") as out:
        for name in ("dolphin.css", "menus.css"):
            out.write("\n" + (HERE.parent / name).read_text())
    flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "Qt6Widgets"], text=True, env=env)
    subprocess.run(["c++", "-std=c++20", "-fPIC", HERE / "union.cpp", *shlex.split(flags),
                    "-o", dest / "union"], env=env, check=True)
    return True


def test():
    dest = Path(tempfile.mkdtemp(prefix="saikot1-controls-"))
    tokens = json.loads((HERE.parent / "tokens.json").read_text())
    prepare(dest, tokens)
    env = dict(os.environ, HOME=str(dest), XDG_CACHE_HOME=str(dest / "cache"),
               XDG_CONFIG_HOME=str(dest / "config"), XDG_DATA_HOME=str(dest / "data"),
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={dest}/no-bus",
               QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software", QT_QPA_PLATFORMTHEME="kde")
    union = prepare_union(dest, env)
    normal, hover, focus = (int(tokens["outline"][k][1:3], 16) for k in ("normal", "hover", "focus"))
    for scale in (1, 1.25, 1.5, 2):
        env["QT_SCALE_FACTOR"] = str(scale)
        for qml in ("preview.qml", "states.qml", "rail.qml", "radii.qml"):
            subprocess.run(["qml6", "--quit-after", "2000", qml], cwd=dest,
                           env=env, check=True, timeout=6)
        if union:
            subprocess.run([dest / "union"], cwd=dest, env=dict(env, QT_STYLE_OVERRIDE="Union"),
                           check=True, timeout=6)

        def result(name):
            path = (dest / f"{name}.png").rename(dest / f"{name}-{int(scale * 100)}.png")
            return Image.open(path)

        def pixel(x, y, dx=0, dy=0):
            return image.getpixel((round(x * scale) + dx, round(y * scale) + dy))[:3]

        def px(x, y, dx=0, dy=0):
            rgb = pixel(x, y, dx, dy)
            assert max(rgb) - min(rgb) < 2, rgb
            return rgb[0]

        with result("preview") as image:
            rest, over, down = (px(34 + 156 * i, 66) for i in range(3))
            assert px(34, 162) < px(10, 10) < rest < over < down

        with result("radii") as image:
            # Frame, list highlights, buttons and fields in the rendered KSvg.
            # Test all four corners (the original raised frame was asymmetric).
            for row, category in enumerate(("field", "item", "field", "field")):
                radius = tokens["radius"][category]
                for col in range(3):
                    x, y = 16 + 188 * col, 16 + 56 * row
                    for left, sx in ((x, 1), (x + 172, -1)):
                        for top, sy in ((y, 1), (y + 40, -1)):
                            dx, dy = min(sx, 0), min(sy, 0)
                            assert px(left, top, dx, dy) == px(0, 0), (scale, row, col)
                            sample = pixel(left, top, dx + sx * round(radius * scale), dy)
                            assert sample == pixel(x + 24, top, 0, dy), (scale, row, col, sample)
        with result("rail") as image:
            assert max(image.getpixel((round(112*scale), round(36*scale)))[:3]) < 60
            accent = bytes.fromhex(tokens["color"]["accent"][1:])
            assert all(abs(c-v) < 3 for c,v in zip(image.getpixel((round(172*scale), round(44*scale))), accent))
        with result("states") as image:
            assert [px(24+i*124, 8) for i in range(5)] == [normal, hover, focus, focus, focus]
            for i in (2, 3, 4):
                assert max(px(24+i*124, 56, dy=j) for j in range(-4, 4)) == focus
            # Force every phase of fractional scaling, including the vertical rule.
            baseline = px(6, 8)
            lines = [[px(42, 112+i*11, dy=j) for j in range(-2, 4)] for i in range(8)]
            lines.append([px(216, 138, dx=j) for j in range(-2, 4)])
            profiles = [[c - baseline for c in row if c > baseline] for row in lines]
            assert profiles[0] and all(p == profiles[0] for p in profiles), (scale, profiles)
            assert abs(sum(profiles[0]) - (255-baseline)*tokens["alpha"]["divider"]*scale) < 4
            assert abs(px(312, 125) - baseline - (255-baseline)*tokens["alpha"]["highlight"]) < 2

        if union:
            # Union composites the stroke against the current window.
            # Only the standalone KSvg controls above use solid RGB edges.
            ink = int(tokens["color"]["text"][1:3], 16)
            paper = int(tokens["color"]["window"][1:3], 16)
            edges = [round(paper + (ink-paper)*value) for value in
                     (tokens["alpha"]["divider"], tokens["alpha"]["pressed"], .44)]
            with result("union") as image:
                actual = [px(30, 8), px(272, 8), px(30, 64), px(272, 64)]
                assert actual == [edges[0], edges[1], edges[0], edges[2]], (scale, actual, edges)
                assert all(px(10, 8, dx=j) == px(10, 64, dx=j) for j in range(round(10*scale)))
            with result("focused") as image:
                assert px(272, 8) == edges[2]
            with result("menu") as image:
                # PNG stores straight RGBA. Compare the rendered result over
                # a common neutral backdrop, including the increased alpha
                # where a separator or hover is painted over the menu.
                def menu_px(x, y, dy=0):
                    a = image.getpixel((round(x*scale), round(y*scale)+dy))[3]/255
                    return px(x, y, dy=dy)*a + baseline*(1-a)
                assert abs(image.getpixel((round(126*scale), round(21*scale)))[3]
                           - 255*tokens["alpha"]["menu"]) <= 1
                rest = menu_px(126, 21)
                assert abs(menu_px(126, 48) - rest - (ink-rest)*tokens["window"]["contentLayer"]) < 2
                coverage = sum(menu_px(66, 67, dy=j) - rest for j in range(-3, 5))
                # Compare effective stroke alpha, accounting for the difference
                # between palette text on the menu and white on the KSvg rail.
                measured = coverage/(ink-rest)
                reference = sum(profiles[0])/(255-baseline)
                assert abs(measured-reference) <= 4/(255-baseline), (scale, measured, reference)
        print(f"{scale:.0%} OK, divider {profiles[0]}")
    for palette in ("Dark", "Light"):
        check_fields(dest, palette)
    print(dest)


if __name__ == "__main__":
    test()
