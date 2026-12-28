# Testing the transition to the desktop

The full development checkout includes the repeat capture in `Saiko-T1-Arrival/Glass-60.mp4` and the original in `Saiko-T1-Arrival/Glass-13.mp4`. The release archive omits both recordings.

The test ran Plasma Login 6.8.4-13 in test mode under isolated KWin Wayland with a 1600 × 900 virtual display at 60 Hz. Both themes used Northstar. The lock screen was recorded separately in KDE’s test client. There is a cut between the lock screen and login. For each palette, the recording runs continuously from login through KSplash to the appearance of the panels.

## Reproducing the second capture

- Use a separate HOME. Before starting KWin, set `XDG_MENU_PREFIX=plasma-`, `XDG_CURRENT_DESKTOP=KDE`, `KDE_FULL_SESSION=true` and `KDE_SESSION_VERSION=6`. Build the cache with `kbuildsycoca6 --noincremental` in the same environment and locale. In the previous test profile, KWin rebuilt KSycoca synchronously during shortcut updates. Control runs showed pauses of 31–66 ms.
- Start the test bus without automatic activation of unrelated services. BlueZ OBEX repeatedly restarted when the system bus was unavailable. Its impact was not measured separately.
- Capture RGBA data through a ring of four OpenGL buffers into a preallocated file on tmpfs. Reserve 1,866,240,000 bytes for 324 frames. Account for the ring’s latency and use only completed frames. In one control run, writing directly to disk from paintScreen took 42.9 ms per frame.
- After capture, encode the frames in order without interpolation. The selected takes use frames 10–279 inclusive. For each palette, the first 775 ms after KSplash closed contained 47 paintScreen timestamps. The median interval was about 16.7 ms and the maximum was 17.1 ms. The blur, saikot1glass and saikot1scale effects were enabled. The active desktop session’s settings were unchanged.

## Checking the encoded files

Run `python3 -B saikot1/audit/motion/arrival.py` from the project root with NumPy, FFmpeg and ffprobe installed. During 0.6 seconds of wallpaper motion, the script compares the brightness of a patch of mountains in consecutive frames. A threshold of 0.6 brightness levels separates motion from H.264 noise in these two recordings. Thresholds of 0.35 and 0.85 gave the same result.

| Theme | Visible changes over 36 intervals, original | Repeat capture |
|---|---:|---:|
| Dark | 18 | 36 |
| Light | 17 | 36 |

These results apply only to the two recorded scenes. The test did not measure authentication time, real user profile loading time or the refresh rate of a physical display.
