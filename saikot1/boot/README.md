# Saiko T1 for Plymouth on CachyOS

This component styles early boot before Plasma starts. Export and preliminary checks run as a regular user. Applying the system Plymouth theme and rebuilding boot images requires a separate `install` command. Switching desktop themes leaves boot unchanged.

A glass “C” from the [desktop shader](../surfaces/glass/contents/ui/crystal.frag) rotates slightly in the center of a dark gradient. Studio lighting brings out the facets. The light position and rotation loop smoothly over 60 frames. The export excludes user wallpapers, photos and screenshots. Early boot needs only the rendered PNG files and the stock Plymouth plugin.

## Build and check

Run these commands from the project root as a regular user.

```bash
package="$(nice -n 19 bash saikot1/boot/export.sh)"
printf '%s\n' "$package"
bash saikot1/boot/export.sh --verify "$package"
/usr/bin/python3 -I -B saikot1/boot/system.py plan "$package"
```

The commands print the full path to a new `saikot1` directory under `$XDG_CACHE_HOME` or `~/.cache`. Each build has its own directory. You can repeat verification with the same directory. Exit code 0 indicates success.

The export targets the installed `/usr/share/plymouth/themes/cachyos-bootanimation` theme and its `/usr/lib/plymouth/two-step.so` plugin. Building requires Bash, a C++17 compiler, pkg-config, Qt 6 Gui, libepoxy, Mesa with software OpenGL 4.4 and Plymouth headers. The script checks for `Qt6Gui`, `epoxy` and `ply-splash-graphics`. It builds a temporary tool in the cache and removes it on completion. To reproduce a build, use the same system library and local theme versions.

## Install on CachyOS with Limine

Installation supports the stock setup with `cachyos-bootanimation` explicitly selected, the `splash` kernel parameter, the `plymouth` mkinitcpio hook, `linux-cachyos` family kernels, the EFI system partition (ESP) at `/boot` and separate initramfs images without UKIs. **Use export only on other configurations.** The `plan` command reads publicly accessible settings and checks the package. Before applying changes, the installer needs administrator access to inspect a restricted ESP and all boot images.

Finish OS updates, connect power and prepare a recovery boot method. Make sure you trust `system.py`. In the same terminal, run these commands from the project root.

```bash
sudo /usr/bin/python3 -I -B "$PWD/saikot1/boot/system.py" install "$package"
sudo /usr/bin/python3 -I -B "$PWD/saikot1/boot/system.py" verify
```

1. The installer checks the export contents, each PNG's format and dimensions, permissions, paths, free space and the current theme in the boot images. The descriptor and six input assets come from the stock theme. The installer refuses to replace an unrelated `/usr/share/plymouth/themes/saikot1` directory.
2. It backs up the original `/etc/plymouth/plymouthd.conf`, `/boot/limine.conf` and current initramfs images, including existing backup images, in a private `/var/lib/saiko-t1-plymouth/backup-*` directory. It prints the path before switching. Keep backups private because boot images may contain system secrets.
3. It installs resources in `/usr/share/plymouth/themes/saikot1`, changes only the `Theme` setting and runs the stock `/usr/bin/limine-mkinitcpio` with its system hooks. This covers kernels without individual presets, boot entry updates and Limine checks.
4. Verification checks installed file hashes, the active theme and Limine paths. It uses `lsinitcpio --list` to confirm that every image includes the configuration, plugin and all 67 resources. Running the installer again with the same package only verifies it. Restore the original first to install a different version.

## Restore

Run this command from the project root.

```bash
sudo /usr/bin/python3 -I -B "$PWD/saikot1/boot/system.py" restore
```

Restore preserves subsequent changes to other Plymouth settings, selects the stock theme, rebuilds images for the **current** kernels and verifies the result. Only then does it remove verified Saiko T1 files. It keeps the backup directory. Manually copying old images over the ESP risks kernel version and Limine checksum mismatches.

If applying changes fails, the installer attempts to restore the stock theme automatically. **Do not reboot if restoration was interrupted or verification failed.** Resolve the cause, such as insufficient space, and repeat `restore`. An interrupted installation leaves a journal at `/var/lib/saiko-t1-plymouth/active.json`. Manually modified theme files or a damaged configuration backup block automatic removal. If the stock rebuild still fails, use CachyOS boot recovery tools.

## Contents and test coverage

- `saikot1.plymouth` preserves modes, fonts, layout and message behavior from the installed theme. Changes cover the name, description, target `ImageDir` and a gradient from `#202020` to `#101010`.
- The script generates transparent frames `throbber-00.png` through `throbber-59.png`. It renders each at 600 × 600 and downsamples to 300 × 300 pixels. On the tested Plymouth version, one loop lasts two seconds.
- Six stock PNG files for the password prompt, Caps Lock and keyboard layout come from the local installation. The repository excludes them. Verification compares these files and settings with the original CachyOS theme.
- The script checks frame count, dimensions, transparent edges and contents. It loads frames through `ply_throbber_load`, creates a `two-step` instance and checks for password and message handlers.

In a separate test on a 1280 × 720 virtual display, the stock plugin rendered the frames, a message and a password prompt with dummy dots. These checks do not boot the system or ask for a real password. Selecting a Plasma theme leaves this package inactive.

Test installation logic without elevated privileges or calls to real boot tools.

```bash
nice -n 19 /usr/bin/python3 -I -B saikot1/boot/test_system.py
```

The test creates a disposable tree with three kernels, a backup image and simulated Limine and Plymouth commands. It checks reinstallation, rebuild errors, interruptions, journal recovery, links, file substitution and preservation of unrelated settings. A real machine boot remains unverified.
