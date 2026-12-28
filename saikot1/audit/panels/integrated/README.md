# Saiko T1 floating panels

> Initial findings. See the [retest after fixes](after/README.md).

**At 125% the player controls lined up and were easy to use.** Most issues appeared during state changes. A stray icon remained outside the panel after the player closed. At high display scales, a side panel could cover the clock. Tooltips sometimes obscured buttons or lost contrast.

[Left panel](../left/README.md) · [Clock and weather](../center/README.md) · [System tray](../right/README.md) · [86 measurements](measurements.csv)

## 1. Desktop and player

The KWin test reproduced the profile's widget order and panel heights. Top panels measured 36 logical pixels high and the dock measured 48. In both themes at 1920 × 1080 and 125%, the player fit comfortably beside the sensors and gamepad. Tray contents depended on the services running in the test session.

![Three top panels during playback in Dark and Light](01-top.png)

Clicking the title opened and closed the card. Play toggled playback, leaving the card open on pause. In all six main runs, the MPRIS service confirmed Paused after the click. A separate left panel test covered [39 clicks](../left/clicks.csv). The 28 px highlight left 4 px above and below.

![Paused with the card open in both themes](02-player.png)

**Hover issue.** A Pause label covered the button while a second tooltip showed track information below the panel. This occurred in Dark at 100%, 125% and 150% and in Light at 125%. The recommendation was a single tooltip below the compact player while keeping the button's accessible name.

![Two simultaneous tooltips](02-tooltip.png)

## 2. Hiding the player

After opening and closing the card and stopping the test music source, a clipped icon remained outside the panel edge at 2.5 seconds. This occurred in all six main runs, including 4K. The pause timeout triggered the same issue. The problem appeared only after the card had opened at least once.

The upper crop shows the original widget. In the lower crop a test copy hides the inner row and background when playback is absent and width is zero. Plasma sets the compact view's visibility itself when creating it. The [log](../left/details.csv) shows visible cover art at zero widget width.

![Panel after the source stopped, original above and test copy below](03-residue.png)

## 3. Long titles and scale

A long title pushed the player to its maximum width at 1920 × 1080. The center panel had the standard weather widget without a station, showing a cloud and the clock. In both Light and Dark there was still a gap at 100%, 125% and 150%. At 175% the left panel covered part of the cloud. At 200% both weather and time disappeared. At 3840 × 2160 and 125% there was ample space.

![Overlap starting at 175%](04-edge.png)

The upper frame at 200% shows the standard 290 px player width limit. In the lower frame a test copy used a 156 px limit for this screen width. The time became readable again, at the cost of some title text. The suggested approach was to shorten the artist name first and calculate available space from the actual panel bounds, including weather text width. The 156 px limit applied only to this example.

![Long title at 200%, original above and trial width limit below](04-overlap.png)

## 4. Clock and weather

Digit width held steady for all 1,440 times without seconds. Test temperatures from 0 to −100 °C left neighboring items in place. Both active backgrounds reached the panel edges. The weather background touched the separator dot. The recommendation was to match the player's margins while preserving the existing hit area.

![Highlight with the calendar open](05-clock.png)

The [location picker](../center/weather.png) showed a clipboard in place of a location pin. In both themes `mark-location.svg` linked to `edit-paste-in-place.svg`. [Center panel measurements](../center/metrics.csv) also showed unequal side margins and no gap between the tooltip and the glass.

## 5. Sensors and legibility

Clicking the CPU/GPU area opened the monitor, but neither hovering nor opening changed its appearance. A three-digit GPU temperature reduced the font from 13 to 8 px. The isolated setup had limited GPU access and reported 0 °C. Actual sensor accuracy was outside the test.

![Monitor card in the test session](06-temp.png)

In Light, **the installed copy's text almost disappeared** when hovering over CPU/GPU. The top crop shows the tooltip with the installed CompactTip.qml and the lower crop uses the project file. The installed copy used a fixed `#f3f3f3`. The project copy used the theme's text color. The gamepad files differed in the same way.

![Installed tooltip and current project tooltip](06-tip.png)

## 6. System tray

The arrow opened the menu and a second click closed it. Grid labels and icons stayed clear of each other. In four runs at 100% and 125%, switching ru → us → ru kept neighboring items in place. The panel and open tray each kept an 8 px right margin. The clipboard tooltip measured 384 × 107 px with four lines. Removing and restoring one icon at 125% changed the arrow tooltip from 173 × 29 to 190 × 40 px with the same text. See the [tray results](../right/README.md).

![Open system tray in Light](07-tray.png)

![Clipboard tooltip with sample data](../right/dark-125-clipboard-tip.png)

## 7. Dock and application launcher

The dock contained the Cachy button, file manager, Firefox and Konsole. Hovering over Firefox displayed its label above the dock. The Cachy button opened and closed the menu. Neither scenario showed overlap or clipping.

![Dock in Light and Dark](08-dock.png)

[Open launcher](08-launcher.png)

## Method

Each theme ran in separate Plasma 6 sessions on a virtual KWin display at 1920 × 1080 with 125% and 200% scaling and at 3840 × 2160 with 125% scaling. The long-title sessions starting at 125% also switched to 100%, 150%, 175% and 200% and back to 125%. The CSV records 62 project states and 24 test-copy states. Widget sizes are in logical pixels. Images are crops of actual Plasma frames with selected details enlarged.

A separate center panel setup tested standard layouts with sample temperatures. A click counter replaced the Game Mode action. A silent MPRIS service simulated music. Tests excluded online weather forecasts, real power profile switching, audio playback, screen reader controls and complete keyboard navigation. Test changes stayed out of the theme project and active profile.
