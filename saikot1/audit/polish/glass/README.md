# Saiko T1 glass, dock and windows

The screenshots come from isolated KWin Wayland and Plasma sessions with networking disabled and no access to the active user session. The baseline frame was 1920 × 1080 at 125%. The compact weather widget and clock used fixed test values. Hardware sensors showed dashes on this test system.

## Panels and dock

In the [Light panels](light-panels.png) and [Light dock](light-dock.png) comparisons, the first two rows show Silence before and after the changes. The next two show Afterglow in the same order. The last row shows the final result with Nocturne. The [Dark panels](dark-panels.png) and [Dark dock](dark-dock.png) show the final frames for 01, 02 and 05. Empty gaps between the top panels were cropped out.

In this revision, Light used a softer stationary highlight. The floating dock's KSvg layer kept an opacity multiplier of at least 0.79 on the already translucent SVG. The top panels retained a multiplier of 0.50 in all three scenes. Dark kept its previous glass rendering.

The [moving highlight](gleam.png) appears in pairs for Light 01, Light 05, Dark 01 and Dark 05. Each pair shows the pointer first on the left and then on the right. The clock and dock were captured in sequence. The [measurements](metrics.csv) estimate the highlight position from the center of the positive changes in frame brightness, using only the rim for the dock. When the pointer left, the moving Canvas returned to zero opacity in every case.

## CachyOS button contrast

| Still wallpaper | Light before | Light after | Dark after |
|---|---:|---:|---:|
| 01 · Silence | 1.56 | 3.92 | 7.57 |
| 02 · Afterglow | 2.52 | 4.12 | 3.63 |
| 05 · Nocturne | — | 3.55 | 3.62 |

The test compared the median color of the embossed mark with the nearest clear patch of glass to its right, using the same coordinates for every scene. Highlights and antialiasing produce local variations around the edges. These results apply to the tested wallpapers.

In Light, five marks listed in `launchers.json` use a darker shade of the same hue. A neutral background or unavailable wallpaper leaves them dark teal. An explicit `--fallback` restores the originals.

Each [Light](trans-Light.png) and [Dark](trans-Dark.png) sequence ran without restarting Plasma. The frame order was 01 → 02 → 01 → 05 → 01 → 02 → repeat 02. Theme switching also tested a separate call to `profile_switch.refresh_icons`. Skipping it on a cold start sometimes left pinned apps in the old color until the model refreshed.

Full copies of both themes each contained 7,816 application PNGs. Outside the registry, 7,157 Light and 7,135 Dark images stayed byte-identical, including 300 Steam game files per theme. The first neutral recoloring changed 100 files in Light and 0 in Dark. Repeating a neutral or colored request changed 0 files and triggered no panel refresh. After restoration, every tested PNG matched its original bytes.

## Dolphin and KWin

[Light](Light-state.png) and [Dark](Dark-state.png) each show three before-and-after pairs without the extra corner effect. The item count has no background over empty space. When it overlaps one of the 94 files, a denser background stops other text from showing through. Full-width mode removes a duplicate fill on the separate row. The stock label remains. The change skips custom palettes and windows with their own alpha channel.

Both builds covered resizing and switching Saiko T1 → Breeze → Saiko T1 within the same process. Switching to Breeze removed SaikoT1Chrome. QWidget and QWindow masks stayed empty. When tiled to the left, the Qt client reported the same WindowNoState as a floating window. KWin controls the lower corners.

The [server-side effect test](kwin.png) used a local build of [saikot1corners](../../../windows/corners/README.md). Light appears on the left and Dark on the right. Four crops in each row show both pairs of corners. From top to bottom the rows show Dolphin with the effect unloaded, the effect reloaded, a file dialog, left tiling and maximization. Aurorae draws the upper curve of a tiled window. The lower corners remain square.

## Application menu separators

[Kickoff headings at 125%](lines.png) show the original on the left and the result on the right, with Light above Dark. On Wayland, the screen reported a scale factor of 2 while the window used 1.25. One line occupied two full pixels instead of one.

On Qt 6.12, separators use the window scale. Versions without that property fall back to the screen scale. The test covered four headings, a sidebar separator and a vertical separator. At 100% a line filled one pixel row. At 125% it filled one row and a quarter of the next row's intensity. At 200% it filled two rows. The vertical separator showed the same pattern across columns.

| Scale | Frame | Light intensity | Dark intensity |
|---|---|---:|---:|
| 100% | 1536 × 864 | 10.7–10.8% | 10.5–10.6% |
| 125% | 1920 × 1080 | 13.4–13.5% | 13.0–13.1% |
| 200% | 3072 × 1728 | 21.4–21.6% | 21.1–21.2% |

The test estimated the background from adjacent pixels in a text-free area. Intensity is the fraction of the sRGB distance from background to separator color, summed across the stroke. At 200%, doubling the number of physical pixels doubled the sum.

Run the automated checks from the project root.

```sh
python3 -B -m unittest saikot1.test_dock_palette saikot1.test_material saikot1.test_launchers
```
