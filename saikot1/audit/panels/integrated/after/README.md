# Floating panels in both themes

[Ten KWin runs](measurements.csv) covered 208 states and 60 hover events across both palettes at Full HD and 4K. The final two runs each repeated 29 checks with copies of the installed widgets. The left panel returned to its original width after the pause timeout and when playback ended. The [final player review](../../../polish/player/README.md) also covers narrow panel edge cases.

The crops below show actual captures at 125%. Dark appears on the left and Light on the right.

## Tooltip spacing

The gap from the top panels' glass edge to the tooltip measured **10 logical pixels**. On the dock it measured 10.2 due to rounding at fractional scale. Side clearance from the screen edge was at least 10. Open cards kept their 8 px gap.

![Gamepad, calendar, tray and dock in both palettes](panels.png)

The player button shows one tooltip with the current action. Hovering over the title still shows track details. The button has an accessible name.

![Pause](tips.png)
![Resume](resume.png)

## Timeout and long title

After opening the card, pausing the track and closing the card, the player disappeared completely after 15 seconds. The bottom crop shows playback resumed.

![Player hiding and returning](recovery.png)

The next comparison uses a long title at 200% on 1920 × 1080. The original appears above the result. When space runs short, the artist disappears first. Every scenario kept at least 24 logical pixels between the glass edges of the left and center panels.

![Weather and clock at high scale](large.png)

| Full HD scale | 100% | 125% | 150% | 175% | 200% | Back to 125% |
|---|---:|---:|---:|---:|---:|---:|
| Player width with a long title | 290 | 290 | 290 | 235 | 166 | 290 |

The CSV records player width, distance between panel edges, tooltip gap, tooltip dimensions and distance to the nearest side of the screen in logical pixels. Window geometry came from KWin. Measurements exclude the 8 px transparent margins on each side of floating panels.

[Sensors and gamepad](../../left/after/README.md) · [Clock and weather](../../center/after/README.md) · [Tray and icon changes](../../right/after/README.md) · [Before changes](../README.md)

A test MPRIS service provided music data. A click handler stood in for power actions, leaving the active power profile unchanged. This run used weather without a station. A separate test supplied temperature readings. Online forecasts and hardware sensor accuracy were outside the test.
