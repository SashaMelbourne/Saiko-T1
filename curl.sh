#!/bin/bash
# Detect the system, install needed packages and run the latest Saiko T1 installer.
set -euo pipefail

ui() {
    local locale=${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}}
    case ${locale,,} in
        ru|ru[_.@-]*) printf '%s' "$2" ;;
        *) printf '%s' "$1" ;;
    esac
}

fail() {
    printf '%s\n' "$1" >&2
    if [[ -z ${CI:-} && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] && command -v kdialog >/dev/null; then
        kdialog --title 'Saiko T1' --error "$1" || :
    fi
    exit 1
}

[[ $EUID -ne 0 ]] || fail "$(ui 'Run the installer as your regular user, without sudo. The script asks for sudo only to install system packages.' 'Запустите установщик от обычного пользователя, без sudo. Скрипт запросит sudo только для установки системных пакетов.')"
command -v curl >/dev/null || fail "$(ui 'The curl command is required to download the installer.' 'Для загрузки установщика нужна команда curl.')"
command -v sha256sum >/dev/null || fail "$(ui 'The sha256sum command is required to check the installer.' 'Для проверки установщика нужна команда sha256sum.')"

restore=no
help=no
check=no
for arg in "$@"; do
    case $arg in
        --restore) restore=yes ;;
        --check) check=yes ;;
        -h|--help) help=yes ;;
    esac
done

if [[ $help == yes ]]; then
    printf '%s\n' "$(ui 'Usage: curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash -s -- [options]' 'Использование: curl -fsSL https://raw.githubusercontent.com/SashaMelbourne/Saiko-T1/main/curl.sh | bash -s -- [параметры]')"
    printf '%s\n' "$(ui 'Options: --check, --restore, --dark, --light, --keep-layout, --bazzite, --nixos, --update, --install-only' 'Параметры: --check, --restore, --dark, --light, --keep-layout, --bazzite, --nixos, --update, --install-only')"
    exit 0
fi

field() {
    sed -n "s/^$1=//p" "$release" 2>/dev/null | head -n 1 | tr -d "\"'" || :
}

arch=$(uname -m)
release=/etc/os-release
[[ -r $release ]] || release=/usr/lib/os-release
[[ -r $release ]] || release=/dev/null
id=$(field ID | tr 'A-Z' 'a-z')
version=$(field VERSION_ID)
variant_id=$(field VARIANT_ID | tr 'A-Z' 'a-z')
variant=$(field VARIANT | tr 'A-Z' 'a-z')
like=" $(field ID_LIKE | tr 'A-Z' 'a-z') "
name=$(field PRETTY_NAME)
[[ -n $name ]] || name=${id:-Linux}
desktop=" $(printf '%s' "${XDG_CURRENT_DESKTOP:-}" | tr 'A-Z:' 'a-z ') "

pacman_packages=(gcc pkgconf python python-pillow python-dbus python-gobject qt6-base qt6-tools
                 qt6-declarative kwindowsystem kcmutils kirigami-addons libnotify union aurorae
                 breeze layer-shell-qt kio qt6-shadertools qt6-imageformats vulkan-headers)
pacman_runtime=(python python-pillow python-dbus python-gobject)
dnf_packages=(gcc-c++ pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools
              qt6-qtshadertools qt6-qtshadertools-devel kf6-kcmutils-devel kf6-kwindowsystem-devel
              kf6-kio-devel kf6-kcoreaddons-devel kf6-ki18n-devel layer-shell-qt-devel libepoxy-devel
              libdrm-devel wayland-devel vulkan-headers kwin-devel kdecoration-devel
              python3-pillow python3-gobject python3-dbus libnotify)
dnf_runtime=(python3-pillow python3-gobject python3-dbus)
apt_packages=(g++ pkgconf qt6-base-dev qt6-declarative-dev libkf6windowsystem-dev libkf6kcmutils-dev
              liblayershellqtinterface-dev qt6-shader-baker qt6-image-formats-plugins qml-qt6
              libvulkan-dev libkf6kio-dev kwin-dev libkdecorations3-dev libepoxy-dev libdrm-dev
              libwayland-dev python3-pil python3-gi python3-dbus libnotify-bin)
apt_runtime=(python3-pil python3-gi python3-dbus)

platform=
pm=
family=
tested=no
packages=()
runtime=()

case $id in
    bazzite)
        [[ $version == 45 && $variant == kde ]] ||
            fail "$(ui "Bazzite $version is not supported. Saiko T1 requires Bazzite KDE 45." "Bazzite $version не поддерживается. Для Saiko T1 нужен Bazzite KDE 45.")"
        [[ $arch == x86_64 ]] ||
            fail "$(ui 'Saiko T1 for Bazzite requires x86-64.' 'Для Saiko T1 в Bazzite нужна архитектура x86-64.')"
        platform=--bazzite
        tested=yes
        ;;
    nixos)
        platform=--nixos
        tested=yes
        ;;
esac

if [[ -z $platform && $id != bazzite ]]; then
    if [[ $id == arch || $id == cachyos || $like == *" arch "* ]]; then
        family=pacman
    elif [[ $id == fedora || $like == *" fedora "* || $like == *" rhel "* ]]; then
        if [[ -e /run/ostree-booted ]] && command -v rpm-ostree >/dev/null; then
            fail "$(ui "$name is an immutable Fedora system. Only Bazzite KDE 45 is supported among immutable images." "Система $name — неизменяемый образ Fedora. Среди неизменяемых образов поддерживается только Bazzite KDE 45.")"
        fi
        family=dnf
    elif [[ $id == ubuntu || $id == debian || $like == *" ubuntu "* || $like == *" debian "* ]]; then
        family=apt-get
    else
        fail "$(ui "Unsupported system: $name. Supported systems are Arch Linux, CachyOS, Fedora KDE 45, Kubuntu 26.04, Bazzite KDE 45 and NixOS. See saikot1/distribution/README.md." "Система не поддерживается: $name. Поддерживаются Arch Linux, CachyOS, Fedora KDE 45, Kubuntu 26.04, Bazzite KDE 45 и NixOS. См. saikot1/distribution/README.md.")"
    fi
    case $family in
        pacman)
            pm=pacman; packages=("${pacman_packages[@]}"); runtime=("${pacman_runtime[@]}")
            if [[ $id == arch || $id == cachyos ]]; then tested=yes; fi
            ;;
        dnf)
            pm=dnf; packages=("${dnf_packages[@]}"); runtime=("${dnf_runtime[@]}")
            if [[ $id == fedora && $version == 45 && $variant_id == kde ]]; then tested=yes; fi
            ;;
        apt-get)
            pm=apt-get; packages=("${apt_packages[@]}"); runtime=("${apt_runtime[@]}")
            if [[ $id == ubuntu && $version == 26.04 && $desktop == *" kde "* ]]; then tested=yes; fi
            ;;
    esac
    command -v "$pm" >/dev/null ||
        fail "$(ui "The $pm package manager is required to install dependencies." "Для установки зависимостей нужен пакетный менеджер $pm.")"
fi

printf '%s\n' "$(ui "Detected $name ($arch)." "Обнаружена система $name ($arch).")"
if [[ $tested == no ]]; then
    printf '%s\n' "$(ui 'This system is not in the tested list. The installer will try the matching package set.' 'Система не входит в список проверенных. Установщик попробует подходящий набор пакетов.')"
fi

base='https://github.com/SashaMelbourne/Saiko-T1/releases/latest/download'
cache=${XDG_CACHE_HOME:-"$HOME/.cache"}
mkdir -p -- "$cache"
work=$(mktemp -d -- "$cache/saikot1-curl.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT

printf '%s\n' "$(ui 'Downloading the latest Saiko T1 installer…' 'Скачиваю последний установщик Saiko T1…')"
curl -fsSL --retry 3 -o "$work/Saiko-T1-SHA256SUMS" "$base/Saiko-T1-SHA256SUMS" ||
    fail "$(ui 'Could not download the installer checksum. Check your network connection.' 'Не удалось скачать контрольную сумму установщика. Проверьте подключение к сети.')"
curl -fsSL --retry 3 -o "$work/Saiko-T1-Setup.sh" "$base/Saiko-T1-Setup.sh" ||
    fail "$(ui 'Could not download the installer. Check your network connection and free disk space.' 'Не удалось скачать установщик. Проверьте подключение к сети и свободное место на диске.')"

expected=$(awk '$2 == "Saiko-T1-Setup.sh" {print $1}' "$work/Saiko-T1-SHA256SUMS")
[[ $expected =~ ^[0-9a-f]{64}$ ]] ||
    fail "$(ui 'The release checksum is missing or damaged. Try again later.' 'Контрольная сумма выпуска отсутствует или повреждена. Повторите попытку позже.')"
actual=$(sha256sum "$work/Saiko-T1-Setup.sh")
[[ ${actual%% *} == "$expected" ]] ||
    fail "$(ui 'The downloaded installer failed the checksum check. Try again.' 'Скачанный установщик не прошёл проверку контрольной суммы. Повторите попытку.')"

missing=()
find_missing() {
    local status
    missing=()
    case $pm in
        pacman)
            mapfile -t missing < <(pacman -T "${packages[@]}" 2>/dev/null || :)
            ;;
        dnf)
            for p in "${packages[@]}"; do
                rpm -q "$p" >/dev/null 2>&1 || missing+=("$p")
            done
            ;;
        apt-get)
            for p in "${packages[@]}"; do
                status=$(dpkg-query -W -f='${Status}' "$p" 2>/dev/null || :)
                [[ $status == *"install ok installed"* ]] || missing+=("$p")
            done
            ;;
    esac
}

if [[ -n $pm ]]; then
    if [[ $restore == yes ]]; then
        packages=("${runtime[@]}")
    fi
    find_missing
    if (( ${#missing[@]} )); then
        if [[ $check == yes ]]; then
            printf '%s\n' "$(ui "Missing packages: ${missing[*]}" "Отсутствуют пакеты: ${missing[*]}")"
        else
            command -v sudo >/dev/null ||
                fail "$(ui 'sudo is required to install missing system packages.' 'Для установки недостающих системных пакетов нужен sudo.')"
            printf '%s\n' "$(ui "Installing missing packages: ${missing[*]}" "Устанавливаю недостающие пакеты: ${missing[*]}")"
            case $pm in
                pacman)
                    sudo pacman -S --needed --noconfirm -- "${missing[@]}" ||
                        fail "$(ui 'Package installation failed. Install the missing packages and run the command again.' 'Не удалось установить пакеты. Установите недостающие пакеты и повторите команду.')"
                    ;;
                dnf)
                    sudo dnf install -y -- "${missing[@]}" ||
                        fail "$(ui 'Package installation failed. Install the missing packages and run the command again.' 'Не удалось установить пакеты. Установите недостающие пакеты и повторите команду.')"
                    ;;
                apt-get)
                    sudo apt-get update ||
                        fail "$(ui 'Could not refresh the package lists.' 'Не удалось обновить списки пакетов.')"
                    sudo apt-get install -y -- "${missing[@]}" ||
                        fail "$(ui 'Package installation failed. Install the missing packages and run the command again.' 'Не удалось установить пакеты. Установите недостающие пакеты и повторите команду.')"
                    ;;
            esac
            find_missing
            (( ${#missing[@]} == 0 )) ||
                fail "$(ui "These packages are still missing: ${missing[*]}" "Эти пакеты всё ещё отсутствуют: ${missing[*]}")"
        fi
    fi
fi

args=()
if [[ -n $platform && $restore == no ]]; then
    pass=yes
    for arg in "$@"; do [[ $arg == "$platform" ]] && pass=no; done
    [[ $pass == no ]] || args+=("$platform")
fi
args+=("$@")

# A piped script owns stdin, so give the installer the terminal for its prompts.
if [[ -t 0 ]]; then
    bash "$work/Saiko-T1-Setup.sh" "${args[@]}"
elif { : </dev/tty; } 2>/dev/null; then
    bash "$work/Saiko-T1-Setup.sh" "${args[@]}" </dev/tty
else
    bash "$work/Saiko-T1-Setup.sh" "${args[@]}" </dev/null
fi
