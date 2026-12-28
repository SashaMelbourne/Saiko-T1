# Controls

![Button and field states, checkboxes, switches and scrolling](examples/controls.png)

**Give one action priority.** In this example, Export has a filled background and Cancel is a flat button. Name each action for its result. Checkboxes determine what to include in the export. Switches apply a setting immediately. This adapts the Apple Human Interface Guidelines on [buttons](https://developer.apple.com/design/human-interface-guidelines/buttons), [toggles](https://developer.apple.com/design/human-interface-guidelines/toggles) and [focus and selection](https://developer.apple.com/design/human-interface-guidelines/focus-and-selection) to Plasma. The measurements below are specific to Saiko T1.

## Geometry and states

The sample buttons and fields measure 168 × 36 logical pixels. Leave 8 pixels between examples and 16 between rows. Labels use Inter at 14 px. Buttons, fields, group frames and row highlights have an 8-pixel corner radius. Menus and tooltips use a radius of 14 and large popups use 16. The outline is 1 logical pixel wide. Colors come from the [palette](../tokens.json).

| State | Border | Appearance and behavior |
|---|---|---|
| Idle | `#383838` | Light button background and darkened field |
| Hovered | `#505050` | Flat buttons use a white fill at 8.5% opacity |
| Pressed or selected | `#505050` | Flat buttons use a white fill at 13.5% opacity |
| Keyboard focus | `#828282` | Focus stays visible on hover and selection. On flat buttons, the ring sits outside the button. |
| Disabled | Muted | Plasma applies its standard opacity reduction. The control ignores input. |

**Exceptions.** The 16 × 16 checkbox keeps an outer radius of 8 when checked. The stroke centerline sits half a pixel inside the edge. A flat button’s focus ring extends 1 pixel beyond the button, so its outer corner radius increases by 1 as well. A switch changes both the track color and the thumb position. The `#f3f3f3` thumb has a contrast ratio of 4.27 to 1 against the default active track and 12.07 to 1 against the inactive track. The active track color changes with the wallpaper.

[Plasma frames](../controls/__init__.py) · [Checkbox and switch](../render_frames.py) · [Union buttons](../templates/dolphin.css.in) · [Menus](../templates/menus.css.in) · [Kickoff dividers](../templates/PopupStyle.qml.in)

## Verification

Run `python3 -B saikot1/kit/native-controls/render.py` from the project root. It renders the [QML example](native-controls/page.qml) in an isolated profile at 125% scale and saves a 1120 × 710 PNG. The example uses native Plasma layers to show the states side by side. For the disabled switch in the off position, it skips an intermediate software rendering layer that would clip the edge of the thumb.

After building the theme, run the [control tests](../controls/check.py) with `python3 -B saikot1/controls/check.py`. They check [all four corners in each state](../controls/radii.qml), borders, selection with focus and eight divider positions at 100%, 125%, 150% and 200% scale. The Union check requires the Union style, Qt6Widgets, a C++ compiler and pkg-config.
