"""Synchronise Saiko T1 accents, selection ink and Liquid Glass icon pigments."""
import argparse
import colorsys
import configparser
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time
from urllib.parse import unquote, urlsplit

from gtk_accent import gtk_stamp, sync_gtk

QDBUS = shutil.which("qdbus6") or shutil.which("qdbus-qt6") or "qdbus6"
HERE = Path(__file__).resolve().parent
DATA = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", Path.home()/".config"))
SCHEME = "SaikoT1Dark"
GLASS = "Saiko-Liquid-Glass"
TOKENS = json.loads((HERE/"tokens.json").read_text())
LIGHT_TOKENS = HERE/"light.json" if (HERE/"light.json").exists() else HERE/"light/tokens.json"
VIDEO = (".mp4", ".webm", ".mkv", ".mov", ".m4v", ".avi")


def _has_accent_patch(sample, peak):
    """Require a coherent 3×3 detail, not scattered pixels or near-black noise."""
    points = set()
    pixels = sample.get_flattened_data() if hasattr(sample, "get_flattened_data") else sample.getdata()
    for pos, (r, g, b, alpha) in enumerate(pixels):
        if (max(r, g, b) - min(r, g, b)) * alpha < .08 * 255**2:
            continue
        hue, sat, _ = colorsys.rgb_to_hsv(r, g, b)
        if sat < .20 or abs((hue - peak + .5) % 1 - .5) > 25 / 360:
            continue
        y, x = divmod(pos, sample.width)
        points.add((x, y))
        if all((x-dx, y-dy) in points for dx in range(3) for dy in range(3)):
            return True
    return False


def _sample(image):
    """Return dominant hue, chroma-weighted saturation and coloured area."""
    from PIL import ImageOps
    image.thumbnail((220, 220))
    sample = ImageOps.exif_transpose(image).convert("RGBA")
    bins = [0.0] * 36
    coverage = [0.0] * len(bins)
    saturation = [0.0] * len(bins)
    coloured = 0
    for r, g, b, alpha in sample.get_flattened_data() if hasattr(sample, "get_flattened_data") else sample.getdata():
        hue, sat, value = colorsys.rgb_to_hsv(r/255, g/255, b/255)
        if sat < .20 or value < .05:
            continue
        index = hue * len(bins)
        low = int(index)
        fraction = index - low
        # Count shadow colours towards the area of a landscape, but keep
        # the stricter noise floor for pigment, saturation and detail lift.
        coverage[low] += alpha / 255 * (1 - fraction)
        coverage[(low+1) % 36] += alpha / 255 * fraction
        if value < .08:
            continue
        coloured += alpha
        weight = (sat * value * alpha / 255) ** 2
        for i, vote in ((low, weight * (1 - fraction)), ((low+1) % 36, weight * fraction)):
            bins[i] += vote
            saturation[i] += vote * sat
    scores = [bins[i] + .75 * (bins[i-1] + bins[(i+1) % 36]) +
              .25 * (bins[i-2] + bins[(i+2) % 36]) for i in range(36)]
    peak = max(range(36), key=scores.__getitem__)
    area = sample.width * sample.height
    if scores[peak] < area * .0006:
        # A small accent on a monochrome scene can dominate the colour votes
        # without covering much of the frame. Keep the usual path unchanged.
        if (scores[peak] < area * .00005 or scores[peak] < .65 * sum(bins)
                or not _has_accent_patch(sample, peak / len(bins))):
            return None, 0.0, 0.0
    elif coverage[peak-1] + coverage[peak] + coverage[(peak+1) % 36] >= .20 * area:
        # Squared chroma can let bright sky overpower a much larger dark
        # foreground. Compare the same hue bands used to mix the pigment.
        # Keep small focal accents and scenes with no clear majority.
        bands = [sum(coverage[(i+k) % 36] for k in range(-2, 3)) for i in range(36)]
        broad = max(range(36), key=lambda i: (bands[i], scores[i]))
        if (bands[broad] > .5 * sum(coverage) and bands[broad] > 1.5 * bands[peak]
                and scores[broad] >= area * .00005):
            peak = broad
    local = [(k, bins[(peak+k) % 36]) for k in range(-2, 3)]
    total = sum(w for _, w in local)
    hue = ((peak + sum(k*w for k, w in local) / total) / 36) % 1
    sat = min(1., sum(saturation[(peak+k) % 36] for k, _ in local) / total)
    return hue, sat, coloured / (255 * area)


def sample_color(image):
    return _sample(image)[:2]


def dominant(image):
    return sample_color(image)[0]


def _luminance(rgb):
    def linear(c):
        x = c / 255
        return x/12.92 if x <= .04045 else ((x+.055)/1.055)**2.4
    return sum(w*linear(c) for w, c in zip((.2126, .7152, .0722), rgb))


def _tone(hue, saturation, value, *, minimum=0., maximum=1.):
    """Preserve hue and saturation until even full value would be too dim."""
    def rgb(v, s=saturation):
        return tuple(round(255*x) for x in colorsys.hsv_to_rgb(hue, s, v))

    color = rgb(value)
    y = _luminance(color)
    if minimum <= y <= maximum:
        return color
    # Search on the actual 8-bit output. Only mix white past the gamut edge.
    if y > maximum:
        candidate = lambda t: rgb(value*(1-t))
    elif _luminance(rgb(1)) >= minimum:
        candidate = lambda t: rgb(value + (1-value)*t)
    else:
        candidate = lambda t: rgb(1, saturation*(1-t))
    low, high = 0., 1.
    for _ in range(12):
        mid = (low+high)/2
        # Test the crossed boundary only. A darkening step can overshoot
        # *both* bounds for bright cyan, in which case we need less of it.
        luma = _luminance(candidate(mid))
        if (luma <= maximum if y > maximum else luma >= minimum):
            high = mid
        else:
            low = mid
    return candidate(high)


def accents(hue, tokens=None, *, saturation=1.):
    tokens = tokens or TOKENS
    if hue is None:
        return {key: tuple(bytes.fromhex(tokens["color"][key][1:]))
                for key in ("accent", "accentText", "link", "visited")}
    if tokens["color"]["highlight"] == "#000000":
        return dict(accent=_tone(hue, saturation, .86, maximum=.078),
                    accentText=_tone(hue, saturation*.80, .48, maximum=.037),
                    link=_tone(hue, saturation*.88, .55, maximum=.037),
                    visited=_tone(hue, saturation*.37, .30, maximum=.037))
    return dict(accent=_tone(hue, saturation, .94, minimum=.36),
                accentText=_tone(hue, saturation*.54, .99, minimum=.49),
                link=_tone(hue, saturation*.62, .98, minimum=.46),
                visited=_tone(hue, saturation*.24, .79, minimum=.37))


def selection_color(hue, palette, tokens):
    """Plasma uses this solid Qt role for the outline and 30% of it for the drag fill.

    It must also work as an opaque selection under text in editors. Reserve
    enough luminance separation for secondary text as well as primary labels.
    """
    if hue is None:
        return tuple(bytes.fromhex(tokens["color"]["selection"][1:]))
    _, sat, _ = colorsys.rgb_to_hsv(*(v / 255 for v in palette.get("icon", palette["accent"])))
    if tokens["color"]["highlight"] == "#000000":
        return _tone(hue, .18 + .26 * sat, .93, minimum=.52, maximum=.61)
    return _tone(hue, .29 + .34 * sat, .48, minimum=.061, maximum=.077)


def wallpaper_palette(image, tokens=None):
    tokens = tokens or TOKENS
    hue, saturation, coverage = _sample(image)
    light = tokens["color"]["highlight"] == "#000000"
    if light and hue is not None:
        # A small coloured detail surrounded by white is easily washed out
        # when sampled. Give it more chroma than a broad pastel field.
        detail = max(0., 1 - coverage / .15)
        lift = max(.82 * detail, .24 * saturation)
        saturation += (1 - saturation) * lift
    palette = accents(hue, tokens, saturation=saturation)
    if hue is not None:
        # Painted icons have their own highlights. Text contrast corrections
        # applied to the pigment would wash it out a second time.
        if light:
            # Pigment on light ceramic has room for a brighter tone.
            # Text, focus marks and the dock launcher keep separate limits.
            palette["icon"] = _tone(hue, saturation, .94, maximum=.17)
        else:
            # Allow for the shadow in the rendered dock glyph, while keeping
            # full-value yellows and greens from overpowering adjacent icons.
            palette["icon"] = _tone(hue, saturation, .97, minimum=.215, maximum=.62)
    return hue, palette


def _image_candidate(path):
    # The resident Desktop service also resolves wallpaper packages. Avoid
    # loading every Pillow decoder just to recognise KDE's usual stills.
    suffix = path.suffix.lower()
    if suffix in (".png", ".jpg", ".jpeg"):
        return True
    from PIL import Image
    return suffix in Image.registered_extensions()


def local_image(value, *, light=None, screen=None):
    url = urlsplit(value)
    if url.scheme and (url.scheme != 'file' or url.netloc not in ('', 'localhost')):
        return None
    path = Path(unquote(url.path) if url.scheme else value)
    if not path.is_absolute():
        return None
    if path.is_dir():
        if light is None:
            light = SCHEME == "SaikoT1Light"
        # A live package can have a full-canvas still and only a small moving
        # video overlay. Prefer the matching full frame, including when paused.
        variants = (("images", "Light"), ("images_dark", "Dark"))
        for directory, variant in (variants if light else reversed(variants)):
            choices = [p for p in (path/"contents"/directory).glob("*")
                       if p.is_file() and _image_candidate(p)]
            if choices:
                # Next contains ultrawide and portrait crops as well as 16:9.
                # The largest PNG by byte count may have a different palette.
                if screen and len(choices) > 1:
                    width, height = screen
                    sizes = [(int(m[1]), int(m[2]), p) for p in choices
                             if (m := re.fullmatch(r"([1-9]\d*)x([1-9]\d*)", p.stem))]
                    if sizes:
                        return min(sizes, key=lambda s: (abs(s[0]/s[1] - width/height),
                                   s[0] < width, abs(s[0]-width)))[2]
                return max(choices, key=lambda p: p.stat().st_size)
            for suffix in (".png", ".webp", ".jpg", ".jpeg", *VIDEO):
                media = path/"contents"/"media"/(variant+suffix)
                if media.is_file() and (suffix not in VIDEO or shutil.which("ffmpeg")):
                    return media
    return path if path.is_file() else None


def wallpaper_source(settings, *, screen=None, light=None):
    """Resolve the current plugin's own local media without sampling windows."""
    for key in ("Image", "Video", "VideoUrl", "VideoPath", "Source", "WallpaperSource", "PreviewImage"):
        value = settings.get(key)
        if not value:
            continue
        path = local_image(str(value), screen=screen, light=light)
        if path and (path.suffix.lower() not in VIDEO or shutil.which("ffmpeg")):
            return path
    plugin = str(settings.get("wallpaperPlugin", ""))
    if not re.fullmatch(r"[a-zA-Z0-9_-][a-zA-Z0-9_.-]*", plugin):
        return None
    dirs = os.environ.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share"
    roots = [p for p in (DATA, *map(Path, dirs.split(os.pathsep))) if p.is_absolute()]
    # A new Plasma profile can display the shell's wallpaper with an empty
    # Image entry. Resolve its KPackage without writing a wallpaper preference.
    if plugin == "org.kde.image":
        name = str(settings.get("Image") or settings.get("ImageDefault") or "")
        if not settings.get("Image") and name:
            if image := local_image(name, screen=screen, light=light):
                return image
        if not name:
            # The long-running desktop service can switch profiles without
            # changing this module's CLI defaults.
            theme = TOKENS["shell"]
            if light is not None and light != (SCHEME == "SaikoT1Light"):
                theme = json.loads((LIGHT_TOKENS if light else HERE/"tokens.json").read_text())["shell"]
            for root in roots:
                shell = root/"plasma/desktoptheme"/theme/"plasmarc"
                if shell.is_file():
                    name = load_config(shell).get("Wallpaper", "defaultWallpaperTheme", fallback="")
                    if name:
                        break
            name = name or "Next"
        if not re.fullmatch(r"[a-zA-Z0-9_-][a-zA-Z0-9_.-]*", name):
            return None
        for root in roots:
            package = root/"wallpapers"/name
            if package.is_dir() and (image := local_image(str(package), screen=screen, light=light)):
                return image
        return None
    for root in roots:
        package = root/"plasma"/"wallpapers"/plugin
        if package.is_dir():
            return local_image(str(package), screen=screen, light=light)
    return None


def open_wallpaper(path):
    from PIL import Image
    if path.suffix.lower() not in VIDEO:
        return Image.open(path)
    # Select a representative keyframe once per source change. No polling,
    # screen capture or network protocols. Limit decoding even for long loops.
    command = [
        "ffmpeg", "-nostdin", "-loglevel", "error", "-protocol_whitelist", "file",
        "-format_whitelist", "mov,mp4,m4a,3gp,3g2,mj2,matroska,webm,avi",
        "-threads", "1", "-filter_threads", "1", "-skip_frame", "nokey",
        "-t", "12", "-i", str(path), "-an", "-sn", "-dn",
        "-vf", "scale=220:124:flags=area,thumbnail=6", "-frames:v", "1",
        "-pix_fmt", "rgb24", "-f", "rawvideo", "pipe:1"]
    try:
        frame = subprocess.run(command, capture_output=True, check=True, timeout=6).stdout
    except subprocess.SubprocessError as error:
        raise OSError("Unable to sample wallpaper video") from error
    return Image.frombytes("RGB", (220, 124), frame)


def wallpaper(screen_id=0, *, screen=None, light=None):
    import dbus
    try:
        shell = dbus.SessionBus().get_object("org.kde.plasmashell", "/PlasmaShell")
        settings = shell.wallpaper(int(screen_id), dbus_interface="org.kde.PlasmaShell")
        if screen is None and settings.get("wallpaperPlugin") == "org.kde.image" and not settings.get("Image"):
            try:
                size = shell.evaluateScript(f"const g=screenGeometry({int(screen_id)}); print(g.width+'x'+g.height)",
                                            dbus_interface="org.kde.PlasmaShell")
                if match := re.fullmatch(r"([1-9]\d*)x([1-9]\d*)", str(size).strip()):
                    screen = tuple(map(int, match.groups()))
            except dbus.DBusException:
                pass  # Shell scripting may be disabled.
        return wallpaper_source(settings, screen=screen, light=light)
    except (dbus.DBusException, OSError, ValueError):
        return None


def panel_wallpapers():
    """Resolve each screen in Plasma's numbering, including a moved panel."""
    import dbus
    sizes = {0: None}
    try:
        shell = dbus.SessionBus().get_object("org.kde.plasmashell", "/PlasmaShell")
        raw = shell.evaluateScript("""
        (function() {
            const ids = new Set([0, ...desktops().map(d => d.screen), ...panels().map(p => p.screen)]);
            print(JSON.stringify(Array.from(ids).filter(i => i >= 0).map(i => {
                const g = screenGeometry(i);
                return [i, g.width, g.height];
            })));
        })()
        """, dbus_interface="org.kde.PlasmaShell")
        for i, width, height in json.loads(str(raw)):
            if all(type(n) is int for n in (i, width, height)) and i >= 0 and min(width, height) > 0:
                sizes[i] = (width, height)
    except (dbus.DBusException, TypeError, ValueError):
        pass  # Desktop scripting may be unavailable.
    return {i: (wallpaper(i, screen=size), size) for i, size in sizes.items()}


def kread(file, group, key):
    return subprocess.check_output(["kreadconfig6", "--file", file, "--group", group,
                                    "--key", key], text=True).strip()


def load_config(path):
    cfg = configparser.RawConfigParser(strict=False,allow_no_value=True)
    cfg.optionxform = str
    cfg.read(path)
    return cfg


def blur_saturation(image):
    """Limit colour in a blurred backdrop, independently of the accent hue."""
    from PIL import Image
    prefs = TOKENS["window"]
    # Average small patches first. A small saturated logo should not make a
    # dark desktop grey. Weight broad, bright colour fields more heavily.
    sample = image.resize((20, 12), Image.Resampling.BOX).convert("RGB")
    total = 0.0
    for r, g, b in sample.get_flattened_data() if hasattr(sample, "get_flattened_data") else sample.getdata():
        luma = (.2126*r + .7152*g + .0722*b) / 255
        total += (max(r,g,b) - min(r,g,b)) * (.5 + luma)
    level = total / (sample.width * sample.height)
    value = round(prefs["saturation"] * min(1, prefs["chromaLimit"]/max(1, level)))
    return max(prefs["saturationFloor"], value)


def glass_saturation(legacy):
    """Keep automatic wallpaper limits only for standalone legacy installs."""
    if not (HERE/"desktop/engine.py").is_file():
        return legacy
    from desktop.engine import preferences
    return preferences()["windowSaturation"]


def sync_blur(value):
    flag = Path(os.environ.get("XDG_RUNTIME_DIR", Path.home()/".cache"))/"saiko-t1-blur.json"
    previous = json.loads(flag.read_text()) if flag.is_file() else {}
    if value is None and not previous:
        return
    current = kread("kwinrc", "Effect-blur", "Saturation")
    if value is None:
        flag.unlink(missing_ok=True)
        if current != previous.get("applied"):
            return
        target = previous["original"]
    else:
        target = str(value)
        original = previous["original"] if previous.get("applied") == current else current
        flag.write_text(json.dumps({"original": original, "applied": target}))
    if current == target:
        return
    subprocess.run(["kwriteconfig6","--file","kwinrc","--group","Effect-blur","--key",
                    "Saturation",target or "--delete"],check=True)
    subprocess.run([QDBUS,"org.kde.KWin","/Effects","org.kde.kwin.Effects.reconfigureEffect",
                    "blur"],check=False)


def icon_inks(palette, hue, tokens, *, glass=False):
    """Return ordinary and launcher pigments for Plasma and the local UI kit."""
    light = tokens["color"]["highlight"] == "#000000"
    if hue is None and not light:
        return None, None
    ink = palette.get("icon", palette["accent"])
    if glass:
        # Clear Light lenses share the launcher's deeper pigment on their
        # inlays. Both profiles use the ordinary ink for the face.
        if hue is None:
            return None, ink
        _, s, _ = colorsys.rgb_to_hsv(*(c/255 for c in ink))
        paint = _tone(hue, s, .97, minimum=.25, maximum=.62)
        button = (_tone(hue, s, .94, maximum=.085) if light else
                  _tone(hue, s, .97, minimum=.24, maximum=.62))
        return paint, button
    if not light:
        return ink, None
    # Both packs ship the same bright launcher. On light glass the symbol
    # needs deeper ink than the accents painted on opaque paper or ceramic,
    # even with a neutral wallpaper or no local image.
    h, s, v = colorsys.rgb_to_hsv(*(c/255 for c in ink))
    return ink, _tone(h, s, v, maximum=.037)


def sync(palette, hue, saturation, *, restore_icons=False):
    if (kread("kdeglobals", "General", "ColorScheme") != SCHEME or
            kread("plasmarc", "Theme", "name") != TOKENS["shell"]):
        return
    scheme = DATA/"color-schemes"/(SCHEME+".colors")
    if not scheme.is_file():
        return
    # Publish the icon files and invalidate the launcher models first. The
    # palette notification below then repaints the dock and open Kickoff
    # together, without waiting for a later KService cache notification.
    pack = kread("kdeglobals", "Icons", "Theme")
    if SCHEME in ("SaikoT1Dark","SaikoT1Light") and pack in (TOKENS["icons"], GLASS):
        import icon_accent
        ink, launcher_ink = (None, None) if restore_icons else icon_inks(palette, hue, TOKENS, glass=pack==GLASS)
        icon_accent.sync(DATA/"icons"/pack, ink, launcher_ink=launcher_ink,
                         light=pack==GLASS and SCHEME=="SaikoT1Light" and not restore_icons)
        # A global theme switch may have overtaken the raster work.
        if (kread("kdeglobals", "General", "ColorScheme") != SCHEME or
                kread("plasmarc", "Theme", "name") != TOKENS["shell"]):
            return
    sync_blur(saturation)
    palette = dict(palette, selection=selection_color(hue, palette, TOKENS))
    cfg = load_config(scheme)
    active = load_config(CONFIG/"kdeglobals")
    changed = False
    file_changed = False
    for name in cfg.sections():
        if not name.startswith("Colors:"):
            continue
        # Light's complementary surface is dark even on light desktops.
        if name == "Colors:Complementary" and SCHEME == "SaikoT1Light":
            continue
        roles = {"ForegroundLink":"link", "ForegroundActive":"accentText", "ForegroundVisited":"visited"}
        if name == "Colors:Selection":
            roles["BackgroundNormal"] = "selection"
        if name == "Colors:Tooltip":
            # This independent SVG role is only used for the small active marks.
            roles["DecorationFocus"] = "accent"
        for key, role in roles.items():
            value = ",".join(map(str, palette[role]))
            if cfg[name].get(key) != value:
                cfg[name][key] = value
                file_changed = True
            if active.get(name, key, fallback=None) != value:
                groups = [part for group in name.split("][") for part in ("--group", group)]
                subprocess.run(["kwriteconfig6","--file","kdeglobals",*groups,"--key",key,value],check=True)
                changed = True
    if file_changed:
        tmp = scheme.with_suffix(".colors.tmp")
        with tmp.open("w") as stream:
            cfg.write(stream, space_around_delimiters=False)
        tmp.replace(scheme)
    if changed:
        subprocess.run(["dbus-send","--session","--type=signal","/KGlobalSettings",
                        "org.kde.KGlobalSettings.notifyChange","int32:0","int32:0"],check=True)
    sync_gtk(CONFIG, palette, TOKENS)


def _sync_primary(path, sources, *, preview=False, fallback=False):
    """Sample the global colour and any other crops of this same frame."""
    from PIL import Image
    hue, palette = None, accents(None)
    saturation = TOKENS["window"]["saturation"]
    veils, crops = {}, {}
    if path:
        try:
            with open_wallpaper(path) as image:
                from panel_material import levels
                # wallpaper_palette shrinks the frame in place. Sample other
                # crops first, except when loading it would disable JPEG's
                # reduced-resolution decoder and change the primary palette.
                if sources and image.format not in ("JPEG", "MPO"):
                    for source in set(sources.values()):
                        if source[0] == path and source != sources[0]:
                            crops[source] = levels(image, TOKENS, source[1])
                hue, palette = wallpaper_palette(image)
                if sources:
                    veils = levels(image, TOKENS, sources[0][1])
                saturation = blur_saturation(image)
        except (OSError, ValueError, Image.DecompressionBombError):
            if preview:
                raise
    saturation = glass_saturation(saturation)
    colors = dict(palette, selection=selection_color(hue, palette, TOKENS))
    print(" ".join(f"{key}=#{bytes(value).hex()}" for key,value in colors.items()))
    if preview:
        print(f"blurSaturation={saturation}")
    else:
        sync(palette, hue, saturation, restore_icons=fallback)
    return veils, crops


def _cached_material(cache, material, primary_stamp):
    """Reuse only a complete successful pass for this profile and primary."""
    try:
        saved = json.loads(cache.read_text())
        if not isinstance(saved, list) or not saved or saved[:-1] != primary_stamp:
            return None
        record = saved[-1]
        if (not isinstance(record, dict) or record.get("gtk") != gtk_stamp(CONFIG)
                or not isinstance(record.get("screens"), dict)
                or not isinstance(record.get("veils"), dict)
                or json.loads(material.read_text()) != {SCHEME: record["veils"]}):
            return None
        return record
    except (OSError, ValueError):
        return None


def main():
    global SCHEME, TOKENS
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", type=Path, help="sample a local image without applying anything")
    parser.add_argument("--fallback", action="store_true", help="use the default accent")
    parser.add_argument("--auto", action="store_true", help="ignore repeated wallpaper notifications")
    parser.add_argument("--light", action="store_true", help="preview the light accent palette")
    args = parser.parse_args()
    current = None if args.preview else kread("kdeglobals", "General", "ColorScheme")
    if args.light or current == "SaikoT1Light":
        SCHEME = "SaikoT1Light"
        TOKENS = json.loads(LIGHT_TOKENS.read_text())
    if args.preview:
        path = local_image(str(args.preview.absolute()))
        if path is None:
            raise SystemExit(f"No local image in {args.preview}")
        _sync_primary(path, {}, preview=True)
        return
    cache = Path(os.environ.get("XDG_RUNTIME_DIR", Path.home()/".cache"))/"saiko-t1-accent.json"
    material = cache.with_name("saiko-t1-material.json")
    if args.auto and (current != SCHEME or kread("plasmarc", "Theme", "name") != TOKENS["shell"]):
        sync_gtk(CONFIG, None)
        sync_blur(None)
        cache.unlink(missing_ok=True)
        return
    if not args.auto or args.fallback:
        _sync_primary(None if args.fallback else wallpaper(), {}, fallback=args.fallback)
        if args.auto:
            material.write_text(json.dumps({SCHEME: {}}))
        cache.unlink(missing_ok=True)
        return

    def modified(file, *, identity=False):
        try:
            if not file:
                return 0
            stat = file.stat()
            return [stat.st_ino, stat.st_mtime_ns] if identity else stat.st_mtime_ns
        except OSError:
            return 0
    def snapshot():
        sources = panel_wallpapers()
        path, primary_size = sources[0]
        files = {p: modified(p, identity=True) for p in {source[0] for source in sources.values()}}
        selected = kread("kdeglobals", "Icons", "Theme")
        # Watch the selected artwork on every pass, including a pack swap
        # while a previous wallpaper is still being processed.
        index = DATA/"icons"/(GLASS if selected == GLASS else TOKENS["icons"])/"index.theme"
        stamp = [SCHEME, str(path), files[path], list(primary_size or ()),
                 modified(HERE/"tokens.json"), modified(LIGHT_TOKENS), modified(HERE/"accent.py"),
                 modified(HERE/"icon_accent.py"), modified(HERE/"panel_material.py"),
                 modified(index, identity=True), modified(index.parent/"saikot1-palette.json"), selected]
        if selected == GLASS:
            stamp.append(modified(index.parent/"widgets/palette.json"))
        screens = {str(i): [str(p), files[p], list(size or ())] for i,(p,size) in sources.items() if i}
        return sources, (stamp, screens)

    # A .path unit coalesces writes while its oneshot runs. Recheck if the
    # wallpaper or pack was replaced while we were processing the last one.
    sources, stamp = snapshot()
    burst_deadline = None
    while True:
        primary, screens = stamp
        saved = _cached_material(cache, material, primary)
        if saved is None:
            veils, crops = _sync_primary(sources[0][0], sources)
        elif screens == saved["screens"]:
            return
        else:
            # Secondary-only changes cannot affect the global icon pack,
            # colour scheme or KWin saturation. Keep other screens intact.
            veils = {k: v for k, v in saved["veils"].items() if not k.isdecimal()}
            crops = {sources[int(i)]: saved["veils"][i] for i in screens
                     if screens[i] == saved["screens"].get(i) and i in saved["veils"]}
        gtk = saved["gtk"] if saved is not None else gtk_stamp(CONFIG)
        from panel_material import extra_levels
        veils.update(extra_levels(sources, TOKENS, veils, open_wallpaper, crops))
        material.write_text(json.dumps({SCHEME: veils}))
        record = dict(gtk=gtk, screens=screens, veils=veils)
        cache.write_text(json.dumps(primary + [record]))
        if burst_deadline is not None and time.monotonic() >= burst_deadline:
            return
        sources, latest = snapshot()
        if latest == stamp:
            return
        # A chooser can send many previews while the first set is rendering.
        # Only debounce overlapping requests. Sample the last selection after
        # a quiet interval rather than discarding it after three renders.
        # Bound the wait under a continuous slideshow so the profile lock
        # is released, with one final pass for the newest observed wallpaper.
        if burst_deadline is None:
            burst_deadline = time.monotonic() + 10
        while True:
            time.sleep(.23)
            sources, stamp = snapshot()
            if stamp == latest or time.monotonic() >= burst_deadline:
                break
            latest = stamp


if __name__ == "__main__":
    main()
