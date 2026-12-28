# Saiko T1 search for KRunner

The search bar matches the Saiko T1 window title bar's color and opacity. The KWin optical effect uses window saturation settings and retains shell blur for readable text. With adaptation enabled, more of the color of an already tinted window shows through. The empty field and expanded results use the same material.

On Plasma 6 Wayland, Saiko T1 Desktop installs both search palettes. Run `bash install.sh` from the extracted archive as your regular user. In a full project checkout, you can run `python3 -B saikot1/install.py` directly with the build dependencies installed. See the [platform instructions](../distribution/README.md) for Bazzite and NixOS. Choose the Saiko T1 Dark or Light global theme.

The build requires KRunner, the `plasma-krunner.service` user service, g++ with C++20, pkg-config, qmake6, moc and development files for Qt 6 QML, KWindowSystem 6 and LayerShellQt. The installer builds both backgrounds from the dock SVG files and installs them and the motion plugin in the user data directory. You can remove the source checkout after installation.

When you activate Saiko T1, the profile service adds `plasma-krunner.service.d/65-saiko-t1-search.conf` to your systemd user configuration. This drop-in adds a separate QML directory for KRunner alone. KRunner reads the current palette each time it opens after switching between Dark and Light. Its standard plugins, shortcuts and history stay intact. Press Down in an empty field to open history or type a question mark for help.

When you choose a different global theme or run `bash install.sh --restore`, the service removes its drop-in and restarts KRunner if it was running. It keeps installed theme files for later use and leaves `krunnerrc` and other service files alone. It also preserves a manually edited drop-in.

Run the Desktop installer again after updating Plasma Extras or replacing the dock SVG files.
