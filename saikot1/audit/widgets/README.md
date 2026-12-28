# Plasma widgets in Saiko T1

The [inventory](inventory.json) lists **68 KDE system IDs**. The test system had 55 Qt plugins and 14 Plasma packages. The System Monitor Sensor appears in both groups and counts once. The inventory includes containers, four hidden components and variants that share a base widget. These are registrations. Availability in the menu depends on the widget's purpose and the device.

**20** components declare a system tray category. Running applications create tray icons dynamically, so these icons are excluded. The inventory also records a count of seven additional packages. Their code never ran.

## Coverage

Tests covered **68 of 68 system IDs in both themes**, including **20 of 20** system tray registrations. The [index](samples.md) links to 112 captures. Each theme has individual windows for 53 components and three shared scenes for the other 15. Two invisible spacers had their geometry checked. Coverage counts initial states, including empty views and test data.

| Group | Checked / total | What the captures show |
|---|---:|---|
| Clocks and calendar · `clock` | 6/6 | All clocks, the timer and the calendar. Adjacent dots stay separate in the binary clock. |
| Utilities and games · `utilities` | 4/4 | Calculator, color picker, sticky note paper and the Fifteen Puzzle board. |
| System tray hardware · `hardware` | 12/12 | Icons, initial panels and a keyboard layout change from US to RU. Messages identify missing devices or services in the hardware-free setup. |
| System tray services and applications · `services` | 8/8 | Notifications, trash, media player, Kate sessions, input, disk quota, clipboard and weather without a forecast. |
| Containers and spacers · `shell` | 6/6 | Grouping, desktop, panel, tray and dimensions of two layout spacers. |
| Window management · `windows` | 9/9 | Two desktops, two activities, a test window, both task managers and window actions. |
| Launchers and search · `launchers` | 6/6 | Application Dashboard icon, Kickoff, Kicker, Quicklaunch, search field and Global Menu. No queries were sent. |
| System Monitor · `sensors` | 7/7 | Titles and empty gauges. Without ksystemstats, graph lines and contrast of real values could not be assessed. |
| Folders and images · `files` | 3/3 | A test folder, a text file and a folder shortcut. The Russian names translate to “Projects” and “Example.txt”. Media Frame had no image selected. |
| Input and session · `session` | 4/4 | Test user, Konsole profile, two input method icons and lock/logout buttons. The actions were never triggered. |
| Online sources · `online` | 3/3 | Dictionary search, comic selection and the browser address bar. With networking isolated, the browser showed Qt WebEngine's internal error page. |

The initial 106 standalone windows passed bounds checks for visible labels, text fields and icons. At the tested sizes there was no overflow or text clipping. Fractional scaling allows one logical pixel for rounding. Fuzzy Clock widens its own window to fit the Russian phrase.

Sticky Note uses the selected paper color. In Fifteen Puzzle, `Piece.qml` sets the background to `#333333`. The sample shows the original version. A separate layer adjusts colors during automatic theme activation, outside this check.

At a trial height of 192 logical pixels, the top of the `diskquota` icon extended 10 pixels beyond the boundary. The final example uses a height of 310. Layout in tighter panels remains unverified.

Launching `activitypager`, `systemtray` and `clipboard` in `plasmawindowed` without services exited with code 139. These three components now run in the standard shell with a private D-Bus and test services.

## Panels in both themes

| Scene | Dark | Light |
|---|---|---|
| Activities, tasks and system icons | [Top panel](examples/shell-top-dark.png) | [Top panel](examples/shell-top-light.png) |
| Desktops, dock and tray | [Bottom panel](examples/shell-bottom-dark.png) | [Bottom panel](examples/shell-bottom-light.png) |
| Desktop container with clock | [Desktop](examples/shell-desktop-dark.png) | [Desktop](examples/shell-desktop-light.png) |

On the wide task button with the Russian title for “Sketches”, the active window marker used to stretch with the middle of the frame. A separate KSvg layer now draws it. The marker measures 12 logical pixels on both the labeled task button and the dock. At 125%, the test measures colored pixels in both places. The marker center assumes standard dimensions for the first icon. Custom icon widths may affect its position.

The selected activity's highlight now leaves 4 logical pixels above and below. Tabs have more horizontal padding. The hit area keeps its original height.

[Component coordinates](examples/shell-geometry.json) use capture pixels. Each `rect` contains X, Y, width and height. The test checks the panel spacer's free width, the margins separator's own width and the reduced height of the tray to its right. The script confirms two activities, two desktops, labels and icons. The test KWin switches the layout. A private Klipper session verifies a sample string. The weather check covers only the icon without a configured source. KIMPanel receives two test properties over D-Bus. The test excludes typing through a real input method, sensor data, forecasts and hardware connections.

## Shell integration

A separate KWin Wayland session with a clean profile completed Breeze → Dark → Light → Breeze. The actual user service restored the original 46 px panel height, seven widgets with their original IDs, the icon set and menu opacity. An extra panel created manually during the test remained after leaving the theme.

Fifteen Puzzle switched to `#363636` and `#f3f3f3` in Dark and `#dadada` and `#202020` in Light. The stock black frame remained. Leaving the theme removed temporary keys.

## Repeat the checks

Run these commands from this audit directory on a system with Plasma 6, Qt 6, Union, Bubblewrap, D-Bus and a C++20 compiler.

```sh
python3 -B audit.py > inventory.json
python3 -B render.py
python3 -B render.py --widget calendar --theme light
python3 -B shell.py
```

`audit.py` reads KPackage and embedded metadata through `qtplugininfo6` without loading dynamic libraries. The `parent` field identifies the shared source package and `tray` specifies the system tray category. New groups go into `other` until classified manually.

`render.py` builds the style in a temporary directory and runs only the listed samples through `plasmawindowed`. Each run gets a temporary home with a test folder and three inactive shortcuts, a private D-Bus with service activation disabled and a Bubblewrap network namespace isolated from the host network. The script checks the palette and identifies QML elements by ID or source. [capture.cpp](capture.cpp) checks visible element bounds and saves only the current widget window at 125%.

`plasmawindowed` supplies its own opaque background. These captures show internal controls and colors. KWin blur, compact mode and popup geometry require a separate Plasma session. Times, dates and the puzzle layout vary between runs.

[shell.py](shell.py) requires KWin Wayland, Plasma Shell, KActivities, KScreen, qml6 and the Python modules Pillow, dbus and gi. It creates a temporary profile with a native desktop and two panels per theme. The Bubblewrap sandbox has no access to the network, user session or `/dev/dri`. It uses Qt Quick software rendering, `nice 15` and `LP_NUM_THREADS=2`. The virtual display measures 1600 × 950 at 125%. To preserve reference images, use `python3 -B shell.py --output /tmp/saikot1-shell-results`.

The [capture plugin](shell_capture.cpp) saves the shell's own windows through `QQuickWindow::grabWindow()`. Without a graphics device, KWin reports compositing unavailable. These captures verify content and geometry. Blur, compositor shadows and transition smoothness require a separate run.
