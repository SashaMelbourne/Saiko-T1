"""Verify GTK's actual recolouring of symbolic window controls and formerly missing icons in an icon pack."""
from pathlib import Path
import sys
import gi

gi.require_version("Gtk","3.0")
from gi.repository import Gtk, Gdk

icons = Gtk.IconTheme.new()
source = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path(__file__).resolve().parents[1]
icons.set_search_path([str(source),*icons.get_search_path()])
icons.set_custom_theme("Saiko-T1-Dark")
families = {
    "list-add", "application-menu", "applications-education-mathematics", "edit-clear-all",
    "filename-divider", "format-text-italic", "list-remove", "input-num-on",
    "battery-profile-balanced", "ime-chinese-traditional", "network-mobile-off",
    *("format-justify-"+side for side in ("left", "right", "center", "fill")),
    *(f"network-mobile-{percent}{suffix}" for percent in range(0, 101, 20)
      for suffix in ("", "-hspa")),
}
symbols = source/"Saiko-T1-Dark/symbolic"
targets = {f.stem:f.resolve() for f in symbols.rglob("*-symbolic.svg")
           if f.resolve().stem in families}
assert families == {p.stem for p in targets.values()}
for size in [16,20,24,32]:
    for name, path in targets.items():
        info = icons.lookup_icon(name, size, Gtk.IconLookupFlags.FORCE_SIZE)
        assert info and Path(info.get_filename()).resolve() == path, name
        colors = []
        for rgb in [(1, .5, .5), (.1, .8, .25)]:
            pixbuf, symbolic = info.load_symbolic(Gdk.RGBA(*rgb, 1),None,None,None)
            pixels = pixbuf.get_pixels()
            assert symbolic and max(pixels[3::4]) > 65, (name, size)
            colors.append(pixels)
        assert colors[0] != colors[1], (name, size)
    for action in ("close","minimize","maximize","restore"):
        info=icons.lookup_icon("window-"+action+"-symbolic",size,Gtk.IconLookupFlags.FORCE_SIZE)
        assert info and Path(info.get_filename()).is_relative_to(source)
        pixbuf, symbolic = info.load_symbolic(Gdk.RGBA(1,1,1,1),None,None,None)
        assert symbolic and pixbuf.get_has_alpha()
        pixels = pixbuf.get_pixels()
        stride = pixbuf.get_rowstride()
        coverage = sum(pixels[y*stride+x*4+3] for x in range(size) for y in range(size))/(255*size**2)
        assert .02 < coverage < .34,(size,action,coverage)
        if action in ("restore","maximize"):
            assert pixels[(size//2)*stride + (size//2)*4+3] < 24,(size,action)
    print(f"GTK {size}px OK, {len(targets)} symbolic names and 4 window controls")
