# Saiko T1 windows and menus

![Dolphin window on a bright wallpaper](examples/dolphin-sunset.png)

This screenshot shows Dolphin 26.12 in a separate KWin Wayland session at 125% scale. Compare [the same view on a dark wallpaper](examples/dolphin.png) and the [test layout with the default Breeze decoration](examples/window.png). All examples use test data.

## Surfaces and navigation

The top of the window holds folder navigation, view controls and search. The sidebar keeps frequently used locations in a fixed position. This leaves more space for the open folder and keeps the current location visible during a search. The layout follows Apple’s guidance on [toolbars](https://developer.apple.com/design/human-interface-guidelines/toolbars) and [sidebars](https://developer.apple.com/design/human-interface-guidelines/sidebars).

| Component | Saiko T1 specification |
| --- | --- |
| Title bar and toolbar | Both use `#202020` at 68% opacity. KDE controls the button order and title font. Buttons measure 30 × 30 with a 24 × 24 hover background and 6 pixels of clearance from each outer edge. On maximized windows, the screen edge remains clickable. |
| KWin decoration | Aurorae v2 and the [corner rounding module](../windows/corners/README.md) give floating windows and dialogs a radius of 12. Without the module, only the top corners are rounded. KWin determines the shape of tiled and full-screen windows. The shadow sits outside the frame. |
| Content and sidebar | The Places panel starts at 220 px wide. Allow 12 pixels of horizontal padding, 8 vertically and a minimum row pitch of 36. The file grid adds `#1B1B1B` at 42% opacity over the glass. The scrollbar thumb is 6 pixels thick, with a white fill at 22% opacity that rises to 40% on hover. |
| Field and focus | The location field darkens the background by 21%. Its radius is 8 and the border is 1 pixel wide. On glass, the white border uses 10.5% opacity at rest, 21% on hover and 44% on focus. |
| Highlight | The white overlay has a radius of 8 and uses 8.5% opacity on hover and 13.5% on selection. Applications that use only the KDE palette show an opaque `#363636` selection. |

The current folder stays selected when search takes focus. Keyboard focus shows which control will receive the next command. [Apple HIG · Focus and selection](https://developer.apple.com/design/human-interface-guidelines/focus-and-selection/).

For opaque thumbnails, Dolphin [chooses the frame](https://github.com/KDE/dolphin/blob/v26.12.0/src/kitemviews/kfileitemmodelrolesupdater.cpp#L1041-L1083) and [adds a black shadow](https://github.com/KDE/dolphin/blob/v26.12.0/src/kitemviews/private/kpixmapmodifier.cpp#L220-L255). The theme leaves generated previews intact.

## Plasma widget settings

[Dark theme](examples/widget-settings.png) · [Light theme](examples/widget-light.png) · [Open drop-down list](examples/widget-dropdown.png)

These screenshots were captured in KWin Wayland at 125% scale. The navigation area, form and window background share a single surface, `#202020` at 68% opacity in Dark and `#F5F5F5` at 72% in Light. The same glass shows through behind thumbnails. Buttons over images have a contrasting background. Labels, icons and images keep their original opacity.

Buttons and combo boxes have a minimum height of 32 px and an 8 px corner radius. Buttons have 10 px of padding on either side. Combo boxes reserve a separate area for the arrow. A button’s fill is more prominent than a field’s. On hover, the fill intensifies first. Keyboard navigation retains a distinct focus ring.

A menu embedded in a window must cover text in the same scene. KWin blurs only the content behind the window. The menu background uses 98.5% opacity and a 14 px radius. Menu items use an 8 px radius. The selection color follows the light or dark palette.

## System Settings and file dialogs

[Display configuration](examples/display-dark.png) · [Light variant](examples/display-light.png) · [Fonts](examples/fonts-dark.png) · [File dialog](examples/open-light.png) · [Checks for all six areas](../audit/glass.md)

The form, navigation area and monitor diagram share one background. KDE can reapply system colors when the page changes. The style checks which backgrounds changed and restores the glass while preserving masks, illustrations and labels. In a file dialog, empty areas of the table and panels reveal a single surface.

Spacing separates groups in the Open and Save dialogs. Toolbar icons measure up to 18 px and the selected tool’s background up to 30 px. The zoom slider has a 3 px track and a round thumb. KDE controls the click target size. In Places, icons default to 20 px and rows are at least 36 px high. Numeric table cells have 12 px of right padding. Selection spans the entire row.

Check normal text against a background at the opposite end of the brightness range. Aim for a contrast ratio of at least 4.5 to 1. In a dark window, row highlights use a neutral gray with limited brightness. Section headings keep fully opaque text. Muted text indicates disabled actions.

## Context menu

![Folder context menu with Open in New Tab highlighted](examples/menu.png)

Commands apply to the selected folder. Put Open at the top, group operations on the folder together and place Properties at the bottom. Arrow keys move the highlight and Esc closes the menu. Keep common actions accessible through the application’s regular commands. [Apple HIG · Context menus](https://developer.apple.com/design/human-interface-guidelines/context-menus).

Union uses `#191919` at 79% opacity with a corner radius of 14 and 6 pixels of padding. The CSS specifies an item height of 28, padding of 5 and a gap of 6 between elements. The width accounts for both labels and keyboard shortcuts. Standard Qt Widgets menus with Breeze also use 79% opacity, with different geometry and spacing.

Corner radii are in logical pixels. In Union, fields, standalone buttons, rows and tiles use a radius of 8. Menus and tooltips use 14, while standalone popups and embedded dialogs use 16. Tables and segmented buttons keep straight joins. Switches and sliders retain their own geometry. The Breeze window decoration determines the outer frame radius.

## Tooltips

Tooltips use `#282828` at 75% opacity in Dark and `#FBFBFB` at 82% in Light. For standalone Qt Widgets tooltip windows with Union, blur follows the 14 px corner radius. Applications with custom tooltips can choose different sizes and backgrounds.

## Installation and scope

- The Saiko T1 Dark or Light global theme sets the window decoration and Qt style through KDE’s global settings. KDE windows need no separate launchers or application-specific settings. Running applications may pick up the style on their next launch. Konsole retains its own workspace transparency and blur.
- A built-in file dialog uses the application’s style. Portal dialogs depend on the `xdg-desktop-portal-kde` process, so the change may first appear at the next login.
- In compatible Breeze GTK 3 and 4 profiles, the Saiko T1 section in `gtk.css` updates links, menus and switches. Rollback removes only that section. Firefox, Electron and applications with client-side decorations can have their own appearance.
- The [theme guide](../../SAIKO-T1.md) covers installation and rollback. See [tokens.json](../tokens.json) for the source colors, opacity values and dimensions.

## Verification

To reproduce the Qt test layouts and menus, run these commands from the project root on Plasma 6.8 with Qt 6, Union, KDecoration3, `g++`, `pkg-config` and the Qt Widgets and Qt Test libraries. Both commands use temporary settings.

```sh
python3 -B saikot1/windows/check.py
python3 -B saikot1/kit/native-windows/render.py
```

The first check covers settings preservation and GTK restoration. The second verifies that all 12 tiles fit in the viewport, navigation moves right and back, Ctrl+F focuses search without losing the selection, the next menu item highlights, and Esc closes the menu.
