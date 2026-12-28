#!/bin/bash
set -euo pipefail
out=$(realpath -m "$1")
mkdir "$out"
cd "$(dirname "$0")/../.."
tar --sort=name --mtime=@0 --owner=0 --group=0 -cf - \
    saikot1/plasmalogin/{prepare.py,LoginSurface.qml,LoginAction.qml,select_scene.py,configure.py,launch.sh,80-saikot1.conf} \
    saikot1/optics/LICENSE.cutefish \
    saikot1/surfaces/glass/contents/ui/{Glass.qml,GlassProfile.qml,LoginBackdrop.qml,GlassClock.qml,ClockDate.qml,Inter-Regular.ttf,Inter-SemiBold.ttf,LICENSE.Inter,Cachy.svg,glass.vert,glass.glsl,crystal.frag,clock.frag} \
    saikot1/sddm/theme/{form.frag,FormGlass.qml,LoginGlyph.qml,LoginDeparture.qml} |gzip -n >"$out/saikot1-visuals.tar.gz"
hash=$(sha256sum "$out/saikot1-visuals.tar.gz" | cut -d' ' -f1)
sed "s/@VISUAL_HASH@/$hash/" saikot1/plasmalogin/PKGBUILD.in >"$out/PKGBUILD"
echo "$out"
