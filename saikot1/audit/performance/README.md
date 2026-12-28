# Saiko T1 · Idle and update performance

These local tests used CachyOS, Qt 6.12.1 and Python 3.14. Interface tests used software rendering and test data. The table measures individual operations. It does not report overall Plasma load or game FPS on the user’s computer.

| Test | Before | After |
|---|---:|---:|
| Dock with 20 tasks, adding and removing one task 30 times. Decoration and highlight objects created | 1,230 + 1,230 | 30 + 30 |
| Canvas.paint calls while moving the highlight 36 times along a straight edge | 36 | 0 |
| Canvas.paint calls at a rounded corner in the same test | 11 | 11 |
| Forecast requests after a failure and five reopenings of the popup | 6 | 1 |
| Parse operations across three settings files for 48 keys | 48 | 3 |
| Settings journal writes across ten identical synchronizations | 30 | 0 |
| One 4K PNG on three displays, elapsed time and peak process memory | 234 ms, 126 MiB | 91 ms, 83 MiB |
| Preparing a 4K frame for Plasma Login, peak process memory | 136 MiB | 59 MiB |
| Reading one million MangoHud frames, elapsed time and peak process memory | 361 ms, 60 MiB | 271 ms, 26 MiB |

Time and memory figures are medians of three runs in separate processes. The wallpaper test used one SaikoT1Live04 frame on 1920 × 1080, 1080 × 1920 and 1280 × 1024 displays. Stubs replaced Plasma calls and icon recoloring. The PNG was decoded once instead of three times. The login test used a 3840 × 2160 night frame from Polar Pass. The resulting RGB bytes matched. The synthetic CSV contained frame times uniformly distributed from 4.5 to 26 ms. Both calculations returned 65.5 FPS on average and 38.6 FPS for the 1% low.

## Visual comparison at 125% scale

Each pair uses identical data and pointer positions. The before and after PNGs are byte-for-byte identical. The system monitor received 72 simulated sensor readings. Additional highlight checks covered five pointer positions on the top panel and dock in both themes at 100% and 125% scale.

| Surface | Before | After |
|---|---|---|
| System monitor, Dark | ![Dark before](monitor-dark-before.png) | ![Dark after](monitor-dark-after.png) |
| System monitor, Light | ![Light before](monitor-light-before.png) | ![Light after](monitor-light-after.png) |
| Panel, Dark | ![Dark before](panel-dark-before.png) | ![Dark after](panel-dark-after.png) |
| Panel, Light | ![Light before](panel-light-before.png) | ![Light after](panel-light-after.png) |

## Behavior checks

- The main suite ran 37 commands without errors. `qmllint` checked the panel, dock and tray QML without warnings. All nine widget archives passed integrity checks and their contents matched the source files byte for byte.
- [Short labels](../../tst_panel_moments.qml) disappeared in 8 of 10 independent runs. After the fix, 15 of 15 runs passed. A repeated notification keeps its text when the timer restarts.
- The [desktop service](../../desktop/test_desktop.py) runs a one-second timer only during a game or countdown, or while settings are open. At idle, requests for the Plasma and KWin service owners fell from 40 to two per minute. The service responds to owner changes through a D-Bus signal.
- A separate D-Bus session covered Dark → Light → Dark, the timer, Gaming mode confirmation, pausing the wallpaper and generating a session summary asynchronously. Test services supplied power and full-screen state. A separate KWin session covered moving a window, entering full screen and reconnecting a virtual display at 125% scale.
- Player and Downloads tests used a private bus, a test MPRIS source and a temporary folder in both themes. At 125% scale, the compact player now requests 25 × 25 pixels of cover art, down from 200 × 200. Closing the Downloads card releases its folder model.

Run the main checks from the root of a full project checkout.

```sh
python3 -B .agents/skills/saikot1-qa/scripts/check.py all
bash saikot1/test_windows.sh
```
