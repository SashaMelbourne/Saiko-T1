#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
if [[ ! -f saikot1/install.py && -f ../../saikot1/install.py ]]; then
    cd ../..
fi

ui() {
    local locale=${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}}
    case ${locale,,} in
        ru|ru[_.@-]*) printf '%s' "$2" ;;
        *) printf '%s' "$1" ;;
    esac
}

fail() {
    local message="${notice:+$notice$'\n\n'}$1"
    printf '%s\n' "$message" >&2
    if [[ $gui == yes && -z ${CI:-} && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] && command -v kdialog >/dev/null; then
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
guide='https://github.com/SashaMelbourne/Saiko-T1/blob/main/saikot1/distribution/README.md'
if (( $# == 0 )) || [[ $# == 1 && $1 == --gui ]]; then gui=yes; fi
[[ $EUID -ne 0 ]] || fail "$(ui 'Run the installer from your Plasma session without sudo.' 'Запустите установщик из своего сеанса Plasma без sudo.')"
[[ -f saikot1/install.py ]] || fail "$(ui 'Extract the entire archive before running install.sh.' 'Распакуйте весь архив перед запуском install.sh.')"
python=/usr/bin/python3
if [[ $bootstrap == nixos || -e /etc/NIXOS || -e /run/current-system/nixos-version ]]; then
    source saikot1/distribution/nixos.sh
else
    unset SAIKOT1_NIX_TOOLS
fi
# Do not require Python to identify a supported Arch desktop. ID_LIKE
# alone must never opt a derivative or immutable image into pacman.
arch=no
release=/etc/os-release
[[ -f $release ]] || release=/usr/lib/os-release
if [[ -z $bootstrap && -z ${SAIKOT1_NIX_TOOLS:-} ]]; then
    # Match the entire result so conflicting ID lines fail closed.
    case "$(grep '^ID=' "$release" 2>/dev/null || :)" in
        ID=arch|ID=cachyos|'ID="arch"'|'ID="cachyos"'|"ID='arch'"|"ID='cachyos'") arch=yes ;;
    esac
fi
[[ -x $python || $arch == yes ]] || fail "$(ui 'Saiko T1 requires Python 3.' 'Для Saiko T1 нужен Python 3.')"
if [[ $bootstrap == bazzite && ${1:-} != --restore ]]; then
    exec bash saikot1/distribution/bazzite.sh "$@"
fi
if [[ ${1:-} != --restore && $arch != yes ]]; then
    notice=$("$python" -B saikot1/distribution/compatibility.py)
fi
if [[ $gui == yes && $arch != yes && ${SAIKOT1_BAZZITE_BUILD:-} != 1 && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] &&
   "$python" -c 'import platform,sys; sys.exit(platform.freedesktop_os_release().get("ID")!="bazzite")'; then
    command -v kdialog >/dev/null || fail "$(ui 'Run the installer with --bazzite to download the temporary build tools.' 'Для загрузки временных инструментов сборки запустите установщик с параметром --bazzite.')"
    kdialog --title 'Saiko T1' --yesno "$(ui 'Download signed Fedora build tools for this installation? The temporary files will be removed afterwards. The system image will stay unchanged.' 'Скачать подписанные инструменты сборки Fedora для этой установки? Временные файлы будут удалены после установки. Образ системы останется без изменений.')" || exit 1
    exec bash saikot1/distribution/bazzite.sh "$@"
fi
if [[ $gui == yes && -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} && ${QT_QPA_PLATFORM:-} != offscreen ]]; then
    fail "$(ui 'Open the installer in a Plasma 6 session. To check dependencies in a terminal, run bash install.sh --check.' 'Откройте установщик в сеансе Plasma 6. Для проверки в терминале используйте bash install.sh --check.')"
fi
# Only offer distribution packages in interactive Arch sessions. The terminal
# owns authentication and pacman's confirmation. Never elevate the installer.
if [[ $gui == yes && $arch == yes && -z ${CI:-} && -f /etc/arch-release && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} &&
      -x /usr/bin/pacman && -x /usr/bin/kdialog && -x /usr/bin/konsole && -x /usr/bin/sudo ]]; then
    packages=(gcc pkgconf python python-pillow python-dbus python-gobject qt6-base
              qt6-tools qt6-declarative kwindowsystem kcmutils kirigami-addons libnotify
              union aurorae breeze layer-shell-qt kio qt6-shadertools qt6-imageformats vulkan-headers)
    mapfile -t missing < <(/usr/bin/pacman -T "${packages[@]}")
    if (( ${#missing[@]} )); then
        answer=0
        kdialog --title 'Saiko T1' --yes-label "$(ui 'Install packages' 'Установить пакеты')" --no-label "$(ui 'Skip' 'Пропустить')" \
            --cancel-label "$(ui 'Cancel' 'Отмена')" --yesnocancel "$(ui 'Packages for the theme and optional effects' 'Для темы и дополнительных эффектов доступны пакеты')

${missing[*]}

$(ui 'Open Konsole to install with pacman? Only system packages require administrator privileges.' 'Открыть Konsole для установки через pacman? Права администратора нужны только для системных пакетов.')" || answer=$?
        case $answer in
            0) konsole --separate -e /usr/bin/sudo /usr/bin/pacman -S --needed -- "${missing[@]}" &&
                   /usr/bin/pacman -T "${missing[@]}" >/dev/null ||
                   fail "$(ui 'Not all packages were installed. Check dependencies with bash install.sh --check.' 'Не все пакеты установлены. Проверьте зависимости командой bash install.sh --check.')" ;;
            1) ;; # Continue with the existing packages, subject to preflight.
            *) exit 0 ;;
        esac
    fi
fi
# Use the interpreter that will run the installed user services, even in a venv.
if [[ ! -x $python ]] || ! "$python" -B -c 'import PIL, dbus' 2>/dev/null; then
    if [[ $arch == yes ]]; then
        missing=()
        if [[ ! -x $python ]] || ! "$python" -B -c 'import sys' 2>/dev/null; then
            missing+=(python)
        else
            "$python" -B -c 'import PIL' 2>/dev/null || missing+=(python-pillow)
            "$python" -B -c 'import dbus' 2>/dev/null || missing+=(python-dbus)
        fi
        command_line='pacman -S --needed python python-pillow python-dbus'
        if [[ -x /usr/bin/sudo ]]; then command_line="sudo $command_line"; fi
        fail "$(ui 'Check system Python packages' 'Проверьте системные пакеты Python') — ${missing[*]:-python python-pillow python-dbus}"$'\n'"$(ui 'Run as administrator, then retry the installer as your regular user.' 'Выполните с правами администратора, затем повторите запуск установщика от обычного пользователя.')"$'\n'"$command_line"$'\n'"$guide"
    fi
    fail "$(ui 'Saiko T1 needs Python 3, Pillow and dbus-python. See the packages for your desktop at' 'Для Saiko T1 нужны Python 3, Pillow и dbus-python. Список пакетов для вашей системы')"$'\n'"$guide"
fi
cache=${XDG_CACHE_HOME:-"$HOME/.cache"}
mkdir -p -- "$cache"
work=$(mktemp -d -- "$cache/saikot1-install.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
if [[ -f saiko-t1-links.json && ${1:-} != --restore ]]; then
    "$python" -B saikot1/distribution/links.py "$work/tree" ||
        fail "$(ui 'The archive contains broken links. Download the full Desktop.tar.gz archive and extract it again.' 'Повреждены ссылки в архиве. Скачайте полный архив Desktop.tar.gz и распакуйте его заново.')"
    if [[ -d "$work/tree" ]]; then cd -- "$work/tree"; fi
fi
if [[ $gui == no ]]; then
    "$python" -B saikot1/install.py "$@"
else
    if ! command -v g++ >/dev/null || ! pkg-config --exists Qt6Widgets; then
        fail "$(ui 'Saiko T1 needs g++, pkg-config and Qt 6 Widgets development files. See the packages for your desktop at' 'Для Saiko T1 нужны g++, pkg-config и файлы разработки Qt 6 Widgets. Список пакетов для вашей системы')"$'\n'"$guide"
    fi
    versions=$("$python" -B saikot1/distribution/update.py --local) ||
        fail "$(ui 'Cannot read Saiko T1 versions. Check the package metadata.' 'Не удалось определить версии Saiko T1. Проверьте метаданные пакетов.')"
    printf '%s\n' "$(ui 'Starting the Saiko T1 installer…' 'Запускаю установщик Saiko T1…')"
    g++ -std=c++20 -fPIC saikot1/distribution/setup.cpp -o "$work/setup" $(pkg-config --cflags --libs Qt6Widgets) ||
        fail "$(ui 'Could not build the installer. Check dependencies with bash install.sh --check.' 'Не удалось собрать установщик. Проверьте зависимости командой bash install.sh --check.')"
    SAIKOT1_DISTRO_WARNING="$notice" SAIKOT1_VERSIONS="$versions" "$work/setup"
fi
