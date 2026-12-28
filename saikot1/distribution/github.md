# Saiko T1 for KDE Plasma 6

Saiko T1 pairs Dark and Light themes with matching icons, window decorations, and a glass effect for KWin. Keep your existing panels or switch to a floating dock and three top panels. The installer keeps your wallpaper and pinned apps.

**Compatibility.** Saiko T1 targets **CachyOS and Arch Linux** with KDE Plasma 6. Ubuntu and other distributions are unsupported. The installer warns you on these systems and lets you check dependencies with `--check`.

**[Download the installer](https://github.com/SashaMelbourne/Saiko-T1/releases/latest/download/Saiko-T1-Setup.sh)** · [Release notes](https://github.com/SashaMelbourne/Saiko-T1/releases/latest) · [Installation and removal](https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/distribution/README.md)

## On the desktop

- **Glass.** Adjust blur and refraction separately for windows and panels in System Settings → Saiko T1. Turn off optical glass to use KWin’s built-in blur.
- **Wallpaper accents.** Change the wallpaper and Saiko T1 updates selection colors, links, and icon details.
- **Panels.** The left panel shows system temperatures, gaming controls, and media playback. Weather and the clock sit in the center. The right panel holds the system tray and Control Center.
- **Dolphin.** Select a local file and press **Space** to preview it. Press **Esc** to close the preview.

## How it works

The installer builds a [C++ KWin effect](https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/optics/saikot1glass.cpp) locally. Its OpenGL shader adapts [Cutefish’s glass model](https://github.com/cutefishos/cutefish-compositor/blob/1140e1204f21f9ba75d1221a5c87db1da2d8cf66/src/render/shaders/glass_fragment_shader.glsl) to KDE windows, menus, and panels. Plasma widgets use Qt Quick, QML, and Kirigami. KDE Union styles the Qt controls, and Aurorae draws the title bars.

A [Python service](https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/profile_switch.py) tracks theme changes and restores the settings Saiko T1 manages when you switch away.

## Install

Tested on CachyOS with Plasma 6.8.4, Qt 6.12.1, and Wayland. Run these commands in your download folder as your regular user. Resolve any missing dependencies before the second command.

```bash
bash Saiko-T1-Setup.sh --check
bash Saiko-T1-Setup.sh
```

For the Desktop archive or source ZIP, extract it and run `bash install.sh`. Login and boot themes are separate.

## Update

**From 1.6.0 or 1.6.1**, download the latest installer and run `bash Saiko-T1-Setup.sh --update`. The update keeps your active theme, icons, wallpaper, panels, and preferences. Sign out and back in to load the updated components.

**From 1.6.2 onwards**, you can also check for updates in **System Settings → Saiko T1 → Appearance**. Choose Download to fetch and verify the release, then confirm in the installer.
