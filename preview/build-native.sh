#!/bin/bash
set -euo pipefail
b=$(realpath "$(dirname "$0")"); out="$b/build/native";mkdir -p "$out";cd "$b/search"
prefix=$(pkg-config --variable=includedir KF6CoreAddons); include=$(dirname "$prefix"); [[ -d $include/KRunner ]] || include="$prefix/KF6"
flags=("-I$include/KConfig" "-I$include/KI18n" "-I$include" "-I$include/KRunner" "-I$include/KConfigCore" -Isrc)
read -r -a qtflags <<< "$(pkg-config --cflags Qt6Widgets Qt6Quick Qt6Network Qt6DBus KF6WindowSystem KF6CoreAddons)"
read -r -a libs <<< "$(pkg-config --libs Qt6Widgets Qt6Quick Qt6Network Qt6DBus KF6WindowSystem KF6CoreAddons)"
for name in searchengine deepseekprovider; do "$(pkg-config --variable=libexecdir Qt6Core)/moc" "${qtflags[@]}" "${flags[@]}" "src/$name.h" -o "$out/moc_$name.cpp";done
"$(pkg-config --variable=libexecdir Qt6Core)/moc" "${qtflags[@]}" "${flags[@]}" materialbridge.h -o "$out/moc_materialbridge.cpp"
compile=("${CXX:-g++}" -std=c++20 -O2 -fPIC "${qtflags[@]}" "${flags[@]}")
for src in src/searchengine.cpp src/deepseekprovider.cpp "$out/moc_searchengine.cpp" "$out/moc_deepseekprovider.cpp" "$out/moc_materialbridge.cpp"; do "${compile[@]}" -c "$src" -o "$out/$(basename "${src%.cpp}").o"; done
link=("$out/searchengine.o" "$out/moc_searchengine.o" "$out/deepseekprovider.o" "$out/moc_deepseekprovider.o" -lKF6Runner -lKF6ConfigCore -lKF6I18n "${libs[@]}")
"${compile[@]}" main.cpp "$out/moc_materialbridge.o" "${link[@]}" -lLayerShellQtInterface -o "$out/saiko-search"
mkdir -p "$out/ui"; cp -R ui/. "$out/ui/"
