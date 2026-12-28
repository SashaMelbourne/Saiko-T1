# Saiko T1 system components

Both palettes share the same layouts. Plasma and Kirigami supply text colors, icons and animation speed.

- **On-screen display (OSD)** shows volume, microphone level, brightness, keyboard layout and other Plasma events. You can change its appearance during a session. The next event reads the new setting.
- **Alt+Tab** shows up to seven thumbnails with icons. The list scrolls when there are more windows. KWin handles switching and activation.
- **Plasma startup splash** shows the glass CachyOS logo over the current wallpaper. KSplash determines startup stages. The logo fades as the desktop becomes ready.
- **Lock screen** shows the date above the system time. Only the date and time remain over the wallpaper when idle. The player sits at the bottom left, session actions at the bottom right and keyboard layout at the top right. See [both palettes](../audit/settings/README.md#lock-screen-and-startup).

## Sign-in form

The Breeze version for Plasma uses standard controls. The wallpaper plugin adjusts their position and appearance while the screen is locked. KDE handles input, password visibility, error messages and authentication. The player appears only when an MPRIS source is available and the lock screen permits media information.

A local shader blurs small regions of the original wallpaper for glass surfaces. Highlights follow the edges. The shader receives only the wallpaper texture and geometry. Without Qt Shader Baker, the theme uses translucent backgrounds. The standard layout stays in place on displays under 720 logical pixels wide or 480 high, with software rendering or when the interface structure is unfamiliar.

Lock screen icons match Plasma Login and SDDM. Installation copies `LoginGlyph.qml` to the wallpaper plugin. For session actions in the shutdown menu, KDE uses SVG files from the active icon set. Dark, Light and Liquid Glass builds take outlines from the same component. In Light, the `Complementary` color group keeps labels and icons light against the dimmed shutdown menu.

## Glass logo

The outline, angled ends and three circles follow the system CachyOS vector in `/usr/share/icons/cachyos.svg`. The shader creates a beveled solid with nine triangular facets, each at a different angle. Each ray refracts twice at glass boundaries, reflects soft light and samples the underlying wallpaper. Four samples per pixel smooth the edges.

Compiling the shader during installation requires Qt Shader Baker from `qt6-shadertools`. The compiled file stays on the user's computer. If compilation is unavailable or Qt uses software rendering, a vector logo appears instead. With `motion=0`, the logo keeps its depth and stays still. The login and lock screens skip loading both variants of the logo.

The splash and lock screen use a local wallpaper file. Live wallpapers need a still frame in the package. If the source is missing, the lock screen keeps its stock wallpaper and the splash uses a simpler design. Turning off `splash` returns Saiko T1 to the stage indicator. Bootloader and system login settings are separate.

## Install and restore

From `saikot1`, the installer calls `surfaces.install(DATA, CONFIG)` and receives a dictionary of available components. This step only prepares files.

```python
surfaces.sync(DATA, CONFIG, enabled=True, osd=True, switcher=True,
              lockScreen=True, splash=True, motion=100)
surfaces.sync(DATA, CONFIG, enabled=False)
```

The first call synchronizes selected components and saves previous settings to `saiko-t1/surfaces.json` in the configuration directory. The second restores previous values, including absent keys. Changes made manually after activation stay intact. The `wallpaper` argument accepts a local path or file URI. In an active profile, `accent.wallpaper()` supplies the default path.

Plasma 6.8 loads the OSD from `org.kde.plasma.workspace.osd`. If available, the `60-saiko-t1-osd.conf` user drop-in adds a custom QML path to `plasma-plasmashell.service`. On first activation the service must start with this environment. It takes effect at the next sign-in or Plasma restart. Disabling Saiko T1 immediately restores the stock OsdItem in the current shell and removes the path from the service settings. Sessions that start the shell another way keep the stock indicator.

The `org.saiko.t1.glass` wallpaper package goes in the user's `plasma/wallpapers` directory. KSplash reads `saiko-t1/glass.ini` in the user profile. Leaving the theme removes this file. Other components work independently of the OSD module. The installer leaves system directories and screen locker code unchanged.

## Wallpaper transitions

With animations enabled, the lock screen wallpaper scales to 125%. After unlocking, the Saiko T1 KWin effect restores the desktop layer to its original scale on each monitor independently. This layer includes desktop icons and widgets. Application windows, panels and the dock keep their size. If you manually change the lock screen wallpaper, the theme removes the effect at the next sync. With Plasma Login 6.8.4-12, KWin continues the wallpaper motion under the panels until it reaches its original scale.

## Clock and glass controls

The large lock and login clocks share `GlassClock.qml`. The digits confine light and refraction to their outlines and sample the underlying wallpaper. The desktop panel keeps its existing clock. With optics disabled or software rendering active, time appears as plain text.

Digits and sign-in fields use a shared function in `glass.glsl`. The `glass.vert` vertex shader compiles for the same GLSL versions as the fragment shaders. Digit edges follow the KWin glass profile. For each pixel, the shader computes four refracted rays based on the font shape, samples the wallpaper texture and accounts for reflected light. Refraction is hard to see over uniform areas. Digit brightness follows background luminance to keep the time legible there.

On lock, the clock, buttons, password field and media player read `[Clock]` in `glass.ini`. The service passes `material` to `surfaces.sync` with density, edge width, refraction, blur, reflections, highlight and the optics switch. Disabling lock screen styling removes the section. Refraction shifts the wallpaper sample across the entire glass surface, including the centers of digits. Masks and hit areas stay fixed. Matching optics on the system login screen require [Plasma Login](../plasmalogin/README.md) package 6.8.4-13 or later.

Dark and Light share one clock profile. Saiko T1 defaults are convexity 53, edge width 43, edge light 13, reflections 57, transparency 67, refraction 90, blur 55 and brightness 46. Shared controls still affect optics. At zero refraction the wallpaper sample stays in place. The clock profile leaves input fields and panels unchanged. Dates use Inter Regular at up to 22 px and 60% opacity. Digits use Inter SemiBold. Both faces ship with `LICENSE.Inter` in the clock directory.

## Tests

`python3 -B saikot1/surfaces/test_surfaces.py` uses temporary directories and KConfig 6. It tests restoration, manual changes, missing OSD support, conflicts with an existing service file and references to the stock module.

For visual checks in a separate Plasma session, run `ksplashqml --test --nofork org.saiko.t1.light` and repeat with `org.saiko.t1.dark`. Use `kwin-tabbox-preview`, `kscreenlocker_greet --testing` and `org.kde.osdService` events. To check the vector fallback, set `QT_QUICK_BACKEND=software`. **Never test on an active lock screen.**
