# Saiko T1 test reports

[Glass review for panels, dock, menus, windows and notifications](glass-review/README.md) · [Final checks for both palettes](polish/README.md) · [Installation and restore](polish/system/README.md)

[Plasma widgets in both themes](widgets/README.md) · [Native screenshots by group](widgets/samples.md) · [Glass and contrast](glass.md)

These are historical results from the 1.4 follow-up checks on December 27, 2026 with Plasma 6.8.4 and Qt 6.12.1. Measurements use logical pixels unless specified. Open the [UI kit](../../Saiko-T1-UI-Kit.html) locally to explore the examples.

| Area | Change | Verification |
| --- | --- | --- |
| Cachy footer | Each button has its own neutral background. Tabs have 13 px padding and actions have 7 px, with a 4 px gap. | Both tabs, three commands and the session menu fit at 125%. The automated test checks both edges of all six buttons, pointer exit and switching. |
| Icons and text | The footer uses 19 px icons and 10 pt Inter Medium. The tray uses 22 px icons and 11 pt labels. Footer icons no longer snap to a smaller standard size. | The app grid stroke measured about 1.75 physical pixels and the vertical letter stroke 1.78–1.84. We checked seven tray rows. The longest label wraps to two lines. |
| Glass and tooltips | Popups use `#191919` at 76% with a 16 px radius. Tooltips use `#282828` at 75% with a 14 px radius. Tray tooltips allow 264 px of text and three description lines. | [KWin at 125%](../kit/design-qa.md#glass-in-kwin) showed contrast of 8.6 to 1 for “72 %” on GreenFeathers and 5.0 to 1 on OrangeFeathers. Blur strength was 8 and saturation 100. |
| Controls | Buttons, items and fields have an 8 px radius. A 16 × 16 checkbox keeps its 8 px radius when checked. The focus border stays `#828282`. | [Before](evidence/states-1.25.png) and [after](evidence/states-after-125.png). [Corner tests](../kit/controls.md) cover four scales. |
| Dividers | Qt menus and Cachy use a 1 px line at 10.5% white. | At 100%, 125%, 150% and 200%, brightness increases in adjacent rows were [24], [24,5], [24,12] and [24,24] respectively. |
| Tasks and meters | Only the dock hides the startup ring. Progress and the fallback background remain available. Volume and brightness use the accent for the filled area. | The [task render](evidence/progress-125.png) shows 0%, 50%, 100%, focus and hover. At 125% the widths were 0, 28 and 58 px. |
| Lists, notifications and calendar | Rows and menus share fills. Widget backgrounds and opaque panels were updated. The panel editor has a [rail](evidence/rail-125.png) with an accent marker. | We tested native KSvg and ProgressBar at four scales. Calendar markers and the notification timer used simulated data. Unavailable components kept their default behavior. |
| Title bar and Dolphin | [Aurorae v2](../windows/decoration.py) and [Saiko T1 Dark](../windows/widgets/style.cpp) use 68% opacity for title bars and panels. The top radius is 12 px. | Wayland tests at 125% covered switching from Breeze, file grid blur, scrollbar adaptation and saturation restore. [Screenshot](../kit/examples/dolphin-sunset.png). |
| Menus and dialogs | Breeze uses 79% opacity for Qt menus. Theme menus have a 14 px radius. The KDE global theme selects the Saiko T1 style. | A test session covered the portal file picker, GTK 3 and 4 link colors, palette changes and rollback. See [windows](../kit/windows.md). |
| Icons | The build converted 819 SVG paths. Nine already used fills. | GTK 3 tests covered 823 images under 2327 `*-symbolic` names at 16 and 24 px. No masks were empty. We also checked 55 previously missing names and four window actions at 16, 20, 24 and 32 px. |
| Monitoring | Four metrics share the accent. The card uses the native background without an expansion strip. The build preserves the source and shared files. | We compared the packaged and installed files. Installation respects widgets the user has removed. |
| Motion | `saikot1launcher` opens and closes Cachy in 165 and 125 ms. `saikot1minimize` minimizes and restores windows in 185 and 210 ms. | In [isolated KWin](../kit/motion.md), the bottom edge stayed fixed in 101 measurements. The original window overlapped the test dock by 52 px. The minimum gap reached 10 px on minimize and 14 px on restore. |

## System limitations at the time of this test

- WindowHeapDelegate hardcodes the 6 px KWin overview frame. Alt+Tab and parts of the panel editor inherit the neutral selection.
- Aurorae v2 draws system title bars with Breeze as a fallback. Applications control their own custom frames. SaikoT1 blurs main KDE windows with system frames. Dialogs and QML surfaces manage their own backgrounds.
- Session startup used a custom splash. Login, lock and logout kept system layouts. Third-party applications had partial coverage. System Settings and Filelight kept Breeze after Union produced warnings.
- We tested session menu actions without shutting down the computer. Some widget bindings depend on Plasma 6.8 internals.

## Original reports

[Plasma shell](plasma.md) · [Windows](windows.md) · [Consistency](consistency.md)

The initial `check_segments.py` experiment covered straight lines. The final `design/masks.cpp` also expands curves, circles and rectangles. Rebuilding the icons from the full source with `build.sh` requires Qt 6.12 and `qguisvg_p.h`. Installing the finished theme requires no private SVG header.
