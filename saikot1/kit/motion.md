# Saiko T1 motion

Both themes use the same timing. The table assumes a system animation multiplier of 1. Where two times appear, the first is for showing the component and the second for hiding it.

| Action | Motion | Duration |
|---|---|---:|
| Open or close a window | [Saiko T1 Scale](../motion/saikot1scale/contents/code/main.js) scales from 96% to 100% with OutCubic and from 100% to 98% with InOutSine | 210 / 140 ms |
| Minimize a window | Shrink to 12% toward the dock icon, preserving the aspect ratio with InOutSine easing | 185 ms |
| Restore a window from the dock | Scale from 12% to 100%, slowing down with OutQuad | 210 ms |
| Click Cachy | Reveal the menu from the bottom edge | 140 / 95 ms |
| Open the tray, weather, calendar, player or another panel widget | Fade in and scale from 97.5% to 100%. The edge next to the panel stays fixed. | 140 / 95 ms |
| Hover over a transparent panel or dock | The highlight follows the pointer. Brightness changes with OutCubic easing. | 125 / 205 ms |
| Hover over a footer button | Highlight with OutCubic easing | Up to 80 ms |
| Maximize a window or enter full screen | Maximize and Fullscreen | 250 ms |
| Switch virtual desktops | The effect selected in KDE. Slide timing depends on the gesture and spring speed. | Variable |
| Show other system surfaces with KDE’s standard slide effect outside Saiko T1 widgets | Sliding Popups | 200 ms |
| Open a context menu, drop-down list or tooltip | Fade in linearly and close with InOutSine | 150 / 100 ms |
| Show a notification | Sliding Notifications | About 400 ms in the test |

## Interrupting or disabling animations

When Cachy or a widget opens, Saiko T1 Glass blurs the background from the first frame. The scale, text, tint and highlights ease in over 140 ms.

In windows and dialogs, blur and refraction follow content opacity. Saiko T1 Glass updates the background every frame and accounts for the application’s own fill. In open widgets and menus, blur stays behind the text and fades out over the last 16% of opacity. In both cases the outline follows the scale through the final frame, even if the application has already destroyed the Wayland surface.

Closing a window while it opens reverses the animation from its current position and opacity. Clicking the dock icon again can also reverse a minimize animation in progress. Once an animation finishes, the next one uses its own easing curve.

Only one window scaling effect runs at a time. If KWin cannot load Saiko T1 Scale, the built-in Scale effect remains active. Switching away from the theme restores the previous effect. If KDE’s animation multiplier is zero, applying the theme or switching palettes preserves that setting.

## Frame-by-frame checks

The test used virtual KWin with a 1920 × 1080 display at 60 Hz and 125% Plasma scale. Distances below are in logical pixels. Plasma supplied the icon and panel coordinates.

**Dock.** When restoring a 760 × 586.4 Dolphin window, switching from OutCubic to OutQuad reduced the top edge’s first step from 123.92 to 85.84 pixels. The duration stayed the same. Rapid clicks reversed the window from its current position. Across visible frames, the minimum gap above the dock was 10.4 pixels while minimizing and 20.2 while restoring. The calculated gap at full transparency was 10 pixels.

**Tray and Cachy.** Both surfaces open from 97.5% to 100% with OutCubic and close with InOutSine. Across 25 tray measurements, the top edge stayed at `y = 52`. Previously it moved by up to 144 pixels, clipping the heading. Across 22 menu measurements, the bottom edge stayed at `y = 796.4` with less than 0.01 pixels of deviation.

| Tray with the slide effect | Tray anchored to the panel |
|---|---|
| ![The top of the tray and its heading are clipped](../audit/motion/tray-slide.png) | ![The heading and both buttons are visible as the tray opens](../audit/motion/tray-reveal.png) |

## Scope and fallback behavior

The [minimize effect](../motion/saikot1minimize/contents/code/main.js) constrains the thumbnail position near the ends of the panel. If the icon coordinates are unavailable or the window already extends past the edge of the dock, the window fades in place while shrinking to 96% and returns with OutCubic.

[PopupStyle](../templates/PopupStyle.qml.in) handles Cachy and the top system tray. [PanelPopupMotion](../../org.saiko.paneltype/contents/ui/PanelPopupMotion.qml) applies the same [reveal effect](../motion/saikot1launcher/contents/code/main.js) to standard widget popups on Saiko T1 panels. The panel’s location on the current monitor determines which edge stays fixed until the popup closes. Clicking again quickly reverses the animation in progress. Tooltips fade out without scaling. Notifications keep their own effect.

The `motion` group in the [Dark](../tokens.json) and [Light](../light/tokens.json) themes sets window and menu timings. The [panel highlight](../templates/PanelLight.qml.in) follows Kirigami’s animation speed. The frame rate on a physical display depends on the hardware. Run the standalone tests from the project root with `python3 -B -m unittest saikot1.motion.test_motion`.
