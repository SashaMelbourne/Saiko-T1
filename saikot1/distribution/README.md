# Saiko T1 for KDE Plasma 6

**Platform support.** Saiko T1 targets CachyOS and Arch Linux with KDE Plasma 6. Ubuntu and other distributions are unsupported. The installer warns you before installation. Passing `--check` on another distribution does not guarantee compatibility.

## Install

Download [Saiko-T1-Setup.sh](https://github.com/SashaMelbourne/Saiko-T1/releases/latest/download/Saiko-T1-Setup.sh). In the download folder, run the installer as your regular user.

```bash
bash Saiko-T1-Setup.sh --check
bash Saiko-T1-Setup.sh
```

If you downloaded the Desktop archive or a source ZIP, extract it and run `bash install.sh` instead. For a split archive, keep all `saiko-t1.partNNN` files and `SHA256SUMS` next to `install.sh`.

Choose Dark or Light. Both themes are installed. You can keep your current panels or switch to the dock and three top panels on a standard Plasma layout. The installer preserves your wallpaper and pinned apps. Sign out and back in after installation so Qt and Plasma can load the new components.

## Update an existing installation

Download the new installer and open it. Leave the theme selection unchanged and choose **Update**. For a terminal update, run `bash Saiko-T1-Setup.sh --update` or `bash install.sh --update` from the new extracted package. An older installer only contains its own release.

Starting with 1.6.2, open **System Settings → Saiko T1 → Appearance → Check for updates**. GitHub is contacted only when you request it. Choose the new version to download it. The updater verifies the file size and SHA-256 digest before opening the installer. Confirm the update there.

Both methods update Dark and Light together. Your current theme, panel layout, pinned apps, wallpaper, and settings stay in place. Sign out and back in to reload Qt and Plasma. To repair the same version, run the update again. Downgrades are blocked.

## Options

Both scripts accept the same options.

| Option | Action |
| --- | --- |
| `--check` | Identify the distribution and check dependencies, the Plasma session, and the Qt dialog warning without installing. |
| `--update` | Update both installed themes from this package without changing the active theme or layout. |
| `--install-only` | Install or update both themes without switching themes. |
| `--dark` or `--light` | Install both themes and apply the selected one. |
| `--keep-layout` | Keep the stock panel on first activation. |
| `--restore` | Disable the integration and restore managed settings. Theme files remain available. |

## Requirements

Tested on CachyOS with Plasma 6.8 and Qt 6.12 on Wayland. Run `--check` for the dependencies needed on your system. On Arch and CachyOS, the graphical installer can offer to install missing packages through pacman. Only the package manager needs administrator privileges.

The optional dialog check uses `qml6` to open a hidden KDE dialog. A warning about `PlasmaQuick::Dialog.visible` does not prevent installation. The Desktop archive includes `saikot1/distribution/libplasma-6.8.4-visible.patch` for developers rebuilding libplasma 6.8.4 with Qt 6.12. The installer never applies the patch or replaces libplasma.

Login and boot themes are separate from the desktop installation.
