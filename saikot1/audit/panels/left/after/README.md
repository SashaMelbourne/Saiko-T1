# Left panel retest

The [monitor 2.1.3](../../../../../org.saiko.temps/contents/ui/main.qml) and [Game Mode 1.1.1](../../../../../org.saiko.gaming/contents/ui/main.qml) ran in both palettes in a separate Plasma session on virtual KWin. Baseline captures used 125% scale, a panel height of 36 logical pixels and a 1920 × 1080 display. See the [original findings](../README.md).

## Monitor

| Dark | Light |
|---|---|
| ![Hover](dark-cpu-hover.png) | ![Hover](light-cpu-hover.png) |
| ![Card open with zero load](dark-cpu-click.png) | ![Card open with zero load](light-cpu-click.png) |
| ![Three-digit temperatures](dark-stress.png) | ![Three-digit temperatures](light-stress.png) |
| ![Readings unavailable](dark-no-probe.png) | ![Readings unavailable](light-no-probe.png) |

The hover highlight stays until the card closes. It measures 28 logical pixels high with 4 px above and below. Pressing the monitor or hovering over it again while open makes the background denser.

The readout area grew from 161 to 171 logical pixels. The two numeric fields have 35 and 24 pixels. At 100.1 °C on the CPU and 100 °C on the GPU, the font stays at 13 pixels. Previously it shrank to 10 and 8. The °C labels stay fixed across value changes. See the [text and position measurements](readings.csv).

A sensor that is unavailable, disabled or reporting an error shows a dash. Zero load displays as 0%. Temperatures have an extra check. If the service initially returns 0 without a measurement range and there has been no nonzero reading, the widget shows a dash. This also hides a genuine first reading of zero when metadata is missing. Once readings are confirmed, the widget displays transitions through 0 °C.

A separate run without the sensor service used the unmodified widget in [Dark](dark-offline.png) and [Light](light-offline.png).

## Gamepad

| Dark | Light |
|---|---|
| ![Tooltip](dark-tooltip.png) | ![Tooltip](light-tooltip.png) |
| ![Active mode](dark-active-tip.png) | ![Active mode](light-active-tip.png) |

The tooltip follows the current state. At 125%, the gap to the panel measured 13 physical pixels. Both clicks with the tooltip visible and all 13 clicks along the gamepad's height registered in each palette. See the [26 vertical checks](clicks.csv).

## Conditions

- Each palette was tested at 100%, 125%, 150% and 200% and panel heights of 36, 40 and 48. Plasma raised a requested height of 28 to 36. [Dark at 200%](dark-scale2.0.png) · [Light at 200%](light-scale2.0.png) · [Dark at height 48](dark-height48.png) · [Light at height 48](light-height48.png).
- The main series supplied test sensor readings to a temporary copy. A counter recorded Game Mode clicks. The player was silent and the desktop and D-Bus were isolated. Real driver behavior and power profile switching were outside the test.
- Run the [automated check](../../../../../widgets/tests/test_temps.py) from the project root with `python3 -B widgets/tests/test_temps.py`. It tests all eight palette and scale combinations outside the session, including decimal commas, 123.4 °C, data loss, reconnection and crossing 0 °C.
