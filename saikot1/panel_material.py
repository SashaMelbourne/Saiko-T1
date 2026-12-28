"""Estimate the backing needed by small white or graphite glyphs over wallpaper."""
import json
import math
from PIL import Image, ImageOps


def content_layer(sample, tokens):
    """Reserve enough contrast for Dolphin's 70% metadata on glass.

    Estimate both native blur and the full window saturation range. Never
    paint a wallpaper sample into the client. Only adjust its transmission.
    """
    light = tokens["color"]["highlight"] == "#000000"
    window = tokens["window"]
    chrome = round(255 * window["chrome"]) / 255
    foreground = int(tokens["color"]["window"][1:3], 16)
    canvas = 255 if light else 0
    # Upper/lower sRGB grey limits for the theme's subdued file details.
    target = 206 if light else 66
    floor = round(255 * window["contentLayer"])
    # Each RGB triplet needs the same correction wherever it occurs. Count
    # duplicates in Pillow, preserving their weight in the percentile.
    area = sample.width * sample.height
    density = [0] * 103
    weights = (.2126, .7152, .0722)
    for count, rgb in sample.getcolors(area):
        y = sum(c*w for c,w in zip(rgb, weights))
        # Luminance after the strongest permitted chroma boost (160%).
        channels = [max(0, min(255, y + 1.6 * (c-y))) for c in rgb]
        if light:
            limit = min(y, sum(c*w for c,w in zip(channels, weights)))
        else:
            limit = max(y, sum(w*c**2.4 for c,w in zip(channels, weights))**(1/2.4))
        base = chrome*foreground + (1-chrome)*limit
        level = 0
        if (light and base < target) or (not light and base > target):
            level = math.ceil(255 * (target-base) / (canvas-base))
        density[min(level, 102)] += count
    # A few stars or specular highlights cannot cover a whole text line.
    # Avoid dimming every window because of a tiny highlight on one display.
    rank = int(.98 * (area-1))
    for level, count in enumerate(density):
        rank -= count
        if rank < 0:
            return max(floor, level)
    return floor


# Panel windows use the physical area under them. This estimate only changes
# transmission. Neither an image nor an accent colour is painted on the surface.
def levels(image, tokens, screen=None):
    if image is None:
        return {}
    # Both exif_transpose and convert copy an already upright RGB image.
    image.load()
    full = ImageOps.exif_transpose(image) if image.getexif().get(274, 1) != 1 else image
    if full.mode != "RGB":
        full = full.convert("RGB")
    if screen and min(screen) > 0:
        # Match the default centred fill crop, including portrait displays.
        ratio = screen[0] / screen[1]
        w = min(full.width, max(1, round(full.height * ratio)))
        h = min(full.height, max(1, round(full.width / ratio)))
        x, y = (full.width - w)//2, (full.height - h)//2
        if (w, h) != full.size:
            # resize(box=...) rounds some edge samples differently.
            full = full.crop((x, y, x + w, y + h))
    sample = full.resize((64,36), Image.Resampling.BOX)
    light = tokens["color"]["highlight"] == "#000000"
    base = int(tokens["color"]["panel"][1:3],16)
    result = {"contentLayer": content_layer(sample, tokens)}
    for location, y in (("top",0),("bottom",33)):
        for name, a, b in (("left",0,16),("center",21,43),("right",48,64)):
            # Use a small percentile range, not a single bright or dark speck.
            area = sample.crop((a,y,b,y+3))
            data = area.get_flattened_data() if hasattr(area,"get_flattened_data") else area.getdata()
            pixels = sorted(sum(c*w for c,w in zip(rgb,(.2126,.7152,.0722))) for rgb in data)
            is_dock = location == "bottom"
            opacity = tokens["alpha"]["dock" if is_dock else "panel"]
            if light:
                # The stock KSvg face is sufficiently opaque for black.
                # Reveal more of a brighter backdrop under the glass.
                low = pixels[int(.075*len(pixels))]
                target = 130 if is_dock else 165
                # The dock carries painted icons on a lighter base. Keep at
                # least 79% of that base, including on bright saturated walls.
                floor = .79 * opacity if is_dock else .32
                desired = max(floor,(target-low)/max(1,base-low))
                level = -round(100*max(0,1-desired/opacity))
            else:
                high = pixels[int(.925*len(pixels))]
                surface = high*(1-opacity)+base*opacity
                target = 115 if is_dock else 87
                level = round(100*min(.50, max(0,(surface-target)/max(1,surface-12))))
            result[location+":"+name]=level
    return result


def extra_levels(sources, tokens, primary, open_image, cached=None):
    """Keep global accent colours. Only local transmission varies per screen."""
    # The caller merges these records back into primary. A shared source
    # must not accidentally create a recursive dict in the JSON cache.
    cache = dict(cached or {})
    if 0 in sources:
        cache[sources[0]] = primary.copy()
    # Decode a shared wallpaper only once even with different screen crops.
    pending = {}
    for screen, source in sources.items():
        if not screen or source in cache:
            continue
        path, size = source
        # Unavailable wallpaper on another screen gets neutral glass.
        cache[source] = {}
        if path:
            pending.setdefault(path, []).append(size)
    for path, sizes in pending.items():
        try:
            with open_image(path) as image:
                for size in sizes:
                    cache[path, size] = levels(image, tokens, size)
        except (OSError, ValueError, Image.DecompressionBombError):
            pass
    return {str(i): cache[source] for i, source in sources.items() if i}


# A newly created panel can be attached at any time. Never attach a second
# light to the same containment, or recreate a helper removed by its user.
def update(state, config, app, shades):
    source = config / "plasma-org.kde.plasma.desktop-appletsrc"
    if not source.is_file():
        return
    signature = source.stat().st_mtime_ns
    if state.get("materialStamp")==[signature,shades]:
        return
    seen = state.get("styledPanels", [])
    panels = state["panelState"]
    values = panels.get("values", [])
    managed = [row for row in values if row[2:5] == ["org.saiko.paneltype","General","backdropVeil"]]
    request = dict(seen=seen, levels=shades, managed=managed,
                   owned=[wid for _,wid,kind in panels.get("added",[]) if kind=="org.saiko.paneltype"])
    script = r"""
    (function (request) {
        const seen=request.seen, added=[], managed=request.managed;
        for (const p of panels()) {
            const widgets = p.widgets();
            let helper=widgets.find(w=>w.type==="org.saiko.paneltype");
            if (!helper && !seen.includes(p.id) && widgets.some(w =>
                    w.type.startsWith("org.kde.") || w.type.startsWith("org.saiko."))) {
                helper=p.addWidget("org.saiko.paneltype");
                if (helper) added.push([p.id,helper.id,helper.type]);
            }
            if (!helper) continue;
            if (!seen.includes(p.id)) seen.push(p.id);
            helper.currentConfigGroup=["General"];
            const local=request.levels[String(p.screen)] || request.levels;
            const value=local[p.location+":"+p.alignment] || 0;
            const old=Number(helper.readConfig("backdropVeil",101));
            if (!request.owned.includes(helper.id) && !added.some(row=>row[1]===helper.id)) {
                // A pre-existing helper must get its own value back at exit,
                // even after several wallpaper changes and Light/Dark switches.
                const record=managed.find(row=>row[0]===p.id && row[1]===helper.id);
                if (record && old!==record[6]) continue;
                if (record) record[6]=value;
                else managed.push([p.id,helper.id,helper.type,"General","backdropVeil",old,value]);
            }
            if (old!==value) {
                helper.writeConfig("backdropVeil",value);
                helper.reloadConfig();
            }
        }
        print(JSON.stringify({added,seen,managed}));
    })(%s)
    """ % json.dumps(request)
    result = json.loads(app.plasma(script))
    panels.setdefault("added",[]).extend(result["added"])
    panels["values"]=[row for row in values if row not in managed] + result["managed"]
    state["styledPanels"]=result["seen"]
    state["materialStamp"]=[signature,shades]
