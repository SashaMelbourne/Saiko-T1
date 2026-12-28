# Saiko T1 system font tests

**Both themes kept their standard layout with Inter at 10 pt.** At that size, all six font families fit the buttons, sidebars and menus, and all actions remained accessible. As the font size increased, the search hint and longer labels were the first to shorten. DejaVu Sans needed the most space.

**The dropdown fix worked in both themes.** In [56 pairs of screenshots](dropdowns/README.md) covering six families and two scale factors, the open list completely obscured the text beneath it.

| Size | Families | Observed behavior in the Russian interface |
|---|---|---|
| 10 pt | All six | Cachy shows separate power actions. Dolphin sidebar labels and buttons fit. |
| 12 pt | All six | The Cachy search hint shortens. Plasma groups the commands under Session Management. All six actions remain available. |
| 12 pt | DejaVu Sans only | Dolphin shortens Modified Today and the narrow test button shortens Test Sound. The button needs 169 logical pixels instead of 168. |
| 14 pt | Inter and DejaVu Sans | Dolphin shortens two and three labels respectively. Both fonts shorten the hint and button label in the narrow layout. DejaVu Sans also shortens Home in the file dialog and System Settings in the menu. |

In Liberation Sans, kerning changes the clock text width by 1.78 logical pixels between 11:11 and 18:08. The clock panel stays in place. In each of the other five families, all 1,440 times of day have the same width.

## Measurements and examples

| Area | Coverage | Screenshots |
|---|---|---|
| [Panels and clock](panels/README.md) | 64 live settings changes and 28 separate Plasma launches. Full coverage at 125% and 150%, boundary cases at 100% and 200%. | [Six fonts in both themes](panels/panels.png) · [Kerning](panels/clock.png) |
| [Cachy menu and system tray](menus/README.md) | 28 combinations at 125% and two runs without Inter. Qt correctly fell back to Noto Sans. | [Menu at 14 pt](menus/light-DejaVuSans-14-menu.png) · [Tray without Inter](menus/fallback-dark-tray.png) |
| [Dolphin and the file dialog](windows/README.md) | 56 windows at 125%. Each Dark and Light pair covered buttons, rendered glyphs, sidebars and long names. | [Inter 10 pt](windows/examples/dolphin-dark-inter10.png) · [DejaVu Sans 14 pt](windows/examples/dolphin-light-dejavusans14.png) |
| [Controls](controls/README.md) | 1,008 measurements across nine components at 125% and 150%, plus 112 dropdown item measurements. All test strings fit at the widths requested by Qt. | [Fixed width](controls/dark-125-12.png) · [Content width](controls/dark-125-12-auto.png) |

## Scope

Both themes were tested with Inter, Noto Sans, Adwaita Sans, Cantarell, DejaVu Sans and Liberation Sans at 10 and 12 pt. Inter and DejaVu Sans also ran at 14 pt. The tests used isolated profiles with Russian labels and checked the fonts Qt actually rendered. Some theme components specify their own fonts, so certain labels remain in Inter or Noto Sans when the system font changes.

Long filenames can already show an ellipsis at 10 pt. The window report counts these separately from interface labels. Results apply to the tested layouts and window sizes. Other applications, custom panels and languages may differ. The tests left the theme, installer packages and active user profile unchanged.
