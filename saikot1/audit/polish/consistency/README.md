# Panels, system tray and Cachy menu

Both themes ran in separate Plasma 6 sessions on virtual KWin at 1920 × 1080. The tests measured geometry and behavior on real components. Changes are in [PopupStyle.qml](../../../../org.saiko.paneltype/contents/ui/PopupStyle.qml) and [its template](../../../../saikot1/templates/PopupStyle.qml.in). Dimensions use logical pixels.

## Top panel

Opening Notifications used to produce a 44 × 36 highlight that extended past the rounded edge. On the standard 36 px panel it now measures 28 × 28, leaving 4 px above and below. As with the clock, weather and mini player, the highlight uses `widgets/button`. It appears on hover and stays while the popup is open. The icon remains 22 × 22, its cell accepts input over 30 × 22 and the arrow still rotates.

The comparisons show the original on the left and the result on the right, with Dark above Light.

![Open notifications in the tray](tray.png)

In Light over black, Plasma's extra hover effect lightened the icon strokes from #202020 to #555555. With Clipboard open, that produced a contrast ratio of 2.96. Keeping the normal color on hover raised it to **6.46**. Dark over white retained 4.60. The muted audio state, keyboard layout indicator and app icons were preserved. The color adjustment skips disabled icons, keyboard layouts, attention indicators and overlay icons.

## Kickoff

While the sidebar initialized, Plasma's original bindings reset the category highlight to 60% intensity. The new bindings take effect after list initialization. Hovering over an application now gives both rows the same full-intensity `widgets/viewitem`. The 274 px column has 12 px margins on both sides, previously 10 and 12. Focusing search still dims the results list highlight as Plasma normally does.

![Category and application row highlights](launcher.png)

For empty results, a 48 × 48 `edit-find-symbolic` magnifier replaces a blank 96 × 96 square. The change checks the search area, zero row count and original `edit-none` symbol. The message keeps its stock text and position. If the Plasma structure changes, the original appearance is preserved.

![Empty search results in Dark and Light](empty.png)

### Menu width with large text

At 960 × 540 and Inter 12 pt, the previous 590 px minimum kept the window at 656 px. That truncated the search hint and grouped three actions under Session Management. Without PopupStyle the same settings produced a 745 px window with all three buttons visible. For larger text the theme now accounts for the menu's natural width and the available screen space.

The crops show the top and bottom rows before and after the change, with Dark above Light.

![Search and session controls at 960 × 540](fit.png)

| Display | Inter | Window width | Result with three actions |
|---|---|---|---|
| 1536 × 864 | 10 pt | 656 | Standard width retained |
| 1536 × 864 and 960 × 540 | 12 pt | 763 | Full search hint and three buttons |
| 768 × 432 | 12 pt | 744 | Three buttons with outer gaps of 11 and 13 |
| 640 × 360 and 600 × 338 | 12 pt | 608 and 570 | Search hint shortens. Session Management remains fully visible. |

The [36 measurements](fit.csv) cover both themes, manual sizes, Noto Sans 12 pt and DejaVu Sans 14 pt. Explicit content sizes of 762 × 573 and 672 × 573 were preserved, with 20 px of frame added to each window dimension. After searching for Dolphin, producing empty results, clearing the search and reopening, both themes kept the width at 763.

Adding Hibernate as a fourth action caused Plasma to group the buttons even at 840 px, including without PopupStyle. Scrolling still reaches the final categories. In a tray with twelve extra icons, long Russian labels use up to two lines and end in an ellipsis in both themes.

## Additional checks

- At 125%, the tests covered [arrow keys and Tab](keys.png), typing, [finding Dolphin again](search.png), repeated empty results, clearing search and Escape. The test profile disabled KRunner's web search row only to reproduce empty results. The [footer QtTest](../../../../saikot1/tst_footer.qml) passed for both themes.
- The [125% sequence](items.png) covered switching ru → us → ru, the arrow, hidden icon grid and removing and restoring a test icon. The [150% sequence](movement.png) moved the pointer across the entire row to the arrow and back. Removing the hovered icon reduced panel width from 330 to 300. Restoring it returned the width to 330. Multi-row and vertical panels omit the new layer. Clicking regular and hidden icons triggered the test handlers.
- Top panel labels kept Inter and tabular digits kept Noto Sans. With system Inter at 10 pt, the app list used regular 13 px text and the bottom row used medium 13 px text. Category icons stayed at 22 px and bottom-row icons at 19 px. Neighboring margins stayed unchanged.

[38 geometry measurements](geometry.csv) · [66 tray states](sni.csv) · [20 contrast measurements](contrast.csv)

At 150%, contrast was calculated from the relative luminance of the upper half of the icon and the local background. The `native-active` column records Plasma's extra lightening after the geometry fix. Sampling above the pointer tip excluded the cursor. Results apply to the tested backgrounds and icons. Third-party apps may provide their own full-color artwork and hover behavior. The tests used mock SNI items, private D-Bus and Wayland sessions and left the active profile untouched.
