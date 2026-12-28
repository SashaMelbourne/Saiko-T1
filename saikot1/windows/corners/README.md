# Saiko T1 rounded window corners

The `saikot1corners` effect uses the title bar radius from both palettes, currently 12 logical pixels. KWin smooths all four window corners together with the frame. This removes bright steps at the blur boundary in the upper Aurorae corners. If an application has already made pixels transparent at a larger radius, the compositor cannot restore them.

The effect skips panels, popup menus, tooltips and fullscreen, maximized or tiled windows. It removes its mask when you change the Aurorae decoration or disable the effect. Application files stay unchanged.

A full theme installation builds the plugin automatically when dependencies are available. Choosing Saiko T1 enables the managed copy. Returning to the previous theme disables it. The installer preserves separately installed copies and explicit opt-outs in KWin settings.

## Standalone build

Tested with KWin 6.8.4 on Wayland with OpenGL. Install headers for your running KWin version, Qt 6, KF6, KDecoration3, Wayland, libdrm and epoxy. You also need Python 3, pkg-config and g++ with C++23. Rebuild after updating KWin because the compiled library is tied to its KWin version.

Run these commands from the project root in a session that already includes the user Qt plugin directory in `QT_PLUGIN_PATH`.

```sh
python3 -B saikot1/windows/corners/build.py "$HOME/.local/lib/qt6/plugins"
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectSupported saikot1corners
```

If the result is `true`, enable the effect under **Desktop Effects**. Check whether the plugin has loaded with this command.

```sh
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded saikot1corners
```

## Disable without restarting

```sh
kwriteconfig6 --file kwinrc --group Plugins --key saikot1cornersEnabled --delete
qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect saikot1corners
```
