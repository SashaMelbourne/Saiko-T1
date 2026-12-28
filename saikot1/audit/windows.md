# Saiko T1 windows and applications

> Baseline before 1.4. See the [summary](README.md) for subsequent results.

We compared the sources and installed settings on Plasma 6.8.4 and Qt 6.12.1. Isolated tests used Qt at 125% and GTK on a separate local socket. We left user windows, browser profiles and login screens closed.

## Confirmed findings

**P1 · Qt context menus**. Union was selected in `~/.config/{plasmashellrc,dolphinrc}`, while `~/.config/kdedefaults/kdeglobals` retained Breeze. A QMenu with three actions and a separator produced these results.

| Style | Physical size | Background | Edge |
| --- | --- | --- | --- |
| Union Saiko T1 | 203 × 134 | #191919 at 94% | Rounded, no outline |
| Breeze | 170 × 125 | #1f1f1f at 88% | Light outline, smaller radius |

Check menus and fields in Kate, Konsole and Dolphin dialogs first. Add applications to `saikot1/install.py` individually after testing. Menus already have `saikot1/templates/menus.css.in`. A global style switch affects other Qt Widgets controls too.

**P1 · GTK and wallpaper colors**. Both `~/.config/gtk-{3,4}.0/colors.css` files kept the previous link color #79dcd2 while `~/.config/kdeglobals` used #fb9da6. GTK 3 Breeze loaded the old value. A selected GtkListBox row kept #363636 on hover, changed to #2b2b2b in an inactive window and retained light text. At the time, `saikot1/accent.py` refreshed the KDE palette and icons. Add link synchronization through KDE’s GTK integration and test wallpaper changes. Switching themes can overwrite generated GTK files.

**P2 · Qt Quick**. A Qt Quick Controls test loaded its field and switch from `/usr/lib/qt6/qml/org/kde/breeze/`. The enabled switch was gray. The style in `saiko-t1-dock/widgets/switch.svgz` applies to Plasma components using that SVG. Check focus, selected tabs and switches separately in Kirigami. Keep solid KDE selection neutral.

**P2 · Decorations and window switching**. In Breeze, both title bars and the top of the toolbar matched #202020. The settings in `saikot1/windows/__init__.py` disabled the outer outline and set the border to `None`. Bottom corners stayed square. Testing `Tiny` brought back a side border while `NoSides` kept a bottom one. Keep the clean edge until a separate decoration can round all four corners. Alt+Tab inherits the theme highlight via `widgets/viewitem` in `/usr/share/kwin/tabbox/thumbnail_grid/contents/ui/main.qml`.

**P3 · Login and logout**. At the time, `org.saiko.t1.dark/contents/` contained only `defaults`. The setting in `~/.config/kdedefaults/ksplashrc` named Saiko T1, but the package lacked `splash/Splash.qml`. Plasma used the standard components in `/usr/share/plasma/shells/org.kde.plasma.desktop/contents/{lockscreen,logout}/`. SDDM used Breeze in `/usr/lib/sddm/sddm.conf.d/general.conf`. Preview splash and logout first. Test login and unlock in a separate session.

## Application checks still needed at the time

- **P1 · Open and save dialogs**. The route in `/usr/share/xdg-desktop-portal/kde-portals.conf` leads to KDE. The portal and built-in file pickers can differ in menus, sidebar and filename fields. Compare the same workflow in Qt Widgets, Qt Quick and an application using the portal. Include keyboard focus.
- **P2 · GTK 4 and libadwaita**. The file `~/.config/gtk-4.0/settings.ini` left the theme unset. Isolated GTK 4 chose Adwaita despite seeing Breeze variables. System Settings may affect a live session. Check headers, menus, links and list rows in both toolkits.
- **P2 · Firefox and Electron**. The test in `saikot1/check_gtk.py` covers symbolic masks for GTK 3 window buttons. Tabs, address bars, menus and custom title bars may keep application styles. Use a clean test profile and check normal, maximized and inactive windows. Start with each application’s supported system theme.
