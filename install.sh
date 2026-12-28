#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if [[ ! -f saikot1/install.py && -f ../../saikot1/install.py ]]; then
    cd ../..
fi

fail() {
    local message="${notice:+$notice$'\n\n'}$1"
    printf '%s\n' "$message" >&2
    if [[ $gui == yes && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] && command -v kdialog >/dev/null; then
        kdialog --title 'Saiko T1' --error "$message" || :
    fi
    exit 1
}

bootstrap=
case ${1:-} in
    --bazzite|--nixos) bootstrap=${1#--}; shift ;;
esac
gui=no
notice=
if (( $# == 0 )) || [[ $# == 1 && $1 == --gui ]]; then gui=yes; fi
[[ $EUID -ne 0 ]] || fail 'Запустите установщик из своего сеанса Plasma без sudo.'
[[ -f saikot1/install.py ]] || fail 'Распакуйте весь архив перед запуском install.sh.'
python=/usr/bin/python3
if [[ $bootstrap == nixos || -e /etc/NIXOS || -e /run/current-system/nixos-version ]]; then
    source saikot1/distribution/nixos.sh
else
    unset SAIKOT1_NIX_TOOLS
fi
[[ -x $python ]] || fail 'Saiko T1 requires Python 3.'
if [[ $bootstrap == bazzite && ${1:-} != --restore ]]; then
    exec bash saikot1/distribution/bazzite.sh "$@"
fi
if [[ ${1:-} != --restore ]]; then
    notice=$("$python" -B saikot1/distribution/compatibility.py)
fi
if [[ $gui == yes && ${SAIKOT1_BAZZITE_BUILD:-} != 1 && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] &&
   "$python" -c 'import platform,sys; sys.exit(platform.freedesktop_os_release().get("ID")!="bazzite")'; then
    command -v kdialog >/dev/null || fail 'Run the installer with --bazzite to download the temporary build tools.'
    kdialog --title 'Saiko T1' --yesno 'Download signed Fedora build tools for this installation? The temporary files will be removed afterwards. The system image will stay unchanged.' || exit 1
    exec bash saikot1/distribution/bazzite.sh "$@"
fi
if [[ $gui == yes && -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} && ${QT_QPA_PLATFORM:-} != offscreen ]]; then
    fail 'Откройте установщик в сеансе Plasma 6. Для проверки в терминале используйте bash install.sh --check.'
fi
# Only offer distribution packages in interactive Arch sessions. The terminal
# owns authentication and pacman's confirmation. Never elevate the installer.
if [[ $gui == yes && -z $notice && -f /etc/arch-release && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} &&
      -x /usr/bin/pacman && -x /usr/bin/kdialog && -x /usr/bin/konsole && -x /usr/bin/sudo ]]; then
    packages=(gcc pkgconf python python-pillow python-dbus python-gobject qt6-base
              qt6-tools qt6-declarative kwindowsystem kcmutils kirigami-addons libnotify
              union aurorae breeze layer-shell-qt kio qt6-shadertools qt6-imageformats vulkan-headers)
    mapfile -t missing < <(/usr/bin/pacman -T "${packages[@]}")
    if (( ${#missing[@]} )); then
        answer=0
        kdialog --title 'Saiko T1' --yes-label 'Установить пакеты' --no-label 'Пропустить' \
            --cancel-label 'Отмена' --yesnocancel "Для темы и дополнительных эффектов доступны пакеты

${missing[*]}

Открыть Konsole для установки через pacman? Права администратора нужны только для системных пакетов." || answer=$?
        case $answer in
            0) konsole --separate -e /usr/bin/sudo /usr/bin/pacman -S --needed -- "${missing[@]}" &&
                   /usr/bin/pacman -T "${missing[@]}" >/dev/null ||
                   fail 'Не все пакеты установлены. Проверьте зависимости командой bash install.sh --check.' ;;
            1) ;; # Continue with the existing packages, subject to preflight.
            *) exit 0 ;;
        esac
    fi
fi
# Use the interpreter that will run the installed user services, even in a venv.
if ! "$python" -c 'import PIL, dbus' 2>/dev/null; then
    fail 'Saiko T1 needs Python 3, Pillow and dbus-python. See the packages for your desktop at
https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/distribution/README.md'
fi
cache=${XDG_CACHE_HOME:-"$HOME/.cache"}
mkdir -p -- "$cache"
work=$(mktemp -d -- "$cache/saikot1-install.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
if [[ -f saiko-t1-links.json && ${1:-} != --restore ]]; then
    "$python" -B saikot1/distribution/links.py "$work/tree" ||
        fail 'Повреждены ссылки в архиве. Скачайте полный архив Desktop.tar.gz и распакуйте его заново.'
    if [[ -d "$work/tree" ]]; then cd -- "$work/tree"; fi
fi
if [[ $gui == no ]]; then
    "$python" -B saikot1/install.py "$@"
else
    if ! command -v g++ >/dev/null || ! pkg-config --exists Qt6Widgets; then
        fail 'Saiko T1 needs g++, pkg-config and Qt 6 Widgets development files. See the packages for your desktop at
https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/distribution/README.md'
    fi
    versions=$("$python" -B saikot1/distribution/update.py --local) ||
        fail 'Cannot read Saiko T1 versions. Check the package metadata.'
    printf '%s\n' 'Запускаю установщик Saiko T1…'
    g++ -std=c++20 -fPIC saikot1/distribution/setup.cpp -o "$work/setup" $(pkg-config --cflags --libs Qt6Widgets) ||
        fail 'Не удалось собрать установщик. Проверьте зависимости командой bash install.sh --check.'
    SAIKOT1_DISTRO_WARNING="$notice" SAIKOT1_VERSIONS="$versions" "$work/setup"
fi
