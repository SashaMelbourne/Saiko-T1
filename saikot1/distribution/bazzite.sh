#!/bin/bash
# Run the installer against a temporary toolchain. Never layer RPMs on the OS.
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.."
ui() {
    local locale=${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}}
    case ${locale,,} in
        ru|ru[_.@-]*) printf '%s' "$2" ;;
        *) printf '%s' "$1" ;;
    esac
}

fail() { printf '%s\n' "$1" >&2; exit 1; }
[[ $EUID -ne 0 ]] || fail "$(ui 'Run the installer as your regular Plasma user.' 'Запустите установщик от имени обычного пользователя Plasma.')"
/usr/bin/python3 -B - <<'PY' || exit 1
import platform
from saikot1.distribution.language import ui
info = platform.freedesktop_os_release()
if (info.get("ID"), info.get("VERSION_ID"), info.get("VARIANT"), platform.machine()) != ("bazzite", "45", "KDE", "x86_64"):
    raise SystemExit(ui("--bazzite requires Bazzite KDE 45 on x86_64.", "Параметр --bazzite доступен только в Bazzite KDE 45 на x86_64."))
PY
[[ ${1:-} != --restore ]] || exec bash install.sh "$@"
for cmd in dnf5 rpm rpmkeys rpm2cpio cpio bwrap; do
    command -v "$cmd" >/dev/null || fail "$(ui "Bazzite is missing $cmd." "В Bazzite нет команды $cmd.")"
done
key=/usr/share/pki/rpm-gpg/RPM-GPG-KEY-fedora-45-primary
[[ -r $key ]] || fail "$(ui 'The Fedora 45 signing key is missing.' 'Не найден ключ подписи Fedora 45.')"
cache=${XDG_CACHE_HOME:-"$HOME/.cache"}
mkdir -p -- "$cache"
work=$(mktemp -d -- "$cache/saikot1-build.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work"/{cache,log,keydb,rpms,layer}
# Check user namespaces and the kernel overlay mount before downloading.
bwrap --ro-bind / / --dev /dev --overlay-src /usr --overlay-src "$work/layer" \
      --ro-overlay /usr /usr/bin/true ||
    fail "$(ui 'Bazzite requires bubblewrap with unprivileged read-only overlay mounts.' 'В Bazzite нужен bubblewrap с поддержкой монтирования слоёв только для чтения без прав администратора.')"

packages=(gcc-c++ pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel
          qt6-qttools qt6-qtshadertools qt6-qtshadertools-devel
          kf6-kcmutils-devel kf6-kwindowsystem-devel kf6-kio-devel
          kf6-kcoreaddons-devel kf6-ki18n-devel layer-shell-qt-devel
          libepoxy-devel libdrm-devel wayland-devel vulkan-headers
          kwin-devel kdecoration-devel)
printf '%s\n' "$(ui 'Downloading temporary build tools from Fedora 45…' 'Скачиваю временные инструменты сборки Fedora 45…')"
dnf5 --repo=fedora --repo=updates --setopt=cachedir="$work/cache" --setopt=logdir="$work/log" \
     --setopt=install_weak_deps=False --setopt=optional_metadata_types=filelists \
     download --resolve --together --arch=x86_64 --arch=noarch --destdir="$work/rpms" "${packages[@]}" ||
    fail "$(ui 'Could not download matching Fedora development packages.' 'Не удалось скачать подходящие пакеты разработки Fedora.')"

# Trust only the Fedora key shipped in the immutable image. Verify the entire
# transaction before extracting files. No RPM scriptlets or triggers run.
printf '%s\n' "$(ui 'Verifying Fedora signatures…' 'Проверяю подписи Fedora…')"
rpmkeys --dbpath "$work/keydb" --import "$key"
rpmkeys --dbpath "$work/keydb" --define '_pkgverify_level signature' \
        --checksig "$work"/rpms/*.rpm >"$work/verified" ||
    fail "$(ui 'A Fedora package failed signature verification. Installation stopped.' 'Пакет Fedora не прошёл проверку подписи. Установка остановлена.')"
for file in "$work"/rpms/*.rpm; do
    package=$(rpm -qp --qf '%{NAME}.%{ARCH}' "$file")
    if installed=$(rpm -q --qf '%{EVR}' "$package" 2>/dev/null); then
        [[ $installed == "$(rpm -qp --qf '%{EVR}' "$file")" ]] ||
            fail "$(ui "Fedora packages do not match the installed $package. Update Bazzite and reboot before retrying." "Пакеты Fedora несовместимы с установленным пакетом $package. Обновите Bazzite и перезагрузите компьютер перед повторной попыткой.")"
        continue
    fi
    (cd "$work/layer" && rpm2cpio "$file" | cpio -idmu --quiet --no-absolute-filenames --no-preserve-owner './usr/*')
done

# Keep Plasma, the user bus and the writable home. Only this process tree
# sees the temporary build files. Restore /dev/null after the nodev bind.
SAIKOT1_BAZZITE_BUILD=1 bwrap --bind / / --dev /dev --overlay-src /usr \
    --overlay-src "$work/layer/usr" --ro-overlay /usr /usr/bin/bash ./install.sh "$@"
