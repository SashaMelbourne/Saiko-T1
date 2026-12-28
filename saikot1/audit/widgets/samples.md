# Native Plasma screenshots

Run `python3 -B render.py --widget folder` to recreate a standalone pair. Replace `folder` with a name from the `--widget` column. To form the full plugin ID, prefix short names with `org.kde.plasma.`. Names starting with `org.kde.` are already complete.

Another 15 IDs appear in shared captures of two panels and the desktop. Use `python3 -B shell.py` for these rows. [Component positions](examples/shell-geometry.json) use capture pixels. The test checked the bounds of two spacers. KIMPanel shows test icons and the weather widget has no forecast. See the [report](README.md) for details and limits.

## Clocks and calendar · `clock`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Analog Clock | `analogclock` | [PNG](examples/analogclock-dark.png) | [PNG](examples/analogclock-light.png) |
| Binary Clock | `binaryclock` | [PNG](examples/binaryclock-dark.png) | [PNG](examples/binaryclock-light.png) |
| Calendar | `calendar` | [PNG](examples/calendar-dark.png) | [PNG](examples/calendar-light.png) |
| Digital Clock | `digitalclock` | [PNG](examples/digitalclock-dark.png) | [PNG](examples/digitalclock-light.png) |
| Fuzzy Clock | `fuzzyclock` | [PNG](examples/fuzzyclock-dark.png) | [PNG](examples/fuzzyclock-light.png) |
| Timer | `timer` | [PNG](examples/timer-dark.png) | [PNG](examples/timer-light.png) |

## Utilities and games · `utilities`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Calculator | `calculator` | [PNG](examples/calculator-dark.png) | [PNG](examples/calculator-light.png) |
| Color Picker | `colorpicker` | [PNG](examples/colorpicker-dark.png) | [PNG](examples/colorpicker-light.png) |
| Fifteen Puzzle | `fifteenpuzzle` | [PNG](examples/fifteenpuzzle-dark.png) | [PNG](examples/fifteenpuzzle-light.png) |
| Sticky Note | `notes` | [PNG](examples/notes-dark.png) | [PNG](examples/notes-light.png) |

## System tray hardware · `hardware`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| KDE Connect | `org.kde.kdeconnect` | [PNG](examples/org.kde.kdeconnect-dark.png) | [PNG](examples/org.kde.kdeconnect-light.png) |
| Display Configuration | `org.kde.kscreen` | [PNG](examples/org.kde.kscreen-dark.png) | [PNG](examples/org.kde.kscreen-light.png) |
| Power & Battery | `battery` | [PNG](examples/battery-dark.png) | [PNG](examples/battery-light.png) |
| Bluetooth | `bluetooth` | [PNG](examples/bluetooth-dark.png) | [PNG](examples/bluetooth-light.png) |
| Brightness & Color | `brightness` | [PNG](examples/brightness-dark.png) | [PNG](examples/brightness-light.png) |
| Camera Indicator | `cameraindicator` | [PNG](examples/cameraindicator-dark.png) | [PNG](examples/cameraindicator-light.png) |
| Disks & Devices | `devicenotifier` | [PNG](examples/devicenotifier-dark.png) | [PNG](examples/devicenotifier-light.png) |
| Dwell Clicker | `dwellclicker` | [PNG](examples/dwellclicker-dark.png) | [PNG](examples/dwellclicker-light.png) |
| Lock Keys Status | `keyboardindicator` | [PNG](examples/keyboardindicator-dark.png) | [PNG](examples/keyboardindicator-light.png) |
| Networks | `networkmanagement` | [PNG](examples/networkmanagement-dark.png) | [PNG](examples/networkmanagement-light.png) |
| Audio Volume | `volume` | [PNG](examples/volume-dark.png) | [PNG](examples/volume-light.png) |
| Keyboard Layout · top panel | `keyboardlayout` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## System tray services and applications · `services`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Kate Sessions | `addons.katesessions` | [PNG](examples/addons.katesessions-dark.png) | [PNG](examples/addons.katesessions-light.png) |
| Disk Quota | `diskquota` | [PNG](examples/diskquota-dark.png) | [PNG](examples/diskquota-light.png) |
| Input Method | `manage-inputmethod` | [PNG](examples/manage-inputmethod-dark.png) | [PNG](examples/manage-inputmethod-light.png) |
| Media Player | `mediacontroller` | [PNG](examples/mediacontroller-dark.png) | [PNG](examples/mediacontroller-light.png) |
| Notifications | `notifications` | [PNG](examples/notifications-dark.png) | [PNG](examples/notifications-light.png) |
| Trashcan | `trash` | [PNG](examples/trash-dark.png) | [PNG](examples/trash-light.png) |
| Clipboard · top panel | `clipboard` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Weather Report · top panel | `weather` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Containers and spacers · `shell`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Grouping Plasmoid | `grouping` | [PNG](examples/grouping-dark.png) | [PNG](examples/grouping-light.png) |
| Desktop | `org.kde.desktopcontainment` | [PNG](examples/shell-desktop-dark.png) | [PNG](examples/shell-desktop-light.png) |
| Panel · bottom panel | `org.kde.panel` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Margins Separator · bottom panel | `marginsseparator` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Panel Spacer · top panel | `panelspacer` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| System Tray · bottom panel | `systemtray` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |

## Window management · `windows`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Minimize All Windows | `minimizeall` | [PNG](examples/minimizeall-dark.png) | [PNG](examples/minimizeall-light.png) |
| Show Activity Manager | `showActivityManager` | [PNG](examples/showActivityManager-dark.png) | [PNG](examples/showActivityManager-light.png) |
| Peek at Desktop | `showdesktop` | [PNG](examples/showdesktop-dark.png) | [PNG](examples/showdesktop-light.png) |
| Window List | `windowlist` | [PNG](examples/windowlist-dark.png) | [PNG](examples/windowlist-light.png) |
| Activity Bar · top panel | `activitybar` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Activity Pager · top panel | `activitypager` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Icons-Only Task Manager · bottom panel | `icontasks` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Pager · bottom panel | `pager` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Icons-and-Text Task Manager · top panel | `taskmanager` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Launchers and search · `launchers`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Application Dashboard | `kickerdash` | [PNG](examples/kickerdash-dark.png) | [PNG](examples/kickerdash-light.png) |
| Search | `org.kde.milou` | [PNG](examples/org.kde.milou-dark.png) | [PNG](examples/org.kde.milou-light.png) |
| Global Menu | `appmenu` | [PNG](examples/appmenu-dark.png) | [PNG](examples/appmenu-light.png) |
| Application Menu | `kicker` | [PNG](examples/kicker-dark.png) | [PNG](examples/kicker-light.png) |
| Application Launcher | `kickoff` | [PNG](examples/kickoff-dark.png) | [PNG](examples/kickoff-light.png) |
| Quicklaunch | `quicklaunch` | [PNG](examples/quicklaunch-dark.png) | [PNG](examples/quicklaunch-light.png) |

## System Monitor · `sensors`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| System Monitor Sensor | `systemmonitor` | [PNG](examples/systemmonitor-dark.png) | [PNG](examples/systemmonitor-light.png) |
| Total CPU Use | `systemmonitor.cpu` | [PNG](examples/systemmonitor.cpu-dark.png) | [PNG](examples/systemmonitor.cpu-light.png) |
| Individual Core Usage | `systemmonitor.cpucore` | [PNG](examples/systemmonitor.cpucore-dark.png) | [PNG](examples/systemmonitor.cpucore-light.png) |
| Hard Disk Activity | `systemmonitor.diskactivity` | [PNG](examples/systemmonitor.diskactivity-dark.png) | [PNG](examples/systemmonitor.diskactivity-light.png) |
| Disk Usage | `systemmonitor.diskusage` | [PNG](examples/systemmonitor.diskusage-dark.png) | [PNG](examples/systemmonitor.diskusage-light.png) |
| Memory Usage | `systemmonitor.memory` | [PNG](examples/systemmonitor.memory-dark.png) | [PNG](examples/systemmonitor.memory-light.png) |
| Network Speed | `systemmonitor.net` | [PNG](examples/systemmonitor.net-dark.png) | [PNG](examples/systemmonitor.net-light.png) |

## Folders and images · `files`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Folder View | `folder` | [PNG](examples/folder-dark.png) | [PNG](examples/folder-light.png) |
| Media Frame | `mediaframe` | [PNG](examples/mediaframe-dark.png) | [PNG](examples/mediaframe-light.png) |
| Icon · top panel | `icon` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Input and session · `session`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Konsole Profiles | `konsoleprofiles` | [PNG](examples/konsoleprofiles-dark.png) | [PNG](examples/konsoleprofiles-light.png) |
| Lock/Logout | `lock_logout` | [PNG](examples/lock_logout-dark.png) | [PNG](examples/lock_logout-light.png) |
| User Switcher | `userswitcher` | [PNG](examples/userswitcher-dark.png) | [PNG](examples/userswitcher-light.png) |
| Input Method Panel · top panel | `kimpanel` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Online sources · `online`

| Widget | `--widget` | Dark | Light |
|---|---|---|---|
| Dictionary | `org.kde.plasma_applet_dict` | [PNG](examples/org.kde.plasma_applet_dict-dark.png) | [PNG](examples/org.kde.plasma_applet_dict-light.png) |
| Web Browser | `webbrowser` | [PNG](examples/webbrowser-dark.png) | [PNG](examples/webbrowser-light.png) |
| Comic Strip | `comic` | [PNG](examples/comic-dark.png) | [PNG](examples/comic-light.png) |
