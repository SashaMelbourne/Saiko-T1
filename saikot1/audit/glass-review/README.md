# Saiko T1 glass in KWin

28 December 2026 · Dark and Light · Plasma 6.8.4 · Qt 6.12.1 · Wayland

The screenshots come from separate KWin sessions using the same wallpaper. The main capture is 1920 × 1080 at 125% scale. Each comparison uses matching crops at their original scale. The test environment had no sensors, so dashes appear in place of temperatures at the top left.

## Window closing in lens-v20

[Dolphin closing at normal speed and slowed down 8×](v20-close.mp4) · [Frame over a second window](v20-close.png)

The left side shows `lens-v19` and the right side shows `lens-v20`. The comparison used virtual KWin at 60 Hz and 125% scale. Each pair of frames is aligned to KWin’s close request. Behind the 760 × 612 logical pixel Dolphin window, the recording first shows the night wallpaper “Dew on the Nerl”, then a second window and test stripes. Both recordings use the same motion settings. The window shrinks to 98% over 140 ms.

Previously, the background stayed blurred until the window had almost disappeared. The strength of the glass effect now follows client opacity as the window opens and closes. On the night wallpaper, 100 ms after the request, the mean absolute brightness difference between adjacent rows inside the window reached 85% of the value on the unobstructed background. The previous result at the same point was 16%. The measurement excluded 30 logical pixels on each side, 56 at the top and 38 at the bottom.

Additional checks covered Light, a maximized window at 150%, closing a dialog while it opened, and disabled animations. Read the `closingWindowFrames` counter with `qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug saikot1glass motion`. At an animation multiplier of zero, closing a window adds no transition frames.

## Light panels and dock over wallpaper in lens-v19

![Light theme comparison on pale blue wallpaper](v19-pale.png)

On pale blue wallpaper, the previous version showed a gray band inside the panel. In `lens-v19`, a shadow outside the mask defines the floating glass outline. On a white background, the vertical sample through the clock at x = 940 measured a brightness of 244 outside at y = 9 and a steady 255 inside from y = 10 onward. At x = 899 on the dock, the values at y = 1009 and 1010 were 232 and 255. The measurements used 125% scale, 100% saturation and 10% reflections.

KWin tests covered six wallpapers, including pastel gradients and a landscape with a bright sky and dark grass, plus solid backgrounds. The pale blue deer wallpaper was tested at 100%, 125% and 150% scale. [Panels and dock on four backgrounds](v19-panels.png) · [Comparison on white](v19-white.png)

## Light panels and dock on white in lens-v18

![Comparison of lens-v17 and lens-v18 in Light on white](v18-light-white.png)

With adaptive contrast enabled, KWin attenuates transmitted light along the curve of the glass. At 125% scale, brightness at the top edges of the clock and dock rises smoothly from 237 to 255 over 11 physical pixels. In the center of both surfaces, the white background stays at RGB (255, 255, 255). The samples start at x = 940, y = 10 on the clock and x = 899, y = 1010 on the dock.

Both frames used 100% saturation, 10% reflections, 60% density, 50% depth, 65% blur and 100% refraction. The [snow wallpaper and reference line](v18-light-control.png) show how the edge changes with the background. The shader test measures both edges at 0%, 10%, 65% and 100% reflections.

KWin checks covered 100%, 125% and 150% scale, [Liquid Glass icons](v18-liquid-white.png), panels touching the screen edge, disabled adaptation and disabled optics. Dark was retested on night wallpaper and solid white and black backgrounds. All 20 commands in the `theme panels wallpapers` groups passed.

## Panels in lens-v17 at 100% saturation

![Dark theme on night wallpaper at 100% saturation](v17-dark-sky.png)

On dark wallpaper, adaptive contrast raises the glass brightness slightly across the lens, with a gradual increase near rounded corners. In the gap to the left of the clock digits (x = 932–950, y = 25–44), mean brightness rose from 17.5 to 33.7 out of 255. Both frames used 100% saturation, 10% reflections, 60% density, 50% depth, 65% blur and 100% refraction.

Compare the reference line at 0% and 100% refraction in [Light](v17-light-curve.png) and [Dark](v17-dark-curve.png). At 125% Plasma scale in Light, the brightest point on the line under the clock shifts by 28 pixels near the edge (y = 11) and by 11 pixels further in (y = 16). The digits stay in place.

## Transparent panels and dock in lens-v16

Floating panels use less neutral fill and less wallpaper blur. When a window touches the panel, the blur behind the text stays at its previous strength. [Compare with lens-v15 in Dark](v16-dark-sky.png) · [Compare in Light](v16-light-sky.png)

![Refraction check on the clock and dock in Light](v16-light-curve.png)

A thin line on the test wallpaper passes under the clock and the right edge of the dock. The top image uses 0% refraction and the bottom image uses 100%. The crops are enlarged twofold. In the original Light frame, the line’s brightness peak under the clock moved from x = 923 to 951 at y = 11 and from 935 to 945 at y = 16. [Same test in Dark](v16-dark-curve.png)

These screenshots used 60% density, 50% depth, 65% blur, 10% reflections and 160% saturation. On solid backgrounds, the brightness difference above the clock between y = 10 and 18 was 9 levels in Light on black and 17 in Dark on white. Both themes were also checked at 0% saturation, with optics disabled, with a maximized window and with the calendar open. All 20 commands in the `theme panels wallpapers` groups passed for this iteration.

## Panels and dock in lens-v15

![Light panels before and after](light-panels.png)

![Dark panels before and after](dark-panels.png)

In both images, “before” shows an intermediate build with bright edges. “After” shows `lens-v15`. [Light at 2×](light-2x.png) · [Full Light desktop](light-desktop.png) · [Full Dark desktop](dark-desktop.png)

The panels and dock now share one source of reflections. This version removes the white line, extra gradient and second brightening pass. Contrast protection accounts for background saturation. Small stars in the wallpaper diffuse more softly before refraction. The CPU and GPU labels and temperature units use fully opaque text. The outer shadow of the top panels is half as strong as the dock shadow.

The brightness measurement compares the first row of the edge with a row 8 physical pixels below it. Each row averages 36 pixels on a 0–255 scale. A smaller difference indicates a softer edge.

| Sample | Light before → after | Dark before → after |
|---|---:|---:|
| Above the clock, x = 952–987, y = 10 and 18 | 48 → 14 | 51 → 21 |
| Above the dock, x = 894–929, y = 1010 and 1018 | 46 → 17 | 52 → 22 |

On [white in Dark](dark-contrast.png), the difference in base tone between the top panel and dock fell from 118 to 2 gray levels. On [black in Light](light-contrast.png), it fell from 116 to 3. The baseline for these measurements predates the first changes. The comparison used the most frequent colors under the monitor readings and between the icons.

### Checking transparency

[Stripes in Light](light-refraction.png) · [Stripes in Dark](dark-refraction.png)

Only refraction strength changes between the images. At 0% the stripes are straight. At 100% they bend near the edge and between icons. The control area outside the panels and window showed no changes greater than 8 RGB levels. Separate checks covered 65% refraction, 0% and 160% saturation, disabling reflections, adaptation and optics, and panels touching a maximized window. QML tests covered the opaque variant and restoration of the native background.

## Notifications

![Light on black at left and Dark on white at right, before at the top and after at the bottom](banners.png)

The Plasma banner using the dock mask now has contrast protection. On the test backgrounds, primary text contrast rose from 1.08 to 9.64 in Light and from 1.38 to 8.92 in Dark. The test profiles used `TopRight` to keep the entire banner in the frame. The user’s layout was unchanged.

## Corners and popups

[Original-size corners](corners.png) · [3× enlargement without interpolation](corners-3x.png)

From top to bottom, the rows show the calendar and Cachy in Light, then the same two windows in Dark. The columns show 100%, 125% and 150% scale from left to right. Each group shows the background with the left curve and then the background with the right curve. At 125%, size rounding in Cachy caused a seam on the right curve. The correction now accounts for the direction of the surface normal and the rounding on each side. Along the sample row from the background into the menu, brightness changes smoothly from 156 → 187 → 199 → 216 in Light and 62 → 55 → 53 → 45 in Dark.

| Component | Changes and checks |
|---|---|
| Calendar | Dates from adjacent months and week numbers have stronger labels. Date contrast in the samples rose from 2.43 to 5.04 in Light and from 2.80 to 4.84 in Dark. |
| Control Center | The active item has a softer fill. In short panels, scrolling keeps the button with keyboard focus visible. A tooltip shows the full Bluetooth device name when truncated. |
| Qt date picker | The standard QDateEdit calendar now uses rounded glass. Weekend colors and custom application calendar styling are preserved. [Light](light-date.png) · [Dark](dark-date.png), with the original on the left. |
| Qt lists and trees | On a style change, only brushes still managed by Saiko T1 are restored. The test also covered palette changes made by the application. |
| Menus and submenus | [Two overlapping menus](menus.png) with Union Saiko T1 loaded in an isolated profile. The test environment’s default theme rendered keyboard shortcuts faintly. |
| Short windows | A regular frameless 480 × 78 window retains the window glass settings. Panel detection checks the layer-shell role and mask in addition to size. |

## Screens tested

| Screens | Light | Dark |
|---|---|---|
| Panels, widgets, tray and search | [12 frames](light-shell.webp) | [12 frames](dark-shell.webp) |
| Windows and Qt controls | [9 frames](light-windows.webp) | [9 frames](dark-windows.webp) |

KRunner was tested with an empty query and with results over both the wallpaper and Konsole. The on-screen display used a separate KWin session. Alt+Tab used the window switcher preview. Glass, motion and login have separate implementations. The two-monitor test covered moving a window, entering full screen, disconnecting a display and reconnecting it at 125% scale.

### Reproducing the checks

From the root of a full checkout, run `python3 -B .agents/skills/saikot1-qa/scripts/check.py theme panels wallpapers login release`. All 33 commands passed. The [shader test](../../test_material.py) uses EGL and OpenGL ES 3 with 216 colors, three densities and three saturation values. It also measures the transition between adjacent pixels at both exposed edges. Qt checks cover 100%, 125%, 150% and 200% scale, plus 175% for scrollbars. Both themes’ resources were built in a separate tree. The KWin and Qt modules were compiled separately. The QML test without a window manager emits a KWindowShadow warning. Shadow screenshots were captured in KWin.

The sessions had no access to the network, system bus or user data. Audio, network, weather and disk screenshots show empty states or unavailable services. Power and Bluetooth checks used models. Temperature checks also used test data. These tests did not verify physical devices, the separate gaming menu, hardware HDR, third-party shells or login on this machine. GTK checks covered CSS. The tests left the active profile and running Plasma session untouched.
