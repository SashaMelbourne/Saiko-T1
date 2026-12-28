# Cyrillic text in Plasma controls

**All six font families fit at 10 pt.** At 12 pt, DejaVu Sans shortened the Russian label for Test Sound on the icon button. Qt requested 169 logical pixels for a button set to 168. This happened in both themes at 125% and 150%.

## Fixed-width layout

| Family | 10 pt | 12 pt | 14 pt stress test |
|---|---|---|---|
| Inter | Fits | Fits | Ellipses in the hint and button label |
| Noto Sans | Fits | Fits | — |
| Adwaita Sans | Fits | Fits | — |
| Cantarell | Fits | Fits | — |
| DejaVu Sans | Fits | Ellipsis in the button label | Two ellipses and a scrolling text field |
| Liberation Sans | Fits | Fits | — |

A dash marks an untested size. All rows fit the 36 px height of the main form. The maximum requested height was 35 px. Text stayed on one line and clear of icons, with at least 4 px between text and an icon or arrow. Adjacent controls did not overlap.

## Fixed and adaptive widths

The right column lets each control expand to its `implicitWidth`. All strings then fit. The tests left the theme and system fonts unchanged.

| Fixed dimensions | Sized to content |
|---|---|
| ![DejaVu Sans 12 pt, Dark, 125%. The button label ends in an ellipsis.](dark-125-12.png) | ![The same button with 1 px of extra width](dark-125-12-auto.png) |
| ![DejaVu Sans 14 pt, Light, 150%. The start of the text is hidden.](light-150-14.png) | ![The start of the text and both labels are fully visible.](light-150-14-auto.png) |

At 14 pt in DejaVu Sans, the Russian text for Home Headphones needed 230 px in a 216 px field. The field scrolled 13.53 px, hiding the first letter. The Search Devices hint and Test Sound button needed 184 and 194 px respectively, each with 168 px available. In the 264 px dropdown, the Built-in Speakers label left just 0.55 px of spare text width.

## Open dropdown

Both entries fit at all tested sizes. Row heights ranged from 31 to 39 px. The [background fix](../dropdowns/README.md) stopped the button labels underneath from showing through.

| Inter 10 pt, Dark, 125% | DejaVu Sans 14 pt, Light, 150% |
|---|---|
| ![Dropdown in Dark](../dropdowns/verified/dark-125-10.png) | ![Dropdown in Light](../dropdowns/verified/light-150-14.png) |

Compare the original [Dark](popup-dark-125-10.png) and [Light](popup-light-150-14.png) screenshots.

## Method

The [Qt Quick scene](sample.qml) uses nine native Plasma controls and the built Saiko T1 SVG assets. Each of the 14 font and size combinations produced eight frames across two themes, two scales and two width settings. The main form produced 112 frames and 1,008 measurements. The 504 fixed-width measurements included 20 ellipses and 4 cases of scrolling. Neither occurred at content width. Another 56 fixed-width frames covered 112 dropdown entries, bringing the totals to 168 frames and 1,120 measurements.

The [Qt test](measure.cpp) sets the font on both the application and its controls, then reads each internal text item's font. Setting it only on the ComboBox leaves its entries in Noto Sans 10 pt in this profile. `QFontInfo` and every run in `QTextLayout.glyphRuns()` matched the requested family, with no missing glyphs. At 96 DPI, 10, 12 and 14 pt corresponded to 13, 16 and 19 logical pixels. The frame title and diagnostic caption use Inter and are excluded.

The test measured text and container widths, first character position, ellipses, line count, glyph bounds and indicator spacing. Results apply to the tested Russian strings and widths in Qt 6.12.1 with software rendering outside the active session. Longer strings and other applications may differ.

[Font summary](results.csv) · [Full measurements, compressed CSV](measurements.csv.gz) · [Test script](run.py)

To reproduce, install the fonts, Plasma Components, Qt 6 Quick, a C++ compiler, pkg-config and Fontconfig. Run `python3 -B saikot1/audit/fonts/controls/run.py` from the project root. The script creates temporary profiles and prints the path to a separate directory containing PNG and CSV files. The test process loads Inter from the directory located by `fc-match`.
