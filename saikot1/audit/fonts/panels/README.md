# Top panels, dock and clock digit widths

Across 92 measurements, all three top panels and the dock fit on screen. Labels had no ellipses or horizontal overflow, and panels stayed clear of each other. The temperature panel held at 195 logical pixels wide, the tray at 150 and the dock with eight pinned apps at 522. These widths apply to the tested widgets and icons.

## After a Plasma restart

In the default Saiko T1 layout the digital clock occupies its own panel without weather. Changing the system font while Plasma was running updated the application font but left the clock in its original DejaVu Sans. After a restart, the clock picked up each of the six families. Time and date text stayed at 12 and 10 logical pixels respectively. The temperature readings and keyboard layout indicator retained Noto Sans. The CPU and GPU labels kept Inter.

The screenshots at 125% and 10 pt follow the table order, with Light on the left and Dark on the right. Only the empty space between panels was removed. Sensors show zeros before the first poll after startup.

![Panels in both themes after a Plasma restart](panels.png)

| Clock font | Left panel width, px | HH:MM width, px | Daily range, px |
|---|---:|---:|---:|
| Inter | 93 | 34.34 | 0 |
| Noto Sans | 94 | 30.64 | 0 |
| Adwaita Sans | 93 | 34.34 | 0 |
| Cantarell | 90 | 30.88 | 0 |
| DejaVu Sans | 100 | 34.53 | 0 |
| Liberation Sans | 92 | 28.23–30.02 | 1.78 |

## Why the width varies in Liberation Sans

The digits have equal widths, but kerning tightens the pair “11”. In the same clock, 11:11 occupies 28.234375 px and 18:08 occupies 30.015625 px. The clock reserves 30.015625 px for both, so the surrounding panel keeps its size.

![Two clock readings with and without kerning](clock.png)

The top row shows normal rendering. The bottom row shows both readings at 30.015625 px with kerning disabled. The control changed only the label text and font setting in a temporary Plasma instance. System time and theme code stayed unchanged.

## Method

- An isolated KWin Wayland session with the Russian locale and a virtual 1920 × 1080 display recorded 64 live font changes. At 125% and 150%, both themes covered all 14 family and size combinations. At 100% and 200%, the test compared Inter 10 pt and DejaVu Sans 14 pt.
- Another 28 measurements at 125% used a fresh Plasma process for each configuration. The test compared the requested and actual application font family and size, then read the rendered family, content width and truncation flag of every visible label.
- QFontMetricsF measured all 1,440 times of day using the clock's actual font object. The test checked both extremes against the live Plasma label's `contentWidth`. See the [per-run measurements](measurements.tsv).
- This test excludes the weather panel layout, custom layouts and other time formats.

From this directory in a full source checkout, run `./run.sh` with the theme dependencies, a C++20 compiler, Qt 6 Quick, KWin, jq, Spectacle, FFmpeg and all six fonts installed. The script creates a temporary environment with separate HOME, XDG directories and D-Bus, then saves results to the reported cache directory. Use `./examples.sh PATH_TO_DIRECTORY` to assemble the illustrations.
