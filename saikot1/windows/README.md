# Saiko T1 windows

The [Saiko T1 Konsole profiles](terminal.py) blur the terminal background and preserve colored text contrast. The theme switches the default profile between Dark and Light if you started with Konsole's built-in profile and disabled Konsole's own synchronization. A new Konsole process (`konsole --separate`) shows the change. Open sessions keep their own profiles. Leaving Saiko T1 restores the previous selection unless you chose another profile in the meantime.

The Dark global theme selects `org.kde.kwin.aurorae.v2` with the `__aurorae__svg__SaikoT1` decoration and the `SaikoT1` Qt style. Both settings live in `org.saiko.t1.dark/contents/defaults`. KDE replaces them when you change global themes. Installing an icon set separately leaves these settings alone.

The [decoration generator](decoration.py) builds the KWin mask, outer shadow and Aurorae button states from shared tokens. You choose the font and button order. System title bars also apply to applications outside Qt. Applications that draw their own title bars control their appearance.

The [Qt 6 plugin](widgets/style.cpp) uses QProxyStyle on top of Union where available. For compatible KDE main windows it requests an alpha channel before window creation and passes the blur region to KWin. Applications with their own transparency take priority. For Konsole the plugin listens for profile changes. In a window without its own alpha channel, the translucent grid background applies to the standard neutral QGraphicsView canvas. Editors and previews keep their own work areas. KFilePlacesView determines sidebar geometry. See the [UI kit](../kit/windows.md) for screenshots and measurements.

[ConfigGlass](widgets/configglass.h) handles standard Plasma widget settings. It checks the `PlasmaQuick::ConfigView` type, window transparency and `AppletConfiguration` structure. Changes affect shared Kirigami backgrounds, dividers and embedded menus. The plugin checks each new page's structure as it loads and restores original properties when the style is disabled. Custom views and editors keep their own backgrounds.

Light uses `__aurorae__svg__SaikoT1Light` for decoration and `SaikoT1Light` for the Qt style. Both styles build from the same source with different palettes. Building requires Qt 6 Widgets, Qt 6 Quick, Qt 6 Quick Widgets and KF6 WindowSystem development packages and a C++20 compiler.

## Install and restore

Run the [installer](../../SAIKO-T1.md) once. It places the decoration in the user Aurorae directory and builds the plugin in `~/.local/lib/qt6/plugins/styles/`. The file `environment.d/65-saiko-t1.conf` lets user services discover the plugin. KDE selects the style. The installer leaves `QT_STYLE_OVERRIDE` unset and preserves existing shortcuts and application profiles. Upgrades from 1.4 remove old application-specific Union assignments using the saved snapshot. The installer checks Aurorae, Union availability and build dependencies. Breeze is the fallback when Union is unavailable.

Switching to another global theme automatically deactivates the Saiko T1 additions. Run `python3 -B saikot1/install.py --restore` to restore previous settings, remove the Qt path registration and disable the profile service. Running applications may need a restart to pick up the style. To check the base Breeze decoration in a temporary profile, run `python3 -B saikot1/windows/preview.py /tmp/saikot1-windows.png`.

## System menus and dialogs

[PopupGlass](widgets/popupglass.h) sets rounded blur regions for standalone menus, standard dropdowns, tooltips and date pickers in Union. The standard Qt popup calendar places its header and grid on shared glass. Embedded calendars, custom palettes and user-defined date formats retain their own rendering. Embedded Qt Quick menus use a separate dense background.

If an application changes a list or tree background after opening, the style restores the viewport fill. On a style change, [palette restoration](widgets/managedpalette.h) affects only colors still managed by Saiko T1. Run `python3 -B saikot1/windows/check_controls.py` to build both plugins in a temporary profile and check these transitions, weekend colors, keyboard date selection and corner transparency at 100%, 125%, 150% and 200%.

System Settings uses Breeze inside Saiko T1. ConfigGlass reveals the shared glass behind standard Kirigami pages, including the sidebar and display arrangement diagram. [QuickControls](widgets/quickcontrols.h) draws fields and buttons in these scenes. Qt handles input events. Filelight and KWin itself use Breeze.

KDE file dialogs, including those in the portal process, and KPageDialog settings use shared glass. In file dialogs the style removes the table background only for KDirOperator views. An existing portal process picks up the style on its next launch. See [screenshots and contrast measurements](../audit/glass.md).

## GTK

In Breeze GTK 3 and 4 profiles where KDE imports `colors.css`, `saikot1/gtk_accent.py` adds a section to `gtk.css` with the existing marker `Saiko T1: GTK begin`. It covers both palettes, styling menus, popovers, title bars, button states, search fields, switch handles and links. The GTK layer does not request KWin blur.

The section sits after imports and before user selectors. The script skips symbolic links and other GTK themes. KDE retains control of the generated `colors.css`. Restoration removes only the managed section.

Run this check from the project root. It uses a temporary home and local KConfig files to test adding applications, rollback, preservation of user CSS and regeneration after palette changes.

```sh
python3 -B saikot1/windows/check.py
```
