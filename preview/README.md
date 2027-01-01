# Saiko T1 2.0.0-rc.1

This opt-in preview targets **Arch Linux and CachyOS, x86-64, Plasma Wayland 6.8.4 with Qt 6.12.1**. Test in a separate account or snapshot. For daily use keep [Desktop 1.6.5](https://github.com/SashaMelbourne/Saiko-T1/releases/tag/v1.6.5). The normal Settings updater follows the stable channel.

## Changes from 1.6.5

* Left uses the four existing Saiko panel hosts. It includes a clock, task list, application catalog, tray and device overview. Native panels stay in place until the receipt, manifest, ABI stamp and files validate. The original layout remains available.
* Saiko System Settings builds the KDE client and Saiko KCM locally. Choose Left, Clear or Regular materials for supported surfaces and optional local game history. The clock uses the approved effect, with ordinary digits as fallback.
* Start Saiko Focus and Saiko Spotlight from Applications. Focus builds against the distribution's Qt WebEngine with its sandbox enabled. It has a separate RC data directory. Close other Focus and System Settings instances before testing.

## Requirements

Use a regular Plasma user with default XDG home directories on one Linux filesystem. Allow at least 6 GiB free and back up your profile before starting. Use a matching system toolchain and the [Desktop dependencies](../saikot1/distribution/README.md). Additional build inputs include Python 3.11+, Bash, GNU tar and coreutils, xz, make, CMake, extra-cmake-modules, GCC with C++20, pkgconf, Vulkan headers, Qt 6 base, tools, declarative, shader tools, WebEngine and Wayland, matching private headers, Plasma Workspace, KWin, LayerShellQt, KDecoration, Kirigami, KDE Frameworks 6 including KRunner, KDBusAddons, KCMUtils, KConfig, KI18n, KWindowSystem, KCoreAddons and libudev. For a full list, review [the build](native.sh) and KDE's bundled CMake files. No third-party SDK or prebuilt RC plugin is required. Review any Desktop dependency prompt yourself.

## Explicit installation

Download the [versioned Setup](https://github.com/SashaMelbourne/Saiko-T1/releases/download/v2.0.0-rc.1/Saiko-T1-2.0.0-rc.1-Setup.sh) and its [SHA-256 file](https://github.com/SashaMelbourne/Saiko-T1/releases/download/v2.0.0-rc.1/Saiko-T1-2.0.0-rc.1-Setup.sh.sha256). Compare against the release notes. Run from the directory containing both files.

```bash
file=Saiko-T1-2.0.0-rc.1-Setup.sh
sha256sum --check "$file.sha256"
bash "$file" --help
```

Choose **one** command. Each install compiles the preview locally. An optional `bash "$file" --check` also compiles it, without applying it.

* Fresh Light with Left — `bash "$file" --light --t1-layout`
* Fresh Dark with Left — `bash "$file" --dark --t1-layout`
* Fresh with your current panel layout — `bash "$file" --dark --keep-layout`
* Upgrade unmodified Desktop 1.6.5 while keeping the layout — `bash "$file" --update`
* Upgrade and explicitly enable Left on the four-host Saiko layout — `bash "$file" --update --left`

Log out and back in. Run `bash "$file" --status` to validate staged files. Check the visible panel and open Settings, Focus and Spotlight. Status alone cannot confirm a running compositor effect. Settings still identifies the base as 1.6.5.

## Recovery

Close the preview applications. To request standard panels at the next login, create an empty file named `~/.config/saiko-t1/left-recovery`. Keep that file only while needed. Run `bash "$file" --rollback` and log out and back in. This returns to Desktop 1.6.5, including after a fresh install. A fresh setup first runs the original stable installer, so a failed preview may leave that stable installation. The original stable installer handles failures inside its own phase. The preview keeps a private recovery record before replacing files. On interruption use the **same Setup** to roll back. If it reports edited files, back up your work and resolve the conflict first. Do not mix stable updates, restore or other RC builds with an active preview.

After returning to stable, use the [1.6.5 Setup](https://github.com/SashaMelbourne/Saiko-T1/releases/download/v1.6.5/Saiko-T1-Setup.sh) with `--restore` to disable Desktop integration. That operation retains theme files. Rollback retains user data, including any RC browser data, settings and local summaries.

## Privacy and limitations

Local game recording is off by default. When enabled in Settings, it checks game processes every two seconds and stores up to 20 summaries locally. Gaming mode can still detect games for its own operation. The preview has no paid AI backend, private model, API keys or HID command client. Spotlight uses local KRunner providers, which follow the system's own settings. The optional local intent service and TVmaze catalog each require explicit user configuration. Currency results are cache-only. Focus accesses websites and search engines you use. Its separate profile under `~/.local/share/org.saiko.Focus.RC1` may restore open tabs.

* KWin optical glass needs compatible hardware OpenGL. Software rendering uses fallback materials. A clock glyph and material preference alone do not prove GPU rendering.
* Known limitations include Focus scrolling, contrast above complex backgrounds and clock details. The latest experimental changes to these areas are excluded. Application icons depend on the system theme. Neutral glyphs replace optional branded artwork.
* Keep this preview on its matching Plasma, KWin and Qt versions. Roll back before upgrading the desktop stack. Nonstandard panel arrangements, mixed-version systems, real gameplay, other distributions and hardware-specific behavior require separate testing.

## Source

The base is the exact [1.6.5 Setup](https://github.com/SashaMelbourne/Saiko-T1/releases/tag/v1.6.5). The package builder checks its digest. From a Git checkout of this tag run `python3 -IB preview/package.py /path/to/1.6.5/Saiko-T1-Setup.sh /path/to/empty-output-directory`. The output embeds the public base and source for the new components. See [NOTICE](NOTICE.md) for attribution and modifications.
