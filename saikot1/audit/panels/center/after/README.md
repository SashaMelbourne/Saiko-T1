# Center panel retest

All 26 checks passed across both themes. Panel and popup sizes stayed the same. The clock and weather responded to hover, opened on click and closed on a second click.

Dark appears on the left and Light on the right. The first pair of rows shows the active clock before and after the fix. The second pair shows weather in the same order.

![Clock and weather highlights compared](compare.png)

| Check | Before | After |
|---|---|---|
| Highlight on a 36 px panel | Touched both edges | 28 px with 4 px above and below. Rounded corners come from `widgets/button`, matching the player. |
| Dot between weather and time | Weather background overlapped the dot by 1 px | 3 px to each active area |
| Side margins to icon and time label | 15 and 21.78 px | 18 and 18.78 px |
| [Clock and weather tooltips](tips.png) | Touched the panel | 10 px gap. Open popups keep their 8 px gap. |
| [Location picker](weather.png) | Clipboard | Location pin in both palettes |

## Digit and layout stability

[Panel measurements](metrics.csv) show a constant glass width of 156 logical pixels at 0, 7, −28 and −100 °C. Enabling seconds increases the width to 174 px while keeping the panel centered. Both themes used Noto Sans 500 for the time and temperature at 125%.

[Another 20 frames](digits.csv) cover every final digit from 11:10 to 11:19. The label position and width stayed fixed. The “11:1” prefix matched pixel for pixel. The digit 4 extended one extra pixel to the right, visible in `content_dp` and `clock_width`, without clipping. The label width `layout_dp` was 33.21875 px, matching the calculated width of all 1,440 times without seconds.

The [same isolated setup](../README.md) ran KWin Wayland and real Plasma widgets. Provider forecasts were unavailable. The test supplied extreme temperatures to the stock compact layout. The weather popup and tooltip show the standard state without a selected station. Dimensions and spacing are in logical pixels. Coordinates of changed pixels in `digits.csv` are physical.

[All states](compact.png) · [Dark calendar](calendar-dark.png) · [Light calendar](calendar-light.png) · [Original captures](../README.md)

A separate directory held the rendered templates. Generated `main.qml`, `PanelCenter.qml` and `PanelTips.qml` matched the widget source files. Both themes passed validation of 2,040 source SVG files and 6,015 links per directory. The primary location pin is `symbolic/actions/mark-location.svg`. `mark-location-symbolic.svg` links to it.
