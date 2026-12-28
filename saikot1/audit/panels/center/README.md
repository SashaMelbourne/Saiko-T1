# Clock and weather on the center panel

In both themes the clock stayed in place as digits changed, temperatures fit and clicking toggled the calendar and weather settings. **The highlight covered the full panel height.** Its edges visibly touched the top and bottom borders, especially in Light.

Dark appears on the left and Light on the right. From top to bottom the rows show no station, a short reading, zero, a negative reading, a stress test, the clock with seconds, the open calendar and the open weather popup.

![Eight panel states](compact.png)

## Inconsistencies

| Component | Observation in both themes | Suggested check |
|---|---|---|
| Open clock and weather | Plasma's `widgets/tabbar` frame with the `north-active-tab` prefix filled all 36 px. The right edge of the weather highlight overlapped the teal dot by 1 px. | Try a 28 px highlight with 4 px margins, matching the player. Keep the existing hit area. |
| Side margins | The cloud container started 15 px from the left glass edge. The clock text ended 21.78 px from the right edge. These are QML bounds. Visible strokes may differ. | Move 3 px of padding from right to left without changing panel width and compare. |
| [Tooltips](tips.png) | Both started at the lower glass edge with a 0 px gap. Open calendar and weather popups had 8 px of clearance. | Leave a small gap below the panel. |
| [Weather without a station](weather.png) | The location prompt showed a clipboard. In both icon sets, `symbolic/actions/mark-location.svg` pointed to `edit-paste-in-place.svg`. | Give `mark-location` a location pin of its own. |

[Dark calendar](calendar-dark.png) · [Light calendar](calendar-light.png) · [26 measurements](metrics.csv)

## Layout stability

- Qt selected Noto Sans 500 at 13 px for time and temperature. Font metrics gave **33.21875 px** for all 1,440 times from 00:00 through 23:59. The Plasma label measured the same at 11:11 and 20:08. With seconds, the text measured 51.59 px.
- Visible glass measured 105 px wide without a temperature, 156 px with a temperature and 174 px with both temperature and seconds. Its center stayed within 0.5 px of screen center. The CSV column `width` includes 8 px transparent margins on each side. `face` measures the glass itself.
- Of the available 42.47 px, the weather label used 24.59 px for 7 °C and 0 °C and 36.19 px for −28 °C. At −100 °C, the standard `Text.Fit` mode reduced the text slightly to 40.25 px wide. No ellipses or overlaps appeared.

## Method

The test used real Plasma in a virtual KWin Wayland session with disposable profiles, a private D-Bus and networking disabled. The screen was 1920 × 1080 at 125%. All measurements above use logical pixels.

Only the 36 px floating center panel was recreated. In order, it contained a 4 px spacer, `org.kde.plasma.weather`, a 1 px spacer, `org.kde.plasma.digitalclock` with Noto Sans 9 pt, a 2 px spacer and `org.saiko.paneltype`. Clicks and pointer movements occurred inside the virtual session. Screenshot crops retain their original scale.

**Live forecasts were outside the test.** The clean profile had no station selected. The weather settings and tooltip captures show this state. For text length checks, a test plugin supplied `lastObservation.temperature` and `metaData.temperatureUnit` to KDE's stock `CompactRepresentation`. Formatting, layout and rendering remained standard. Two reference times were set only on the clock label in the test process. Tooltips and the calendar used the session time. The side panels were absent from this test.
