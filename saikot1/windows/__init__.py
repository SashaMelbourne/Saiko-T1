"""Saiko T1 title bars and native Breeze controls. No writes to the live session."""


def apply_palette(theme, tokens):
    """Update an initialized KDE color-scheme ConfigParser before serialization."""
    colors = tokens["color"]

    def rgb(value):
        return ",".join(map(str, bytes.fromhex(value.removeprefix("#"))))

    # Toolbars and the decoration form one surface. Focus only changes the text.
    surface = rgb(colors["window"])
    text, muted = rgb(colors["text"]), rgb(colors["secondary"])

    # KDecoration3 reads the inactive Header palette, including ForegroundNormal.
    # Qt clients with older title bars still read the matching WM roles.
    theme["Colors:Header"].update(
        BackgroundNormal=surface, BackgroundAlternate=surface,
        ForegroundNormal=text, ForegroundInactive=muted)
    theme["Colors:Header][Inactive"].update(
        BackgroundNormal=surface, BackgroundAlternate=surface,
        ForegroundNormal=muted, ForegroundInactive=muted)
    theme["WM"].update(
        activeBackground=surface, inactiveBackground=surface,
        activeForeground=text, inactiveForeground=muted,
        activeBlend=text, inactiveBlend=muted)


def window_settings(tokens):
    """Map (KConfig file, group, key) to KDE strings for selective apply/restore."""
    prefs = tokens["window"]
    deco = "org.kde.kdecoration2"
    return {
        ("breezerc", "Common", "ShadowSize"): prefs["shadow"],
        ("breezerc", "Common", "ShadowStrength"): str(prefs["strength"]),
        ("breezerc", "Common", "ShadowColor"): "0,0,0",
        ("breezerc", "Common", "RoundedCorners"): "true",
        ("breezerc", "Common", "OutlineEnabled"): "false",
        ("breezerc", "Style", "ToolBarDrawItemSeparator"): "false",
        ("breezerc", "Windeco", "DrawBackgroundGradient"): str(prefs.get("gradient", False)).lower(),
        ("breezerc", "Style", "MenuOpacity"): str(prefs.get("menuOpacity", 88)),
        ("kwinrc", deco, "BorderSizeAuto"): "false",
        ("kwinrc", deco, "BorderSize"): prefs.get("border", "None"),
    }
