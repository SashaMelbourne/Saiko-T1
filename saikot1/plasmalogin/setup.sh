#!/bin/bash
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
name=saiko-t1-login
pkg="$name-6.8.4-17-x86_64.pkg.tar.zst"
helper=/usr/lib/$name/configure.py
if [[ $EUID -eq 0 ]]; then
    echo "Запустите из своей учётной записи KDE без sudo." >&2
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
    *) echo "Доступны --check, --install и --remove"; exit 2 ;;
esac
test "$(readlink -f /etc/systemd/system/display-manager.service)" = /usr/lib/systemd/system/plasmalogin.service ||
    { echo "Для этой сборки требуется активный Plasma Login." >&2;exit 1; }
test -r "$pkg" || { echo "Рядом со скриптом нужен $pkg." >&2;exit 1; }
sha256sum --quiet -c SHA256SUMS
expected=$(bsdtar -xOf "$pkg" "usr/lib/$name/stock.sha256")
actual=$(sha256sum /usr/lib/plasma-login-greeter | cut -d' ' -f1)
test "$expected" = "$actual" && [[ $(pacman -Q plasma-login-manager) = "plasma-login-manager 6.8.4-"* ]] ||
    { echo "Версия Plasma Login изменилась. Потребуется новая сборка." >&2;exit 1; }
test -f "$HOME/.local/share/saiko-t1/desktop/login_scene.py" ||
    { echo "Сначала установите рабочую тему Saiko T1 с поддержкой Plasma Login." >&2;exit 1; }
test ! -e /etc/systemd/user/plasma-login.service &&
    test ! -d /etc/systemd/user/plasma-login.service.d ||
    { echo "Обнаружена пользовательская конфигурация службы входа. Установка остановлена." >&2;exit 1; }
echo "Сборка совместима с установленным Plasma Login."
if [[ $1 = --check ]]; then exit 0; fi
echo "На общем экране входа будут видны обои основного монитора и оформление из вашего профиля."
sudo /usr/bin/pacman -U "$PWD/$pkg"
sudo /usr/bin/python3 -I -B "$helper" "$UID"
if ! systemctl --user is-active --quiet saiko-t1-desktop.service; then
    echo "Синхронизация запустится вместе со службой настроек Saiko T1."
    exit 0
fi
# The desktop service also notices installation on its regular theme check.
qdbus6 org.saiko.T1 /SaikoT1 org.saiko.T1.Reconcile >/dev/null || true
if [[ -f /var/lib/saiko-t1-login/scene/active ]]; then
    echo "Профиль Saiko T1 готов. Оформление появится при следующем запуске Plasma Login."
else
    echo "Пакет установлен. Проверьте выбор темы и переключатель в разделе «Окна» Saiko T1."
fi
