#!/bin/bash
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
message() {
    case ${LC_ALL:-${LC_MESSAGES:-${LANG:-C}}} in
        ru|ru[_@.-]*) printf '%s\n' "$2" ;;
        *) printf '%s\n' "$1" ;;
    esac
}
name=saiko-t1-login
pkg="$name-6.8.4-17-x86_64.pkg.tar.zst"
helper=/usr/lib/$name/configure.py
if [[ $EUID -eq 0 ]]; then
    message "Run this from your KDE account without sudo." "Запустите из своей учётной записи KDE без sudo." >&2
    exit 1
fi
case ${1:-} in
    --remove)
        if test -f "$helper"; then
            sudo /usr/bin/python3 -I -B "$helper" --disable
            sudo /usr/bin/pacman -R "$name"
        fi
        exit 0 ;;
    --check|--install) ;;
    *) message "Choose --check, --install or --remove" "Доступны --check, --install и --remove"; exit 2 ;;
esac
test "$(readlink -f /etc/systemd/system/display-manager.service)" = /usr/lib/systemd/system/plasmalogin.service ||
    { message "This build requires Plasma Login to be active." "Для этой сборки требуется активный Plasma Login." >&2;exit 1; }
test -r "$pkg" || { message "Place $pkg next to this script." "Рядом со скриптом нужен $pkg." >&2;exit 1; }
sha256sum --quiet -c SHA256SUMS
expected=$(bsdtar -xOf "$pkg" "usr/lib/$name/stock.sha256")
actual=$(sha256sum /usr/lib/plasma-login-greeter | cut -d' ' -f1)
test "$expected" = "$actual" && [[ $(pacman -Q plasma-login-manager) = "plasma-login-manager 6.8.4-"* ]] ||
    { message "The Plasma Login version has changed. A new build is required." "Версия Plasma Login изменилась. Потребуется новая сборка." >&2;exit 1; }
test -f "$HOME/.local/share/saiko-t1/desktop/login_scene.py" ||
    { message "First install the Saiko T1 desktop theme with Plasma Login support." "Сначала установите рабочую тему Saiko T1 с поддержкой Plasma Login." >&2;exit 1; }
test ! -e /etc/systemd/user/plasma-login.service &&
    test ! -d /etc/systemd/user/plasma-login.service.d ||
    { message "Found a custom login service configuration. Installation stopped." "Обнаружена пользовательская конфигурация службы входа. Установка остановлена." >&2;exit 1; }
message "This build is compatible with your installed Plasma Login." "Сборка совместима с установленным Plasma Login."
if [[ $1 = --check ]]; then exit 0; fi
message "All users will see your main display wallpaper and profile appearance on the login screen." "На общем экране входа будут видны обои основного монитора и оформление из вашего профиля."
sudo /usr/bin/pacman -U "$PWD/$pkg"
sudo /usr/bin/python3 -I -B "$helper" "$UID"
if ! systemctl --user is-active --quiet saiko-t1-desktop.service; then
    message "Sync will start with the Saiko T1 settings service." "Синхронизация запустится вместе со службой настроек Saiko T1."
    exit 0
fi
# The desktop service also notices installation on its regular theme check.
qdbus6 org.saiko.T1 /SaikoT1 org.saiko.T1.Reconcile >/dev/null || true
if [[ -f /var/lib/saiko-t1-login/scene/active ]]; then
    message "Your Saiko T1 profile is ready. The theme will appear the next time Plasma Login starts." "Профиль Saiko T1 готов. Оформление появится при следующем запуске Plasma Login."
else
    message "Package installed. Check your selected theme and the Plasma Login switch under Windows in Saiko T1." "Пакет установлен. Проверьте выбор темы и переключатель в разделе «Окна» Saiko T1."
fi
