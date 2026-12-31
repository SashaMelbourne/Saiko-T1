#!/bin/bash
# Download the latest Saiko T1 installer, verify it and run it.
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

[[ $EUID -ne 0 ]] || fail "$(ui 'Run the installer as your regular user, without sudo.' 'Запустите установщик от обычного пользователя, без sudo.')"
command -v curl >/dev/null || fail "$(ui 'The curl command is required to download the installer.' 'Для загрузки установщика нужна команда curl.')"
command -v sha256sum >/dev/null || fail "$(ui 'The sha256sum command is required to check the installer.' 'Для проверки установщика нужна команда sha256sum.')"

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

# A piped script owns stdin, so give the installer the terminal for its prompts.
if [[ -t 0 ]]; then
    bash "$work/Saiko-T1-Setup.sh" "$@"
elif { : </dev/tty; } 2>/dev/null; then
    bash "$work/Saiko-T1-Setup.sh" "$@" </dev/tty
else
    bash "$work/Saiko-T1-Setup.sh" "$@" </dev/null
fi
