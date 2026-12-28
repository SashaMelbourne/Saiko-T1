#!/bin/bash
# Compile in a private temporary directory. Do not install this probe.
set -eu
dest=$(mktemp -d /tmp/saikot1-menuprobe.XXXXXXXX)
cp "$(dirname "$0")/menuprobe.cpp" "$dest/"
cd "$dest"
mkdir -p plugin/generic
echo '{"Keys":["menuprobe"]}' > menuprobe.json
/usr/lib/qt6/moc $(pkg-config --cflags Qt6Widgets Qt6Quick) menuprobe.cpp -o menuprobe.moc
g++ -std=c++20 -shared -fPIC menuprobe.cpp $(pkg-config --cflags --libs Qt6Widgets Qt6Quick) -o plugin/generic/menuprobe.so
printf '%s\n' "$dest/plugin"
