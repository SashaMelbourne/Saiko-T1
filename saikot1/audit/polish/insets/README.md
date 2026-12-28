# Spacing on the top panels

From top to bottom, the screenshots show the original dark panel and the revised Dark and Light panels. At 125%, the example has 17 physical pixels on each side of the separator dot. Previously the left gap was 19 and the right gap was 11.

![Weather and clock under identical conditions](center.png)

Separate KWin sessions produced 84 captures without hover using the original panel layout and test readings. The clock used a fixed font size in 42 captures and a height-fitted font in the other 42. The tests covered both themes at 100%, 125% and 150%, temperatures from −100 to 15 °C and times starting with 0, 1 or 2.

In 83 captures the gap difference was 0–1 px. One height-fitted case at −100 °C and 150% showed a 2 px difference. To locate glyph and dot edges, the test used columns with brightness above 105 out of 255 on dark backgrounds and below 150 on light ones. The dot disappears when no reading is available.

On a panel 36 logical pixels high, the highlight is 26 px high with a 5 px inset on every side. Horizontally, the Plasma grid contributes 4 px and the theme adds 1. Depending on the temperature string, the highlight sits 1.25–5 px from the dot, equally on both sides.

At 125% with −2 °C and 14:57, the left and right inner margins of each highlight measured 11 physical pixels. The tray arrow stays centered in its highlight in both states. The [automated test](../../../tst_center.qml) covers the center panel and the icons at both ends of the tray.

![Weather, clock and arrow with the tray closed and open](balance.png)

## Corner radii

At the outer edge, the highlight follows the glass contour. On a 36 px panel the two arcs share a center, with radii of 18 and 13 px. In the top row the radius toward the dot was 11 px. In the bottom row both sides use 13 px. The pointer is over the weather on the left and the clock on the right.

![Glass and highlight arcs before and after](edges.png)

When the player appears, the Game Mode button moves inward from the panel edge. The highlight follows the panel boundary in both states. The inner play button retains its own shape.

![Hover highlights for weather, clock, sensors, Game Mode, player and tray](hover.png)
