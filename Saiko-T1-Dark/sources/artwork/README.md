# Saiko T1 icon sources

`../linux.json` maps each additional application icon to its source file and KDE names. `sources.json` lists upstream projects, versions and license information from the packages. Independent projects and trademarks belong to their respective owners. This theme is an unofficial adaptation.

- `Arch` contains icons from Arch Linux application packages, including OBS Studio, GIMP, Inkscape and GNOME applications. The package license lists are provided for reference. See the SVG files and upstream projects for individual terms and attribution.
- Papirus Development Team, Papirus 20260801, GPL 3.0. The theme uses vector marks from `Papirus/64x64/apps`.
- `Devicon` contains sources from Devicon 2.18.0 and its `LICENSE` file. `Tela-circle` contains marks from vinceliuice's project. `Breeze` contains KDE icons and folder artwork sources. The theme uses only the inner symbol from each KDE folder.
- The blue three-dimensional [Flatpak Project](https://flatpak.org/press/) icon uses the cube geometry from `logo-black.svg`. See the source metadata for the license. The Pamac icon comes from [Manjaro](https://github.com/manjaro/pamac).

The Saiko T1 Dark variants were built locally with changes to materials, lighting, optical size and layer depth. The original marks, modified versions and accompanying notices retain their respective projects' terms. See `../relief.cpp` and `../grid.h` for relief rendering and `../export.cpp` for size export. The renderer takes the path to `linux.json`, this directory and the output directory. It requires C++20, OpenMP, Qt 6 Gui, Qt 6 Xml and librsvg.

## KDE Plasma

`Breeze/apps` and `Breeze/controls` contain original SVG files from the local KDE breeze-icons 6.33.0-1.1 package. Credits go to KDE contributors and the authors named in the files. The `licenses` directory includes the package terms LGPL-3.0-or-later and LGPL-2.1-only. See the [upstream project](https://invent.kde.org/frameworks/breeze-icons).

Saiko T1 variants build from unmodified sources. Application icons use the layers, lighting and materials in `relief.cpp`. For monochrome actions, `redraw.cpp` extracts outlines and translucent layers, aligns optical size and line weight and rounds corners. `kde-controls.json` maps files to actions. Entries with `@` refer to existing Saiko T1 artwork. Original interface drawings live in `outline.mjs`, `system.mjs`, `tray.mjs` and `kde.mjs`.

## Browser and AI

`Clients` contains original marks for [Helium](https://helium.computer/brand), [Claude](https://claude.com/), [OpenCode](https://opencode.ai/brand), [DeepSeek](https://www.deepseek.com/) and [Alice](https://alice.yandex.ru/) along with variants on backplates. `Lobe` contains paths from [Lobe Icons](https://github.com/lobehub/lobe-icons) under the included [MIT license](licenses/Lobe-icons-MIT.txt). The tray outlines were drawn separately on a 24 × 24 grid.

## Steam games

[chart.json](Steam/chart.json) records 15 games from [Valve's Steam Deck chart](https://store.steampowered.com/charts/steamdecktopplayed/pastmonth?l=english) for November 27 through December 26, 2026. Rankings apply to Steam Deck. Each entry includes the Steam AppID, title and original ICO URL on Steam's network. File identifiers came from the `clienticon` field through the [SteamCMD API](https://steamcmd.net/).

The set includes 14 vector adaptations and one portrait. Automatically processed PNG files are excluded. The Disco Elysium icon uses a detail from the official cover on Steam. Rights to artwork and trademarks remain with their owners.

`game.h` defines silhouette and optical size. `material.h` creates the soft relief. When games are installed, the user service reads local images without downloading files.
