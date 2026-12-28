"""Audit GTK symbolic masks in the current icon set. Never reads application data."""
from collections import defaultdict
from pathlib import Path
import sys
import gi

gi.require_version("Gtk","3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gtk, Gdk, GdkPixbuf

base = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(__file__).resolve().parents[2]
name = "Saiko-T1-Dark"
folder = base / name / "symbolic"
icons = Gtk.IconTheme.new()
icons.set_search_path([str(base),*icons.get_search_path()])
icons.set_custom_theme(name)
ink = Gdk.RGBA(1,1,1,1)
def mask(pb):
    data = pb.get_pixels()
    stride = pb.get_rowstride()
    return [data[y*stride+x*4+3]/255 for y in range(pb.get_height()) for x in range(pb.get_width())]

groups = defaultdict(list)
for path in sorted(folder.rglob("*-symbolic.svg")):
    groups[path.resolve()].append(path.stem)
print("Files",len(groups),"Names",sum(map(len,groups.values())))
failed = False
for size in [16,24]:
    missing,empty,changed,invalid=[],{},[],[]
    for file, names in groups.items():
        info = icons.lookup_icon(names[0],size,Gtk.IconLookupFlags.FORCE_SIZE)
        if not info or Path(info.get_filename()).resolve()!=file:
            missing.append(names[0])
            continue
        try:
            a = mask(GdkPixbuf.Pixbuf.new_from_file_at_scale(str(file),size,size,True))
            b = mask(info.load_symbolic(ink,None,None,None)[0])
        except Exception:
            invalid.append(file.name)
            continue
        if sum(b)<.5 and sum(a)>1:
            empty[file.stem]=names
        elif len(a)==len(b) and sum(a)>1 and sum(abs(x-y) for x,y in zip(a,b))/sum(a)>.85:
            changed.append(file.stem)
    print("Size",size,"other resolution",len(missing),"unreadable",len(invalid),"empty",len(empty),
          "including aliases",sum(map(len,empty.values())),"substantially changed",len(changed))
    print("Blank:", ', '.join(empty))
    print("Review sample:", ', '.join(changed[:10]))

    failed |= bool(missing or invalid or empty)
if not groups or failed:
    raise SystemExit("GTK symbolic mask check failed")
