# Panel events, glass and dock

Both themes use the same components from `org.saiko.paneltype`. They read settings from the `State` property of the `org.saiko.T1` session service and receive updates by D-Bus signal.

## Behavior

- The separate top panel next to the clock shows the current track, a new Bluetooth device with a battery reading, or the name of a new file in Downloads. After 3.9 seconds the panel returns to its previous width and any running countdown reappears. Events use at most 244 logical pixels and stay within the space between adjacent panels.
- Focus, Cinema and Gaming suppress temporary messages. The timer remains visible in Focus. Cinema and fullscreen games hide it. All timer digits have equal width.
- Track artwork loads only from local files. Plasma startup skips tracks, files and devices it already knows about. The download indicator detects new nonempty files in the system Downloads directory, including files copied there. It ignores temporary browser extensions. Comparing two successive file sizes reduces premature notices but cannot guarantee that a long write has finished.
- The tray panel's microphone indicator tracks active recording streams and excludes audio from monitor devices. The standard PipeWire monitor tracks cameras. If the tray already shows KDE's camera icon, a dot appears next to it. Disabling the option removes only the Saiko T1 styling. KDE continues to manage system warnings and device access.
- In this revision, glass density depended on local wallpaper brightness on each display and on panel position. The wallpaper used a centered crop to fill the screen. For live wallpapers the estimate used a local image or a single frame when the source changed. When a window covered the panel, the glass became denser using only window coordinates. The primary display supplied the shared accent color.
- At normal KDE animation speed, an app icon rises up to 3 logical pixels over 160 ms on launch and returns over 230 ms. The button stays in place. Vertical scrolling without modifiers cycles through windows in a group. Plasma handles modified input and file drops.

## Pausing live wallpapers

`desktop/playback.py` adds a Saiko T1 state check to the single-line `readonly property bool playing` expression in installed `org.saiko.*` packages. The helper loads from the local `SaikoT1Playback.qml` file. Playback resumes when the service stops. An already open scene picks up the helper on its next load. Restore removes the inserted check and the unmodified helper file. The original wallpaper QML sources stay intact.

## Verification

Run the following commands from the project root in a profile with a private session bus.

```sh
python3 -B saikot1/test_panel_screens.py
python3 -B saikot1/test_playback.py
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_panel_moments.qml
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_dock_actions.qml
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software qml6 saikot1/check_dock.qml
```

An isolated KWin session covered both themes, two virtual displays with different wallpapers, three Konsole windows, a file drop into a test application, mock MPRIS and BlueZ events and synthetic PipeWire video and audio. Restore tests on copies of five installed wallpaper packages preserved all 13 original QML files byte for byte. No physical Bluetooth device, microphone or camera was involved.
