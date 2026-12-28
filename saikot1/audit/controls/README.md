# Text contrast in Plasma

At 125%, 150% and 200% scale, all tested labels on enabled controls exceeded a contrast ratio of 4.5 to 1. **Disabled combo boxes** still had the lowest text contrast.

## Before and after at 125% scale

Both columns use the same SVG files. The left column shows the previous palette and the right column shows the updated palette.

In Dark on a white background, the “Device description” placeholder improved from 1.33∶1 to 4.93∶1. Secondary text improved from 3.87∶1 to 4.74∶1.

![Dark theme on white, previous palette on the left and updated palette on the right](dark.png)

In Light on a black background, the same placeholder improved from 1.40∶1 to 4.87∶1. Disabled button text improved from 1.19∶1 to 3.64∶1.

![Light theme on black, previous palette on the left and updated palette on the right](light.png)

## Minimum contrast after the change

Each value is a ratio to 1. The minimum for each row was the same at all three scales to two decimal places.

| Label | Dark | Light |
|---|---:|---:|
| Primary text | 7.15 | 8.58 |
| Secondary text | 4.74 | 5.46 |
| Single-line field placeholder | 6.39 | 6.46 |
| Multiline field placeholder | 4.93 | 4.87 |
| Selected button with focus and hover | 4.66 | 6.54 |
| Disabled checkbox, radio button and switch labels | 5.41 | 6.46 |
| Disabled button | 3.56 | 3.64 |
| Disabled text field | 3.49 | 2.94 |
| Disabled spin box | 3.06 | 2.43 |
| Disabled combo box | 1.69 | 1.55 |

**Plasma limitation.** When disabled, the standard `TextField.qml`, `SpinBox.qml` and `ComboBox.qml` components reduce opacity to 60%, 50% and 30% respectively. The SVG has no control over this multiplier. Repeat essential information in a nearby label at normal opacity.

## Method

The [label](../../controls/labels.qml) and [button state](../../controls/interactions.qml) tests ran on native Plasma components with the `dialogs/background` surface in a separate KWin Wayland session. Rendering used OpenGL via llvmpipe. Qt scaling was set with `QT_SCALE_FACTOR`. For each palette, the tests compared black and white backgrounds and kept the lower contrast result.

Measurements excluded icons and borders. The most common shade in the text area represented the background. The brightest pixel in Dark and the darkest pixel in Light represented the text. The [test](../../controls/check.py) computes contrast from relative sRGB luminance. Run `python3 -B saikot1/controls/check.py` to repeat the measurements offscreen with Qt’s software renderer. Results may differ slightly on translucent components.
