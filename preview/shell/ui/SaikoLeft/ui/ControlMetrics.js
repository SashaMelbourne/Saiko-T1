// SPDX-License-Identifier: GPL-2.0-or-later
.pragma library

// All three surfaces measure from the visible plate, excluding the 4 px
// KWin mask guard and Plasma's panel margins. Endpoints refer to ink.
function content(width) {
    const inset = Math.min(16, Math.max(13, Math.round(width / 14)))
    // At the compact breakpoint the 15 px symbol extends half a pixel
    // beyond its 13 px slot after the SVG's own optical padding.
    const compact = width < 180
    return { left: inset, right: width - inset, width: width - 2 * inset,
             compact, inkInset: inset - (compact ? .5 : 0) }
}
