# Right panel and tooltip spacing

**Every tested tooltip kept 10 px from the panel and at least 10 px from the screen edge.** Both themes ran in isolated KWin and Plasma at 1920 × 1080. Coordinates are in logical pixels. The test used project QML, test icons and sample text. [42 measurements](results.csv) · [Earlier findings](../README.md).

## Moving quickly between icons

Moving from a short label to the clipboard previously triggered two tooltip owners in succession, the nested `CompactApplet` and the tray cell. The first showed a stock frame 384 px wide. The popup then narrowed to 284 px and lost its gap for one frame. [PanelTips](../../../../templates/PanelTips.qml.in) now handles both hover regions. The [test](../../../../tst_center.qml) checks matching dimensions, the text and the return to the widget's tooltip when custom content appears.

In a separate Plasma 6.8.4 session, the pointer moved between ChatGPT and the clipboard every 150 ms. Each theme received six clipboard hovers at each of 100%, 125%, 150%, 175% and 200%. In all 60 cases the tooltip with sample text stayed at 284 × 76 with a 10 px gap. At 125%, a further check moved the pointer from the cell edge to the center of the icon. With a 14 pt font, height increased to 100 px while width and spacing stayed fixed.

These three consecutive frames at 125% start when the clipboard text first appears in each run.

![Moving to the clipboard before and after the fix](tray-tooltip-handoff.png)

## Tray at 100% and 125%

[PanelTips](../../../../../org.saiko.paneltype/contents/ui/PanelTips.qml) preserves existing tooltip bindings when icons appear or disappear. Hovering again after the icon list changed gave the same sizes in all four runs.

| Element | Before | After |
|---|---|---|
| Arrow after a tray update | 190 × 40 at 125% | 173 × 29 [before](dark-125-arrow-tip.png) and [after](dark-125-arrow-after.png) the update |
| Clipboard and application icon with long text | 384 × 107, four lines | 284 × 76, three lines with an ellipsis. [Clipboard](dark-125-clipboard-tip.png) · [Icon](light-125-tip.png) |
| [Keyboard layout](light-125-keyboard-tip.png) | Touched the panel | 157 × 46 with 10 px top and right margins |

Every run passed layout switching from ru → us → ru, [opening the tray](light-125-open.png), [hovering over a hidden item](dark-125-hidden-hover.png), clicking and closing. The Dolphin test handler received the click. Removing an icon narrowed the panel from 314 to 284 px. Restoring it restored the original size. The panel and open tray kept 8 px from the screen edge. See the [arrow](dark-1-arrow-after.png) and [clipboard](light-1-clipboard-after.png) at 100%.

## Other panels at 125%

The standard clock, [monitor](dark-125-central-cpu.png), player and [gamepad](light-125-central-game.png) tooltips started at y = 54 with the panel bottom at y = 44. A separate check placed the clock and task icons on one panel. Moving from the clock to a task and back preserved the gap. DockPreviews still handles task previews.
