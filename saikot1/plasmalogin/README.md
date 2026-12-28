# Saiko T1 for Plasma Login

This component targets Plasma Login Manager 6.8.4 on CachyOS and Arch Linux. The shared login screen displays the selected account's primary monitor wallpaper. **Anyone at the computer can see it before signing in.** For live wallpapers, the greeter uses a still frame if the package provides one.

## Setup

Install the Saiko T1 desktop theme first. In the directory containing the prebuilt login package, run these commands as your regular user.

~~~bash
bash setup.sh --check
bash setup.sh --install
~~~

The first command checks compatibility. The second installs the local package through pacman and designates the current account as the source of appearance settings. This step requires administrator privileges. The installer leaves your session open, the login manager running and your active theme unchanged. Changes appear the next time Plasma Login starts.

To update an earlier 6.8.4 build, run the same commands from the new directory under the same account. Leave the previous version installed. The update preserves wallpaper, profile selection and glass settings. The `--check` command verifies package compatibility with KDE. Rendering also depends on the graphics driver.

Open **System Settings → Colors & Themes → Saiko T1 → Windows** and use the Plasma Login appearance switch in either palette. Login shares the desktop settings for density, optics, edge width, refraction, blur, reflections, highlight and transition duration. The form uses its own Qt Quick shaders. Translucent backgrounds remain available without shader support. A subtle brightness change indicates focus.

The clock shader uses the Cutefish optical model. The license is in `LICENSE.cutefish` beside the installer and `saikot1/optics/LICENSE.cutefish` in the source archive. Installation places it in `/usr/share/licenses/saiko-t1-login/LICENSE.cutefish`.

## Build history

- **6.8.4-17** replaces the previous appearance package through pacman. During an update, the installer migrates the existing scene directory only after checking ownership and permissions. The current session stays open.
- **6.8.4-16** reads the shared glass saturation setting from Saiko T1. Values from 0 to 160 apply to refraction and reflections inside the clock, password field and buttons. Wallpaper and text color settings stay intact. The new service sends the extended profile only when the installed system package contains `glass-saturation`. Older packages receive the previous format.
- **6.8.4-14** uses the dock glass profile for the password field, buttons and avatar. Short highlights follow the rounded corners. Bright wallpaper areas beneath white symbols dim. Clock settings stay independent.
- **6.8.4-13** refracts the background across the entire button and password field surfaces and inside the clock digits. Blur extends to the edge. At startup, both themes load the latest shared Saiko T1 glass settings. You can change them without configuring login separately or reinstalling the package.
- **6.8.4-12** introduces the login-to-desktop transition described below.
- **6.8.4-7** reduces clock spacing by 0.022 em. The time stays centered as digits change. Glass and date settings stay intact.
- **6.8.4-6** applies the clock profile selected in the studio to both palettes. On large screens, the date uses 22 px Inter Regular at 60% opacity. Digits use Inter SemiBold. Both faces are embedded in the Plasma Login client, so system-wide font installation is optional. See `LICENSE.Inter`.
- **6.8.4-5** includes built-in Saiko T1 outline icons for both palettes. The snowflake indicates hibernation, the crescent indicates sleep and the silhouette with an arrow means signing in under another name. The layout button shows a language code or a globe if the code is unavailable. The password field retains KDE's standard show and hide action. The desktop icon theme can stay as it is.
- **6.8.4-4** fixes rendering of the clock, Cachy logo and glass buttons under OpenGL ES 3. Digits and the password field use the same opacity formula. With optics disabled the clock remains legible as plain text.

### Login transition in 6.8.4-12

After sign-in, the date and clock move up while the form and buttons move down. Both groups fade out together in 210 ms. The wallpaper begins zooming out from 125% to 121%. The splash retains the loading indicator as the wallpaper keeps moving, staying at or above 111% until the splash closes.

When the panels appear, KWin scales the splash and desktop layers together. At normal speed, the wallpaper returns to 100% within 760 ms of the panels starting to slide in. Each monitor has its own transition. Windows and panels retain their scale. Desktop icons and widgets move with the wallpaper.

The transition across sessions requires the updated desktop theme, the Plasma Login clock, the Saiko T1 splash, the Saiko T1 window effect in KWin and enabled animations. With motion disabled the wallpaper stays at 100%. Animation does not delay session startup. A display mode change may cause a short pause. Plymouth early boot stays unchanged.

## Restore

Turn off the switch or choose a different global theme. The Saiko T1 service removes the published data. The next launch uses the stock screen with its previous system settings. Returning to Saiko T1 reactivates the appearance if the switch is on.

To remove the additional package completely, run the following command.

~~~bash
bash setup.sh --remove
~~~

To restore the stock startup from a text console, remove the package directly with `sudo pacman -R saiko-t1-login`. Your account files, PAM, automatic login configuration and the system Plasma Login package stay in place.

## How it works

The KDE theme has no option to replace the Plasma Login interface. The build uses [KDE 6.8.4 sources](https://github.com/KDE/plasma-login-manager/tree/v6.8.4/src/frontend/greeter) with changes to graphics and QML layout. KDE supplies the original C++ modules, login handling, user selection, standard password field, session model and display manager.

The package installs a separate greeter, a startup selector and `/usr/lib/systemd/user/plasma-login.service.d/80-saikot1.conf`. The selector runs as the `plasmalogin` account before startup. It uses the stock client if the KDE executable has changed or the scene data is unavailable or invalid. After updates, check the version and install a compatible build. The package leaves `plasma-login-manager` files intact.

Only 13 bytes of settings and a size-limited RGB image without metadata go to `/var/lib/saiko-t1-login/scene`. The user session publishes this data without administrator privileges. The login service does not read theme settings from your home directory, execute user scripts or QML, or load user plugins.

## Build from source

Run from the project root on Linux with Arch build tools, CMake, Ninja, extra-cmake-modules and Qt Shader Tools installed. Use fresh directories for each build.

~~~bash
bash saikot1/plasmalogin/package.sh build-login
(cd build-login && makepkg -s)
bash saikot1/plasmalogin/bundle.sh build-login/saiko-t1-login-*.pkg.tar.zst Saiko-T1-Login-Package
python3 -B saikot1/plasmalogin/test_sync.py
~~~

The logic test requires no system changes. Visual checks used only the KDE test client in an isolated environment. Never enter a real password during a visual check.
