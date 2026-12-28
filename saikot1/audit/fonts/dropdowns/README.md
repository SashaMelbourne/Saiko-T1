# Plasma dropdowns

**The open list completely hid the labels underneath in all 56 cases.** The tests covered both themes at 125% and 150%, with Inter, Noto Sans, Adwaita Sans, Cantarell, DejaVu Sans and Liberation Sans at 10 and 12 pt. Inter and DejaVu Sans also ran at 14 pt.

| Theme | Inter 10 pt at 125% | DejaVu Sans 14 pt at 125% |
|---|---|---|
| Light | ![Inter](verified/light-125-10.png) | ![DejaVu Sans](verified/light-125-14.png) |
| Dark | ![Inter](verified/dark-125-10.png) | ![DejaVu Sans](verified/dark-125-14.png) |

## Background

Plasma draws a ComboBox list inside the application window. KWin cannot blur one control behind another within that window. Plasma uses the same `solid/widgets/tooltip` asset for the list, inline menus and inline tooltips. Its center now fully covers underlying text, while the corner radii, highlight and outer shadow remain unchanged. Separate popup windows with normal or translucent backgrounds still use glass.

## Verification

The [Qt Quick test](probe.cpp) opens the dropdown in the [sample form](../controls/sample.qml). Each pair of frames differs only in the visibility of the Test Sound and Save buttons. The test measures the largest per-channel difference inside the list background, excluding a margin of 16 logical pixels. A control pair with the dropdown closed confirms that text occupies the covered area. Qt rendered the frames in software in a separate profile.

| Maximum channel difference, out of 255 | Dark | Light |
|---|---:|---:|
| [Before the fix](before.csv) | 56 | 32 |
| [After the fix](verified/coverage.csv) | 0 | 0 |

Run `python3 -B saikot1/audit/fonts/dropdowns/check.py` from the project root. This requires Qt 6 Quick, Plasma Components, a C++20 compiler, pkg-config, Fontconfig and the listed fonts. The test excludes QComboBox from Qt Widgets.

## Initial KWin check

At 125% with DejaVu Sans 14 pt, adjacent button labels showed through the first row of the list even after the animation finished. These crops show the original behavior.

| Theme | Inter 10 pt | DejaVu Sans 14 pt |
|---|---|---|
| Light | [Frame](light10.png) | [Frame](light14.png) |
| Dark | [Frame](dark10.png) | [Frame](dark14.png) |

## KWin retest

An isolated Plasma Wayland session at 125% showed the list over two buttons. Hiding those buttons changed zero pixels in eight overlapping regions across four frame pairs. The test captured QQuickWindow before KWin compositing. At 14 pt, the fixed-width field itself still hid part of its label.

| Theme | Inter 10 pt | DejaVu Sans 14 pt |
|---|---|---|
| Light | [Frame](kwin/light10.png) | [Frame](kwin/light14.png) |
| Dark | [Frame](kwin/dark10.png) | [Frame](kwin/dark14.png) |

With the adaptive layout, increasing the width from 560 to 604 logical pixels let all four labels fit at 14 pt. A second measurement of four areas under the list again found zero changed pixels.

| Theme | Closed | Open |
|---|---|---|
| Light | [Frame](kwin/light14-closed.png) | [Frame](kwin/light14-open.png) |
| Dark | [Frame](kwin/dark14-closed.png) | [Frame](kwin/dark14-open.png) |
