# Saiko T1 settings

Open **System Settings → Colors & Themes → Saiko T1**. You can also search for Saiko T1 in the application launcher or click the gear icon on the right panel. Run `kcmshell6 kcm_saikot1` to open the module in a separate window. Both themes share the same KDE module and settings.

| Section | Dark | Light |
| --- | --- | --- |
| Appearance | [Preview, glass and motion](app-dark.png) | [Preview, glass and motion](app-light.png) |
| Panels | [Clock, Control Center and dock](app-panels-dark.png) | [Clock, Control Center and dock](app-panels-light.png) |
| Windows | [System components and displays](app-windows-dark.png) | [System components and displays](app-windows-light.png) |

Changes take effect immediately. The Defaults button asks for confirmation. Your global theme, wallpaper and pinned applications are preserved. Switch between Light and Dark directly in the module or use automatic mode to follow KDE’s schedule. While Saiko T1 is active, KDE’s light and dark themes for automatic switching are Saiko T1 Light and Saiko T1 Dark, not the stock Breeze pair. Paired wallpapers switch between day and night images. A single photo stays in place.

## Controls

- Click the tray arrow to open the [Control Center](../../control_center/README.md). Click the network or Bluetooth label for details. All icons returns to Plasma’s standard tray grid.
- The timer and [brief activity updates](../polish/moments/README.md) appear next to the clock. Scroll over the player to adjust its volume. Scroll over a group of dock windows to switch the active window. Enable Recent downloads in the dock to add the widget.
- In Dolphin, select one local file and press Space to preview it. Press Esc or Space again to close the preview. Restart Dolphin after installation. Preview requires a compatible version of Dolphin 6, KIO and the Qt modules for the file type.
- Meta + Shift + ↑ and Meta + Shift + ↓ move the window to the display above or below. When a monitor reconnects, Saiko T1 accounts for its scale and position. Window positions stay in memory until the session ends.
- [System components](../../surfaces/README.md) include on-screen indicators, Alt + Tab, the lock screen and the session splash screen. For live wallpapers, they use an available still frame. The installer compiles the shader locally with qsb. With motion disabled, the [CachyOS logo](crystal.png) stays still on the Plasma splash screen.

## Modes

Focus automatically hides the dock and quiets notifications. Cinema also hides the top panels. If KDE can identify the second monitor unambiguously and control its brightness, Cinema dims it to 14% or keeps the current brightness if it is already lower. Night enables Dark, sets a warm color temperature of 3900 K and shortens transitions. Select Normal to undo temporary changes. Manual brightness adjustments made during the session are preserved.

Gaming requires the gamepad widget. Polkit handles authorization for the optional GPU profile when you have explicitly enabled it. Installing the module or selecting the theme alone does not overclock the GPU. To pause animation, the installer adds a reversible handler to supported local Saiko live wallpaper packages. Reinstall the theme after updating those wallpapers.

The latest session summary stays on this computer. Available metrics depend on your sensors. FPS tracking requires a MangoHud log. For an individual Steam game, add the following to its launch options.

```sh
~/.local/bin/saiko-t1-log %command%
```

Logs are stored in `~/.local/share/saiko-t1/mangologs`. Average FPS uses the duration of all frames. The 1% low uses the mean duration of the slowest one percent of frames. Both figures appear once the game session has at least one hundred measurements.

## Lock screen and startup

| State | Dark | Light |
| --- | --- | --- |
| Date and clock | [Idle](idle-dark.png) | [Idle](idle-light.png) |
| Password, player and session actions | [Unlock form](lock-dark.png) | [Unlock form](lock-light.png) |

The idle lock screen shows the date and time over the wallpaper. Move the mouse or use the keyboard to reveal the password form. If your profile has no photo, it shows your initials. The virtual keyboard and layout switcher are at the top right. Hover over a power icon at the bottom right or focus it with Tab to read its action name. The moon means sleep and the snowflake means hibernate.

The theme includes [session startup and lock screen styling](../../surfaces/README.md). Install the [Plymouth boot screen](../../boot/README.md) separately.

## Before login

After you install the [Plasma Login component](../../plasmalogin/README.md), the Windows section gains a Plasma Login appearance switch. The palette, wallpaper still frame and eight glass and animation settings follow the desktop theme. If you turn the switch off or choose another theme, Plasma Login uses its default appearance the next time it starts. [SDDM](../../sddm/README.md) has a separate export.

| Screen | Dark | Light |
| --- | --- | --- |
| SDDM with test users | [Login form](sddm-dark.png) | [Login form](sddm-light.png) |

The screenshots come from an isolated SDDM instance on a virtual 1600 × 900 display. Qt Quick shaders ran through OpenGL on the CPU. The test used neither real user passwords nor the system login service.

## Verification

The desktop screenshots were captured in isolated KWin at 125% scale. Lock screen checks used KDE’s test mode without a real password. Both palettes were tested with and without a media player and during keyboard layout changes. The player was restarted five times per palette. Checks covered tab clicks, settings changes over D-Bus, palette switching, and canceling and confirming a reset. Gaming used test power services. Switching to Breeze restored the dock position, removed the added Downloads widget and restored the window switcher and animation duration. Reapplying Saiko T1 preserved the user’s preferences.

```sh
python3 -B saikot1/desktop/test_desktop.py
python3 -B saikot1/test_profile.py
python3 -B saikot1/surfaces/test_surfaces.py
python3 -B saikot1/preview/test_preview.py
bash saikot1/test_windows.sh
```
