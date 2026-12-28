# Нативные снимки Plasma

Отдельную пару можно повторить командой `python3 -B render.py --widget folder`. Подставьте имя из столбца `--widget`. Для полного ID добавьте к короткому имени `org.kde.plasma.`. Имя, уже начинающееся с `org.kde.`, используется целиком.

Ещё 15 ID показаны на общих кадрах с двух панелей и рабочего стола. Для них используйте `python3 -B shell.py`. [Расположение на кадрах](examples/shell-geometry.json) указано в пикселях. У двух разделителей проверены границы. KIMPanel показывает тестовые значки, погода — состояние без прогноза. Подробности и ограничения приведены в [отчёте](README.md).

## Часы и календарь · `clock`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Часы с циферблатом | `analogclock` | [PNG](examples/analogclock-dark.png) | [PNG](examples/analogclock-light.png) |
| Двоичные часы | `binaryclock` | [PNG](examples/binaryclock-dark.png) | [PNG](examples/binaryclock-light.png) |
| Календарь | `calendar` | [PNG](examples/calendar-dark.png) | [PNG](examples/calendar-light.png) |
| Цифровые часы | `digitalclock` | [PNG](examples/digitalclock-dark.png) | [PNG](examples/digitalclock-light.png) |
| Неточное время | `fuzzyclock` | [PNG](examples/fuzzyclock-dark.png) | [PNG](examples/fuzzyclock-light.png) |
| Таймер | `timer` | [PNG](examples/timer-dark.png) | [PNG](examples/timer-light.png) |

## Утилиты и игры · `utilities`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Калькулятор | `calculator` | [PNG](examples/calculator-dark.png) | [PNG](examples/calculator-light.png) |
| Выбор цвета | `colorpicker` | [PNG](examples/colorpicker-dark.png) | [PNG](examples/colorpicker-light.png) |
| Пятнашки | `fifteenpuzzle` | [PNG](examples/fifteenpuzzle-dark.png) | [PNG](examples/fifteenpuzzle-light.png) |
| Клейкая заметка | `notes` | [PNG](examples/notes-dark.png) | [PNG](examples/notes-light.png) |

## Лоток, оборудование · `hardware`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| KDE Connect | `org.kde.kdeconnect` | [PNG](examples/org.kde.kdeconnect-dark.png) | [PNG](examples/org.kde.kdeconnect-light.png) |
| Настройка экранов | `org.kde.kscreen` | [PNG](examples/org.kde.kscreen-dark.png) | [PNG](examples/org.kde.kscreen-light.png) |
| Питание и батарея | `battery` | [PNG](examples/battery-dark.png) | [PNG](examples/battery-light.png) |
| Bluetooth | `bluetooth` | [PNG](examples/bluetooth-dark.png) | [PNG](examples/bluetooth-light.png) |
| Яркость и цвет | `brightness` | [PNG](examples/brightness-dark.png) | [PNG](examples/brightness-light.png) |
| Индикатор камеры | `cameraindicator` | [PNG](examples/cameraindicator-dark.png) | [PNG](examples/cameraindicator-light.png) |
| Диски и устройства | `devicenotifier` | [PNG](examples/devicenotifier-dark.png) | [PNG](examples/devicenotifier-light.png) |
| Автонажатие | `dwellclicker` | [PNG](examples/dwellclicker-dark.png) | [PNG](examples/dwellclicker-light.png) |
| Состояние фиксации режимов клавиш | `keyboardindicator` | [PNG](examples/keyboardindicator-dark.png) | [PNG](examples/keyboardindicator-light.png) |
| Сети | `networkmanagement` | [PNG](examples/networkmanagement-dark.png) | [PNG](examples/networkmanagement-light.png) |
| Громкость | `volume` | [PNG](examples/volume-dark.png) | [PNG](examples/volume-light.png) |
| Раскладка клавиатуры · верхняя панель | `keyboardlayout` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Лоток, службы и приложения · `services`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Kate: сеансы | `addons.katesessions` | [PNG](examples/addons.katesessions-dark.png) | [PNG](examples/addons.katesessions-light.png) |
| Дисковые квоты | `diskquota` | [PNG](examples/diskquota-dark.png) | [PNG](examples/diskquota-light.png) |
| Метод ввода | `manage-inputmethod` | [PNG](examples/manage-inputmethod-dark.png) | [PNG](examples/manage-inputmethod-light.png) |
| Проигрыватель | `mediacontroller` | [PNG](examples/mediacontroller-dark.png) | [PNG](examples/mediacontroller-light.png) |
| Уведомления | `notifications` | [PNG](examples/notifications-dark.png) | [PNG](examples/notifications-light.png) |
| Корзина | `trash` | [PNG](examples/trash-dark.png) | [PNG](examples/trash-light.png) |
| Буфер обмена · верхняя панель | `clipboard` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Прогноз погоды · верхняя панель | `weather` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Контейнеры и разделители · `shell`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Группирующий виджет | `grouping` | [PNG](examples/grouping-dark.png) | [PNG](examples/grouping-light.png) |
| Рабочий стол | `org.kde.desktopcontainment` | [PNG](examples/shell-desktop-dark.png) | [PNG](examples/shell-desktop-light.png) |
| Панель · нижняя панель | `org.kde.panel` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Разделитель полей · нижняя панель | `marginsseparator` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Разделитель · верхняя панель | `panelspacer` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Системный лоток · нижняя панель | `systemtray` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |

## Управление окнами · `windows`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Свернуть все окна | `minimizeall` | [PNG](examples/minimizeall-dark.png) | [PNG](examples/minimizeall-light.png) |
| Диспетчер комнат | `showActivityManager` | [PNG](examples/showActivityManager-dark.png) | [PNG](examples/showActivityManager-light.png) |
| Быстрый просмотр рабочего стола | `showdesktop` | [PNG](examples/showdesktop-dark.png) | [PNG](examples/showdesktop-light.png) |
| Список окон | `windowlist` | [PNG](examples/windowlist-dark.png) | [PNG](examples/windowlist-light.png) |
| Панель комнат · верхняя панель | `activitybar` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Переключение комнат · верхняя панель | `activitypager` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |
| Панель задач (только значки) · нижняя панель | `icontasks` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Переключение рабочих столов · нижняя панель | `pager` | [PNG](examples/shell-bottom-dark.png) | [PNG](examples/shell-bottom-light.png) |
| Панель задач (значки и текст) · верхняя панель | `taskmanager` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Запуск и поиск · `launchers`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Доска приложений | `kickerdash` | [PNG](examples/kickerdash-dark.png) | [PNG](examples/kickerdash-light.png) |
| Поиск | `org.kde.milou` | [PNG](examples/org.kde.milou-dark.png) | [PNG](examples/org.kde.milou-light.png) |
| Меню приложения | `appmenu` | [PNG](examples/appmenu-dark.png) | [PNG](examples/appmenu-light.png) |
| Классическое меню приложений | `kicker` | [PNG](examples/kicker-dark.png) | [PNG](examples/kicker-light.png) |
| Меню запуска приложений | `kickoff` | [PNG](examples/kickoff-dark.png) | [PNG](examples/kickoff-light.png) |
| Панель запуска | `quicklaunch` | [PNG](examples/quicklaunch-dark.png) | [PNG](examples/quicklaunch-light.png) |


## Системный монитор · `sensors`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Датчик системного монитора | `systemmonitor` | [PNG](examples/systemmonitor-dark.png) | [PNG](examples/systemmonitor-light.png) |
| Общая загрузка ЦП | `systemmonitor.cpu` | [PNG](examples/systemmonitor.cpu-dark.png) | [PNG](examples/systemmonitor.cpu-light.png) |
| Загрузка ядер ЦП | `systemmonitor.cpucore` | [PNG](examples/systemmonitor.cpucore-dark.png) | [PNG](examples/systemmonitor.cpucore-light.png) |
| Загрузка дисковой подсистемы | `systemmonitor.diskactivity` | [PNG](examples/systemmonitor.diskactivity-dark.png) | [PNG](examples/systemmonitor.diskactivity-light.png) |
| Использование дискового пространства | `systemmonitor.diskusage` | [PNG](examples/systemmonitor.diskusage-dark.png) | [PNG](examples/systemmonitor.diskusage-light.png) |
| Использование памяти | `systemmonitor.memory` | [PNG](examples/systemmonitor.memory-dark.png) | [PNG](examples/systemmonitor.memory-light.png) |
| Скорость передачи данных по сети | `systemmonitor.net` | [PNG](examples/systemmonitor.net-dark.png) | [PNG](examples/systemmonitor.net-light.png) |

## Папки и изображения · `files`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Просмотр папки | `folder` | [PNG](examples/folder-dark.png) | [PNG](examples/folder-light.png) |
| Фоторамка | `mediaframe` | [PNG](examples/mediaframe-dark.png) | [PNG](examples/mediaframe-light.png) |
| Значок · верхняя панель | `icon` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Ввод и сеанс · `session`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Konsole: профили | `konsoleprofiles` | [PNG](examples/konsoleprofiles-dark.png) | [PNG](examples/konsoleprofiles-light.png) |
| Блокировка экрана и выход | `lock_logout` | [PNG](examples/lock_logout-dark.png) | [PNG](examples/lock_logout-light.png) |
| Переключатель пользователей | `userswitcher` | [PNG](examples/userswitcher-dark.png) | [PNG](examples/userswitcher-light.png) |
| Панель метода ввода · верхняя панель | `kimpanel` | [PNG](examples/shell-top-dark.png) | [PNG](examples/shell-top-light.png) |

## Сетевые источники · `online`

| Виджет | `--widget` | Тёмная | Светлая |
|---|---|---|---|
| Словарь | `org.kde.plasma_applet_dict` | [PNG](examples/org.kde.plasma_applet_dict-dark.png) | [PNG](examples/org.kde.plasma_applet_dict-light.png) |
| Веб-браузер | `webbrowser` | [PNG](examples/webbrowser-dark.png) | [PNG](examples/webbrowser-light.png) |
| Комиксы | `comic` | [PNG](examples/comic-dark.png) | [PNG](examples/comic-light.png) |
