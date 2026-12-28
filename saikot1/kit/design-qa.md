# UI kit verification

## Native components

The original reference images showed the system tray at 586 × 385 and the Cachy footer at 860 × 81, including a 174 × 73 crop of an elongated marker. The images below show Plasma at 125% scale. To protect privacy, they show only the components under test on a neutral background. The tray image includes the heading and grid without the outer frame.

![Cachy footer](examples/footer.png)

![System tray grid](examples/tray.png)

- Each footer tab has its own rounded background. The bar between tabs is hidden. Tests moved the pointer into all six buttons from both edges, checked that brightness returned to its original level on exit, and switched between the two tabs. The test power buttons trigger no system actions.
- At 125% scale, the 19-pixel icons have strokes about 1.75 physical pixels wide. Vertical letter strokes measure about 1.78–1.84 physical pixels. Tray icons went from 32 to 22 pixels and labels from 10 to 11 pt.
- Native rendering produced the [fields and buttons](examples/controls.png), [window](examples/window.png), [menu](examples/menu.png), [panels](examples/shell.png) and [splash screen](examples/splash.png). Transitions were tested in a [virtual KWin session](motion.md). The [audit](../audit/README.md) lists limitations by component.

## Glass in KWin

Before the widget update, the KWin test at 125% scale used a `#191919` popup at 58% opacity and a `#282828` tooltip at 68%. Blur strength was 8 and saturation was 100. Both measurements used the “72 %” value in the selected Sound row.

| Dark GreenFeathers wallpaper | Light OrangeFeathers wallpaper |
|---|---|
| ![Tooltip and quick settings on the dark wallpaper](examples/glass-dark.png) | ![Tooltip and quick settings on the light wallpaper](examples/glass-light.png) |
| Contrast of 8.6 to 1 | Contrast of 5.0 to 1 |

To reproduce the measurement, sample a 38 × 17 pixel rectangle starting at `(789, 296)` in each original PNG. Compare the relative luminance of the brightest text pixel with that of the median background color in the rectangle. Changing the wallpaper or moving the window changes the contrast.

## Geometry and motion

- The 16 × 16 checkbox keeps an outer radius of 8 when checked. The stroke centerline sits 0.5 pixels inside the outline. [Control state checks](controls.md).
- In [isolated KWin](motion.md), the bottom edge of the Cachy menu stayed fixed across 101 measurements during rapid toggling. The test window previously overlapped the dock by 52 pixels. After the fix, the minimum gap was 10 pixels while minimizing and 14 while restoring. The test supplied the dock geometry.

## Standalone guide

| Browser viewport | Checks |
|---|---|
| 1265 × 712 | Main view, navigation bar and desktop demo |
| 736 × 946 | All 11 sections, expandable navigation and no horizontal page scrolling |
| 390 × 844 | All 11 sections, collapsed menu, readable labels and no horizontal page scrolling |

The checks covered wallpaper changes, accent updates, minimizing and restoring the window, tab selection, searching for `footerIcon` with a value of 19, and the checklist counter. All illustrations loaded and the browser console reported no errors. The narrow layouts apply only to the guide. Plasma retains its desktop layout.

## Rechecking the footer, frames and effects

Run these commands from the project root with Qt Quick Test and Plasma 6 available.

```sh
for scale in 1 1.25 1.5 2; do
    QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=kde \
    QT_QUICK_BACKEND=software QT_SCALE_FACTOR="$scale" \
    /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_footer.qml || exit 1
done
python3 -B -m unittest saikot1.popups.test_popups saikot1.motion.test_motion
```

The JavaScript dock geometry check requires Node.js. These tests run without connecting to the active desktop session. Frame-by-frame measurements and screenshots with blur require a separate KWin session.

## System windows and saturation

The test applied Breeze and Saiko T1 Dark in a separate KWin session at 125% scale. KDE selected `org.kde.kwin.aurorae.v2` and `SaikoT1` without per-application overrides. The checks covered Dolphin, Kate and Konsole. A frame captured on hover showed the title bar margins around a 24 × 24 area inset 6 logical pixels from the edges.

On the [bright wallpaper](examples/dolphin-sunset.png), blur saturation cycled through 100 → 20 → 100. At (427, 171), the title bar color changed from (112, 66, 42) to (82, 73, 68) and back. Icons and labels retained their own colors. On the [dark purple background](examples/dolphin.png), the calculated saturation was 88%. Konsole kept its profile background. With terminal blur off and the menu bar hidden, the blur region covered only the top 42 logical pixels of the client area.

Both horizontal and vertical lines were tested in the standard `Kirigami.Separator` at 125% scale. On `#202020`, changing `KDE/frameContrast` from 0.2 to 0.09 changed the divider from `#4a4a4a` to `#333333`. The subtle divider rendered as `#292929`. The color scheme stores the setting and reapplies it when switching back from Breeze.
