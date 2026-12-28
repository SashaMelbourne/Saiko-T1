# Plasma 6.8.4 verification

Each isolated KWin Wayland session had its own home directory and D-Bus. The player and weather widget used test data. Dimensions use logical pixels.

## Glass and color

![Dock on six pairs of backgrounds, Light on the left and Dark on the right](docks.png)

The [56 measurements](glass.csv) cover four scale factors from 100% to 200%. For each theme the test selected six backgrounds in sequence and then restored the first. The last column gives the mean absolute RGB channel difference in the Cachy mark area after restoring that background. All eight runs measured 0.00 to two decimal places.

For the mark, the test used the 10th percentile of relative luminance in Light and the 90th in Dark. The background used the median from an adjacent area of glass. The lowest contrast ratios were **3.89∶1 in Light and 4.72∶1 in Dark**. These measurements apply to the menu icon on the tested wallpapers. A [separate check](../consistency/README.md) covered the tray and labels.

## Installation and restore

| Check | Result |
|---|---|
| [Eight installation cycles](switch.csv) | Breeze → Light → reapply → Dark → Light → Breeze. The standard layout went from one panel to four and back to one. Pinned apps stayed intact. |
| [Dock height](heights.csv) | When Plasma raised the height from 40 or 46 to 48, leaving the theme restored the original value. A height of 56 stayed unchanged. |
| Custom layout | `--keep-layout` preserved both a one-panel and a two-panel profile. A manual height of 52 and an added widget survived the switch. |
| [Compositor effects](effects.csv) | D-Bus reported loaded effects. Tests covered upgrading two previous installations, explicitly disabling motion and enabling the corners plugin. Returning to Breeze restored stock Scale and Squash. An empty factor field means no explicit value was set. |
| [Opening popups](dismiss.csv) | On five widgets in both themes, the tooltip had disappeared by the first measurement after clicking. Previously six cases still showed both windows at that point. |

## Text and lines

The [48 font and scale combinations](fonts.csv) cover Inter, Noto Sans, Adwaita Sans, Cantarell, DejaVu Sans and Liberation Sans at 10 and 12 pt, in Light and Dark at 125% and 200%. At least 24 px separated the panel showing a long track from the clock panel. The layout returned to its original state every time. The last two counters before `restored` sample image changes on an eight-pixel grid as the tooltip and menu appear. They confirm opening without evaluating every label. Some long lists require scrolling on a 540 px high screen.

![Temperature grid before and after the fix](graph.png)

The [guide checks](guides.csv) cover six graph lines and the memory separator. The values measure local brightness differences relative to adjacent pixels. The first row shows the earlier behavior at 125%. Computing thickness from the window's own scale made all seven lines visible at 100%, 125%, 150%, 175% and 200%.

## Application menu size

Across [14 cycles and 28 menu openings](menus.csv), the test compared KConfig sizes before enabling the theme, after closing the menu in each theme and after returning to Breeze. At 200% on a 540 px high display, the default menu uses the available height with an 8 px gap at each panel edge. Plasma may combine four actions into one button.

Different theme margins cause Plasma to update the saved content size even without manual resizing. A manually chosen 762 × 573 became 750 × 561 in the file. Leaving the theme now restores both original values only if the saved dimensions still match the automatically written pair. [Resizing with the mouse](../interactions/README.md) preserves the user's choice.

## Build and installation

A clean profile repeated the installation from an extracted archive. On the first run the KWin header directory was unavailable. The lower corners kept their standard shape, and both themes activated successfully. After the installed headers became accessible, a repeat installation loaded the corners plugin in Light and Dark and unloaded it on return to Breeze. Both cycles began with one panel of height 46, switched to a dock of height 48 and three panels of height 36, then returned to one panel of height 46. The test started the profile service manually on a private D-Bus.

Run `python3 -B saikot1/audit/polish/system/check.py` from the project root to verify the recorded tables offline. See the [verification script](check.py).
