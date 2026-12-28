# Mini player 1.1.5

Dark and Light ran in separate Plasma 6 sessions on virtual KWin with a 1920 × 1080 physical pixel resolution and scaling from 125% to 300%. All dimensions below use logical pixels.

## Panel width

The left panel with sensors and the gamepad measured 241 before playback, 421 with a short track and 245 after opening the popup and quitting the player. Plasma restored the widget status but left a gap between columns. The [widget](../../../../org.saiko.player/contents/ui/main.qml) now resynchronizes its status after closing. Both themes return to 241, and all actions become available again when the player restarts.

| Before | After |
|---|---|
| ![Residual gap](closed-before.png) | ![Panel back to its original width](closed-after.png) |

On a 960 px wide display without a center panel, [PanelSpace](../../../../org.saiko.player/contents/ui/PanelSpace.qml) mistook its own edge for the clock boundary. The panel width alternated between 535 and 417 every 80 ms. After the fix it held at 535 for the full 1,645 ms recording. The [two-panel trace](width.csv) and [three-panel measurements](panels.csv) include baseline and verification states.

| Width available to the player | Result |
|---|---|
| 89 or more | [Title and pause button](short-title.png), up to 290. As space decreases, the artist disappears first and then the title shortens. |
| 58–88 | [Artwork and pause button](actions.png) |
| 28–57 | [Artwork](cover.png) opens the popup and retains its accessible name. |
| Below 28 | The player hides and the popup closes. More space brings the player back if the track is still playing. |

After opening the popup on a 698 px wide display, the test reduced the work area to 640. Previously the controls overlapped the adjacent panel. The player now frees all the space it used.

| Before | After |
|---|---|
| ![Compressed controls](compact-before.png) | ![Separate panels](compact-after.png) |

## Title and tooltip

The player collapses line breaks, tabs and repeated spaces in metadata into a single space. It rounds short titles up to the next whole pixel of measured text width. The Russian title “Forest Shore” measured 82.75 px and needed 83 instead of 82. Qt reported no truncation across [50 measurements](labels.csv) of the same 25 titles in both themes.

| Before | After |
|---|---|
| ![Line breaks in metadata](multiline-before.png) | ![Single-line title](multiline-after.png) |
| ![Old tooltip behind the popup](tooltip-before.png) | ![Opening the popup dismisses the player's tooltip](tooltip-after.png) |

Clicking the track immediately hides only the player's own tooltip. Additional checks covered [hovering over Pause](pause.png) and a long title in [Dark](dark-open-long.png) and [Light](light-open-long.png).

## Coverage and limits

- KWin checks covered a horizontal floating panel on the left, a panel on the right and a layout with the clock centered. The test copy used fixed sensor readings, a mock Game Mode widget and a separate silent MPRIS process.
- The system fonts were Inter 10 pt, Noto Sans 12 pt, DejaVu Sans 14 pt, Cantarell 12 pt and Liberation Sans 10 pt. The compact title uses its own Inter Medium at 12 px. Changing the system font primarily exercises the surrounding controls and popup.
- [QtTest](../../../../widgets/tests/interaction.py) checked the exact 27/28, 57/58 and 88/89 thresholds in both directions, focus, Tab, Enter, Space and a 15-second pause. When Pause hides, focus moves to the artwork. When the entire widget hides, Space stops controlling playback. Each theme passed 3 steps with no skips. Key events went to the QtTest window. Global KWin shortcuts were outside the test.
