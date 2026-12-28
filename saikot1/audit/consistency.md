# Saiko T1 consistency across Plasma and Qt

> Baseline before 1.4. See the [summary](README.md) for subsequent results.

December 27, 2026, 03:04–03:07. Paths are relative to the project root. We built the theme, widgets and Union CSS in an isolated copy. Qt 6 software rendering tests covered Plasma controls, QMenu, QPushButton and QLineEdit at 100%, 125%, 150% and 200%. This pass excluded live Dolphin windows and compositor effects.

## 1. Hover hides keyboard focus

The straight part of the top border on a standard Plasma button had the same values at all four scales.

| State | Idle | Hover | Focus | Focus + hover | Focus + checked |
| --- | --- | --- | --- | --- | --- |
| Color | `#383838` | `#505050` | `#828282` | `#505050` | `#505050` |

![Plasma button states at 125%](evidence/states-1.25.png)

The columns follow the table. Compare columns three and four for standard buttons above and flat buttons below.

In `/usr/lib/qt6/qml/org/kde/plasma/components/private/RaisedButtonBackground.qml`, hover and pressed layers follow the focus layer. In `saikot1/controls/__init__.py` their opaque outlines cover the focus border when the pointer moves. Flat buttons retain the indicator.

Use SVG margins to move the focus outline outside the main border. Add focus with hover and focus with selection to `saikot1/controls/check.py`. The original `preview.qml` shows individual states.

## 2. Monitoring and extra widgets use a separate palette

`widgets/shared/Frame.qml` uses a background from `#eb202326` to `#f016181b` with accent `#79dcd2`. The same turquoise appears in `widgets/shared/Action.qml` and `Meter.qml`. We confirmed that `org.saiko.temps/contents/ui/main.qml` uses `#79dcd2` for the separator dot and `#1679dcd2` for the expanded button. They ignore wallpaper changes. The clock dot in `paneltype.qml.in` already uses `palette.link`.

Use the palette accent for charts and icons, translucent white for selection, and neutral colors at both gradient stops. Preserve warning colors.

## 3. Union and Plasma buttons differ in shape and selection

`saikot1/templates/dolphin.css.in` applies radius 8 to fields. Union buttons inherit 5 from `/usr/share/union/styles/breeze/contents/css/variables.css`. Plasma buttons use 8. Checked borders are `#4a4a4a` in Union and `#505050` in Plasma. Both use `#383838` at rest and `#828282` for focused fields.

Use `radius.field` for standard Union buttons and define `button:checked` explicitly. Test flat toolbar buttons separately. When the plugin is present, `saikot1/install.py` configures Union for Dolphin and Plasma. Other Qt applications keep Breeze.

## 4. Dividers use different pixel grids

`saikot1/templates/PopupStyle.qml.in` draws a one-physical-pixel Kickoff line at 10.5% opacity. `saikot1/templates/menus.css.in` uses one logical pixel at 8.5% for QMenu. The background gray level was 25.

| Scale | 100% | 125% | 150% | 200% |
| --- | ---: | ---: | ---: | ---: |
| QMenu gray levels | 45 | 30 and 45 | 35 and 45 | 45 and 45 |

Rasterization spreads a fractional line over neighboring rows. Use `alpha.divider` in both templates to match contrast. Align physical and logical units separately for matching thickness. Menu backgrounds `#191919`, highlights `#2d2d2d` and disabled text `#b5b5b5` were stable at all scales.

## 5. Spacing, fonts and reproducibility

The top panels and dock have radii of 18 and 24 at heights of 36 and 48. In `saikot1/templates/panel-background.svg.in`, left and right dock margins of 5 and 1 compensate for Plasma geometry. Check the center-to-edge distance of the first and last icons after changing dock contents.

Clock and weather use Noto Sans 9 from `saikot1/tokens.json`. Sensors hardcode the same values and a gap of 16 in QML. Generate shared constants in `widgets/shared` to keep these in sync.

The first rebuild lost the graphs because of an old `saikot1/templates/temps.qml.in`. We disabled generation for that widget and added `widgets/shared` to the package. A fresh rebuild preserved QML, SVG, CSS and palette files. Add a regression test that rebuilds an extracted archive.
