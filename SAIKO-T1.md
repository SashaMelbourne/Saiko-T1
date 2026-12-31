# Saiko T1 for Plasma 6

[Latest review of both themes](saikot1/audit/polish/README.md) · [All interface checks](saikot1/audit/README.md)

[Interactive UI kit](Saiko-T1-UI-Kit.html) · [Developer guide](saikot1/kit/README.md) · [Motion](saikot1/kit/motion.md)

## Two themes

The installer adds **Saiko T1 Dark** and **Saiko T1 Light**. Updates keep the theme IDs and your settings. Some directories use the name `saikot1`. Your current theme stays active until you choose another. In **System Settings → Global Theme**, you can switch window decorations, colors, application style and icons together.

Your wallpaper stays in place. For wallpaper packs with paired images, Light looks in `contents/images` first and Dark looks in `contents/images_dark` first. Both use the same image if only one is available.

[Saiko T1 settings in KDE](saikot1/audit/settings/README.md) · [Optical glass and performance](saikot1/optics/README.md) · [Light](saikot1/audit/settings/app-light.png) · [Dark](saikot1/audit/settings/app-dark.png)

[Widget settings in Dark](saikot1/kit/examples/widget-settings.png) · [Widget settings in Light](saikot1/kit/examples/widget-light.png) · [Open dropdown](saikot1/kit/examples/widget-dropdown.png) · [Glass coverage](saikot1/audit/glass.md)

The [Light palette](saikot1/light/tokens.json) defines a `#F5F5F5` window base at 72% opacity, panels at 64%, the dock at 61% and text in `#202020`. Buttons, lists and system icons follow the active color scheme. The Cachy logo on the light dock uses one wallpaper accent for its letter and dots. Links and indicators also follow the accent. Light uses neutral silver folders and Dark uses graphite.

Both themes use the same Qt style for glass in file dialogs, application preferences and standard System Settings pages. See the [screenshots and contrast measurements](saikot1/audit/glass.md).

## Theme structure

[saikot1/tokens.json](saikot1/tokens.json) defines colors, opacity, dimensions, fonts and window parameters. The build uses [templates](saikot1/templates) to update SVG, QML, the KDE color scheme, the Union style and the global theme package.

| Component | Behavior |
| --- | --- |
| Dock and top panels | A neutral base with a soft transition at the top and a level lower edge. KWin blur saturation ranges from 18–100% in Dark and 46–100% in Light. |
| Launching from the dock | DockStartup hides the startup ring over the icon. Other counters and indicators stay visible. |
| Plasma highlights | Translucent white with no colored outline. Opacity is 8.5% on hover and 13.5% for selection. |
| Buttons and fields | One logical pixel for the border. Normal `#383838`, hover `#505050`, focus `#828282`. A brighter line replaces the previous line. |
| Menus | Separate backgrounds for Plasma and Qt. Union handles context menus in the shell and supported applications where available. The launcher retains native search, categories and favorites. |
| Cachy categories | Hover and selection highlights fill the column with 12 px insets on both sides. The whole row is clickable. The divider takes one logical pixel even at fractional scales. |
| Readouts | Noto Sans Medium with tabular digits, fixed-width temperature fields and Inter labels. |
| Windows | The Aurorae title bar and Qt panels use `#202020` at 68% in Dark. Fields and the file grid have their own translucent layers above the glass. |
| Icons | Each of Saiko T1 Dark and Light contains 863 color icons including 54 widget catalog illustrations, 2,117 outline drawings, 25 additional 16 px variants and a loading indicator. Monochrome icons export as closed, filled paths so GTK can generate masks correctly. |

## Launcher button

The button settings offer `cachyos`, `start-here-kde` (Plasma), `archlinux`, `fedora` and `debian`. All five support automatic coloring. Choose an icon from the theme to use this feature. Plasma loads absolute file paths directly.

## Wallpaper and accents

[Dock comparison in KWin](saikot1/audit/panels/README.md) · [Text contrast](saikot1/audit/controls/README.md)

The theme samples the left, center and right sections of the top and bottom wallpaper edges. Light lets more of a bright background through. Dark reduces brightness over bright areas. These calculations run when the wallpaper changes. The pointer highlight updates only during movement and fade-out. Image analysis excludes panels, windows and the pointer. Your panel opacity setting takes precedence.

Accent color and blur saturation are separate calculations. Saturation uses an averaged 20 × 12 image. Bright, saturated wallpapers reduce saturation through glass. On the primary display, OrangeFeathers and PurpleFeathers produced 20% and 88% respectively. KWin uses one setting across all screens and blurred surfaces. The wallpaper file stays unchanged.

A user `systemd.path` unit watches Plasma settings and triggers a short task. It groups pixels in the local wallpaper on screen 0 by hue, weighting visible colors by area and saturation. It selects a high-contrast accent for text and small indicators and a separate shade for icon details. The accent applies to theme indicators and switches, the dot by the clock and KDE links. Breeze GTK 3 and 4 links and monitoring charts match KDE links. Active markers use a more saturated accent. Backgrounds, selections, warnings and brand colors remain independent.

Gray wallpapers use a fallback teal. For the *Scarlet Wind · Gust* wallpaper, the service uses the daytime or nighttime frame in the installed pack. Local videos without a still frame require FFmpeg. Wallpaper plugins that provide no local file use the base accent.

- **Saiko T1 Dark** blends 18% of the wallpaper hue into matte graphite on 237 application, folder, category, device and file icons and 66 widget catalog illustrations. Neutral wallpapers restore the original graphite. The CachyOS logo, Dolphin fin, controls and indicators keep a separate accent. Small tray marks use a 5% accent blend. Application branding, game covers, folder labels and file format colors stay intact.
- **Saiko T1 Light** adjusts the accent on 62 icons including the entire CachyOS logo, the dolphin silhouette on the Dolphin folder and controls. Silver folders, paper, format labels and other brand colors stay intact. For automatic coloring, match the Saiko T1 variant across the color scheme, Plasma style and icons.
- **Saiko Liquid Glass** is a separate icon set compatible with both schemes. Select it under **Icons** after applying Dark or Light. The wallpaper hue affects 128 glass icon surfaces including application backplates, categories, devices, neutral documents and widget illustrations. In Dark, the icons show a local highlight. In Light, the light panel shows through. Folders and system locations keep their matte relief. Application branding and format labels keep their colors.

If the wallpaper is gray or unavailable, the base teal returns to `#64dbce` in Dark or `#00655f` in Light. The service reads originals from `.saikot1-originals` inside the installed icon theme so repeated runs do not accumulate color. Changes refresh application icons and the launcher button without restarting Plasma.

Run `python3 saikot1/accent.py` to recalculate the accent. To preview an image without writing settings, run `python3 saikot1/accent.py --preview /path/to/image.jpg`.

## Install, update and switch

Read the [platform instructions](saikot1/distribution/README.md) first. Use an x86-64 Plasma 6 Wayland session and run the installer as your regular user. Starting with 1.6.4, Saiko T1 uses Russian for Russian locales and English for other locales.

For a direct install from GitHub, run the curl installer. It detects your system, installs missing packages with your package manager after a sudo prompt, selects the Bazzite or NixOS mode when needed, downloads the latest release installer, checks its SHA-256 digest and runs it.

```sh
curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash
```

Pass options after `bash -s --`, for example `bash -s -- --check` or `bash -s -- --update`.

For the single file from GitHub Releases, run `bash Saiko-T1-Setup.sh` in your download folder. For the Desktop archive or repository ZIP, extract everything, open the folder containing `install.sh` in Dolphin, press F4 and run the following command.

```sh
bash install.sh
```

On Bazzite KDE 45, put `--bazzite` first. On NixOS 26.11 with Plasma, put `--nixos` first. Use the same flag for dependency checks and updates. Restoring settings requires neither flag.

Choose Dark or Light, a panel layout and whether to apply the theme now or later. On CachyOS and Arch Linux, installing missing packages through pacman requires separate confirmation. Use `bash install.sh --check` to check dependencies or `bash install.sh --install-only` to install without switching. Use `--dark` or `--light` to select a theme from the command line. Reinstalling keeps your layout preference.

For an existing installation, use the **new** installer with `--update`. It preserves the active theme, icons, panels and settings. Since 1.6.2 you can also check for updates manually in **System Settings → Saiko T1 → Appearance**. Run `bash install.sh --restore` to disable integration and keep the installed themes.

The installer adds both global themes and icon sets to your user directories. The desktop uses KWin, Aurorae v2, Breeze, a systemd user manager, Python 3 with Pillow, PyGObject and dbus-python, g++ with C++20, pkg-config, qmake6, moc, rcc and Qt 6, KF6 and LayerShellQt development files. These include Qt Widgets, Quick Widgets and KF6 WindowSystem. The original Plasma 6.8 setup used KDE Union. Where Union is unavailable, menus and tooltips fall back to Breeze. Optional optical glass needs compatible KWin development files and GPU acceleration. The panels use Inter and Noto Sans.

The installer registers plugins for the current Qt version through `environment.d`. Sign out and back in after installing or updating. Restart open applications that still show their old style.

Choose **Saiko T1 Dark** or **Saiko T1 Light** later under **Global Theme**. A user service watches selection changes through `systemd.path` and saves the original settings in `~/.local/state/saiko-t1-desktop/`. When you select another global theme, the service restores settings that still match the last values written by Saiko T1. Returning to the original theme also restores its custom icons and application style. KDE handles the new theme's appearance. While Saiko T1 is active, KDE's automatic day and night switch and the Quick Settings dark mode toggle use Saiko T1 Light and Saiko T1 Dark instead of the Breeze pair. Leaving Saiko T1 restores the previous pair.

A stock bottom Plasma panel with seven standard widgets becomes a dock. The clock, indicators and tray appear at the top. Original widgets stay in place and reappear when you switch back. To keep the stock panel, pass `--keep-layout` before first activation. Other layouts keep their panel positions. Favorites, weather, sensors and pinned applications depend on the profile and hardware.

If no Places icon size is set, the profile temporarily sets it to 20 px in KDE file dialogs. Application-specific preferences take priority. See the [window guide](saikot1/windows/README.md).

## Login and boot

After you connect its separate package once, [Plasma Login](saikot1/plasmalogin/README.md) follows glass settings and wallpaper changes automatically. Leaving the theme restores the default appearance. The [SDDM export](saikot1/sddm/README.md) captures settings at build time. Install the [Plymouth boot theme](saikot1/boot/README.md) separately.

## Widgets

The [gallery](saikot1/audit/widgets/README.md) shows paired native screenshots and test coverage. Open **Panels and dock** in the HTML reference and select a widget. Both Plasma themes provide shared backgrounds, buttons and indicators. The profile also adjusts the default colors in the Fifteen Puzzle game while preserving custom colors and images.

Checks in both palettes covered [68 system components](saikot1/audit/widgets/samples.md) and [Plasma dropdowns](saikot1/audit/fonts/dropdowns/README.md).

To work on the source, install Qt SVG, Node.js and rsvg-convert and run `python3 -B saikot1/build.py`. The prebuilt package needs no build step. From the full project, `bash saikot1/package.sh --github` creates a Desktop archive, a Git source tree and a browser upload package. For another export, pass a fresh directory as the second argument.

## Motion

KWin uses Saiko T1 Scale to open windows from 96% to 100% and close them from 100% to 98% over 210 ms. Closing a window while it opens reverses the motion smoothly. KWin falls back to its standard Scale effect if Saiko T1 Scale is unavailable. KDE's disabled animations stay disabled.

Saiko T1 minimizes windows to the dock in 185 ms and restores them in 210 ms. It keeps the aspect ratio and a 10 px gap between the nearest window edge and the dock. The installer places the effect in `~/.local/share/kwin/effects/saikot1minimize/` and disables the competing Squash effect.

The separate `saikot1launcher` effect opens Cachy in 165 ms and closes it in 125 ms with the bottom edge fixed. The top system tray uses the same timings with the top edge fixed. The global KDE duration multiplier is 1. Use Plasma's animation speed setting to disable animation. The session splash uses the three dots of the Cachy logo to show startup stages.

## Restore settings

```sh
python3 -B saikot1/install.py --restore
```

To change appearance, simply choose another global theme. The command above also disables the service, removes the Qt path registration and deactivates the profile. Packages stay installed. Running the installer again re-enables integration.

## Checks

The monitoring widget lives in `org.saiko.temps` and uses `widgets/shared`. The build leaves it intact. Both directories ship in the archive.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software qml6 saikot1/check_dock.qml
python3 -B -m unittest saikot1.test_theme saikot1.test_profile saikot1.test_widget_palette saikot1.popups.test_popups saikot1.motion.test_motion
python3 -B saikot1/windows/check.py
QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=kde QT_QUICK_BACKEND=software /usr/lib/qt6/bin/qmltestrunner -input saikot1/tst_footer.qml
python3 -B saikot1/controls/check.py
python3 -B saikot1/windows/preview.py /tmp/saikot1-windows.png
python3 -B saikot1/check_gtk.py
```

The last check requires PyGObject with GTK 3. The build validates SVG and runs qmllint when available. The archive includes the UI kit, demo windows and individual menu samples without personal content. It excludes backups and full desktop screenshots.

## Steam game icons

Both themes include 15 hand-crafted icons from the [monthly Steam Deck chart](https://store.steampowered.com/charts/steamdecktopplayed/pastmonth?l=english) for November 27 through December 26, 2026. Other games get locally generated images when a local source is available. If you remove the source, the handler clears the cache and preserves manual edits.

In a full installation, the `saiko-t1-games.path` user unit watches for shortcuts and hicolor icons. A short local task runs at sign-in and on changes. It rounds square images and preserves the silhouettes of transparent icons. Steam files stay unchanged and no network connection is required. To disable processing, run `systemctl --user disable --now saiko-t1-games.path saiko-t1-games.service`.
