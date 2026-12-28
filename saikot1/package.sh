#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 -B saikot1/kit/build.py
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
archive=Saiko-T1-Desktop.tar.gz
setup=Saiko-T1-Setup.sh
cp saikot1/distribution/{install.sh,README.md} "$stage"
cp saikot1/distribution/gitignore "$stage/.gitignore"
tar --sort=name --mtime=@0 --owner=0 --group=0 -cf - \
    --exclude=__pycache__ --exclude='*.pyc' \
    SAIKO-T1.md Saiko-T1-UI-Kit.html saikot1 org.saiko.paneltype org.saiko.weather org.saiko.calendar org.saiko.temps org.saiko.player org.saiko.gaming org.saiko.downloads widgets/shared widgets/tests/{fixture,interaction,player,test_temps}.py org.saiko.trayicons \
    org.saiko.t1.dark SaikoT1Dark.colors saiko-t1-dock Saiko-T1-Dark \
    org.saiko.t1.light SaikoT1Light.colors saiko-t1-dock-light Saiko-T1-Light Saiko-T1 \
    -C "$stage" README.md install.sh .gitignore | gzip -n -1 > "$stage/$archive"
tar -tzf "$stage/$archive" > /dev/null
digest=$(sha256sum < "$stage/$archive")
digest=${digest%% *}
{
    sed "s/^payload=''$/payload='$digest'/" saikot1/distribution/upload.sh
    printf '%s\n' '__SAIKOT1_ARCHIVE__'
    cat "$stage/$archive"
} > "$stage/$setup"
chmod 755 "$stage/$setup"
(cd "$stage"; sha256sum "$setup"; printf '%s  %s\n' "$digest" "$archive") > "$stage/Saiko-T1-SHA256SUMS"
mv "$stage/$setup" "$stage/Saiko-T1-SHA256SUMS" .
mv "$stage/$archive" .
if [[ ${1:-} == --github ]]; then
    # Always export to a new directory. Preserve any .git metadata or changes in prior exports.
    out=${2:-Saiko-T1-GitHub}
    mkdir "$out"
    tar -xzf "$archive" -C "$out"
    cp saikot1/distribution/github.md "$out/README.md"
    python3 -B saikot1/distribution/links.py --index "$out"
    web="${out}-Upload"
    mkdir "$web"
    split -b 19M -a 3 -d "$archive" "$web/saiko-t1.part"
    cp saikot1/distribution/upload.sh "$web/install.sh"
    sed -e 's@^2\. Распакуйте весь архив в домашнюю папку\.@2. Распакуйте весь ZIP в домашнюю папку. Оставьте все части `saiko-t1.partNNN` и `SHA256SUMS` рядом с `install.sh`.@' \
        -e 's@^-[[:space:]]*\[KRunner\](saikot1/runner/README.md)@- KRunner@' \
        -e '/^## Вход и ранняя загрузка/,/^## Что меняется при выборе темы/{ /^## Что меняется при выборе темы/!d; }' \
        -e '/^\[Устройство темы\]/,$d' saikot1/distribution/README.md > "$web/README.md"
    (cd "$web"; sha256sum saiko-t1.part??? > SHA256SUMS)
fi
