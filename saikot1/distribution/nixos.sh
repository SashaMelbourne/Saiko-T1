#!/bin/bash
# Sourced by the desktop installer on NixOS. Keep the environment rooted after logout.
[[ -e /etc/NIXOS || -e /etc/nixos || -e /run/current-system/nixos-version ]] || fail 'The --nixos option requires NixOS.'
profile="${XDG_DATA_HOME:-$HOME/.local/share}/saiko-t1/nix-tools"
system_kwin=$(readlink -e /run/current-system/sw/bin/kwin_wayland || :)
if [[ -n ${SAIKOT1_NIX_TOOLS:-} ]]; then
    tools=$(readlink -e -- "$SAIKOT1_NIX_TOOLS") || fail 'Cannot resolve the Nix tool environment.'
elif [[ ${1:-} == --restore && -x $profile/bin/saiko-t1-python ]]; then
    tools=$(readlink -e -- "$profile")
elif [[ $bootstrap == nixos ]]; then
    command -v nix-build >/dev/null || fail 'Enable nix-build and set NIX_PATH to your current nixpkgs.'
    mkdir -p -- "$(dirname "$profile")"
    [[ ! -e $profile || -L $profile ]] || fail "An existing directory blocks $profile."
    nix_args=()
    if [[ -n $system_kwin ]]; then nix_args=(--argstr systemKWin "$system_kwin"); fi
    nix-build saikot1/distribution/nixos.nix "${nix_args[@]}" --out-link "$profile" ||
        fail 'Could not build the Saiko T1 environment. Use the same nixpkgs revision as your running KDE desktop.'
    tools=$(readlink -e -- "$profile")
elif [[ -x $profile/bin/saiko-t1-python ]]; then
    tools=$(readlink -e -- "$profile")
else
    fail 'NixOS needs its own build environment. Run the installer with --nixos --check first.'
fi
[[ $tools == /nix/store/*-saiko-t1-tools && -x $tools/bin/saiko-t1-python ]] ||
    fail 'The selected Nix store path does not contain Saiko T1 tools.'
if [[ ${1:-} != --restore && -n $system_kwin && $system_kwin != "$(readlink -e "$tools/bin/kwin_wayland")" ]]; then
    fail 'KWin has changed. Run the new installer with --nixos and matching nixpkgs.'
fi
export SAIKOT1_NIX_TOOLS="$tools"
export PATH="$tools/bin:$PATH"
export PKG_CONFIG_PATH="$tools/lib/pkgconfig:$tools/share/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
export CPATH="$tools/include${CPATH:+:$CPATH}"
export LIBRARY_PATH="$tools/lib${LIBRARY_PATH:+:$LIBRARY_PATH}"
export NIX_LDFLAGS="-L$tools/lib -rpath $tools/lib ${NIX_LDFLAGS:-}"
export QML_IMPORT_PATH="$tools/lib/qt-6/qml${QML_IMPORT_PATH:+:$QML_IMPORT_PATH}"
export QT_PLUGIN_PATH="$tools/lib/qt-6/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
python="$tools/bin/saiko-t1-python"
