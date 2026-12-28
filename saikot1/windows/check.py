"""Private HOME checks for application overrides, GTK, and upgrade/restore."""
from pathlib import Path
import json
import os
import re
import sys
import tempfile
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))


def check_gtk_chrome(css, tokens, gtk4):
    """Verify adaptive GTK layers and the fully composited text contrast."""
    colors, alpha = tokens["color"], tokens["alpha"]
    assert "popover list," in css
    assert ("popover listview" in css) == gtk4
    assert "popover entry.search:not(.error):not(.warning)" in css
    assert (":focus-within:not(:disabled)" in css) == gtk4
    field = tokens["plasmaField"]
    assert f'alpha({field["fill"]},{field["base"]})' in css
    assert ("menu menuitem" in css) != gtk4
    assert (":not(windowcontrols)" in css) == gtk4
    assert "button:not(.titlebutton):not(.link):not(.osd):not(.color)" in css
    assert ":not(.suggested-action):not(.destructive-action)" in css
    assert f'alpha({colors["header"]},{alpha["popover"]})' in css
    focus = ":focus-visible" if gtk4 else ":focus"
    assert focus + ":not(:disabled)" in css
    assert f'inset 0 0 0 1px {tokens["plasmaField"]["focusOutline"]}' in css
    assert " label:disabled" in css and f'color: {colors["secondary"]};' in css

    def luminance(gray):
        x = gray / 255
        return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4

    def gray(role):
        r, g, b = bytes.fromhex(colors[role][1:])
        assert r == g == b
        return r

    assert "notebook > header > tabs > tab:checked:not(:disabled)" in css
    layer, pressed = tokens["window"]["contentLayer"], tokens["window"]["fieldLayer"]
    for state, strength in (("normal", .03), ("hover", layer),
                            ("checked", pressed), ("active", pressed),
                            ("disabled", 0)):
        if state in ("checked", "active"):
            selected = css.split("notebook > header > tabs > tab:" + state + ":not(:disabled) {", 1)[1].split("}", 1)[0]
            wash = re.search(r"background-color: alpha\((#[0-9a-f]{6}),([.\d]+)\)", selected)
            assert wash and float(wash[2]) == strength
            red, green, blue = bytes.fromhex(wash[1][1:])
            assert green > max(red, blue)  # test wallpaper is green
        elif strength:
            assert f'background-color: alpha({colors["highlight"]},{strength});' in css
        ink = luminance(gray("secondary" if state == "disabled" else "text"))
        for layer in ("header", "popup"):
            for backdrop in (0, 255):
                bg = backdrop + (gray(layer) - backdrop) * alpha["popover"]
                surface = luminance(bg + (gray("highlight") - bg) * strength)
                contrast = (max(ink, surface) + .05) / (min(ink, surface) + .05)
                assert contrast >= 4.5, (gtk4, state, layer, backdrop, contrast)


def check_window_text(tokens):
    """Keep regular text readable over the brightest and darkest backdrops."""
    from PIL import Image
    from panel_material import content_layer

    def channel(name):
        red, green, blue = bytes.fromhex(tokens["color"][name][1:])
        assert red == green == blue, name
        return red

    def luminance(value):
        x = value / 255
        return x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4

    def over(back, front, alpha):
        return round((back * (255 - alpha) + front * alpha) / 255)

    # Union shares this CSS across both palettes. PopupGlass supplies the
    # menu background separately, using the active variant's opacity.
    css = (HERE.parent/"menus.css").read_text()

    def css_alpha(selector):
        body = css.split(selector, 1)[1].split("}", 1)[0]
        return round(255 * float(re.search(r"set-alpha ([.\d]+)", body)[1]))

    shortcut = css_alpha("menuitem shortcuttext {")
    hover = css_alpha("menuitem:hovered, menuitem:highlighted")
    pressed = css_alpha("menuitem:pressed, menuitem.with-submenu:pressed")
    dark = channel("text") > channel("window")
    for backdrop in (0, 255):
        base = over(backdrop, channel("window"), round(255 * tokens["window"]["chrome"]))
        # KFilePlacesView blends 40% of its Window role into section titles.
        # Round toward the background for a conservative text-contrast check.
        tint = 224 if dark else 96
        heading = over(channel("text"), tint, 102) + (-1 if dark else 1)
        lo, hi = sorted((luminance(base), luminance(heading)))
        assert (hi + .05) / (lo + .05) >= 4.5, (tokens["name"], "places", backdrop)
        # Dolphin uses an integer 70:30 mix of Text and Base for dates,
        # paths and hidden filenames, even over a translucent file view.
        layer = content_layer(Image.new("RGB", (1, 1), (backdrop,) * 3), tokens)
        paper = 0 if dark else 255
        canvas = over(base, paper, layer)
        details = (7 * (255 if dark else 16) + 3 * paper) // 10
        # Kirigami forms use source-over in software and additive alpha
        # in embedded Quick textures. Exercise both at full desktop range.
        tint = 0 if dark else 255
        card = over(base, tint, min(layer, 61 if dark else 36))
        amount = min(layer, round(255 * tokens["alpha"]["highlight"]))
        opacity = round(255 * tokens["window"]["chrome"])
        texture = over(over(0, channel("window"), opacity), tint, amount)
        texture += round(backdrop * max(0, 255 - opacity - amount) / 255)
        for label, background, text in (
            ("column label", canvas, channel("text")), ("file details", canvas, details),
            ("form description", card, channel("secondary")), ("embedded description", texture, channel("secondary")),
        ):
            lo, hi = sorted((luminance(background), luminance(text)))
            assert (hi + .05) / (lo + .05) >= 4.5, (tokens["name"], label, backdrop)
        menu = over(backdrop, channel("popup"), round(255 * tokens["alpha"]["menu"]))
        for alpha in (0, hover, pressed):
            fill = over(menu, channel("text"), alpha)
            ink = over(fill, channel("text"), shortcut)
            lo, hi = sorted((luminance(fill), luminance(ink)))
            assert (hi + .05) / (lo + .05) >= 4.5, (tokens["name"], "shortcut", backdrop, alpha)
        for state in ("plain", "highlight", "selected", "selectedHover", "pressed"):
            alpha = round(255 * tokens["alpha"].get(state, 0))
            tone = 255 if dark else 0
            limit = tokens["window"]["contentLayer" if dark else "fieldLayer"]
            amount = min(round(255*limit), round(alpha * .35))
            background = over(base, tone, amount)
            lo, hi = sorted((luminance(background), luminance(channel("text"))))
            ratio = (hi + .05) / (lo + .05)
            assert ratio >= 4.5, (tokens["name"], backdrop, state, ratio)


def exercise(root):
    # All configuration constants are evaluated after entering a disposable HOME.
    import install as app
    import accent
    from gtk_accent import PROFILES, sync_gtk, gtk_stamp

    config = root/"config"
    assert app.CONFIG == config and app.HOME == root
    (config/"kdeglobals").write_text("[KDE]\nwidgetStyle=Breeze\n")
    (config/"katerc").write_text("[KDE]\nwidgetStyle=Breeze\n[Editor]\nKeep=1\n")
    (config/"arkrc").write_text("[KDE]\nwidgetStyle=Fusion\n")
    app.snapshot()
    baseline = json.loads(app.BACKUP.read_text())
    app.snapshot()
    assert baseline == json.loads(app.BACKUP.read_text())
    settings = app.keys()
    assert not any(key == "widgetStyle" for _, _, key in settings)
    group = "KFileDialog Settings"
    places = {("kdeglobals",group,"Places Icons Static Size"): "20",
              ("kdeglobals",group,"Places Icons Auto-resize"): "false"}
    assert app.file_dialog_defaults() == places and places.items() <= settings.items()
    assert all([*key, None] in baseline["settings"] for key in places)
    app.set_values(places)
    assert not app.file_dialog_defaults()
    app.snapshot()
    assert json.loads(app.BACKUP.read_text()) == baseline
    saved = dict.fromkeys(places)
    app.keep_custom_places(saved)
    assert saved == dict.fromkeys(places)
    app.set_values(saved)
    assert app.file_dialog_defaults() == places
    for key, value in zip(places, ("32", "true")):
        app.set_values({key: value})
        assert not app.file_dialog_defaults()
        saved = dict.fromkeys(places)
        app.keep_custom_places(saved)
        assert not saved
        app.set_values({key: None})
    package = app.DATA/"plasma/look-and-feel"/app.PACKAGE/"contents"
    package.mkdir(parents=True)
    if app.HAS_UNION:
        app.install_union()
        style = app.DATA/"union/styles/saiko-t1/contents/css/style.css"
        assert "--saikot1-mark" in style.read_text()
        assert "menubar, .inactive menubar" in style.read_text()
    # Simulate the last release. A newer manual choice takes precedence.
    baseline["settings"] += [["dolphinrc","KDE","widgetStyle",None],
                             ["arkrc","KDE","widgetStyle","Breeze"]]
    app.BACKUP.write_text(json.dumps(baseline))
    (config/"dolphinrc").write_text("[KDE]\nwidgetStyle=Union\n[MainWindow]\nKeep=1\n")
    with patch.object(app.widgets, "compile_style", side_effect=OSError("test fallback")):
        assert not app.install_window_theme()
    assert "widgetStyle=Breeze" in (package/"defaults").read_text()
    if app.HAS_UNION:
        with patch.object(app.widgets, "compile_style"):
            assert app.install_window_theme()
        assert "widgetStyle=SaikoT1" in (package/"defaults").read_text()
        env = config/"environment.d/65-saiko-t1.conf"
        assert "QT_STYLE_OVERRIDE" not in env.read_text()
        app.widgets.plugin_environment(config, False)
        assert not env.exists()
    assert not app.load_config(config/"dolphinrc").has_option("KDE","widgetStyle")
    assert app.load_config(config/"dolphinrc").get("MainWindow","Keep") == "1"
    assert app.load_config(config/"katerc").get("Editor","Keep") == "1"
    assert app.load_config(config/"arkrc").get("KDE","widgetStyle") == "Fusion"
    import xml.etree.ElementTree as ET
    theme = root/"test-frame"
    app.decoration.build(app.TOKENS, theme)
    for name in app.decoration.BUTTONS:
        ids = {e.get("id") for e in ET.parse(theme/(name+".svg")).iter()}
        assert {"active-center","inactive-center","hover-center","pressed-center"} <= ids
    frame = ET.parse(theme/"decoration.svg")
    ids = {node.get("id") for node in frame.iter() if node.get("id")}
    for part in ("center","left","top","right","bottom","topleft","topright","bottomleft","bottomright"):
        assert {"decoration-"+part,"mask-"+part} <= ids
    def shadow(part):
        tile = frame.find(f".//*[@id='decoration-{part}']")
        return [node.get("d") for node in tile if node.get("fill") == "#000"]
    for side in ("left", "right"):
        upper = shadow("top"+side)
        assert upper and upper == shadow("bottom"+side)
    print("System theme defaults, migration, Aurorae layers and environment OK")

    source = b"@import 'colors.css';\r\n@import 'custom.css';\r\n/* local CSS */\r\n"
    generated = b"@define-color link_color_breeze #79dcd2;\n"
    for name in PROFILES:
        directory = config/name
        directory.mkdir()
        (directory/"gtk.css").write_bytes(source)
        (directory/"colors.css").write_bytes(generated)
        (directory/"settings.ini").write_text("[Settings]\ngtk-application-prefer-dark-theme=true\n")
    sync_gtk(config, accent.accents(0), app.TOKENS)
    previous = gtk_stamp(config)
    sync_gtk(config, accent.accents(0), app.TOKENS)
    assert gtk_stamp(config) == previous
    green = accent.accents(1/3)
    sync_gtk(config, green, app.TOKENS)
    for name in PROFILES:
        path = config/name/"gtk.css"
        css = path.read_text()
        assert css.count("GTK begin") == 1
        assert css.index("custom.css") < css.index("GTK begin") < css.index("local CSS")
        assert bytes(green["link"]).hex() in css and bytes(green["visited"]).hex() in css
        tooltip = css.split("tooltip, tooltip.background {", 1)[1].split("}", 1)[0]
        rgb = ",".join(map(str, bytes.fromhex(app.TOKENS["color"]["tooltip"][1:])))
        assert f'rgba({rgb},{app.TOKENS["alpha"]["tooltip"]})' in tooltip
        assert f'border-radius: {app.TOKENS["radius"]["tooltip"]}px' in tooltip
        assert (config/name/"colors.css").read_bytes() == generated
        with path.open("ab") as stream:
            stream.write(b"/* edited while installed */")
    sync_gtk(config, None)
    for name in PROFILES:
        assert (config/name/"gtk.css").read_bytes() == source+b"/* edited while installed */"
    # A rewritten gtk.css may end directly after the closing comment.
    # Updating must still replace that block and uninstall must remove it.
    bare_import = b"@import 'colors.css';"
    for name in PROFILES:
        (config/name/"gtk.css").write_bytes(bare_import)
    sync_gtk(config, green, app.TOKENS)
    for name in PROFILES:
        path = config/name/"gtk.css"
        path.write_bytes(path.read_bytes().rstrip(b"\n"))
    updated = accent.accents(2/3)
    sync_gtk(config, updated, app.TOKENS)
    for name in PROFILES:
        text = (config/name/"gtk.css").read_text()
        assert text.count("GTK begin") == 1 and bytes(updated["link"]).hex() in text
    sync_gtk(config, None)
    for name in PROFILES:
        assert (config/name/"gtk.css").read_bytes() == bare_import
        (config/name/"gtk.css").write_bytes(source+b"/* edited while installed */")
    # GTK4 separates the arrow from the popover body. The shared fill must
    # not give the arrow a radius. Also exercise the actual light profile.
    import light
    for spec, dark in ((app.TOKENS, True), (light.TOKENS, False)):
        check_window_text(spec)
        for name in PROFILES:
            (config/name/"settings.ini").write_text(
                f"[Settings]\ngtk-application-prefer-dark-theme={str(dark).lower()}\n")
        sync_gtk(config, accent.accents(1/3, spec), spec)
        fill = ",".join(map(str, bytes.fromhex(spec["color"]["popup"][1:])))
        for name in PROFILES:
            css = (config/name/"gtk.css").read_text()
            body = "popover > contents, popover > arrow" if name == "gtk-4.0" else "popover.background, menu"
            style = css.split(body+" {", 1)[1].split("}", 1)[0]
            assert f'rgba({fill},{spec["alpha"]["popover"]})' in style
            assert "border-radius" not in style
            assert css.count("GTK begin") == 1
            check_gtk_chrome(css, spec, name == "gtk-4.0")
            assert (config/name/"colors.css").read_bytes() == generated
        sync_gtk(config, None)
    # A user-selected non-Breeze profile must remain byte-identical.
    for name in PROFILES:
        (config/name/"settings.ini").write_text(
            "[Settings]\ngtk-application-prefer-dark-theme=true\ngtk-theme-name=Adwaita\n")
    sync_gtk(config, green, app.TOKENS)
    for name in PROFILES:
        assert (config/name/"gtk.css").read_bytes() == source+b"/* edited while installed */"
    for name in PROFILES:
        (config/name/"settings.ini").write_text("[Settings]\ngtk-application-prefer-dark-theme=true\n")
    # Simulate the KDE GTK exporter replacing gtk.css after the accent was cached.
    with patch.object(accent,"kread",side_effect=lambda f,g,k: app.SCHEME if f=="kdeglobals" else app.SHELL), \
         patch.object(accent,"wallpaper",return_value=None), \
         patch.object(accent,"sync",side_effect=lambda p,h,s,*,restore_icons=False: sync_gtk(config,p,app.TOKENS)) as synced, \
         patch.object(sys,"argv",["accent.py","--auto"]):
        accent.main()
        accent.main()
        assert synced.call_count == 1
        (config/PROFILES[0]/"gtk.css").write_bytes(source)
        accent.main()
        assert synced.call_count == 2
    print("GTK 3/4 reapply, palette switch, cache invalidation and restore OK")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="saikot1-check-") as temp:
        root = Path(temp)
        for folder in ("config","data","state","runtime","cache"):
            (root/folder).mkdir(mode=0o700)
        with patch.dict(os.environ, HOME=temp, XDG_CONFIG_HOME=temp+"/config",
                        XDG_DATA_HOME=temp+"/data", XDG_RUNTIME_DIR=temp+"/runtime",
                        XDG_STATE_HOME=temp+"/state", XDG_CACHE_HOME=temp+"/cache",
                        QT_QPA_PLATFORM="offscreen", DBUS_SESSION_BUS_ADDRESS="unix:path="+temp+"/no-bus"):
            exercise(root)
