"""Native Konsole profiles for the two Saiko T1 variants."""
from pathlib import Path

DEFAULT = ("konsolerc", "Desktop Entry", "DefaultProfile")
SYNC = ("konsolerc", "LightDarkTheme", "SyncProfileWithSystemTheme")
# ANSI order. These meanings stay fixed when the wallpaper accent changes.
# Keep ANSI 0/7 opposite for applications drawing explicit black/white pairs.
DARK = ("111111", "ffadb0", "95dbaa", "f7ce8c", "99c9ff", "e1b5f7", "87dadd", "efefef")
LIGHT = ("202020", "971f31", "155832", "724800", "184f8b", "704087", "04565e", "f6f6f6")


def resources(tokens):
    light = tokens["color"]["highlight"] == "#000000"
    # Konsole and the saved desktop profile refer to these files by name.
    # Derive the stable file ID independently of the translated display name.
    name = tokens["name"]
    profile_id = "Saiko T1 " + ("Light" if light else "Dark")
    stem = profile_id.replace(" ", "")
    # Inherit the built-in profile. Do not copy a shell, command, font or cwd.
    profile = f"[General]\nName={name}\nParent=FALLBACK/\n\n[Appearance]\nColorScheme={stem}\n"
    # Match the entire Aurorae face, including the neutral RGB, not just
    # its alpha. Konsole paints a separate client surface below the title.
    alpha = tokens["window"]["chrome"]
    scheme = f"[General]\nDescription={name}\nOpacity={alpha}\nBlur=true\n"
    colors = {"Background": tokens["color"]["window"][1:], "Foreground": tokens["color"]["text"][1:]}
    colors.update({f"Color{i}": value for i, value in enumerate(LIGHT if light else DARK)})
    for role, value in colors.items():
        rgb = bytes.fromhex(value)
        for suffix in ("", "Intense", "Faint"):
            # Konsole uses independent colours for faint text and bold ANSI.
            channels = rgb
            if suffix == "Intense" and role != "Background":
                channels = [round(c*.81 + (0 if light else 255)*.19) for c in rgb]
            elif suffix == "Faint" and role == "Foreground":
                channels = [72 if light else 204] * 3
            scheme += f"\n[{role}{suffix}]\nColor=" + ",".join(map(str, channels)) + "\n"
    return {f"{stem}.colorscheme": scheme, f"{profile_id}.profile": profile}


def prepare(data, tokens):
    """Never overwrite a user-created or subsequently edited scheme."""
    directory = Path(data)/"konsole"
    files = resources(tokens)
    # Migrate only the previous generated swatch, byte for byte. Preserve
    # edited ANSI palettes, unrelated schemes and custom profiles.
    light = tokens["color"]["highlight"] == "#000000"
    old = tokens.copy()
    old["window"] = dict(tokens["window"],chrome=.8 if light else .76)
    old["color"] = dict(tokens["color"],window="#ffffff" if light else "#181818")
    previous = resources(old)
    legacy = dict(tokens, name="Saiko Porcelain " + ("Light" if light else "Dark"))
    candidates = (files, previous, resources(legacy), resources(dict(old, name=legacy["name"])))
    directory.mkdir(parents=True, exist_ok=True)
    existing = {}
    for filename in files:
        dest = directory/filename
        if dest.is_symlink() or (dest.exists() and not dest.is_file()):
            return None
        if dest.is_file():
            existing[filename] = dest.read_bytes()
            if not any(existing[filename] == version[filename].encode() for version in candidates):
                return None
    for filename, contents in files.items():
        path = directory/filename
        if filename in existing and existing[filename] != contents.encode():
            import tempfile
            with tempfile.NamedTemporaryFile(dir=directory, delete=False) as stage:
                stage.write(contents.encode())
            if path.is_symlink() or path.read_bytes() != existing[filename]:
                Path(stage.name).unlink()
                return None
            Path(stage.name).replace(path)
        elif not path.exists():
            with path.open("x", encoding="utf-8") as file:
                file.write(contents)
    return next(f for f in files if f.endswith(".profile"))
