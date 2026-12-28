"""Generate one portable HTML guide using Saiko T1's current exports."""
import base64
import html
import io
import json
from pathlib import Path
import re
import sys
from PIL import Image

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parents[1]
sys.path.insert(0,str(HERE.parent))
from accent import TOKENS, icon_inks, wallpaper_palette
from icon_accent import GraphiteInk, icon_paint, raster, targets
from panel_material import levels

LIGHT = json.loads((HERE.parent/"light/tokens.json").read_text())

ICONS = PROJECT / TOKENS["icons"]
ART = HERE / "examples"


def url(path):
    kind = {"png":"png", "webp":"webp", "svg":"svg+xml"}[path.suffix[1:]]
    return "data:image/"+kind+";base64,"+base64.b64encode(path.read_bytes()).decode()


def export():
    symbolic = {p.stem:p for p in (ICONS/"symbolic").rglob("*.svg")
                if not p.parent.name.startswith("ui-")}
    source = (HERE/"index.html.in").read_text()
    icons = {}
    for key in ["edit-find","window-maximize","window-minimize","go-home","user-home"]:
        icons[key]=url(symbolic.get(key) or symbolic[key+"-symbolic"])
    for key in re.findall(r'\[\[([a-z0-9-]+)\]\]',source):
        if key not in icons:
            icons[key] = url(symbolic.get(key) or symbolic[key+"-symbolic"])
    for key in icons:
        source=source.replace("[["+key+"]]",'<i class="i i-'+key+'" aria-hidden="true"></i>')
    css="\n".join('.i-'+k+'{--icon:url("'+v+'")}' for k,v in icons.items())
    css += "\n:root{" + "".join("--radius-"+k+":"+str(v)+"px;" for k,v in TOKENS["radius"].items()) + "}"
    apps={k:url(ICONS/"64x64/apps"/(k+".png")) for k in
          ["cachyos","dolphin","firefox","konsole","chatgpt","steam","telegram","spotify","systemsettings"]}
    shots = {p.stem:url(p) for p in sorted(ART.glob("*.png"))}
    shots.update({p.stem:url(p) for p in (HERE.parent/"audit/panels").glob("*.png")})
    shots["panel-tips"] = url(HERE.parent/"audit/panels/integrated/after/tips.png")
    audit = HERE.parent/"audit/widgets"
    samples = {}
    geometry = json.loads((audit/"examples/shell-geometry.json").read_text())
    def shell_sample(widget_id, mode):
        area = geometry[mode][widget_id]
        path = audit/"examples"/area["file"]
        if path.stem not in shots:
            shots[path.stem] = url(path)
        with Image.open(path) as image:
            width, height = image.size
        x, y, w, h = area["rect"]
        if not (0 <= x < x+w <= width and 0 <= y < y+h <= height):
            raise ValueError(f"{widget_id} outside {path.name}")
        return [path.stem, 100*x/width, 100*y/height, 100*w/width, 100*h/height]

    for widget in json.loads((audit/"inventory.json").read_text())["items"]:
        key = widget["id"].removeprefix("org.kde.plasma.")
        files = [audit/"examples"/(key+"-"+mode+".png") for mode in ("dark","light")]
        if widget["id"] in geometry["dark"]:
            samples[key] = [widget["name"], *[shell_sample(widget["id"], mode) for mode in ("dark", "light")]]
        elif all(f.is_file() for f in files):
            samples[key] = [widget["name"], *map(url, files)]
        else:
            raise FileNotFoundError(f'Missing widget examples for {widget["id"]}')
    source = source.replace("%%WIDGETS%%", json.dumps(samples,ensure_ascii=False).replace("<",r"\u003c"))
    wallpapers=[]
    def preview(image, tokens):
        root=PROJECT/tokens["icons"]
        materials=dict(targets(root.resolve()))
        hue, colors=wallpaper_palette(image,tokens)
        shades=levels(image,tokens)
        ink, launcher_ink=icon_inks(colors, hue, tokens)
        palette={k:"#"+bytes(v).hex() for k,v in colors.items()}
        adaptive={}
        for key in apps:
            icon=(root/"64x64/apps"/(key+".png")).resolve()
            part=materials.get(icon)
            pigment=icon_paint(icon,ink,launcher_ink)
            if isinstance(part, tuple) and pigment and (pigment != part[0] or isinstance(part, GraphiteInk)):
                data=raster(icon.read_bytes(),part,pigment,part[1])
                adaptive[key]="data:image/png;base64,"+base64.b64encode(data).decode()
        return dict(shades=shades,adaptive=adaptive,**palette)

    light_apps={k:url(PROJECT/LIGHT["icons"]/"64x64/apps"/(k+".png")) for k in apps}
    for name,title in [("Metal","Metal"),("OrangeFeathers","Sunset"),("GreenFeathers","Emerald"),("PurpleFeathers","Amethyst")]:
        p=ART/(name+".webp")
        with Image.open(p) as image:
            wallpapers.append(dict(url=url(p),title=title,light=preview(image,LIGHT),**preview(image,TOKENS)))
    # All four photographs have a measurable hue. Include a truly neutral
    # swatch to demonstrate the same fallback used without a local image.
    neutral=Image.new("RGB",(16,9),"#868686")
    data=io.BytesIO()
    neutral.save(data, "PNG")
    wallpapers.append(dict(url="data:image/png;base64,"+base64.b64encode(data.getvalue()).decode(),
                           title="Neutral background",light=preview(neutral,LIGHT),**preview(neutral,TOKENS)))
    for key,value in {"STYLES":css, "WALLS":json.dumps(wallpapers), "APPS":json.dumps(apps),
                      "LIGHTAPPS":json.dumps(light_apps), "DAY":json.dumps(LIGHT,ensure_ascii=False),
                      "SHOTS":json.dumps(shots), "THEME":json.dumps(TOKENS,ensure_ascii=False),
                      "LICENSE":html.escape((ART/"CachyOS-Wallpapers-LICENSE.txt").read_text())}.items():
        source=source.replace("%%"+key+"%%",value)
    out=PROJECT/"Saiko-T1-UI-Kit.html"
    out.write_text(source)
    print(out.name,len(icons),"symbols",len(shots),"native examples",len(samples),"widget pairs",len(source))

if __name__=="__main__":
    export()
