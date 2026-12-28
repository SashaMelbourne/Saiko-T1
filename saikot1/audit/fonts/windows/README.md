# Russian text in Dolphin and the Open File dialog

**At 125% all titles and button labels fit in all 56 windows.** Text positions and control sizes matched across all 28 Dark and Light pairs. DejaVu Sans took the most space in the narrow sidebar. At 12 pt only this family shortened Modified Today. At 10 pt all six families fit the sidebar.

## Labels and filenames shown with ellipses

Counts below use the same six files and folders in every pair. Both themes shortened the same strings. Label names here are English translations of the Russian text in the test.

| Size and family | Dolphin sidebar | Dialog sidebar | Dolphin names | Dialog names |
|---|---:|---:|---:|---:|
| 10 pt, all six | 0 | 0 | 1 | 1 |
| 12 pt, Cantarell and Liberation Sans | 0 | 0 | 1 | 1 |
| 12 pt, Inter, Adwaita Sans and Noto Sans | 0 | 0 | 1 | 2 |
| 12 pt, DejaVu Sans | 1 | 0 | 2 | 2 |
| 14 pt, Inter | 2 | 0 | 1 | 2 |
| 14 pt, DejaVu Sans | 3 | 1 | 2 | 3 |

- At 14 pt, Inter shortened Home and Modified Today in Dolphin. DejaVu Sans also shortened Modified Yesterday in Dolphin and Home in the dialog.
- In the Dolphin grid, the Russian word for “preliminary” broke across lines in every tested family at 12 and 14 pt. At 10 pt, only DejaVu Sans broke it. The `first_line` column records the first line. Both windows shortened the 85-character filename while preserving its extension. The Name field exposes the full text through horizontal scrolling. Qt displays the end of the string on selection.
- Split, Open and Cancel each had at least 19 logical pixels of horizontal space left after accounting for the text, icon and 4 px gap. The minimum vertical clearance to a button edge was 4.5 px for Split and 6 px in the dialog, both with Inter at 14 pt.

| Client-area captures | Dolphin | KDE dialog |
|---|---|---|
| Dark, Inter 10 pt | [PNG](examples/dolphin-dark-inter10.png) | [PNG](examples/dialog-dark-inter10.png) |
| Light, DejaVu Sans 14 pt | [PNG](examples/dolphin-light-dejavusans14.png) | [PNG](examples/dialog-light-dejavusans14.png) |

## Method and limits

The [results table](examples/results.csv) has one row per window. The tests used Qt 6.12.1, Dolphin and KDialog 26.12.0, and KIO 6.33.0. Each new profile launched stock Dolphin or KDialog with `KDEPlatformFileDialog`. The 896 × 560 logical pixel window at a Qt scale factor of 1.25 produced a 1120 × 700 PNG. The fixture used three folders and three files with no personal data.

The [capture plugin](capture.cpp) checked the style, scale, font size and family via `QFontInfo`. It used `QGlyphRun` to identify the actual font for the Cyrillic Documents label. Across all 1,794 text fragments on repaint, Qt confirmed the expected family and size. Inter and Adwaita Sans share many metrics, and the test found no font substitution.

Overlap checks used text rectangles in window coordinates with clipping applied. Identical repeated selection fragments were merged. A tolerance of 0.6 logical pixels accounted for Qt's integer rounding. The only exclusion from `clipped` was scrolling at the start of the long filename in the Name field. The `edit_scroll` column records that offset. Both `clipped` and `overlaps` were zero in every row.

The measurements cover text metrics. Individual strokes and icons did not receive pixel-level analysis. The smallest and largest sizes also received visual checks. Repeat runs reproduced the geometry. A blinking caret in the Name field changed a 2 × 20 pixel area in one dialog frame. Results apply to this window size, Russian interface and sample content. KWin frames, blur, popup menus and Wayland behavior were outside the test.

## Reproduce

From the project root with built themes, run `python3 -B saikot1/audit/fonts/windows/run.py`. Add `--all --output /tmp/saikot1-qt-font-examples` to save all 56 screenshots separately.

Install the six fonts, Qt 6 build tools, KF6WindowSystem, KDE Integration, Union Breeze, Dolphin, KDialog, Russian translations, Bubblewrap, D-Bus and a C++20 compiler. The script builds both QStyle variants in a temporary directory. Each Qt Offscreen window runs in a separate sandbox with networking disabled, its own HOME and a private D-Bus. If available, the local Inter directory is copied into the temporary profile only for Inter tests.
