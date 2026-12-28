# Plasma shell

![Audio output menu, volume slider, tooltip, dock and top panels](examples/shell.png)

A widget’s heading, list and buttons share a single surface with one shadow and one blur mask. The neutral background lets the wallpaper color show through. KWin uses `BlurStrength=8`. Blur saturation varies with the wallpaper’s color intensity, from 18% to 100% in Dark and from 46% to 100% in Light. [Compare light and dark wallpapers](design-qa.md#glass-in-kwin).

## Panel edges

[KWin screenshots in both palettes](../audit/panels/README.md) show the idle and hover states. Plasma handles the shape, blur and input. [PanelLight](../templates/PanelLight.qml.in) draws two soft arcs over the background and adds a local highlight under the pointer. When the [panel touches the screen edge](../audit/polish/attachment/README.md), the highlight and shading follow the size and visible edges of the Plasma background. The outer shadow leaves the inside of the bottom edge clear. The hover highlight fades in over 125 ms and out over 205 ms, adjusted for the system animation speed.

The [glass opacity module](../panel_material.py) samples wallpaper brightness near the edges of the primary display. Each panel’s position and alignment determine the sample area. Light reduces background opacity over bright areas. Dark increases it where light text sits over a bright background.

## Widgets

The [Plasma gallery](../audit/widgets/samples.md) pairs examples from both palettes. The accent draws attention to an action or a reading. The clock uses it for the second hand. Timer digits have equal widths. The active calendar tab matches the row’s corner radius and keeps its rounded corners when stretched. Notes keep the chosen paper color. A transparent note on a panel uses the panel surface.

For plasmoids that draw their own content, the source controls chart colors, album art and web page content. Custom widget colors are preserved. [Test method and limitations](../audit/widgets/README.md).

## Dimensions and spacing

Dimensions are in logical pixels, font sizes in points and fill values in percent opacity.

| Component | Dimensions | Appearance |
|---|---|---|
| Top panel | Height 36, radius 18 | `#282828` at 46% with a soft highlight along the top |
| Dock | Height 48, radius 24 | `#282828` at 41.5%. A dot at the top marks a running app, or an 8 × 3 bar marks the active app. A separate 2-pixel progress bar sits at the bottom. |
| Widget menu | Radius 16, padding 10 | `#191919` at 76%. The `solid` and `opaque` variants use 100% opacity. |
| Standalone tooltip | Radius 14, frame margins 4 | `#282828` at 75% in Dark and `#fbfbfb` at 82% in Light |
| Built-in Plasma lists, menus and tooltips | Radius 14, frame margins 4 | Both `solid` and `opaque` fully hide any text underneath. The `solid` variant retains the outer shadow and highlight. |
| Hidden tray icons | Minimum cell size 50, icon 22, gap to label 9 | Inter Medium at 11 pt or larger. The grid grows with the row count and scrolls after seven rows. |
| Application menu footer | Icons 19, gap 5, highlight height up to 32, radius 8 | Inter Medium at 10 pt or larger. Allow 13 pixels of padding on each side of a tab and 7 for actions. Leave 4 pixels between actions. |
| System bar | Thickness 6, radius 3 | Wallpaper accent for the filled portion, white at 13% for the remaining track |
| Monitor bar | Height 5 | Accent over a white track at 12%. Values are clamped to 0–100%. |

The clock uses Noto Sans Medium at 9 pt. The system monitor uses Inter Medium at a single size on a shared baseline for the CPU and GPU labels, temperatures and °C units. It converts 8.5 pt to pixels using the screen density, with a minimum of 12 logical pixels. Values are centered in fields three digits wide. When a temperature changes from 99 to 100 °C, the labels, separator and units stay in place.

The keyboard layout code on the right panel uses the current theme’s text color without a separate background. In a 36-pixel row, a standard icon has a 28 × 26 highlight with 5 pixels above and below. Near the ends of the panel, highlight width depends on the distance to the edge.

[Game Mode](../audit/polish/gaming/README.md) resumes after a Plasma restart within the same session. Its active highlight appears once all three requests succeed. It stays off after manual deactivation or a new login. Temporary CPU weights apply until Game Mode ends. Only manual activation can trigger a password prompt for the optional GPU profile. The tooltip shows the core clock offset once the driver confirms it.

Leave a gap between the mini player and the next panel. As space shrinks, hide the label first, then the controls. At widths of 58–88, keep the cover art and button. At 28–57, show only the cover art. Below that, hide the widget and remove it from the Tab order. [Player checks](../audit/polish/player/README.md).

## Tooltips and popups

[CompactTip](../templates/CompactTip.qml.in) limits text width to 264 pixels. Allow up to two lines for the heading and three for the description, separated by 2 pixels. Add 6 pixels at the sides and 3 at the top and bottom to the frame margins. This leaves 10 pixels horizontally and 7 vertically between the edge and the text. Inter starts at 9 pt. Long text wraps and ends with an ellipsis.

Leave 10 logical pixels between a tooltip and the glass edge of a panel or dock. At screen corners, leave another 10 pixels to the side of the screen. An open widget card uses a separate 8-pixel gap. Show one tooltip per button. In the player, the track and action share a single tooltip window as the pointer moves from the title to a playback button. Give the button an accessible name even when its tooltip is hidden.

The [top panel highlight](../templates/PanelHighlight.qml.in) is 26 px high. Use the same radius at both ends, including the end next to the dot. At the panel edge, the glass and highlight arcs share a center. Subtract the vertical inset from the outer radius and use the same inset at the side. On a 36 px panel, the glass radius is 18 px and the highlight radius is 13 px. This leaves a 5 px gap along the entire arc. [Compare panel ends](../audit/polish/insets/edges.png).

The monitor has 8 px of padding on each side plus clearance for the outer arc. The full player leaves 7 px before the cover art. Keep the click target and keyboard focus intact. The highlight stays visible while the card is open.

Center the 3 px [separator](../templates/PanelCenter.qml.in) in the visible gap between the reading and the clock. Account for unused space in the text fields and the side bearings of the outermost characters. Leave 3 px between each side of the dot and the highlight. Hide the dot when no temperature is available. [Compare both themes](../audit/polish/insets/README.md).

[PanelTips](../templates/PanelTips.qml.in) replaces only standard text tooltips on panels and in the tray. Clipboard content appears as plain text. Window previews, the calendar and custom widget tooltips keep their native layout and controls.

The default Cachy menu starts at 636 × 470 with a target content area of 590 × 454. At larger font sizes, reserve space for search and actions. Limit the width to the available screen space. If the default height will not fit, size a new menu to the space between panels. A 960 × 540 screen leaves 8 px to each glass edge. A user-defined size takes priority. If the actions do not fit, keep Plasma’s standard grouping. [Sizing checks](../audit/polish/consistency/README.md).

[Highlights](../popups/glass.py) stay inside the mask and fade over 5 pixels. The bottom edge stays fixed as the menu [opens and closes](motion.md).

The desktop widget background and blur mask have a radius of 16. The built-in shadow needs an 8-pixel margin. A frame with this shadow must measure at least 48 × 48 to prevent KSvg from clipping the corners. Virtual desktop thumbnails use a radius of 4 so their corners fit even at 12 × 9.

## States

Use white highlights in Dark and black in Light. Adjust opacity by state. List rows use 8.5% on hover and 13.5% when selected. A selected tab uses 17.5% on hover and a pressed footer button uses 21%. The transition takes 80 ms. Disabled buttons hide the highlight. Plasma draws keyboard focus. A hovered or selected menu category has a highlight spanning the column with 12 px insets on both sides. The entire row is clickable.

Use the accent for short indicators, bar fills and event dots without their own color. Turquoise #64dbce is the fallback and demo color. Critical alerts keep their own color.

The [notification banner](../../org.saiko.paneltype/contents/ui/PanelBanner.qml) places a 40 × 40 px icon on the left. The application name, heading and body share one column. Plasma’s timer runs without a visible bar. A close button appears on hover. Right-clicking the icon or heading opens the settings menu when available. Repeating an identical notification without actions updates the counter and timer in place. The glass uses the 24 px corners from the south section of the dock background. Only this surface disables Plasma’s native shadow. KWin moves the mask with the card as it slides in. Height including padding is rounded to the window scale. Tasks with progress indicators and windows with an unrecognized structure keep the standard Plasma card.

## Verification

- On Plasma 6.8.4 and Qt 6.12.1, `saikot1/tst_footer.qml` passed at 100%, 125%, 150% and 200% scale. It covered both sides of each of the six buttons, pointer exit and tab switching.
- A separate copy of the test covered presses, disabled buttons and keyboard focus at 125%. The `saikot1/check_dock.qml` test also passed at 125%. For a task 60 physical pixels wide, progress values of 0%, 50% and 100% produced visible indicators 0, 28 and 58 physical pixels wide.
- In the sample on #191919, the empty track rendered as #373737 and the active bar as #64dbce. The contrast ratio of 7.12 to 1 applies to that accent. Check contrast again when the wallpaper changes color.

The [sample source](native-shell/Shell.qml) combines KSvg frames, ProgressBar, CompactTip and local icons with sample data. Offscreen rendering omits KWin blur. To regenerate the sample, run `bash saikot1/kit/native-shell/render.sh` from the project root.
