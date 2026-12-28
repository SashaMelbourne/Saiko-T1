# Left floating panel

This test covered mini player 1.1.3, CPU/GPU readings and the gamepad in an isolated Plasma 6 session on virtual KWin. Both themes came from the project. The display was 1920 × 1080 at 125%, with a 36-logical-pixel panel. Crops preserve the original scale. The installed profile stayed untouched. Source line references below refer to the revision tested. Later revisions may have moved or replaced those lines.

## High priority · A clipped icon remains after the player hides

Stopping the test MPRIS service twice after a clean start let the panel shrink fully each time. After clicking the track to open and close its card, stopping the service again left a clipped icon at the right edge. Stopping with the card open produced the same result. Clicking the remaining icon did not open the player.

| Before first opening | After first opening |
|---|---|
| ![Player hidden completely](clean.png) | ![Icon beyond the right edge](after-open.png) |

Both themes showed the same issue when the player hid after a pause. With the [card open](open-16.png), the player remained visible after 16 seconds. After closing the card, the player was still visible at 13.9 seconds. By 16.5 seconds only the icon remained. Resuming playback restored the player.

![Paused before timeout](paused-14.png)  
![Paused after timeout](paused-16.png)

The [visibility log](details.csv) shows that after the first opening, `showPlayer=false` leaves the compact view at `visible=true` with zero width. The cover remains visible too. Line 40 of the stock `/usr/share/plasma/shells/org.kde.plasma.desktop/contents/applet/CompactApplet.qml` sets `compactRepresentation.visible = true`, replacing the [player binding](../../../../org.saiko.player/contents/ui/main.qml#L168). An empty source leaves the [fallback icon](../../../../org.saiko.player/contents/ui/main.qml#L89). The proposed fix was to hide the child `RowLayout` and `PanelFeedback` too when `!root.showPlayer` or width is zero.

## Medium priority · CPU/GPU feedback

Clicking CPU opened System and clicking GPU closed it. The readouts looked the same on hover and while open. No pixel in this area changed by more than three RGB levels. The gamepad and track had visible hover areas of 38 × 35 and 220 × 35 physical pixels. The readouts would benefit from the same soft highlight at 28 logical pixels high.

![Hover over CPU](monitor-hover.png)  
![Monitor open](monitor.png)  
![Gamepad with the player open](both.png)

## Other checks

- **Clicks.** [Simulated Game Mode](game.png) changed color and returned to its original state. In Dark, clicks at 13 vertical positions on the gamepad and 13 on the pause button each registered exactly once. With a typical title, the outermost working horizontal coordinates for pause were 364 and 391 at y=26. At x=362 and x=392 playback continued. See the [click log](clicks.csv).
- **Size.** Plasma returned 36 for requested heights of 28 and 32. Text and icons fit at [36](height-36.png), 40 and [48](height-48.png). Dark also went through 100 → 150 → 200 → 125% scaling. With a typical track in Dark at 125%, the gamepad center was one physical pixel off the panel axis. Changing titles kept the gamepad fixed. Letter and digit bounds moved at most one pixel.
- **Long titles.** At 125%, the panel measured 380, 494 and 636 physical pixels for short, typical and long titles respectively. At the player width limit of 290 logical pixels, the title ended with an ellipsis and pause remained accessible.
- **Temperatures.** Readout slots stayed fixed. At [100.1 and 100 °C](triple.png), font height in Dark fell from 13 to 10 and 8 logical pixels respectively. Missing values showed a dash. In a separate run without hardware sensors, `ksystemstats` reported CPU status Ready with numeric 0 and GPU status Loading with an undefined value. The [formatter](../../../../org.saiko.temps/contents/ui/main.qml#L64) treats zero as a valid reading. Status alone cannot distinguish these cases.

![Short title](brief.png)  
![Long title](long.png)

## Test scope

Processes ran in a separate namespace with a private D-Bus and a virtual pointer. The panel copy kept the order temps → gaming → player → paneltype. A silent MPRIS test service supplied player data. For repeatability, the test copy used fixed readings in the compact panel and a click counter in place of GameSession. The test excluded real sensors, audio, power profile changes and notification blocking.
