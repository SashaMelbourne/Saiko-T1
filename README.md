# Saiko T1 for KDE Plasma 6

Saiko T1 pairs Dark and Light themes with matching icons, window decorations and optional glass for KWin. Keep your panels or use a floating dock and three top panels. Both layouts keep your wallpaper and pinned apps.

**[Download the installer](https://github.com/SashaMelbourne/Saiko-T1/releases/latest/download/Saiko-T1-Setup.sh)** · [Release notes](https://github.com/SashaMelbourne/Saiko-T1/releases/latest) · [Dependencies and removal](saikot1/distribution/README.md)

## New in 1.6.4

The installer, settings and widgets now use Russian for Russian locales and English for all others. The [desktop guide](SAIKO-T1.md), [UI kit](saikot1/kit/README.md) and [test reports](saikot1/audit/README.md) are in English.

## Supported systems

| Tested on x86-64 Wayland | Plasma | Installation |
| --- | --- | --- |
| Arch Linux and CachyOS | 6.8.4 | The installer can offer missing packages through pacman. |
| Fedora KDE 45 | 6.8.1 | Install the [Fedora build tools](saikot1/distribution/README.md#fedora-kde-45). |
| Kubuntu 26.04 LTS | 6.6.6 | Install the [Ubuntu packages](saikot1/distribution/README.md#kubuntu-2604-lts). Menus use Breeze. |
| Bazzite KDE 45 | 6.8.4 | Add `--bazzite` to use temporary signed Fedora packages. |
| NixOS 26.11 with Plasma | 6.8.4 | Add `--nixos` to build the tools with your system’s nixpkgs. |

## On the desktop

- **Glass** — Adjust blur and refraction for windows and panels in System Settings → Saiko T1. The [C++ KWin effect](saikot1/optics/saikot1glass.cpp) adapts [Cutefish’s OpenGL shader](https://github.com/cutefishos/cutefish-compositor/blob/1140e1204f21f9ba75d1221a5c87db1da2d8cf66/src/render/shaders/glass_fragment_shader.glsl). KWin’s built-in blur is the fallback.
- **Wallpaper accents** — A [Python service](saikot1/profile_switch.py) updates selection colors, links and icon details when your wallpaper changes.
- **Panels** — Qt Quick and Kirigami widgets show temperatures, gaming controls, media, weather and the system tray. Aurorae draws title bars and KDE Union styles menus where available.
- **Dolphin** — Select a local file and press **Space** to preview it. Press **Esc** to close it.

## Install or update

Run as your regular user in Plasma. You can install directly from GitHub with curl:

```bash
curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash
```

The curl script detects your system. It installs the missing packages with your package manager after a sudo prompt, selects the Bazzite or NixOS mode when needed, and then starts the installer.

Or download the installer and run it locally. On Bazzite and NixOS, insert the option from the table immediately after the filename in each command.

```bash
bash Saiko-T1-Setup.sh --check
bash Saiko-T1-Setup.sh
```

To pass options to the curl installer, add `bash -s --` after the pipe, for example `curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash -s -- --check`.

To update both themes while keeping your current layout and settings, run `bash Saiko-T1-Setup.sh --update` with the latest installer. From 1.6.2 you can also use **System Settings → Saiko T1 → Appearance → Check for updates**. Sign out and back in after installing or updating.

For the extracted Desktop archive or source ZIP, use `bash install.sh`. Login and boot themes are separate.
