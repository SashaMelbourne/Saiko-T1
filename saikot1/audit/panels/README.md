# Panels and dock

These Plasma 6 captures use a virtual 3840 × 2160 KWin display at 200% scale. Each crop preserves the original physical pixels. The test profile had the same applications pinned to the dock throughout.

## First Stroke

![Dock with light icons and a graphite Cachy logo](dock-light.png)
![Pointer over Konsole](dock-hover.png)
![Dock with dark icons and a teal Cachy logo](dock-dark.png)

The top and bottom edges reflect light from opposite directions. On hover, the brightest part of the highlight follows the pointer. The shadow stays outside the dock. KWin blurs the wallpaper. Highlights and shadows ignore clicks. No repaint timer runs while idle.

## Scarlet Wind · Gust

![Light dock with a warm red accent](gust-light.png)
![Dark dock with a red accent](gust-dark.png)

Both palettes sample the accent from a local frame supplied by this wallpaper plugin. The system selected `#92282A` for the Light indicator and `#FF787E` for Dark. Icon highlights and regular text use different brightness limits. The neutral base, application branding and system warning colors stay intact.

## Checks

- In Light, the wallpaper showed through the dock in bright and dark areas of all six scenes. In Dark, bright backgrounds dimmed automatically. The calculation uses panel positions from Plasma settings and one image across monitors.
- `test_material.py` checks 360 hues at six saturation levels, 216 uniform backgrounds per palette and independent behavior of the top and bottom regions. These are color calculations. The [KWin label check](../controls/README.md) measured rendered pixels.
- At 125% and 200%, checks covered dock hover, switching between Light and Dark and highlighting the active application. Switching back to Breeze kept all seven original widgets in the stock layout. A separate panel with a preinstalled helper recovered its original setting.
- Disabling KWin compositing effects or choosing an opaque panel may remove actual blur. Plasma keeps standard KSvg rendering for unknown layouts.
