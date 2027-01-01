// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

// Values mirrored from saikot1/tokens.json and saikot1/light/tokens.json.
// The candidate uses the existing neutral palette, divider alpha and corner
// roles. KWin owns the actual Clear/Regular lens; QML never adds a second
// glass layer or changes ink polarity from the wallpaper.
var variants = Object.freeze(["clear", "regular"])
var radii = Object.freeze({
    header: 12,
    dock: 24,
    top: 18,
    popup: 16,
    tooltip: 14,
    item: 8,
    field: 8,
    menu: 14
})
var dividerAlpha = 0.105
var dark = Object.freeze({
    ink: "#f3f3f3",
    secondary: "#c8c8c8",
    canvas: "#1b1b1b",
    window: "#202020",
    selection: "#363636",
    popup: "#191919",
    accent: "#64dbce",
    warning: "#f6bd73",
    danger: "#ff868e",
    success: "#6ed7a2",
    highlight: "#ffffff",
    popupAlpha: 0.75
})
var light = Object.freeze({
    ink: "#202020",
    secondary: "#404040",
    canvas: "#fafafa",
    window: "#f5f5f5",
    selection: "#dadada",
    popup: "#f8f8f8",
    accent: "#00655f",
    warning: "#703f00",
    danger: "#90202c",
    success: "#1a5537",
    highlight: "#000000",
    popupAlpha: 0.76
})

function palette(isLight) {
    return isLight ? light : dark
}

function variant(value) {
    return value === "regular" ? "regular" : "clear"
}
