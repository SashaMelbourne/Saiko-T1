# Saiko T1 Control Center

Click the arrow on the right of the top panel. The gear in the header opens Saiko T1 settings.

- Click the Wi-Fi or Bluetooth icon to toggle the adapter. Click its label to list networks or devices. On Ethernet-only systems the section is called **Network**.
- **Mode** lists each option with a description. A check mark shows the selection confirmed by the Saiko T1 service. Errors appear at the bottom. **Theme** switches between Dark and Light immediately.
- Hover over **Sound** to see the current audio output or click to choose another. The speaker button mutes audio. The slider controls system volume from 0 to 100%.
- Each display available to PowerDevil gets a brightness slider. Hover over a shortened label to read the full name. If no displays are available, use the link to display settings.
- **Disks** in the bottom row opens Plasma's **Disks and devices** widget.
- **Clipboard** opens Klipper with search and previews. Only Klipper stores history. Control Center tells you if the history is empty or the widget is disabled.
- **Timer** starts a countdown for 5, 15 or 25 minutes. Click the remaining time to cancel or replace the timer.
- **All icons** returns to the standard Plasma grid. Click the sliders in its header to return to Control Center.
- Scroll over the mini player or its expanded card to change the current MPRIS player's volume. Each wheel step changes it by 4%. Smaller steps accumulate. Volume support depends on the player. System volume stays unchanged.

## Integration

Both themes share one set of files. The hidden `org.saiko.trayicons` widget, the stock `org.kde.plasma.systemtray` and `org.saiko.paneltype` must share the same top panel. The last widget sets the standard popup height through `PopupStyle.qml`. After devices load, `CenterHost.qml` checks the actual height of the open center. It reserves a separate scrollbar gutter when space is limited.

The standard grid remains available if the center is disabled, the service disappears, the popup structure is incompatible or Saiko T1 icons are unavailable. Player volume scrolling requires `org.saiko.player`.

The session service and interface are both `org.saiko.T1` at `/SaikoT1`. Widgets watch the string property `State` with JSON fields `enabled`, `controlCenter`, `playerWheel`, `theme`, `mode`, `timerEnd`, `gameRequest` and `error`. Changes arrive through `org.freedesktop.DBus.Properties.PropertiesChanged`. Service requests are asynchronous.

| Method | Argument |
| --- | --- |
| `OpenSettings` | None |
| `Theme` | `dark`, `light` |
| `Mode` | `normal`, `game`, `focus`, `cinema`, `night` |
| `Timer` | Seconds as a string. Zero cancels the timer. |

Audio, display, networking and Bluetooth integrations load independently through Plasma 6 modules. If a module is missing, direct hardware control is unavailable. The center can still open the corresponding KDE widget or settings page when installed.

## Tests

Run `saikot1/control_center/test.sh` from the project root. It requires Qt 6 Quick Test, Plasma 6 components, Kirigami and dbus-run-session. The script creates a temporary home directory and private D-Bus session. Tests simulate devices, scroll events and button presses.

Before release, test both themes in a separate Plasma session at 125% scale. Open the tray without the service, start the service, change the profile and timer, then disable and re-enable Control Center. Try two PipeWire outputs, displays with different brightness ranges and switching between Klipper, disks and Control Center. Close the menu, change themes and repeat.
