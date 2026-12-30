"""Apply the active Plasma palette to selected Saiko T1 icon materials."""
from functools import lru_cache
import base64
import hashlib
import io
import json
import os
from pathlib import Path
from typing import NamedTuple
import re
import shutil
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageDraw, PngImagePlugin


STRENGTH = .05
GRAPHITE_STRENGTH = .18
# Ignore Dolphin's explicit colour labels. Aliases always point at their master.
LABELS = set("blue cyan red green violet orange pink grey yellow brown black magenta turquoise".split())
SURFACE_PATH = re.compile(r"[0-9]+x[0-9]+/(?:apps|devices|categories|places|mimetypes)/[\w.+-]+\.png"
                          r"|widgets/(?:128|256|512)/org\.[\w.-]+\.svg")
LEDS = {"drive-harddisk": (102, 108, 3.8), "drive-harddisk-encrypted": (102, 108, 3.8),
        "printer": (104, 51, 4), "camera-photo": (109, 35, 3.4)}


class GraphiteInk(NamedTuple):
    base: tuple
    digest: str
    detail: bool


class GlassInk(NamedTuple):
    base: tuple
    digest: str
    surface: bool = False
    detail: bool = True
    lens: tuple | None = None
    coverage: tuple | None = None
    satin: bool = False


def targets(theme, *, light=False):
    # Only the pack renderer knows which controls can change colour. Never
    # infer this from a blue pixel in an arbitrary application logo.
    palette = theme/"saikot1-palette.json"
    materials = {}
    if palette.is_file() and not palette.is_symlink():
        manifest = json.loads(palette.read_text())
        glass = manifest.get("variant") == "glass"
        base = tuple(bytes.fromhex(manifest["base"].lstrip("#")))
        overrides = {name: tuple(bytes.fromhex(color.lstrip("#")))
                     for name, color in manifest.get("baseOverrides", {}).items()}
        for name, digest in manifest["files"].items():
            if re.fullmatch(r"[0-9]+x[0-9]+/(?:apps|devices|categories)/[\w.+-]+\.png", name):
                ink = overrides.get(name.split("/", 1)[1], base)
                materials[theme/name] = GlassInk(ink, digest) if glass else (ink, digest)
        # Widget previews may have a pigment, a glass surface, or both.
        registry=theme/"widgets/palette.json"
        if registry.is_file() and not registry.is_symlink():
            for name,digest in json.loads(registry.read_text()).items():
                if re.fullmatch(r"widgets/(?:128|256|512)/org\.[\w.-]+\.svg", name):
                    materials[theme/name] = GlassInk(base, digest) if glass else (base, digest)
        if glass:
            for name, digest in manifest.get("surfaces", {}).items():
                if not SURFACE_PATH.fullmatch(name):
                    continue
                prev = materials.get(theme/name)
                if prev and prev.digest != digest:
                    continue
                mask_digest = manifest.get("masks", {}).get(name)
                coverage = ((theme/"lens-masks"/name).with_suffix('.png'), mask_digest) if mask_digest else None
                materials[theme/name] = GlassInk(prev.base if prev else base, digest,
                                                  surface=True, detail=prev is not None, coverage=coverage)
            satin = set(manifest.get("satin", []))
            for name, pair in manifest.get("lenses", {}).items():
                if not SURFACE_PATH.fullmatch(name):
                    continue
                digest, clear_digest = pair
                prev = materials.get(theme/name, GlassInk(base, digest, detail=False))
                if prev.digest == digest:
                    lens = (theme/"light-lenses"/name, clear_digest) if light else None
                    materials[theme/name] = prev._replace(lens=lens, base=base if light else prev.base,
                                                          satin=Path(name).stem in satin)
        if manifest.get("variant", "dark") == "dark":
            for name, digest in manifest.get("graphite", {}).items():
                if not SURFACE_PATH.fullmatch(name):
                    continue
                prev = materials.get(theme/name)
                if prev is None or prev[1] == digest:
                    materials[theme/name] = GraphiteInk(prev[0] if prev else base, digest, prev is not None)
        yield from materials.items()
        # Light uses a dedicated ink on the controls. Keep the neutral
        # ceramic, paper stock and the two-tone neutral folder binding fixed.
        if glass or manifest.get("variant")=="light":
            return
    for size in theme.glob("[0-9]*x[0-9]*"):
        if size.is_symlink() or not size.is_dir():
            continue
        for path in (size/"places").glob("folder*.png"):
            if path not in materials and path.stem.removeprefix("folder-") not in LABELS:
                yield path, "tab"
        if size/"places/user-home.png" not in materials:
            yield size/"places/user-home.png", "roof"
        if size/"apps/preferences-system.png" not in materials:
            yield size/"apps/preferences-system.png", "sliders"
        if size/"categories/applications-settings.png" not in materials:
            yield size/"categories/applications-settings.png", "tracks"
        for name in LEDS:
            led = size/"devices"/(name+".png")
            if led not in materials:
                yield led, name
    panel, status = theme/"symbolic/panel", theme/"symbolic/status"
    yield panel/"notification-active.svg", 'cy="10.5" r="2.1"'
    yield panel/"kdeconnect-connected.svg", 'd="M9.5 10l2 2 3.5-4"'
    yield panel/"night-light-on.svg", 'd="M17 3v5M14.5 5.5h5"'
    yield status/"bluetooth-paired.svg", 'cy="12" r="1.35"'
    for path in status.glob("network-wireless-[1-9]*.svg"):
        yield path, 'cy="19" r="1.45"'
    for path in status.glob("battery-???-charging*.svg"):
        yield path, 'd="M13 2q2-1 1.5 1L12 10'


@lru_cache(maxsize=128)
def mask(part, side):
    # Coordinates match the 128-unit construction drawings in design/models.mjs.
    area = Image.new("L", (512, 512))
    draw = ImageDraw.Draw(area)
    if part == "tab":
        draw.rectangle((7*4, 15*4, 121*4-1, 34*4-1), fill=255)
    elif part == "roof":
        draw.line([(54, 220), (256, 57), (458, 220)], fill=255, width=58, joint="curve")
        for x, y in [(54, 220), (256, 57), (458, 220)]:
            draw.ellipse((x-29, y-29, x+29, y+29), fill=255)
    elif part == "tracks":
        for x, end, y in [(31, 39, 48), (63, 96, 48), (31, 65, 80), (89, 96, 80)]:
            draw.rectangle((4*x, 4*y-12, 4*end, 4*y+11), fill=255)
    elif part == "sliders":
        for x, y in [(76, 47), (44, 76)]:
            draw.rectangle((22*4, 4*y-16, 4*x, 4*y+16), fill=255)
    else:
        x, y, r = LEDS[part]
        draw.ellipse((4*(x-r), 4*(y-r), 4*(x+r), 4*(y+r)), fill=255)
    return area.resize((side, side), Image.Resampling.BOX)


def offset(accent):
    # Only borrow chroma. Keep the existing surface brightness, relief and alpha.
    light = sum(c*w for c, w in zip(accent, (.2126, .7152, .0722)))
    return tuple(round((c-light)*STRENGTH) for c in accent)


@lru_cache(maxsize=24)
def pigment(base, accent):
    # A full coat of the pack's ink has G-R = base[1]-base[0].
    # Convert that difference to the contribution of the ink to G, then
    # scale the new pigment by the same amount, including in shadows.
    peak = base[1]
    spread = peak - base[0]
    coverage = [min(255, round(n*peak/spread)) for n in range(256)]
    channels = [[min(255, round(n*c/peak)) for n in range(256)] for c in accent]
    return coverage, channels


def material(image, base, accent, *, glass=False):
    # Only the registered turquoise material changes. Keep neutral shine,
    # shading, alpha and the other painted details from the master.
    red, green, _, alpha = image.split()
    amount = ImageChops.subtract(green, red)
    if not amount.getbbox() or base[1] <= base[0]:
        return None
    if base == accent:
        return image
    coverage, channels = pigment(base, accent)
    ink = ImageChops.darker(green, amount.point(coverage))
    shine = ImageChops.subtract(green, ink)
    tinted = [ImageChops.add(shine, ink.point(lut)) for lut in channels]
    paint = Image.merge("RGBA", (*tinted, alpha))
    if glass:
        # The graphite lens and white specular reflections are slightly cool
        # (G-R up to 14). Fade into the pigment only beyond that range.
        mask = amount.point(lambda n: min(255, max(0, n-14)*20))
        if not mask.getbbox():
            return None
        return Image.composite(paint, image, mask)
    return Image.composite(paint, image, amount.point(lambda n: min(255, n*32)))


def _read_layer(layer):
    path, digest = layer
    if not path.is_file() or path.resolve() != path:
        return None
    data = path.read_bytes()
    return data if hashlib.sha256(data).hexdigest() == digest else None


def glass_surface(original, painted, accent, part):
    """Tint the carrier up to its white glints, leaving the inlays untouched."""
    if part.coverage:
        layer = _read_layer(part.coverage)
        if not layer:
            return painted
        with Image.open(io.BytesIO(layer)) as mask:
            if mask.mode != 'L' or mask.size != original.size:
                return painted
            # Carry hue continuously into the bevel. White is the endpoint,
            # without a grey band where the body meets the specular edge.
            shade, tint = (.55, .46) if part.lens else (.82, .30)
            gray = original.convert("L")
            def channel(c):
                return gray.point(lambda n: n + ((shade-1)*n+tint*c)*min(1,(255-n)/125))
            coat = Image.merge("RGBA", (*map(channel, accent), original.getchannel("A")))
            return Image.composite(coat, painted, mask)
    # Older packs did not include separate coverage masks.
    red, green, blue, alpha = original.split()
    high = ImageChops.lighter(ImageChops.lighter(red, green), blue)
    low = ImageChops.darker(ImageChops.darker(red, green), blue)
    # Fade out before the saturated inserts, the white type and the bright
    # specular edge. Leave the external contact shadow untouched.
    neutral = ImageChops.subtract(high, low).point(lambda n: (27-n)*17)
    body = high.point(lambda n: min((n-12)*10, (165-n)*5))
    opacity = alpha.point(lambda n: (n-52)*3)
    mask = ImageChops.darker(ImageChops.darker(neutral, body), opacity)
    if not mask.getbbox():
        return painted
    # Retain the moulded shading and cap lightness below the white glyphs.
    gray = original.convert("L")
    coat = Image.merge("RGBA", (*[gray.point(lambda n: .82*n + .30*c)
                                   for c in accent], alpha))
    return Image.composite(coat, painted, mask)


@lru_cache(maxsize=1)
def _contrast_launchers():
    # CachyOS keeps the same adaptive pigment as the other application icons.
    return frozenset(json.loads(Path(__file__).with_name("launchers.json").read_text())) - {"cachyos"}


def icon_paint(path, accent, launcher_ink, *, glass=False):
    """Choose the same pigment in Plasma and the UI kit."""
    if (launcher_ink and path.parent.name == "apps"
            and (path.stem in _contrast_launchers() or (glass and path.stem == "cachyos"))):
        return launcher_ink
    return accent


@lru_cache(maxsize=32)
def satin_tone(accent, light):
    # A gentle hue shift on the original Saiko T1 relief. Preserve the
    # white papers, dark keylines and the neutral cast shadow.
    amount = [max(0, min(.22, (n-18)/400, (254-n)/145)) for n in range(256)]
    anchor = max(accent) if light else min(accent)
    return [round(n+(c-anchor)*w) for c in accent for n, w in enumerate(amount)] + list(range(256))


def _fade(t):
    t = max(0, min(1, t))
    return round(255*t*t*(3-2*t))


_OPACITY = [_fade((a-24)/125) for a in range(256)]
_MIDTONES = [round(_fade((v-5)/26)*_fade((189-v)/87)/255) for v in range(256)]
_NEUTRAL = [_fade((28-d)/19) for d in range(256)]


@lru_cache(maxsize=24)
def graphite_offsets(accent):
    r, g, b = accent
    lum = .25*r + .65*g + .10*b
    limit = min(1, 170/max(1, max(accent)-min(accent)))
    # Match the Dark study. Lift very dark matte surfaces slightly so their
    # shadow detail survives even the most saturated wallpaper.
    return [[128+round(GRAPHITE_STRENGTH*((c-lum)*limit+36)*i/255)
             for i in range(256)] for c in accent]


def graphite_surface(original, painted, accent):
    # Derive the mask from the unpainted master, never from a recoloured
    # inlay. Preserve chromatic logos, light lettering, edges and alpha.
    r, g, b, alpha = original.split()
    high = ImageChops.lighter(ImageChops.lighter(r, g), b)
    low = ImageChops.darker(ImageChops.darker(r, g), b)
    area = ImageChops.multiply(alpha.point(_OPACITY), high.point(_MIDTONES))
    area = ImageChops.multiply(area, ImageChops.subtract(high, low).point(_NEUTRAL))
    if not area.getbbox():
        return painted
    channels = [ImageChops.add(channel, area.point(lut), offset=-128)
                for channel, lut in zip((painted or original).split(), graphite_offsets(accent))]
    return Image.merge("RGBA", (*channels, alpha))


def raster(source, part, accent, key, *, detail_ink=None):
    with Image.open(io.BytesIO(source)) as icon:
        image = icon.convert("RGBA")
    if isinstance(part, GraphiteInk):
        painted = material(image, part.base, accent) if part.detail else None
        image = graphite_surface(image, painted, accent)
        if image is None:
            return source
    elif isinstance(part, GlassInk) and part.satin:
        if accent:
            image = image.point(satin_tone(accent, bool(part.lens)))
    elif isinstance(part, GlassInk) and (part.surface or part.lens):
        if part.detail and (detail_ink or accent):
            detail = material(image, part.base, detail_ink or accent, glass=True)
        else:
            detail = None
        painted = detail if detail is not None else image
        image = (glass_surface(image, painted, accent, part)
                 if part.surface and accent else painted)
    elif isinstance(part, tuple):
        image = material(image, part[0], accent, glass=isinstance(part, GlassInk))
        if image is None:
            return source
    else:
        image = detail_tint(image, part, accent)
        if image is None:
            return source
    info = PngImagePlugin.PngInfo()
    info.add_text("SaikoT1Original", key)
    out = io.BytesIO()
    image.save(out, "PNG", pnginfo=info, compress_level=2)
    return out.getvalue()


def detail_tint(image, part, accent):
    area = mask(part, image.width)
    area = ImageChops.multiply(area, image.getchannel("A"))
    if part == "sliders":
        # Limit the adjustment to the blue rails, preserving both ivory knobs.
        blue = ImageChops.subtract(image.getchannel("B"), image.getchannel("R"))
        area = ImageChops.multiply(area, blue.point(lambda x: max(0, (x-25)*3)))
    box = area.getbbox()
    if not box:
        return None
    region = image.crop(box)
    channels = [ch.point(lambda value: value+delta)
                for ch, delta in zip(region.split(), offset(accent))]
    result = Image.merge("RGBA", (*channels, region.getchannel("A")))
    image.paste(result, box, area.crop(box))
    return image


def symbolic(source, detail, accent, key, *, detail_ink=None):
    if isinstance(detail,tuple):
        # Rebuild from the approved original even when the previous accent
        # was a very different hue. Leave the outer SVG geometry intact.
        match=re.search(rb'base64,([A-Za-z0-9+/=]+)"',source)
        if not match:return source
        original=base64.b64decode(match[1],validate=True)
        raw=raster(original,detail,accent,key,detail_ink=detail_ink)
        if raw==original:return source
        return (source[:match.start(1)]+base64.b64encode(raw)+source[match.end(1):]
                +f"<!--SaikoT1Original={key}-->\n".encode())
    # Keep currentColor underneath, including in selected and disabled states.
    color = "#"+bytes(accent).hex()
    expanded = {'d="M9.5 10l2 2 3.5-4"': 'data-detail="connected"',
                    'd="M17 3v5M14.5 5.5h5"': 'data-detail="sun"'}
    def overlay(match):
        shape = match.group()
        if detail not in shape and expanded.get(detail, detail) not in shape:
            return shape
        if 'fill="currentColor"' in shape:
            tint = shape.replace('fill="currentColor"', f'fill="{color}"')
        else:
            tint = shape.replace("/>", f' stroke="{color}"/>')
        return shape + f'<g opacity="{STRENGTH}">{tint}</g>'
    svg = re.sub(r"<(?:circle|path) [^>]+/>", overlay, source.decode()).encode()
    if svg == source:
        return source
    return svg + f"<!--SaikoT1Original={key}-->\n".encode()


def write_atomic(path, data, *, mode=0o644):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            temp.chmod(mode)
            temp.replace(path)
        finally:
            temp.unlink(missing_ok=True)


def size_variants(theme, paths):
    """Index each KIconTheme wrapper once per pass, not once per PNG."""
    variants = {}
    sizes = {p.parent.parent.name.partition('x')[0] for p in paths if p.suffix == ".png"}
    directories = [(size, theme/"symbolic"/("ui-"+size)) for size in sizes]
    directories.extend((size, theme/"widgets"/size) for size in sizes & {"128","256","512"})
    for size, directory in directories:
        if int(size) <= 40 or directory.is_symlink() or not directory.is_dir():
            continue
        for variant in directory.glob("*.svg"):
            if variant.is_symlink() or variant.resolve() != variant.absolute():
                continue
            with variant.open("rb") as f:
                match = re.search(rb'data-saikot1="([^"]+)"', f.read(256))
            if match:
                variants.setdefault((size, match[1]), []).append(variant)
    return variants


def update_size_variants(variants, path, previous, current):
    """Keep the large KIconTheme SVG variant in sync with its bitmap master."""
    size = path.parent.parent.name.partition("x")[0]
    source = f"{path.parent.name}/{path.name}".encode()
    for variant in variants.get((size, source), ()):
        if variant.is_symlink() or variant.resolve() != variant.absolute():
            continue
        with variant.open('rb') as f:
            if b'data-saikot1="' + source + b'"' not in f.read(256):
                continue
            f.seek(0)
            data = f.read()
        old = base64.b64encode(previous)
        if old in data:
            write_atomic(variant, data.replace(old, base64.b64encode(current), 1))


def _install_dock_fallbacks(theme, source):
    """Keep the original eight-icon pack independent of the full tray theme."""
    import launchers
    folder = theme/"22x22/apps"
    if not folder.parent.is_symlink() and not folder.is_symlink() and folder.is_dir():
        for alias, name in (("bluetooth-active-symbolic", "bluetooth"),
                            ("weather-wind-symbolic", "weather-wind")):
            data = (source/"symbolic/status"/(name+".svg")).read_bytes()
            # Link a complete file exclusively. Never replace user files or links.
            with tempfile.NamedTemporaryFile(dir=folder) as temp:
                temp.write(data)
                temp.flush()
                os.fchmod(temp.fileno(), 0o644)
                try:
                    os.link(temp.name, folder/(alias+".svg"))
                except FileExistsError:
                    pass
    names = launchers.generic_names()
    for folder in theme.glob("*x*/apps"):
        if folder.is_symlink() or folder.parent.is_symlink() or not folder.is_dir():
            continue
        for key, name in names.items():
            target = folder/(name+".png")
            if target.is_symlink() or not target.is_file():
                continue
            try:
                (folder/(key+".png")).symlink_to(target.name)
            except FileExistsError:
                pass


def migrate_parents(theme, *, dock_icons=None):
    """Remove external parents from unmodified legacy chains only."""
    stock = {
        "Saiko-T1-Dark": ("Saiko T1 Dark", "breeze-dark,breeze,Tela-circle-dark,hicolor"),
        "Saiko-T1": ("Saiko T1", "Saiko-Prism,Tela-circle-dark,breeze-dark,breeze,hicolor"),
    }
    index = theme/"index.theme"
    if theme.name not in stock or theme.is_symlink() or index.is_symlink() or not index.is_file():
        return False
    name, legacy = stock[theme.name]
    before = index.read_bytes()
    # Restrict the migration to unambiguous original entries. Preserve all
    # other sections, including local compatibility aliases, byte for byte.
    header, _, rest = before.partition(b"\n")
    if header != b"[Icon Theme]" or re.search(rb"(?m)^\s*\[Icon Theme\]", rest):
        return False
    group = re.split(rb"(?m)^[ \t]*\[", rest, maxsplit=1)[0]
    def single(key, expected):
        rows = [line for line in group.splitlines() if re.match(rb"^\s*"+key+rb"\s*=", line)]
        return rows == [key+b"="+expected.encode()]
    portable = "breeze-dark,breeze,hicolor"
    candidates = [legacy]
    if theme.name == "Saiko-T1":
        candidates += ["Saiko-Prism,"+portable, "Tela-circle-dark,"+portable]
    original = next((value for value in candidates if single(b"Inherits", value)), None)
    if not original or not single(b"Name", name):
        return False

    if theme.name == "Saiko-T1" and dock_icons:
        _install_dock_fallbacks(theme, dock_icons)
    if index.is_symlink() or index.read_bytes() != before:
        return False
    changed = before.replace(b"\nInherits="+original.encode(), b"\nInherits="+portable.encode(), 1)
    write_atomic(index, changed, mode=index.stat().st_mode & 0o777)
    return True


def upgrade_name(theme):
    """Relabel only the original icon pack, retaining local aliases and extra sections."""
    index = theme / "index.theme"
    if theme.is_symlink() or index.is_symlink() or not index.is_file():
        return False
    names = {"Saiko-T1" + suffix.replace(" ", "-"): suffix
             for suffix in ("", " Dark", " Light")}
    if theme.name not in names:
        return False
    suffix = names[theme.name].encode()
    before = index.read_bytes()
    head, section, rest = before.partition(b"[Icon Theme]\n")
    if not section:
        return False
    group, separator, other = rest.partition(b"\n[")
    old = b"Name=Saiko Porcelain" + suffix
    lines = group.split(b"\n")
    if lines.count(old) != 1 or sum(line.startswith(b"Name=") for line in lines) != 1:
        return False
    lines[lines.index(old)] = b"Name=Saiko T1" + suffix
    if index.is_symlink() or index.read_bytes() != before:
        return False
    write_atomic(index, head + section + b"\n".join(lines) + separator + other, mode=index.stat().st_mode & 0o777)
    return True


def apply(theme, accent, *, widgets_only=False, launcher_ink=None, parallel=False, light=False):
    """Only update real files in this installation. None restores exact originals."""
    theme = theme.absolute()
    originals = theme/".saikot1-originals"
    index = theme/"index.theme"
    if theme.is_symlink() or originals.is_symlink() or not index.is_file():
        return 0
    # Also handle an older standalone icon archive selected after Desktop was updated.
    lines=[line.replace("Name=Saiko Porcelain ", "Name=Saiko T1 ", 1)
           for line in index.read_text().splitlines()]
    if "Name=Saiko T1 Light" in lines or "Name=Saiko Liquid Glass" in lines:
        expected = "glass" if "Name=Saiko Liquid Glass" in lines else "light"
        palette=theme/"saikot1-palette.json"
        if palette.is_symlink() or not palette.is_file() or json.loads(palette.read_text()).get("variant")!=expected:
            return 0
    elif "Name=Saiko T1 Dark" not in lines:
        return 0
    if accent is None and launcher_ink is None and not originals.exists():
        return 0
    items = [(p, part) for p, part in targets(theme, light=light and launcher_ink is not None)
             if (not widgets_only or p.parent.parent == theme/"widgets") and not p.is_symlink() and p.is_file()]
    variants = size_variants(theme, (p for p, _ in items))
    # Interleave sizes so that the expensive 512px rasters and embedded
    # widget previews are spread evenly. Keep tiny updates and restores local.
    cpus = len(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else os.cpu_count()
    workers = min(8, cpus or 1, len(items) // 64)
    if not parallel or workers < 2 or (accent is None and launcher_ink is None):
        return _apply_batch(items, originals, variants, accent, launcher_ink)
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(max_workers=workers) as pool:
        jobs = [pool.submit(_apply_batch, items[i::workers], originals, variants, accent, launcher_ink)
                for i in range(workers)]
        return sum(job.result() for job in jobs)


def _apply_batch(items, originals, variants, accent, launcher_ink):
    changed = 0
    for path, part in items:
        if path.is_symlink() or not path.is_file() or path.resolve() != path:
            continue
        lens = part.lens if isinstance(part, GlassInk) else None
        if isinstance(part, GlassInk) and not (part.surface or part.detail or part.satin or lens):
            # A freestanding brand like Firefox only switches glass material.
            accent_here = None
        else:
            accent_here = accent
        ink = icon_paint(path, accent_here, launcher_ink, glass=isinstance(part, GlassInk))
        current = path.read_bytes()
        # The hash lives in a PNG text chunk or an SVG comment. A fresh export
        # has no marker, so it becomes the new master even after a partial update.
        marker = re.search(rb"SaikoT1Original[=\0]([0-9a-f]{64})", current)
        if marker:
            key = marker[1].decode()
            master = originals/key
            if master.is_symlink() or not master.is_file():
                continue
            source = master.read_bytes()
            if hashlib.sha256(source).hexdigest() != key:
                continue
        elif ink is None and not lens:
            continue
        else:
            source = current
            key = hashlib.sha256(source).hexdigest()
            master = originals/key
        if isinstance(part, tuple) and key != part[1]:
            continue  # preserve manual replacements or an incomplete upgrade
        # A registered drawing already using this pigment needs no tint or
        # metadata. Return its untouched bytes even after a colourful wallpaper.
        original_ink = (isinstance(part, tuple) and ink == part[0] and not isinstance(part, GraphiteInk)
                        and not (isinstance(part, GlassInk) and part.surface))
        if lens:
            clear = _read_layer(lens)
            if clear is None:
                continue
            render = symbolic if path.suffix == ".svg" else raster
            output = render(clear, part, ink, key, detail_ink=launcher_ink)
        elif ink is None or original_ink:
            output = source
        elif path.suffix == ".svg":
            output = symbolic(source, part, ink, key, detail_ink=launcher_ink)
        else:
            # Glass inlays share the launcher's pigment on both panels.
            # The carrier continues to use the softer wallpaper colour.
            output = raster(source, part, ink, key, detail_ink=launcher_ink)
        if output == current:
            continue
        if not marker:
            originals.mkdir(exist_ok=True)
            if master.is_symlink() or (master.exists() and master.read_bytes() != source):
                continue
            if not master.exists():
                write_atomic(master, source)
        if path.is_symlink() or path.read_bytes() != current:
            continue
        write_atomic(path, output)
        update_size_variants(variants, path, current, output)
        changed += 1
    return changed


# Kickoff holds a rendered texture even after KIconLoader has been reset.
# Reload through the pack's second name for the exact same drawing, then
# restore the original key in the same Plasma script, before the next frame.
REFRESH_MENU = """
var menuNames = SAIKOT1_MENU_NAMES;
panels().forEach(function(panel) {
    panel.widgets().forEach(function(widget) {
        if (["org.kde.plasma.kickoff","org.kde.plasma.kicker","org.kde.plasma.kickerdash",
             "org.kde.plasma.kickofflegacy"].indexOf(widget.type) === -1) return;
        widget.currentConfigGroup = ["General"];
        var key = widget.readConfig("icon", "");
        if (!Object.prototype.hasOwnProperty.call(menuNames,key)) return;
        try {
            widget.writeConfig("icon", menuNames[key]);
            widget.reloadConfig();
        } finally {
            widget.writeConfig("icon", key);
            widget.reloadConfig();
        }
    });
});
"""

def menu_refresh_script(theme):
    """Only switch to aliases that point at the same installed image."""
    names = {}
    folder = theme/"48x48/apps"
    buttons = json.loads(Path(__file__).with_name("launchers.json").read_text())
    for key, entry in buttons.items():
        original = folder/(key+".png")
        if not original.is_file():
            continue
        for alias in [*entry["aliases"], "start-here", "distributor-logo"]:
            file = folder/(alias+".png")
            if file.is_symlink() and file.readlink()==Path(original.name):
                names[alias] = key
                names.setdefault(key, alias)
    return REFRESH_MENU.replace("SAIKOT1_MENU_NAMES",json.dumps(names))

def refresh_panel(theme):
    if not (theme/"saikot1-palette.json").is_file():
        return
    # Give the shell a synchronous turn to process the icon change before
    # KService asks its task model to fetch the new launcher images.
    qdbus = next((name for name in ("qdbus6", "qdbus-qt6") if shutil.which(name)), None)
    if qdbus:
        subprocess.run([qdbus,"org.kde.plasmashell","/PlasmaShell",
                        "org.kde.PlasmaShell.evaluateScript",menu_refresh_script(theme)],check=False)
    if shutil.which("kbuildsycoca6"):
        # The .desktop files themselves didn't change. An incremental run can
        # leave the original panel texture in place indefinitely after login.
        subprocess.run(["kbuildsycoca6", "--noincremental"], check=False)


def sync(theme, accent, *, launcher_ink=None, light=False):
    count = apply(theme, accent, launcher_ink=launcher_ink, parallel=True, light=light)
    if count:
        for group in (0, 4):  # KIconLoader::Desktop and KIconLoader::Panel
            subprocess.run(["dbus-send", "--session", "--type=signal", "/KIconLoader",
                            "org.kde.KIconLoader.iconChanged", f"int32:{group}"], check=True)
        refresh_panel(theme)
        print(f"Updated {count} Saiko T1 icon files")


def _matching_action_packs(source, installed):
    expected = {"Name=Saiko T1 Dark", "Name=Saiko T1 Light", "Name=Saiko Liquid Glass"}
    for pack in (source, installed):
        index = pack / "index.theme"
        folder = pack / "symbolic/actions"
        if (pack.is_symlink() or index.is_symlink() or not index.is_file()
                or not folder.is_dir() or folder.resolve() != folder.absolute()):
            return False
        expected.intersection_update(index.read_text().splitlines())
    return bool(expected)


HIBERNATE_ALIASES = tuple(
    stem + suffix + ".svg"
    for stem in ("system-suspend-hibernate", "xfsm-hibernate")
    for suffix in ("", "-symbolic")
)
SLEEP_MASTERS = ("system-suspend.svg", "system-hibernate.svg")


def upgrade_hibernate_aliases(source, installed):
    """Redirect only the four original moon aliases to the existing snowflake."""
    if not _matching_action_packs(source, installed):
        return 0
    src, dest = (pack / "symbolic/actions" for pack in (source, installed))
    for name in SLEEP_MASTERS:
        if any((folder/name).is_symlink() or not (folder/name).is_file() for folder in (src, dest)):
            return 0
        if (src/name).read_bytes() != (dest/name).read_bytes():
            return 0
    old, new = SLEEP_MASTERS
    count = 0
    for name in HIBERNATE_ALIASES:
        reference, target = src/name, dest/name
        if not reference.is_symlink() or os.readlink(reference) != new:
            continue
        if not target.is_symlink() or os.readlink(target) != old:
            continue
        with tempfile.TemporaryDirectory(dir=dest) as work:
            link = Path(work)/name
            link.symlink_to(new)
            if target.is_symlink() and os.readlink(target) == old:
                link.replace(target)
                count += 1
    return count


# Hash only the old geometry. Each palette has its own embedded colour roles.
OLD_SESSION_PATHS = {
    "system-hibernate.svg": "e659bc0119da806760de511eb7b0766fd59bb791af9304f4470141f2c45b22fd",
    "system-log-out-rtl.svg": "c0423d4e48116aba5191c0be6a5544edc3b423ee27441d960594da13fd1e8173",
    "system-log-out.svg": "41220daecba3e97bd84978f629543ea41f724987be3349168a338f28b81b4633",
    "system-reboot.svg": "b770e02451c8c027aade63fdffa08dbdef82355c5ee2d359ea742ee85e75f642",
    "system-shutdown.svg": "4db8491565af889fe29c39b0ba756b11feab50eb624a1895d667dbb0e02fda57",
    "system-suspend.svg": "af714420bb3a0b3e6427e6ecd249790ee39afa673e724e5de979cb7dc8a2eadb",
    "system-switch-user.svg": "501577ab7e714859ee5f8662119c8e28c273ad64bf49561694d2d4d9bf0f0792",
    "system-user-prompt.svg": "cce4c1878551c8d5b524f964222c5fd95764dd4305f93a5d92589daacff64418",
}


# Kickoff used to share these names with file actions. Each new master must
# replace the link itself, never the document icon that the link points to.
SESSION_FILE_LINKS = {
    name + suffix + ".svg": (old + ".svg", master + ".svg")
    for name, old, master in (
        ("system-lock-screen", "document-encrypt", "system-lock-screen"),
        ("screen-lock", "document-encrypt", "system-lock-screen"),
        ("system-save-session", "document-save", "system-save-session"),
    )
    for suffix in ("", "-symbolic")
}


def _upgrade_kickoff_actions(src, dest):
    count = 0
    for name, (old, master) in SESSION_FILE_LINKS.items():
        target = dest / name
        if not target.is_symlink() or os.readlink(target) != old:
            continue
        reference = src / master
        if reference.is_symlink() or not reference.is_file():
            continue
        if name == master:
            write_atomic(target, reference.read_bytes())
        else:
            alias = src / name
            if (not alias.is_symlink() or os.readlink(alias) != master
                    or (dest/master).is_symlink() or not (dest/master).is_file()):
                continue
            with tempfile.TemporaryDirectory(dir=dest) as work:
                link = Path(work) / name
                link.symlink_to(master)
                if not target.is_symlink() or os.readlink(target) != old:
                    continue
                link.replace(target)
        count += 1
    return count


def upgrade_session_icons(source, installed):
    """Update stock session controls without following aliases or overwriting edited paths."""
    if not _matching_action_packs(source, installed):
        return 0
    src, dest = (pack / "symbolic/actions" for pack in (source, installed))
    count = 0
    for name, digest in OLD_SESSION_PATHS.items():
        new, old = src/name, dest/name
        if any(f.is_symlink() or not f.is_file() for f in (new, old)):
            continue
        previous = old.read_bytes()
        palette, sep, body = previous.partition(b"</style>")
        if not sep or hashlib.sha256(body).hexdigest() != digest:
            continue
        drawing = new.read_bytes().partition(b"</style>")[2]
        if drawing and drawing != body and old.read_bytes() == previous:
            write_atomic(old, palette + sep + drawing)
            count += 1
    count += upgrade_hibernate_aliases(source, installed)
    count += _upgrade_kickoff_actions(src, dest)
    if count:
        (installed / "index.theme").touch()
    return count


def upgrade_location_icon(source, installed):
    """Replace the old weather aliases without ever writing through a symlink."""
    if not _matching_action_packs(source, installed):
        return 0
    master = source / "symbolic/actions/mark-location.svg"
    if master.is_symlink() or not master.is_file():
        return 0
    count = 0
    for name in ("mark-location.svg", "mark-location-symbolic.svg"):
        target = installed / "symbolic/actions" / name
        if not target.is_symlink() or target.readlink() != Path("edit-paste-in-place.svg"):
            continue
        if name == master.name:
            write_atomic(target, master.read_bytes())
        else:
            with tempfile.TemporaryDirectory(dir=target.parent) as temp:
                link = Path(temp) / name
                link.symlink_to(master.name)
                link.replace(target)
        count += 1
    if count:
        (installed / "index.theme").touch()
    return count


# The original Steam glyphs were already expanded. Their file digests
# differ from the hashes of the new paths before stroke expansion.
PREVIOUS_PANEL_ICONS = {
    "symbolic/panel/steam_tray_mono.svg": "70e3dfa4722b91bf2d018f92aa6760c727e1ee4dd9a69440c131e4dc11414426",
    "symbolic/panel/steam-tray-offline.svg": "a1e87d8edd6dcddb9c3b49327a33910689bba59745c18f7a234882760e8da547",
    "symbolic/panel/steam-tray-attention.svg": "cfafb36d2662007c5f2a21a77af9f1404e9446f63225ee735c5a974aa16374f4"
}


def upgrade_symbolic(source, installed):
    """Replace only the original strokes the pack was built from, preserving edits."""
    for theme in (source, installed):
        index = theme/"index.theme"
        if (theme.is_symlink() or not index.is_file()
                or "Name=Saiko T1 Dark" not in index.read_text().splitlines()):
            return 0
    count = 0
    for new in (source/"symbolic").rglob("*.svg"):
        if new.is_symlink():
            continue
        target = installed/new.relative_to(source)
        if not target.is_file() or target.resolve() != target.absolute():
            continue
        data = new.read_bytes()
        source_hash = re.search(rb"<!--SaikoT1Stroke=([0-9a-f]{64})-->", data)
        if not source_hash:
            continue
        previous = target.read_bytes()
        # The installed master can be tinted. Use its saved identifier in that case.
        origin = re.search(rb"<!--SaikoT1Original=([0-9a-f]{64})-->", previous)
        original = origin[1] if origin else hashlib.sha256(previous).hexdigest().encode()
        prior = PREVIOUS_PANEL_ICONS.get(str(new.relative_to(source)))
        if original != source_hash[1] and original.decode() != prior:
            continue
        if target.read_bytes() != previous:
            continue
        write_atomic(target, data)
        count += 1
    if count:
        (installed/"index.theme").touch()
    return count
