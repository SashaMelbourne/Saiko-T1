# Right floating panel

Both themes ran at 100% and 125% on a 1920 × 1080 virtual KWin display. The test used the project's QML, a separate Plasma session in bwrap, simulated application status notifiers and sample text. Measurements are in logical pixels. See the [four configurations](results.csv).

## Issues

**P1 · Tooltips lose their compact style.** Clipboard and the test application opened a stock 384 × 107 DefaultToolTip in all four cases. The description occupied four lines. [CompactTip](../../../../org.saiko.paneltype/contents/ui/CompactTip.qml) allows 264 px for text and at most three description lines. [Dark](dark-125-clipboard-tip.png) · [Light](light-125-clipboard-tip.png).

At 125% in both themes, removing and registering one icon again changed even the arrow tooltip from 173 × 29 to 190 × 40. Its text stayed the same. A possible cause was binding restoration when [PanelTips](../../../../org.saiko.paneltype/contents/ui/PanelTips.qml) rebuilt delegates. This was unconfirmed in the initial check.

| Before the icon list changed | After the icon returned |
|---|---|
| ![Compact tooltip](dark-125-arrow-before.png) | ![Stock tooltip](dark-125-arrow-after.png) |

**P2 · Tooltips have no right margin.** The arrow and clipboard tooltips reached the screen edge. The panel and open tray each kept 8 px of clearance. The gap below the panel measured 0 px for tooltips and 8 px for the open tray.

## Working behavior

- The [panel](dark-125-idle.png) measured 314 × 36 with cells spaced 30 px apart. Removing an icon shortened the panel by 30 px while preserving its right margin.
- The [keyboard layout](dark-125-keyboard-tip.png) switched [from ru to us](light-125-switch.png) and back without shifting adjacent items. The hover highlight was visible. No colored stripe appeared below the arrow.
- The tray opened and closed, showing six hidden items without clipping. Hover highlighted a single cell. The Dolphin test receiver got the click. No applications launched.

| Scale | Dark | Light |
|---|---|---|
| 100% | [Tray](dark-1-open.png) | [Tray](light-1-open.png) |
| 125% | [Hover](dark-125-hidden-hover.png) | [Tray](light-125-open.png) |
