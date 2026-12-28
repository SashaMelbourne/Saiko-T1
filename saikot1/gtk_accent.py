"""Small reversible GTK overrides for KDE-managed Breeze profiles."""
from pathlib import Path
import os
import re
import stat
import tempfile

PROFILES = ("gtk-3.0", "gtk-4.0")
START = "\n/* Saiko T1: GTK begin */\n"
END = "/* Saiko T1: GTK end */\n"
# Some desktop tools trim the final newline on save. Require the complete
# closing marker, including when it sits exactly at the end of the file.
BLOCK = re.compile(re.escape(START) + r".*?" + re.escape(END.rstrip("\n")) + r"(?:\n|\Z)", re.S)
IMPORT = re.compile(r"""@import\s+(?:url\(\s*)?['"](?:\./)?colors\.css['"]\s*\)?\s*;""")
IMPORT_LINE = re.compile(r"(?m)^[ \t]*@import\s+[^;]+;")


def gtk_stamp(config):
    files = [Path(__file__)]
    for name in PROFILES:
        files.extend(config/name/item for item in ("colors.css", "gtk.css", "settings.ini"))
    return [p.stat().st_mtime_ns if p.is_file() else 0 for p in files]


def _chrome(tokens, gtk4, choice):
    """Adaptive controls on GTK's own chrome, leaving app content and semantic actions alone."""
    colors, alpha = tokens["color"], tokens["alpha"]
    text = colors["text"]
    def tint(amount):
        return f'alpha({colors["highlight"]},{amount})'

    def rule(nodes, state, declarations):
        return ",\n".join(node + state for node in nodes) + " {\n  " + declarations + "\n}\n"

    # GTK 4's caption buttons have no .titlebutton and sit in windowcontrols.
    # A GtkDropDown's popup lives below headerbar too, outside its trigger.
    header = "headerbar:not(.selection-mode):not(.development)"
    action = "button:not(.titlebutton):not(.link):not(.osd):not(.color)"
    neutral = ":not(.suggested-action):not(.destructive-action)"
    buttons = [header + (" :not(windowcontrols) > " if gtk4 else " ") + action + neutral,
               "popover " + action + neutral]
    rows = ["popover modelbutton" + neutral, "popover list > row" + neutral]
    # Breeze paints list backgrounds even inside nested boxes and scrollers.
    layers = ["popover list"]
    if gtk4:
        rows.append("popover listview > row" + neutral)
        layers.extend(("popover listview", "popover .dropdown-searchbar",
                       header + " dropdown > button > box > stack > row"))
    else:
        rows.append("menu menuitem" + neutral)
    controls = buttons + rows
    clear = "background-image: none; background-color: transparent; box-shadow: none;"
    # GTK does not guarantee compositor blur. Use the same density as the
    # popover so white behind a pressed button cannot wash out the label.
    result = rule([header], "", f'background-image: none; background-color: alpha({colors["header"]},{alpha["popover"]});'
                  f' color: {text}; border-color: {tint(alpha["divider"])};')
    result += rule(layers + [node + " > label" for node in controls], "", clear)
    result += rule(controls, "", clear + " border-color: transparent;")
    result += rule(rows, "", f'border-radius: {tokens["radius"]["item"]}px;')
    # Nested buttons and tabs reveal the material of their own header.
    # Only checked items pick up the palette accent.
    layer, pressed = tokens["window"]["contentLayer"], tokens["window"]["fieldLayer"]
    result += rule(buttons, ":not(.flat):not(:disabled)",
                   f'background-color: {tint(.03)}; border-color: {tint(alpha["divider"])};')
    result += rule(controls, ":not(:disabled)", f"color: {text};")
    # Breeze assigns the insensitive colour directly to child labels.
    result += rule(controls + [node + " label" for node in controls], ":disabled",
                   f'color: {colors["secondary"]};')
    result += rule(buttons, ":hover:not(:disabled)", f'border-color: {tint(alpha["pressed"])};')
    tabs = ["notebook > header > tabs > tab"]
    result += rule(tabs, "", clear)
    for state, strength in ((":hover", layer), (":checked", pressed),
                            (":selected", pressed), (":active", pressed)):
        fill = tint(strength) if state == ":hover" else f'alpha({choice},{strength})'
        result += rule(controls + tabs, state + ":not(:disabled)", f'background-color: {fill};')
    result += rule(controls, ":checked:disabled", f'background-color: {tint(layer)};')
    focus = ":focus-visible" if gtk4 else ":focus"
    field = tokens["plasmaField"]
    result += rule(controls, focus + ":not(:disabled)",
                   f'box-shadow: inset 0 0 0 1px {field["focusOutline"]};')
    # GtkDropDown puts an opaque GtkSearchEntry above its list, even when
    # the enclosing search bar is transparent. Keep validation states native.
    search = [node + " entry.search:not(.error):not(.warning)" for node in (header, "popover")]
    result += rule(search, "", "background-image: none; box-shadow: none;"
                   f' background-color: alpha({field["fill"]},{field["base"]});'
                   f' border-color: {tint(alpha["divider"])}; color: {text};')
    result += rule(search, ":hover:not(:disabled)", f'border-color: {tint(alpha["pressed"])};')
    result += rule(search, ":focus-within:not(:disabled)" if gtk4 else ":focus:not(:disabled)",
                   f'border-color: {field["focusOutline"]};')
    result += rule(search, ":disabled", f'color: {colors["secondary"]};')
    if gtk4:
        result += rule(search, " > text > placeholder", f'color: {colors["secondary"]};')
        result += rule(["dropdown popover listview > row"], "", "padding: 4px 8px;")
    return result


def styles(palette, tokens, gtk4):
    def color(role):
        return "#" + bytes(palette[role]).hex()
    alpha = tokens["alpha"]
    radius = tokens["radius"]
    def rgb(role):
        return ",".join(map(str, bytes.fromhex(tokens["color"][role][1:])))
    # Precompute the wash identically for GTK 3 and 4, preserving the
    # neutral foreground's contrast budget on both variants.
    neutral = bytes.fromhex(tokens["color"]["highlight"][1:])
    choice = "#" + bytes(round(.4*n + .6*c) for n,c in zip(neutral, palette["link"])).hex()
    popup = rgb("popup")
    # GTK 4 draws the arrow and the body as siblings. Only the body
    # gets rounded corners. GTK 3 draws the arrow on the popover itself.
    surfaces = "popover > contents, popover > arrow" if gtk4 else "popover.background, menu"
    menu = "popover.menu > contents" if gtk4 else "menu, popover.background.menu"
    shell = "popover > contents" if gtk4 else "popover.background"
    separators = "popover separator" if gtk4 else "popover separator, menu separator"
    panels = ("popover > contents > list, popover > contents > .view, popover > contents > toolbar"
              if gtk4 else "popover.background > list, popover.background > .view, popover.background > toolbar")
    row = "listview > row" if gtk4 else "list > row"
    # Named overrides rebind Breeze's own text, including visited links.
    # Direct selectors also work for GTK 4 providers that ignore Breeze's names.
    return f"""@define-color link_color_breeze {color("link")};
@define-color link_visited_color_breeze {color("visited")};
label link:link, button.link:link {{ color: @link_color_breeze; }}
label link:visited, button.link:visited {{ color: @link_visited_color_breeze; }}
:not(.linked) > entry:not(.flat),
:not(.linked) > button.text-button:not(.circular):not(.pill):not(.titlebutton) {{
  border-radius: {radius["field"]}px;
}}
tooltip, tooltip.background {{
  background-image: none;
  background-color: rgba({rgb("tooltip")},{alpha["tooltip"]});
  color: {tokens["color"]["text"]};
  padding: 5px 9px;
  border: none;
  border-radius: {radius["tooltip"]}px;
  box-shadow: none;
  text-shadow: none;
}}
tooltip label {{
  background-color: transparent;
  color: {tokens["color"]["text"]};
  padding: 0;
}}
{surfaces} {{
  background-image: none;
  background-color: rgba({popup},{alpha["popover"]});
  color: {tokens["color"]["text"]};
  border: 1px solid rgba({rgb("highlight")},{alpha["divider"]});
}}
{shell} {{ border-radius: {radius["popup"]}px; }}
{menu} {{ border-radius: {radius["menu"]}px; }}
{panels} {{
  background-color: transparent;
  background-image: none;
  border: none;
}}
{separators} {{
  background-image: none;
  background-color: rgba({rgb("highlight")},{alpha["divider"]});
}}
{row}:hover, {row}:selected {{
  border-radius: {radius["item"]}px;
}}
switch:checked:not(:disabled) {{
  background-image: none;
  background-color: alpha({choice},{alpha["selected"]});
}}
switch:checked:not(:disabled) slider {{
  background-image: none;
  background-color: {color("accent")};
  border-color: {color("accent")};
}}
""" + _chrome(tokens, gtk4, choice)


def sync_gtk(config, palette, tokens=None):
    """Update just our marked section, leaving existing GTK rules and imports intact."""
    for name in PROFILES:
        directory = config/name
        path = directory/"gtk.css"
        if path.is_symlink() or not path.is_file():
            continue
        original = path.read_bytes()
        source = original.decode("utf-8", errors="surrogateescape")
        result = BLOCK.sub("", source)
        if "/* Saiko T1: GTK begin */" in result:
            continue  # do not change a manually edited or incomplete marker
        settings = directory/"settings.ini"
        if palette and settings.is_file() and (directory/"colors.css").is_file():
            settings_text = settings.read_text(errors="replace")
            theme = re.search(r"(?m)^gtk-theme-name\s*=\s*(.+)$", settings_text)
            dark = re.search(r"(?im)^gtk-application-prefer-dark-theme\s*=\s*(true|1)\s*$", settings_text)
            imports = list(IMPORT_LINE.finditer(result))
            kde = any(IMPORT.search(line[0]) for line in imports)
            light = tokens["color"]["highlight"] == "#000000"
            allowed = ("breeze", "breeze-light") if light else ("breeze", "breeze-dark")
            if kde and bool(dark) != light and (not theme or theme[1].strip().lower() in allowed):
                # Earlier imports keep working. Existing user selectors remain later in the file.
                pos = imports[-1].end()
                rules = styles(palette, tokens, name == "gtk-4.0")
                result = result[:pos] + START + rules + END + result[pos:]
        updated = result.encode("utf-8", errors="surrogateescape")
        if updated == original:
            continue
        with tempfile.NamedTemporaryFile(dir=directory, delete=False) as out:
            out.write(updated)
        tmp = Path(out.name)
        try:
            if not path.is_symlink() and path.read_bytes() == original:
                os.chmod(tmp, stat.S_IMODE(path.stat().st_mode))
                tmp.replace(path)
        finally:
            tmp.unlink(missing_ok=True)
