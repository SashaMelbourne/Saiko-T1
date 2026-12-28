#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
ui() {
    local locale=${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}}
    case ${locale,,} in
        ru|ru[_.@-]*) printf '%s' "$2" ;;
        *) printf '%s' "$1" ;;
    esac
}

fail() {
    printf '%s\n' "$1" >&2
    if [[ $gui == yes && -n ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]] && command -v kdialog >/dev/null; then
        kdialog --title 'Saiko T1' --error "$1" || :
    fi
    exit 1
}
gui=no
if (( $# == 0 )) || [[ $# == 1 && $1 == --gui ]]; then gui=yes; fi
[[ $EUID -ne 0 ]] || fail "$(ui 'Run the installer from your Plasma session without sudo.' 'Запустите установщик из своего сеанса Plasma без sudo.')"
# package.sh fills this only for the self-extracting GitHub Releases asset.
payload=''
printf '%s\n' "$(ui 'Checking Saiko T1 files…' 'Проверяю файлы Saiko T1…')"
if [[ -n $payload ]]; then
    self=./${BASH_SOURCE[0]##*/}
    line=$(LC_ALL=C awk '/^__SAIKOT1_ARCHIVE__$/{print NR+1; exit}' "$self")
    error="$(ui 'The installer is damaged or incomplete. Download it again.' 'Установщик повреждён или скачан не полностью. Скачайте файл заново.')"
    [[ $line =~ ^[0-9]+$ ]] || fail "$error"
    read_archive() { tail -n "+$line" -- "$self"; }
    digest=$(read_archive | sha256sum) || fail "$error"
    [[ ${digest%% *} == "$payload" ]] || fail "$error"
else
    error="$(ui 'The package is incomplete or damaged. Download the entire ZIP and extract all parts next to install.sh.' 'Пакет неполный или повреждён. Скачайте весь ZIP и распакуйте все части рядом с install.sh.')"
    [[ -s SHA256SUMS ]] || fail "$error"
    parts=()
    while read -r hash file; do
        printf -v expected 'saiko-t1.part%03d' "${#parts[@]}"
        [[ "$hash" =~ ^[0-9a-f]{64}$ && "$file" == "$expected" && -f "$file" ]] || fail "$error"
        parts+=("$file")
    done < SHA256SUMS
    sha256sum --strict --check --quiet SHA256SUMS || fail "$error"
    read_archive() { cat -- "${parts[@]}"; }
fi
cache=${XDG_CACHE_HOME:-"$HOME/.cache"}
mkdir -p -- "$cache"
stage=$(mktemp -d -- "$cache/saikot1-unpack.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
printf '%s\n' "$(ui 'Extracting the theme…' 'Распаковываю тему…')"
read_archive | tar -xzf - --no-same-owner -C "$stage" ||
    fail "$(ui 'Could not extract the theme. Check the archive and the free space in your home directory.' 'Не удалось распаковать тему. Проверьте архив и свободное место в домашней папке.')"
bash "$stage/install.sh" "$@"
exit 0
