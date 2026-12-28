# Saiko T1 login screen

Install this package separately from the desktop theme. Login settings apply before the home directory opens and affect all users. Export creates a new directory and leaves the current display manager and active sessions unchanged.

On a systemd machine, identify the active display manager first.

```sh
readlink -f /etc/systemd/system/display-manager.service
```

## Plasma Login Manager

These steps set a static background in the stock greeter. The separate Saiko T1 package for Plasma Login 6.8.4 in `saikot1/plasmalogin` supports automatic theme changes, glass fields and automatic restoration when you leave the theme.

A path ending in `plasmalogin.service` indicates KDE's built-in login screen. Plasma Login 6.8 offers a [fixed list of wallpaper plugins](https://github.com/KDE/plasma-login-manager/blob/master/src/frontend/settings/plasmaloginsettings.cpp) and cannot load SDDM themes.

1. Open **System Settings → Login Screen → Appearance**. If installed, you can launch this module directly with `kcmshell6 kcm_plasmalogin`.
2. Note the current wallpaper type and image. Select **Image**, then open `plasma-login/Light.png` or `plasma-login/Dark.png` from the package. Exporting your own photo preserves its file extension.
3. Keep the clock enabled and apply only appearance settings. Login, user selection, sessions and keyboard layouts keep their standard behavior. The static background has no embedded clock, password form or logo. The glass logo appears on the Plasma startup splash.

To restore the previous appearance, select the saved wallpaper type and image in the same module. The profile works independently of the SDDM folder's location.

## SDDM with Qt 6

Version 1.2 includes built-in Saiko T1 outline icons for both themes. The snowflake button appears when SDDM reports hibernation support. The crescent means sleep. The arrow beside the silhouette opens manual username entry.

If the path ends in `sddm.service`, use a package from the `sddm` directory. This variant targets KDE Plasma with SDDM 0.21, Qt 6.8 or later and Kirigami 6. On-screen keyboard support depends on KWin or Qt Virtual Keyboard.

1. Note the current theme name. From the exported package root, preview the extracted theme with the test greeter using the command below. **Never enter a real password during a test.**
2. In [System Settings → Login Screen (SDDM)](https://github.com/KDE/sddm-kcm/blob/master/src/ui/main.qml), click **Install from File**. Choose `sddm/Saiko-T1-SDDM-Light.tar.gz` or `sddm/Saiko-T1-SDDM-Dark.tar.gz`. Install, select and apply the desired variant.
3. The theme appears at the next login. After one minute of inactivity or when you press Esc, only the date and clock remain over the wallpaper if enabled. Move the mouse to bring back the form. SDDM supplies users, sessions, layouts and available power actions. Use **Other User** for hidden accounts.

```sh
sddm-greeter-qt6 --test-mode --theme "$PWD/sddm/saiko-t1-dark"
```

In both palettes, the clock digits refract the background during password entry and idle mode. The time appears as plain text with optics disabled or software rendering active. To hide it, set `showClock=false` in the `[General]` section of the installed theme's `theme.conf.user`.

To roll back, first select and apply the previous theme in the same module. You can then remove the inactive Saiko T1 variant. Leave the display manager, automatic login and PAM unchanged. No service restart is required.

## Export from source

Run as your regular user from the project root. Supply a new directory. Export leaves existing directories untouched.

```sh
python3 -B saikot1/sddm/export.py "$HOME/Saiko-T1-Login"
```

Export reads **Colors & Themes → Saiko T1** and saves only visual settings in each palette's `theme.conf` and in `manifest.json`. These include glass density, optics, depth, refraction, blur, reflections, highlight and animation duration. Missing settings use Saiko T1 defaults. Pass `--defaults` to use them in any profile.

SDDM runs before the desktop and renders its own material over the selected photo. Geometry and lighting depend on the renderer. The greeter never reads your home directory. To change the shared login screen, export to a fresh directory and update the system login theme. Changing a desktop slider alone leaves other users' login screens unchanged. The static Plasma Login option changes only the chosen background.

By default, `rsvg-convert` generates two original 3840 × 2160 PNG gradients. To replace both with local PNG, JPEG or WebP images, pass `--light /path/to/day.png --dark /path/to/night.png`. Export copies files unchanged. Prepare public copies first if the files contain private data or metadata. Publish only images you have permission to distribute.

For SDDM, the local Qt Shader Tools utility `qsb` compiles clock and input field shaders. The exporter uses simplified rendering if the tool is missing or you pass `--software`. Pass `--motion 0` to disable smooth transitions.

Run `python3 -B saikot1/sddm/test_export.py` to test export. This excludes real authentication.

To check icon rendering and centering in both login themes, run this command from the project root.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR=1 /usr/lib/qt6/bin/qmltestrunner -input saikot1/sddm/tests
```
