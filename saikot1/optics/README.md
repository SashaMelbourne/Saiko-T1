# Saiko T1 optical glass

[Panels, dock, menus and windows in KWin](../audit/glass-review/README.md) · [Early Cutefish comparison](../audit/optics/index.html)

Open **Saiko T1 → Appearance → Glass → Optical glass**. Light and Dark share these settings. Turning optics off restores KWin's standard blur. When you change themes, the service restores the previous value of `kwinrc/Plugins/saikot1glassEnabled` while preserving later manual changes.

| Setting | Default | Effect |
|---|---:|---|
| Glass density | 75% | Adjusts the neutral backing of panels, the dock and expanded widgets. |
| Edge width | 80% | Sets the width and depth of the curved edge. The transparent dock ranges from 2 to 9.8 logical pixels. |
| Panel and menu refraction | 90% | Bends the background across panels, the dock, menus and popups. |
| Panel and menu blur | 35% | Sets the blur radius behind panels, the dock and popups. |
| Reflections | 65% | Controls the brightness of the directional edge highlight. |
| Glass saturation | 120% | The shared Appearance setting for panels, menus, search and windows. At 0% the background under glass is monochrome, at 100% it retains its original saturation and at 160% saturation increases. Text and icon colors stay intact. |

**Saiko T1 → Windows → Window glass** has separate settings for applications and dialogs. Open the tab directly with `kcmshell6 --args saikot1-windows kcm_saikot1`.

| Setting | Default | Effect |
|---|---:|---|
| Full-window glass | On | Uniform blur and a smooth bend across the glass. When off, the glass edge blends into a matte center. |
| Background blur | 35% | Window blur strength from 0 to 100%. Upgrades use the previous shared value until you save a separate setting. |
| Refraction | 90% | Background bending from 0 to 100%, across the surface or only at its edge depending on the mode. Upgrades inherit the previous refraction setting. You can then adjust it independently of the dock. |

With optics enabled in either theme, KWin previews changes as you drag. Release the slider to save. Refraction is easiest to see between areas of different wallpaper colors at low blur. Window content stays sharp.

A color sample appears above the sliders. Refraction bends lines inside the sample and along its edge. Saturation changes the colors inside the glass. The outside stays unchanged for comparison. The preview uses KWin's surface profile and an approximation of blur, so the final result depends on wallpaper color and detail. The preview needs Qt Shader Tools (`qsb`) at install time and Qt Quick hardware acceleration. Without them the sliders still affect real windows.

Saturation and density remain available with optics off. The other four controls appear when the effect is available and you turn optics on.

## Rounded popup corners

Plasma and Qt draw a translucent fill after the KWin effect. At corners it covers only part of each pixel. The shader accounts for fill opacity `a`, client mask coverage `m` and antialiased arc coverage `q`. It blends glass with the background using a weight of `q·(1−a)/(1−m·a)`. The fill color correction is `(q−m)·a/(1−m·a)` times the difference between the fill and background colors. This lets refraction and the highlight fade together. At fractional scales the shader accounts for window size rounding.

The top edge of dark popups picks up the color of transmitted light. A separate white stripe there would introduce a gray cast. The dock and top panels keep their own lighting profile.

## Transparent dock and top panels

The dock and top panels share a transparent lens. In the tested implementation at 75% density, the neutral QML layer had 3.2% opacity on the dock and 4% on the top panels in both themes. These figures describe the amount of paint over the refracted image. Adaptive contrast takes the color after saturation into account to keep panels close in tone on white and black backgrounds. The top panel shadow is half as strong as the dock shadow and independent of density.

KWin refracts the background and computes one soft reflection based on lighting. Transparent panels have no extra QML gradient or second popup highlight. The local highlight under the pointer remains a separate setting. The reflection disappears at the screen edge. Turning optics off restores the standard Plasma material.

In Light, adaptive contrast separates floating panels from the wallpaper with a soft outer shadow, cut away completely inside the glass. KWin reduces reflections over very bright areas. When panels touch the screen edge, the outer shadow disappears. The shader slightly darkens exposed edges within three logical pixels. See the [wallpaper comparison](../audit/glass-review/v19-panels.png).

In Dark, adaptive contrast gently brightens dark areas behind the glass. Brightness changes gradually from the center to the rounded corners. This keeps the panel shape visible on night wallpapers with weak reflections and natural 100% saturation. See the [KWin review](../audit/glass-review/README.md).

Plasma banners using the dock mask with a radius of 24 have separate contrast protection beneath the application name and message. With adaptation off, the neutral backing remains. Other notification masks keep their own material.

## Cutefish parameters

The optical model uses the [Cutefish shader](https://github.com/cutefishos/cutefish-compositor/blob/1140e1204f21f9ba75d1221a5c87db1da2d8cf66/src/render/shaders/glass_fragment_shader.glsl), the [middle dock setting](https://github.com/cutefishos/cutefish-compositor/blob/1140e1204f21f9ba75d1221a5c87db1da2d8cf66/src/shell/dock/dock_window.cpp#L512-L580) and [FishUI menu and tooltip parameters](https://github.com/cutefishos/cutefish-compositor/blob/1140e1204f21f9ba75d1221a5c87db1da2d8cf66/src/shell/shell_data.cpp#L38-L88). See [LICENSE.cutefish](LICENSE.cutefish) for terms.

| Surface | Edge / depth | Refractive index | Profile | Offset | Blur σ | Saturation | Dispersion |
|---|---:|---:|---:|---:|---:|---:|---:|
| Transparent dock and top panels | 11 / 12.57 | 1.7 | 2.5 | 31 | 0.22 | 1.2 | 0.012 |
| Standard rounded panels and banners with the dock mask | 7.4 / 8.46 | 1.7 | 2.5 | 23 | 1.65 | 1.2 | 0 |
| Expanded Plasma widgets and Cachy | 7.88 / 9.01 | 1.7 | 2.5 | 25.92 | 2.65 | 1.2 | 0.018 |
| KRunner | 9.2 / 10.51 | 1.7 | 2.5 | 30.96 | 2.85 | 1.2 | 0.018 |
| Qt menus with the Saiko T1 mask | 7.88 / 9.01 | 1.7 | 2.5 | 19.44 | 3.1 | 1.2 | 0.018 |
| Plasma and Qt tooltips | up to 4.5 / 5.06 | 1.7 | 2.5 | 4.5 | 2.85 + 4 | 1.2 | 0 |
| Windows and dialogs | 20.3 / 23.2 | 1.7 | 2.5 | 54 | 8 | 1.2 | 0.03 |
| Firefox panels without their own blur mask | 20.3 / 23.2 | 1.7 | 2.5 | 54 | 11 | 1.2 | 0.03 |

These are nominal values at the Saiko T1 defaults. Some coefficients round to 1/256, matching Cutefish's Wayland transport. In both themes panel height limits the offset at the edge. A gentle bend through the center steepens near rounded corners. Check text legibility after Plasma or Qt applies the client fill.

### Windows and panels

Refraction shifts the already blurred background across the window, including the edge. The blur radius stays constant right up to the edge. The edge widens as refraction increases. At 0% there is no displacement.

Place Dolphin over a diagonal line in the wallpaper. Compare 0%, 65% and 100% refraction at constant blur. With full-window glass enabled, bending is visible both inside the window and around its edge. The exact center stays fixed. Turn off this mode and repeat. Refraction should now change only near the edge.

For panels and the dock, compare 0% and 90% refraction over diagonal lines. Lines bend between icons and along the edge. The center of the lens stays fixed. Text and icons keep their positions. The full-window glass switch under Windows has no effect on panels, the dock, menus or popups.

Translucent panels keep their lens when they touch a window or change SVG files. The dense backing stays off. At the default 35% blur, the transparent lens uses σ = 0.22 over wallpaper and σ = 8.05 over windows or when touching an edge. This preserves fine wallpaper details while preventing letters and icons from repeating along the edge. Zero blur disables both filters.

### Widgets and tooltips

Plasma widget popups use the dock shader for reflections. The frames in `dialogs/background.svgz` and `widgets/tooltip.svgz` retain a neutral fill, mask and outer shadow. To keep text readable, the shader accounts for KSvg fill opacity and increases widget blur to σ = 6.65 over windows or next to a panel. It omits reflections where the surfaces meet. The widget styles its own internal controls.

Standalone tooltip edge width is capped at one sixth of the shorter side and five logical pixels. The background bends smoothly across the entire tooltip. Short tooltips have less displacement for readability. Plasma gets a single soft shader highlight. For Qt Widgets, the application style already draws it.

On Wayland, a passive Qt tooltip with a Saiko T1 mask lacks the input grab used by menus and dropdowns. Test a short tooltip and a multiline tooltip over high-contrast text, then open a menu and a dropdown for comparison.

## How the effect works

The effect captures the background before KWin blur. Two Gaussian filter passes prepare the image. The shader shifts coordinates in the blurred background along a smooth curve. At rounded edges it also calculates refraction for four rays per pixel. After KWin's standard blur the shader draws the optical layer, then the compositor draws application content. Text and icons stay sharp.

The Wayland client and window decoration define the glass region. The title bar and transparent areas below it share one blur grid. The lens covers all transparent parts of the window. Highlights stay on the outer edge. Opaque areas, including the terminal background in an opaque profile, retain their appearance.

Firefox on Wayland may leave translucent GTK panels without a blur request. In that case Saiko T1 detects the page bounds from the surface's opaque region and blurs the background behind the top bar and vertical tabs on either side. The effect tracks the panel width. Firefox's own blur mask takes priority when present. Fullscreen and picture-in-picture windows are excluded.

The sampling grid aligns with physical screen pixels. For large windows the effect downsamples the background in whole blocks while keeping the corners at full resolution. Slowly move Konsole, Dolphin or Firefox over stationary high-contrast text. The background should move smoothly with the lens without flickering. Return the window to its original position and compare the pattern with the first frame.

This behavior is part of both themes' optical effect. Processing stops when you leave Saiko T1 or turn optics off. The Firefox profile and `userChrome.css` stay unchanged. Run `qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug saikot1glass firefox` to see how many browser regions are cached across windows and displays. The count can be zero if the browser theme is fully opaque or the window has yet to become visible since the effect started.

### Texture cache and filtering

The texture cache budget is 32 MiB. The effect allows direct scanout and requests no continuous repaint. Locking the screen clears the cache. A fullscreen game recognized by Saiko T1 suspends the effect. HDR uses a separate floating-point texture format and the display's reference luminance. Results on a physical HDR display remain unverified.

For partially visible windows, the filter restricts rendering when the required area, including margins for refraction and blur, is less than 75% of the texture. The grid, resolution and all samples within the visible area stay intact. Zero blur frees two intermediate textures. Disabling the effect or entering a fullscreen game clears the cache.

Run `qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.debug saikot1glass filter` to see processed and skipped pixel counts across all filter passes since plugin load. With fully visible windows, `skipped` can stay at zero. These counters cover only the Saiko T1 filter. Measure total GPU load separately.

## Installation

The Saiko T1 installer builds `saikot1glass.so` locally. Use development headers matching the installed KWin version. The source supports the KWin 6.6 and 6.8 APIs. Other requirements include KDecoration3, Qt 6 Quick, Widgets and D-Bus, KF6, libepoxy, libdrm, Wayland and Vulkan headers, a C++23 compiler, moc and pkg-config. On CachyOS, `vulkan-headers` provides the Vulkan headers. Rendering uses OpenGL. The plugin was tested with KWin 6.8.4 and Qt 6.12.1 on Wayland.

The Saiko T1 service checks the KWin version and plugin checksum. If your session predates theme installation and KWin cannot discover the effect yet, the service loads a QML extension through KWin's scripting interface. The extension temporarily adds a private directory containing a single link to `saikot1glass.so` to Qt's search paths. It removes the directory when you disable optics or leave the theme. At the next sign-in, KWin discovers the plugin normally.

If the extension failed to build, sign out and back in to Plasma. After a KWin update, rerun the installer with matching headers. Standard blur remains active until the optical effect loads. Run `qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.activeEffects` to check. On an unlocked desktop outside a fullscreen game, the list should include `blur` and `saikot1glass`.

## Visual checks

### Popups and transitions

In Light and Dark, open and close the Cachy menu, calendar, tray and a panel widget. Slow down KWin animations and inspect the last opening frame and first closing frame. Glass brightness should change smoothly. The effect follows widget window scaling and keeps the background anchored to the screen.

Switch between weather and calendar several times, including before opening finishes. Compare brightness in a blank area shared by both cards. During transitions both cards sample the same frame captured before drawing the first widget. The shader accounts for Plasma fill opacity so the overlap receives a single tint. Outside the overlap, check that the wider card's edges fade smoothly.

Over a striped background, switch between two Qt context menus in the same position, then repeat with dropdowns. Sharp stripes should stay hidden through the shared glass area. Opening a submenu should leave its parent visible. Check the first frame of a short Qt tooltip and of clock and dock tooltips.

### Dock and panel edges

Move a window across the right half of the floating dock and back, then hover over several icons. As the dock moves to the screen edge it uses one background buffer across the panel. Both halves and the lower edge of the window should update together. Once motion stops, the effect should stop requesting frames on its own.

Also close a tooltip at the right edge of the dock. When an update affects only part of the panel, Saiko T1 expands the area to the panel bounds on the current screen before drawing windows behind the glass. This refreshes the background, glass and icons in one pass. Repeat on a second monitor at another scale.

[Corner comparison at five scales](../audit/optics/index.html#edges)

Maximize and restore a window to check how panels meet the screen edges. Only the bottom facet of the dock should disappear. Top panels lose the top facet and any side facets touching screen edges. Other corners should stay smooth. Place high-contrast digits and vertical lines beneath the panel to check refraction. Character outlines should never repeat at the opposite edge. This transition was tested in both themes at five scales and on two vertically stacked virtual displays at 100% and 125%.

For rounded floating panels, the shader accounts for the fraction of each physical pixel inside the arc. At the edge it blends the material with the original background captured before KWin blur. The panel position rounds after scaling. The original background stays at full resolution even with strong blur. Rectangular panels and custom masks keep their original blur region.

A 48-logical-pixel dock has a radius of 24. A 36-pixel top panel has a radius of 18. At other heights the effect compares both profiles with the client mask. It also smooths compatible menus, tooltips, notifications and windows with a KWin radius of 12 pixels. At the lower window corners, the shader extends the Aurorae shadow beneath the curve. A magnified capture at 200% may show a faint brightness step one physical pixel wide at the join with the raster shadow.

### Previous test coverage

Separate isolated Plasma Wayland sessions covered both themes at 100%, 125%, 150%, 175% and 200%. On a 1536 × 960 workspace, checks included three panels and the dock, Dolphin, the application launcher, Control Center, the calendar, Dolphin and dock context menus, a tooltip, a notification, a file dialog and Saiko T1 settings. Each configuration also included captures of the same window with optical glass and with standard KWin blur.

The corner test covered both themes, the dock and top panel, four corners and the same five scales. In isolated KWin over a striped background at 0%, 35% and 100% blur, all 80 corners matched the background outside the transition, starting 0.85 physical pixels outward. At default blur the test was repeated with KSvg masks from both themes. The reference frame for that run included the same translucent KSvg backing with blur disabled.

For comparison, the original Cutefish fragment shader was built separately in a KWin test wrapper. At 125% scale both variants received the same filtered background texture and mask. On a striped background in both themes, the maximum difference was 1 out of 255 per RGB channel in the central 624 × 85 pixels of the dock. The ends were excluded because the Saiko T1 outline and highlight now follow the SVG arc.

### Performance before the antialiasing update

The test ran in isolated KWin Wayland with OpenGL ES 3.2 at 125% scale on a virtual 60 Hz output. Translucent surfaces with blur masks sat over a moving striped background. These included a 270 × 46 top panel, a 576 × 68 dock and a window covering two thirds of the screen width and height. The test build forced repaints.

A separate GPU timestamp run measured background capture, filtering and optical layer rendering. It recorded 289–292 frames per scene after 60 warm-up frames. These intervals excluded standard blur. OpenGL reported no errors.

A second measurement covered the entire `paintScreen` pass with GPU waits at both boundaries. Each scene alternated four intervals with standard blur and four with the effect. Each interval lasted 1.25 seconds, giving about 300 frames per state. These times include CPU and GPU work.

| Scene | GPU optics, median / p95 (ms) | Full KWin pass without optics, median (ms) | With optics, median (ms) | Rate with optics (Hz) |
|---|---:|---:|---:|---:|
| RTX 4070 Ti, 4K, panel and dock only | 0.075 / 0.237 | 0.597 | 0.854 | 59.97 |
| RTX 4070 Ti, 4K, Light with window | 0.180 / 0.473 | 0.858 | 1.696 | 59.98 |
| RTX 4070 Ti, 4K, Dark with window | 0.258 / 0.820 | 0.879 | 1.662 | 59.96 |
| Intel RPL-S, 1080p, Light with window | 1.382 / 1.529 | 2.928 | 4.570 | 59.97 |

Rates came from the test compositor's frame intervals. Physical 160 Hz output and game FPS were outside the measurements.

Both themes were tested at the extremes of four controls and with optics disabled. In a simulated fullscreen game, the capture matched the effect-off reference. After leaving the game it matched the original frame. Text contrast calculations covered 216 solid backgrounds at three density levels. All calculated combinations passed the 4.5 to 1 threshold. Results can vary with patterned wallpapers.
