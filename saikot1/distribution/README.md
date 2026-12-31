# Install Saiko T1 for KDE Plasma 6

Use a Wayland session with Plasma, KWin and a systemd user manager. The tested systems below are x86-64. The Ubuntu target is **Kubuntu 26.04 LTS** with Plasma. GNOME and Plasma 5 are unsupported.

Install directly from GitHub with curl. The command detects your system, installs missing packages with your package manager after a sudo prompt, selects the Bazzite or NixOS mode when needed, downloads the latest release installer, checks its SHA-256 digest and runs it as your regular user:

```bash
curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash
```

Supported package managers are pacman for Arch Linux and CachyOS, dnf for Fedora KDE 45, and apt for Kubuntu 26.04. Other systems with the same package manager families are tried with a warning. Bazzite and NixOS need no extra packages and use their own temporary or Nix toolchains.

To pass options, add `bash -s --` after the pipe, for example `bash -s -- --check` or `bash -s -- --update`.

Or download [Saiko-T1-Setup.sh](https://github.com/SashaMelbourne/Saiko-T1/releases/latest/download/Saiko-T1-Setup.sh). Run it as your regular user from the download folder. For the extracted Desktop archive or source ZIP, use `bash install.sh` with the same options. Keep split archive parts and `SHA256SUMS` together.

## Language

Starting with 1.6.4, Saiko T1 uses Russian for Russian locales and English everywhere else. To update from an older Russian-only installer, download the latest installer and run it with `--update`. Sign out and back in to reload the widgets. The installer leaves your Plasma language settings unchanged.

## Prepare your system

### Arch Linux and CachyOS

The installer needs system Python, Pillow and dbus-python before it can open. On Arch Linux and CachyOS the graphical launcher can offer missing packages through KDialog and Konsole when pacman and sudo are available. In Konsole, sudo handles authentication and pacman asks for confirmation. Command-line actions such as `--check`, `--update`, `--install-only` and `--restore` do not offer to install packages.

If the launcher reports missing Python packages, run this in a terminal or ask your administrator to install them.

```sh
sudo pacman -S --needed python python-pillow python-dbus
/usr/bin/python3 -B -c 'import PIL, dbus'
```

Retry the installer as your regular user. If the imports still fail, check the system Python installation even if pacman reports that all three packages are installed.

### Fedora KDE 45

Install the development tools on a standard KDE desktop.

```bash
sudo dnf install gcc-c++ pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel \
  qt6-qttools qt6-qtshadertools qt6-qtshadertools-devel kf6-kcmutils-devel \
  kf6-kwindowsystem-devel kf6-kio-devel kf6-kcoreaddons-devel kf6-ki18n-devel \
  layer-shell-qt-devel libepoxy-devel libdrm-devel wayland-devel vulkan-headers \
  kwin-devel kdecoration-devel
```

### Kubuntu 26.04 LTS

Use the main and universe repositories. Menus and tooltips use Breeze when KDE Union is unavailable.

```bash
sudo apt update
sudo apt install g++ pkgconf qt6-base-dev qt6-declarative-dev libkf6windowsystem-dev \
  libkf6kcmutils-dev liblayershellqtinterface-dev qt6-shader-baker \
  qt6-image-formats-plugins qml-qt6 libvulkan-dev libkf6kio-dev kwin-dev \
  libkdecorations3-dev libepoxy-dev libdrm-dev libwayland-dev
```

### Bazzite KDE 45

Use `bash Saiko-T1-Setup.sh --bazzite --check` and then `bash Saiko-T1-Setup.sh --bazzite`. For updates use `bash Saiko-T1-Setup.sh --bazzite --update`.

Each run downloads Fedora build packages, verifies their signatures and mounts them temporarily with bubblewrap. This needs network access and unprivileged user namespaces. The system image stays unchanged. If package versions conflict, update Bazzite and reboot first. A plain `--check` skips the download.

### NixOS 26.11 with Plasma

Use `bash Saiko-T1-Setup.sh --nixos --check` and then `bash Saiko-T1-Setup.sh --nixos`. For updates use `bash Saiko-T1-Setup.sh --nixos --update`.

The first command uses `nix-build` and keeps the tools available for user services through a Nix store link in `$XDG_DATA_HOME/saiko-t1/nix-tools` (normally under `~/.local/share`). Set `<nixpkgs>` to the same revision as your running desktop. If you use flakes without a channel, set `export NIX_PATH=nixpkgs=/path/to/matching/nixpkgs` first. Rerun the update after changing KDE versions.

## Install and update

On Arch, CachyOS, Fedora and Kubuntu run the following commands. For Bazzite and NixOS use the commands above.

```bash
bash Saiko-T1-Setup.sh --check
bash Saiko-T1-Setup.sh
```

Choose Dark or Light. The installer adds both themes and keeps your wallpaper and pinned apps. Choose the existing panels or the Saiko T1 layout on a stock desktop. Sign out and back in to load the Qt plugins.

For an existing installation, download the latest installer and choose **Update** or run `bash Saiko-T1-Setup.sh --update`. This preserves your active theme, icons, panels and settings. Repeat the update to repair the same version. Downgrades are blocked.

From 1.6.2 you can also open **System Settings → Saiko T1 → Appearance → Check for updates**. The updater contacts GitHub on request, checks the download size and SHA-256 digest and asks you to confirm installation.

## Other options

| Option | Action |
| --- | --- |
| `--check` | Check dependencies, the active session and the Qt dialog warning without installing themes. |
| `--install-only` | Install both themes without switching. |
| `--dark` or `--light` | Install both themes and apply one. |
| `--keep-layout` | Keep the stock panel on first activation. |
| `--restore` | Disable integration and restore managed settings. Theme files remain available. No build flags are required. |

The optional glass effect requires compatible KWin development files and hardware acceleration. A `PlasmaQuick::Dialog.visible` warning does not block installation. The archive includes a source patch for developers using libplasma 6.8.4 and Qt 6.12. The installer never replaces libplasma. Login and boot themes are separate.
