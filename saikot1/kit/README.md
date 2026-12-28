# Saiko T1 · UI kit for Plasma 6

[Open the UI kit](../../Saiko-T1-UI-Kit.html) · [Tokens](../tokens.json) · [Design checks](design-qa.md) · [Theme coverage](../audit/README.md)

The interactive guide has 11 sections. Try the Dark and Light palettes on the desktop, inspect the color swatches or export the design tokens. You can change the wallpaper, test button states, minimize a window to the dock and see how scaling affects dimensions. The guide runs locally. Its controls affect only the page.

## Designing a new component

1. **Define its role.** A window holds the workspace. A panel groups frequent actions. A temporary menu opens where the user invoked it. Preserve system commands, keyboard shortcuts and gesture directions. These conventions follow the desktop window and pointer guidance in [Apple HIG · macOS](https://developer.apple.com/design/human-interface-guidelines/designing-for-macos/).
2. **Choose one material.** Use a more opaque background for content that takes longer to read. Combine the title and toolbar into one surface. A blurred surface needs only one outer shadow and a gradual highlight at the top. The wallpaper supplies the color behind the glass. [Apple HIG · Materials](https://developer.apple.com/design/human-interface-guidelines/materials)
3. **Group commands.** Start with spacing. Add a thin divider if needed. Use one column of icons in an action menu. Keep the familiar command order and show the keyboard shortcuts. [Apple HIG · Menus](https://developer.apple.com/design/human-interface-guidelines/menus/)
4. **Match icons to text.** At the target scale, compare a straight stroke in the icon with a vertical stem in the text. Align the icon by its optical center, accounting for any offset from the geometric center of the SVG. A small icon can have a large click target. Saiko T1 uses its own symbols. [Apple HIG · SF Symbols](https://developer.apple.com/design/human-interface-guidelines/sf-symbols/)
5. **Show state changes.** Selection persists when the pointer leaves. Keyboard focus stays visible during navigation. A window minimizes to a point above its dock icon. The lower edge of the Cachy menu stays fixed. Test with animations disabled too. [Apple HIG · Motion](https://developer.apple.com/design/human-interface-guidelines/motion/)

## Saiko T1 defaults

Dimensions are in KDE logical pixels and type sizes are in points. Opacity values apply before the layer is composited over the wallpaper. These values are specific to this theme.

| Area | Specification |
|---|---|
| Window | The workspace uses `#1b1b1b`. The [Aurorae v2 decoration](../windows/decoration.py) uses `#202020` at 68% opacity for the title bar. The [Saiko T1 Dark style](../windows/widgets/style.cpp) uses the same values for Dolphin’s toolbar and sidebar. The file grid adds a layer at 42% opacity over the glass. |
| Shell | The dock and top panels use `#282828` at 41.5% and 46% opacity respectively. Plasma popups use `#191919` at 76%, tooltips `#282828` at 75%. Breeze uses 79% for Qt menus. |
| Light shell | The dock and top panels use `#fafafa` at 61% and 64% opacity respectively. Over bright areas of the wallpaper, opacity drops to 48% for the dock and 32% for the top panels. Text uses `#202020` and captions use `#404040`. See the [dock samples](../audit/polish/system/README.md) and [contrast checks](../audit/controls/README.md). |
| Glass | KWin blur strength is 8. Saturation adjusts automatically from 18% to 100% in Dark and from 46% to 100% in Light. [Highlights](../popups/glass.py) stay inside the mask and fade over 5 pixels. [Compare two backgrounds](design-qa.md#glass-in-kwin). |
| Corner radii | Dock 24, panel 18, popup 16, menu and tooltip 14, floating window 12, list item and field 8. Without the additional KWin effect, only the top window corners are rounded. |
| Color | Primary text uses `#f3f3f3` and secondary text uses `#c8c8c8`. Small markers and links use the wallpaper accent, with `#64dbce` as the fallback. Warning and error colors retain their meaning when the wallpaper changes. |
| Highlight | One white layer over the background at 8.5% opacity on hover, 13.5% when selected, 17.5% when selected and hovered, and 21% when pressed. The button size stays constant. |
| Lines | Use one divider per boundary. On glass, use white at 10.5% opacity. In Kirigami settings, a contrast of 0.09 produces `#333333` on `#202020`. The subtle divider uses `#292929`. A 1-pixel field border changes from `#383838` at rest to `#505050` on hover and `#828282` on focus. |
| Text | Inter Medium 500. Use Noto Sans Medium with tabular digits for readings. Reserve space for the widest value. |
| System tray | Icon size 22, gap 9, label size at least 11 pt, cell size at least 50. |
| Cachy footer | Icon size 19, gap 5, label size at least 10 pt. Allow 13 pixels of padding on each side inside a tab highlight and 7 for commands. Leave 4 pixels between commands. |
| Motion | At an animation multiplier of 1, highlights take 80 ms. The Cachy menu and widgets open in 140 ms and close in 95 ms. Context menus and tooltips close in 100 ms. Windows open in 210 ms, close in 140 ms, minimize in 185 ms and restore in 210 ms. |

## Components

- [Shell](shell.md) covers the dock, panels, launcher, system tray, widgets and tooltips.
- [Windows](windows.md) covers the title bar, sidebar, menus, list rows and the scope of Qt and GTK support.
- [Controls](controls.md) covers fields, buttons, checkboxes, switches and scrollbars.
- [Motion](motion.md) covers KWin effects, timing, measurements and rollback.

## Updating the kit

Edit the [tokens](../tokens.json) and [templates](../templates) in the source tree. Run these commands from the project root to build the theme and standalone guide. The build leaves the current session’s settings intact.

```sh
python3 -B saikot1/build.py
python3 -B saikot1/kit/build.py
```

To refresh the native examples, run `python3 -B saikot1/kit/native-controls/render.py`, `python3 -B saikot1/kit/native-windows/render.py` and `bash saikot1/kit/native-shell/render.sh` on a system with Plasma 6 and Qt 6 before the second build command. The sample wallpapers come from CachyOS Wallpapers. [License](examples/CachyOS-Wallpapers-LICENSE.txt).
