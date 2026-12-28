# Fonts in Cachy and the system tray

**The bottom row, session menu and tray showed no overlap or truncated labels.** In the main Cachy window, the search hint shortened at 12 and 14 pt. At 14 pt, DejaVu Sans also clipped the second line of the System Settings tile. Both themes behaved identically.

| Size | Bottom row at 636 px content width | Cachy labels |
|---|---|---|
| 10 pt | Two tabs, Sleep, Restart, Shut Down and a 33 × 32 px leave icon with an 8 px gap before it | All labels fit |
| 12 pt | Two tabs and a 237 px Session Management button | All six families shorten the search hint |
| 14 pt | A 270 px session button and a 26 px gap after the tabs | Both families shorten the hint. DejaVu Sans shows two columns of favorites and an ellipsis in System Settings. |

The leave menu contains three commands at 10 pt. At 12 and 14 pt the three power actions move into that menu too. Log Out remains available. The smallest gap between the tray heading and its settings button was 20.3 px with DejaVu Sans 14 pt. Long labels in the five tested tray cells fit on two lines.

## Which elements follow the system font?

Cachy categories, the tray heading and the leave menu commands used the selected system font. [PopupStyle](../../../templates/PopupStyle.qml.in) sets Inter for the bottom buttons and tray cells. Button text follows the system size. Tray cells use at least 11 pt.

In two extra runs with Noto Sans 10 pt and no Inter installed, Qt used Noto Sans for those elements as well. All six bottom buttons remained visible. Tray cells used 11 pt and the heading used 13.5 pt.

| Dark, Inter 10 pt | Light, DejaVu Sans 14 pt |
|---|---|
| [Leave menu](dark-Inter-10-leave.png) | [Leave menu](light-DejaVuSans-14-leave.png) · [Search and tiles](light-DejaVuSans-14-menu.png) |
| [Leave menu without Inter](fallback-dark-leave.png) · [Tray without Inter](fallback-dark-tray.png) | [Tray at the largest size](light-DejaVuSans-14-tray.png) |

## Method and limits

Two isolated Plasma profiles ran in Bubblewrap (bwrap) on a virtual 1920 × 1080 KWin display at 125% with the Russian interface. Cachy used a content size of 636 × 470 and a window size of 656 × 490 including margins. The table uses logical pixels. Each profile tested Inter, Noto Sans, Adwaita Sans, Cantarell, DejaVu Sans and Liberation Sans at 10 and 12 pt, plus Inter and DejaVu Sans at 14 pt.

Each run started Plasma afresh and opened Cachy, the leave menu and the tray. KDE test mode `PLASMA_SESSION_GUI_TEST=1` provided the power actions. The setting `systemFavorites=suspend,reboot,shutdown` gave direct access to them. No session commands were executed. Changing the actions or window size can change when Plasma groups the buttons.

The [Qt probe](menuprobe.cpp) recorded rendered fonts through QFontInfo, control bounds, QML truncation flags and QMenu row geometry. The [30 configurations](results.csv) produced [90 geometry snapshots](measurements.json.gz). To recalculate the results without launching Plasma, run this command from this directory.

```bash
python3 -B measure.py | cmp - results.csv
```
