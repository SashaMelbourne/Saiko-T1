{ pkgs ? import <nixpkgs> {}, systemKWin ? null }:
let
  kde = pkgs.kdePackages;
  python = pkgs.python3.withPackages (p: [ p.pillow p.dbus-python p.pygobject3 ]);
  libraries = (with kde; [
    qtbase qtdeclarative qttools qtshadertools qtwayland qtsvg
    kwindowsystem kcmutils kcoreaddons kconfig kio ki18n layer-shell-qt
    kwin kdecoration kglobalaccel kirigami.unwrapped ksvg libplasma
  ]) ++ (with pkgs; [ libepoxy libdrm wayland libxkbcommon libxcb libglvnd vulkan-headers ]);
in if systemKWin != null && systemKWin != "${kde.kwin}/bin/kwin_wayland" then
  throw "The selected nixpkgs supplies a different KWin build. Use the revision of your current NixOS system."
else pkgs.buildEnv {
  name = "saiko-t1-tools";
  paths = [ pkgs.bash pkgs.coreutils python pkgs.pkg-config pkgs.stdenv.cc pkgs.libnotify pkgs.dbus ]
    ++ (with kde; [ plasma-workspace kde-cli-tools kirigami-addons aurorae breeze union kservice ])
    ++ libraries ++ map pkgs.lib.getDev libraries;
  pathsToLink = [ "/bin" "/lib" "/libexec" "/include" "/share/union" "/share/pkgconfig" ];
  ignoreCollisions = true;
  # The worker must be usable by systemd after the download has gone away.
  postBuild = ''
    ln -s qdbus "$out/bin/qdbus6"
    ln -s qml "$out/bin/qml6"
    ln -s qsb "$out/bin/qsb6"
    cat > "$out/bin/saiko-t1-python" <<EOF
#!${pkgs.runtimeShell}
export SAIKOT1_NIX_TOOLS="$out"
export PATH="$out/bin:\$PATH"
exec "$out/bin/python3" "\$@"
EOF
    chmod +x "$out/bin/saiko-t1-python"
  '';
}
