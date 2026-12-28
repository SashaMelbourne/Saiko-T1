# Menu, dock and notifications

The private Wayland session ran KWin and Plasma 6.8.4 with Qt 6.12.1 on a virtual 1920 × 1080 display at 125%, 150% and 200%. The test used `install_assets()` in an isolated profile. Stock `plasma-apply-lookandfeel` switched from Breeze to Dark, then Light and back to Breeze. The installed copy of `profile_switch.py` ran in place of the user service without restarting Plasma between switches. KWin captured screenshots with sample data. Qt supplied window sizes and KWin supplied focus information.

## Notifications

In the compact dock layout, Plasma anchored notifications to the hidden tray. The Dolphin preview obscured **78.49%** of the notification rectangle, including its text. The new default layout places notifications at the top right unless the user has selected a position. When the tray opens, the notification moves 36 logical pixels below its lower edge. Live updates through KConfigWatcher require the relative path `plasmanotifyrc` and `--notify`. Leaving the theme removes the previously absent key.

| Scale | Breeze before and after | Dark and Light | Tray open |
|---|---|---|---|
| 125% | 1460, 834 | 1445, 110 | 1445, 465 |
| 150% | 1368, 785 | 1350, 132 | 1350, 558 |
| 200% | 1184, 686 | 1160, 176 | 1160, 712 |

Coordinates are the rounded top-left corner in physical pixels. Compare the [original anchor](overlap.png) and [new position](separate.png) at 150%. A separate 125% cycle shows [Breeze](breeze.png), [Dark](dark.png), [Light with the tray open](tray.png) and [restored Breeze](restored.png). Test notifications also covered [a long name and action buttons](actions.png).

## Kickoff and input

At 960 × 540 logical pixels, Kickoff initially opened 513 px high and covered both panels. Reopening reduced the height to 456 px. The standard dock layout has 424 px between panel windows. In both themes, `AppletPopup` now opens at y=52 with a height of 424 px from the first frame, leaving 8 px above and below. Compare [before](height-before.png) and [after](height-after.png). One original panel shortcut could not resolve in this clean profile and appears as a question mark.

The height limit uses `availableScreenRect` and `Layout` hints only for the automatically selected Kickoff. Saved sizes account for frame margin changes. Manual resizing stops the helper from managing height. Tests covered both axes and a separate profile with a preset size. Across eight openings and 530 frames the stabilization handler ran nine times. It disconnects after the initial layout.

All 42 Escape checks closed the popup and returned focus to Dolphin. Tests used Tab and ↓ for hidden icons and two ↓ presses for the menu. In the [window group](group.png), hovering again restored the popup without moving it. Closing the second thumbnail left the first in place. The dock preview keeps focus with the active app, remains under the pointer on Escape and disappears when the pointer leaves.

## Limits

- At 960 × 540 in the alternate layout with seven shortcuts, the [open tray and preview of the outermost app](small.png) together covered 40.41% of a regular notification. The preview alone had no overlap with a regular notification. It overlapped a 175 px tall notification by 6 px. With BottomRight selected, the long notification above the tray extended off screen.
- At the same size, Calendar, Clipboard, Networks and Volume can overlap up to 24 px of the dock with Inter 10 or 12 pt. Their stock limits stayed unchanged. The alternate profile disables automatic Kickoff height adjustment. The tests covered popup behavior and input, with no physical audio or network hardware checks.
- In one 150% run after Breeze, the Dark palette appeared with Breeze frames. The notification measured 332 × 99 instead of 344 × 111. A clean repeat did not reproduce the issue. The table reports that repeat.

See [placement](placement.csv), [anchor comparison](comparison.csv), [keyboard and gaps](keys.csv), [dock](dock.csv) and [resizing](sizes.csv). The xywh fields use logical pixels. Negative gaps indicate overlap. The installed profile corresponds to the installed theme. Inter10 and Inter12 identify the additional layout. To validate the tables offline, run `python3 -B saikot1/audit/polish/interactions/check.py`.
