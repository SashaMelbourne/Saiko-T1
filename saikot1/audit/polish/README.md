# Saiko T1 in Plasma 6

The Light and Dark tests ran in isolated KWin Wayland sessions. The screenshots show real Plasma windows and panels with repeatable test tracks, sensor readings and third-party service icons. Each report documents its test conditions.

![Light and Dark docks on six pairs of backgrounds](system/docks.png)

| Area | Changes | Evidence |
|---|---|---|
| [Glass](glass/README.md) | Softened the top edge and retained the denser Light dock background to keep the Cachy mark legible on saturated wallpapers. | [Contrast and color restoration](system/glass.csv) |
| [Player](player/README.md) | Balanced margins around the artwork and button, reclaimed space when hidden and preserved keyboard controls. | [Width thresholds](player/width.csv) |
| [Tray and Cachy](consistency/README.md) | Reduced edge highlights, aligned spacing and rules, restored the magnifier for empty results and adapted the menu for larger fonts and smaller screens. | [Size comparison](consistency/fit.png) |
| [Tooltips](../panels/integrated/after/README.md) | Tooltips sit 10 px from the top panels and dock and disappear when a popup opens. | [Measurements on click](system/dismiss.csv) |
| [Notifications and keyboard](interactions/README.md) | Made room above dock thumbnails in the new layout while retaining explicit notification placement. | [Return to Breeze](interactions/placement.csv) |
| [Windows and motion](motion/README.md) | Closing a window early reverses its motion smoothly. Interrupted minimize animations leave no extra frames. Disabled animations stay disabled. | [Loaded KWin effects](system/effects.csv) |
| [Installation and restore](system/README.md) | Preserved pinned apps, original panel heights and manual edits. Tested an update of the rounded corners plugin. | [Six font families](system/fonts.csv) |

## Limits

On a display 540 logical pixels high, some stock Plasma popups, including Calendar and Volume, can overlap the dock. Applications that draw their own frames and controls determine their appearance. Without a compatible KWin plugin, bottom corners retain their default shape.

[UI kit](../../../Saiko-T1-UI-Kit.html) · [Installation](../../../SAIKO-T1.md)
