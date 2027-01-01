#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
export LC_ALL=C.UTF-8
cd "$(dirname "$(realpath "$0")")"
root=$PWD
out=$PWD/build
mkdir -p "$out"
build_left() (
 cd shell/left
 mkdir -p build "$out/panel/SaikoLeft/Native"
 qtinc=$(pkg-config --variable=includedir Qt6Gui); qtver=$(pkg-config --modversion Qt6Gui)
 moc=$(pkg-config --variable=libexecdir Qt6Core)/moc
 read -r -a flags <<< "$(pkg-config --cflags Qt6Quick Qt6DBus Qt6Concurrent KF6WindowSystem)"
 for key in QtGui QtCore;do flags+=("-I$qtinc/$key/$qtver" "-I$qtinc/$key/$qtver/$key");done
 for key in shelf traymodel;do "$moc" -I. "${flags[@]}" "$key.h" -o "build/moc_$key.cpp";done
 "$moc" -I. "${flags[@]}" left.cpp -o build/left.moc
 g++ -std=c++20 -O1 -fPIC -shared -Wl,-z,defs "${flags[@]}" -Ibuild left.cpp -o "$out/panel/SaikoLeft/Native/libsaikoleft.so" $(pkg-config --libs Qt6Quick Qt6DBus Qt6Concurrent KF6WindowSystem) -lLayerShellQtInterface -ltaskmanager -lwayland-client
 cd ../release/device-approved-source
 mkdir -p out
 for name in PadSource BluetoothMice ChargeFeed; do "$moc" "src/$name.h" -o "out/moc_$name.cpp"; done
 "$moc" $(pkg-config --cflags Qt6Qml) src/plugin.cpp -o out/plugin.moc
 g++ -std=c++20 -Os -fPIC -fvisibility=hidden -Isrc -Iout -shared -Wl,-z,relro,-z,now,-z,defs src/{PadSource,BluetoothMice,ChargeFeed,plugin}.cpp out/moc_*.cpp -o "$out/panel/SaikoLeft/libsaikodevices.so" $(pkg-config --libs --cflags Qt6Qml Qt6DBus libudev)
 cd ../../bridge
 mkdir -p "$out/panel/ClockScene" "$out/panel/NotificationScene/Native"
 for name in notificationlink clocklink;do
   lib=ClockScene/libclocklink.so
   if [[ $name == notificationlink ]];then lib=NotificationScene/Native/libnotificationmaterial.so;fi
   "$moc" "$name.cpp" -o "$name.moc" $(pkg-config --cflags Qt6Quick Qt6DBus KWaylandClient)
   g++ -std=c++23 -O1 -fPIC -shared -Wl,-z,defs "$name.cpp" -o "$out/panel/$lib" $(pkg-config --libs --cflags Qt6Quick Qt6DBus KWaylandClient)
 done
 cp -R ../ui/. "$out/panel/"
 mkdir -p "$out/shaders"
 cd "$out/shaders"
 cp "$root/shell/"{panels_left/ui/CarouselEdgeFade.frag,panels_left/digits.frag,surfaces/glass/contents/ui/glass.glsl} .
 python3 -IB - "$root/shell/optics/optics.h" <<'PY'
from pathlib import Path
import sys
x=Path(sys.argv[1]).read_text()
i=x.index('float panelTransmission(')
Path('transmission.glsl').write_text(x[i:x.index('\n}',i)+2])
PY
 /usr/lib/qt6/bin/qsb --qt6 -o ../panel/SaikoLeft/ui/CarouselEdgeFade.frag.qsb CarouselEdgeFade.frag
 /usr/lib/qt6/bin/qsb --glsl '300 es,330,150' -o ../panel/SaikoLeft/ui/digits.frag.qsb digits.frag
 printf '.pragma library\nvar digitsReady = true\n' > ../panel/SaikoLeft/ui/Features.js
)
build_settings() (
 python3 -IB desktop/compiler.py
 cd "$out"
 echo '08e5995f07aa7cf534f68816b98eea6ee2d2dafcc8dcef2bc0556c9079a3b404  ../settings/systemsettings-6.8.4.tar.xz'|sha256sum --check -
 tar -xJf ../settings/systemsettings-6.8.4.tar.xz
 cd systemsettings-6.8.4
 cp -R "$root/settings/overlay/." .
 cmake -S . -B ../native-settings -G 'Unix Makefiles' -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="-O1 -DNDEBUG -ffile-prefix-map=$out=/saiko/settings" -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_AUTOGEN_PARALLEL=2 -DCMAKE_DISABLE_FIND_PACKAGE_KF6DocTools=ON
 cmake --build ../native-settings --target systemsettings --parallel 2
)
build_optics() (
 cd shell
 python3 -IB - <<'PY'
from pathlib import Path
import sys, json
root=Path.cwd()
sys.path.insert(0,str(root/'release'))
sys.path.insert(0,str(root))
from kwin_plugin import build_plugin
from style import compile_style
for path,name in [('optics','saikot1glass'),('release/clock-approved-source','saikot1clock')]:
 print(build_plugin(root.parent/'build/plugins',root/path,name,libraries=['-lkdecorations3']))
for f,key in [('tokens.json','SaikoT1'),('light-tokens.json','SaikoT1Light')]:
 compile_style(json.loads((root/f).read_text()),root.parent/'build/plugins/styles'/(key+'.so'),key)
PY
)
build_focus() (
 export FOCUS_PROJECT_ROOT=$root FOCUS_ASSET_ROOT=$root FOCUS_OUT=$out/focus
 python3 -IB browser-source/preview/build.py
)
build_search() ( bash build-native.sh )
if ! (($#)); then set -- left optics settings focus search;fi
for component in "$@"; do
 case "$component" in left|optics|settings|focus|search) ;; *) exit 2;; esac
 echo "Building $component"
 "build_$component"
 echo "Built $component"
done
