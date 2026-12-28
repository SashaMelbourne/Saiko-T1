pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PC3
import "Language.js" as Lang

FocusScope {
    id: view
    required property var options
    required property string problem
    required property bool busy
    required property bool opened
    property bool hasItems: true
    signal request(string method, var args)
    signal details(string id, string fallback)
    signal allItems()
    property string page: ""
    property var fixtures: null
    readonly property var audio: fixtures?.audio ?? sink.item
    readonly property var monitors: fixtures ?? screenProvider.item
    readonly property var displays: monitors?.displays ?? null
    readonly property var wifi: fixtures?.wifi ?? network.item
    readonly property var bluetooth: fixtures?.bluetooth ?? blue.item
    readonly property bool dark: options.theme === "dark"
    readonly property color ink: Kirigami.Theme.textColor
    readonly property bool timerOn: (options.timerEnd ?? 0) > now
    readonly property var modes: [
        {key: "normal", name: Lang.pick("Обычный", "Normal"), detail: Lang.pick("Ваши настройки рабочего стола", "Your desktop settings")},
        {key: "focus", name: Lang.pick("Фокус", "Focus"), detail: Lang.pick("Скрывает док и приглушает уведомления", "Hides the dock and silences notifications")},
        {key: "cinema", name: Lang.pick("Кино", "Cinema"), detail: Lang.pick("Скрывает панели и приглушает второй экран", "Hides panels and dims the second display")},
        {key: "night", name: Lang.pick("Ночной", "Night"), detail: Lang.pick("Включает тёмную тему и тёплый свет", "Enables the dark theme and warm lighting")},
        {key: "game", name: Lang.pick("Игровой", "Gaming"), detail: Lang.pick("Повышает производительность и отключает автосон", "Boosts performance and disables automatic sleep")}
    ]
    readonly property var currentMode: modes.find(mode => mode.key === options.mode) ?? modes[0]
    implicitWidth: 430
    implicitHeight: Math.ceil(body.implicitHeight + 20)
    clip: true
    function reset() {
        page = ""
        scroll.contentY = 0
    }
    function focusFirst() { (page ? back : settings).forceActiveFocus(Qt.OtherFocusReason) }
    onPageChanged: {
        scroll.contentY = 0
        if (opened) Qt.callLater(focusFirst)
    }
    Keys.onPressed: event => {
        if (page && (event.key === Qt.Key_Escape || event.key === Qt.Key_Back)) {
            reset()
            focusFirst()
            event.accepted = true
        }
    }

    // Keep popup geometry and navigation available before the first click.
    // Device models are only needed while interacting with the center. A
    // short grace period covers the closing animation and quick page swaps.
    property bool devicesNeeded: false
    readonly property bool loadDevices: devicesNeeded && !fixtures
    onOpenedChanged: {
        if (opened) {
            release.stop()
            devicesNeeded = true
            now = Math.floor(Date.now() / 1000)
        } else if (devicesNeeded) release.restart()
    }
    Timer {
        id: release
        interval: 1500
        onTriggered: if (!view.opened) view.devicesNeeded = false
    }
    // Missing Plasma integrations degrade to native applet/KCM links.
    Loader { id: sink; active: view.loadDevices; source: "Audio.qml" }
    Loader { id: screenProvider; active: view.loadDevices; source: "Brightness.qml" }
    Loader { id: network; active: view.loadDevices; source: "Wireless.qml" }
    Loader { id: blue; active: view.loadDevices; source: "Bluetooth.qml" }
    property double now: Math.floor(Date.now() / 1000)
    Timer {
        repeat: true
        interval: 1000
        triggeredOnStart: true
        running: view.opened && view.timerOn
        onTriggered: view.now = Math.floor(Date.now() / 1000)
    }
    readonly property int secondsLeft: Math.max(0, (options.timerEnd ?? 0) - now)
    readonly property string remaining: Math.floor(secondsLeft / 60) + ":" + String(secondsLeft % 60).padStart(2, "0")

    component Tile: QQC.AbstractButton {
        id: tile
        required property string detail
        property string glyph: ""
        property string hint: ""
        property var radio: null
        property bool link: true
        property bool choice: false
        // Follow the animated wash so small labels stay legible in transition.
        readonly property color secondaryInk: Qt.alpha(view.ink, Math.min(1, .76 + highlight.color.a))
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: 0
        implicitHeight: Math.max(56, contentItem.implicitHeight + 14)
        hoverEnabled: true
        activeFocusOnTab: true
        Accessible.name: text + " · " + detail
        Accessible.description: hint
        CenterTip {
            text: toggle.hovered || toggle.pressed ? "" : tile.hint || (detailLabel.truncated ? tile.detail : "")
        }
        opacity: enabled ? 1 : .55
        leftPadding: choice ? 12 : 7
        rightPadding: 12
        background: CenterHighlight {
            id: highlight
            control: tile
            radius: 12
            surface: tile.choice ? 0 : .04
            over: tile.hovered && !toggle.hovered
        }
        contentItem: RowLayout {
            spacing: 7
            CenterButton {
                id: toggle
                visible: !!tile.radio
                glyph: tile.glyph
                selected: tile.radio?.active ?? false
                glyphSize: 20
                implicitWidth: 36
                implicitHeight: 36
                hint: (selected ? Lang.pick("Выключить ", "Turn off ") : Lang.pick("Включить ", "Turn on ")) + tile.text
                enabled: !!tile.radio?.available
                onClicked: tile.radio.toggle()
            }
            Kirigami.Icon {
                visible: !tile.radio && !tile.choice
                source: tile.glyph
                isMask: true
                color: view.ink
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                Layout.leftMargin: 8
                Layout.rightMargin: 8
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 1
                PC3.Label {
                    text: tile.text
                    textFormat: Text.PlainText
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                }
                PC3.Label {
                    id: detailLabel
                    text: tile.detail
                    textFormat: Text.PlainText
                    font.pointSize: Math.max(9, Kirigami.Theme.defaultFont.pointSize - 1)
                    color: tile.secondaryInk
                    wrapMode: tile.choice ? Text.WordWrap : Text.NoWrap
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                }
            }
            Kirigami.Icon {
                visible: tile.link || tile.choice
                source: tile.choice ? "dialog-ok-apply-symbolic" : "arrow-right-symbolic"
                opacity: tile.choice && !tile.checked ? 0 : 1
                isMask: true
                color: tile.choice ? view.ink : tile.secondaryInk
                Layout.preferredWidth: tile.choice ? 18 : 12
                Layout.preferredHeight: tile.choice ? 18 : 12
            }
        }
    }
    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        contentWidth: width
        contentHeight: view.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        interactive: contentHeight > height
        // A short popup can clip a whole row of controls. Only follow
        // keyboard focus, so pointer interaction leaves the scroll offset alone.
        function revealFocus(): void {
            if (!view.opened || !view.activeFocus || !interactive) return
            const control = view.Window.window?.activeFocusItem
            if (!control?.visualFocus) return
            const top = control.mapToItem(contentItem, 0, 0).y
            const gap = Math.min(10, Math.max(0, (height - control.height) / 2))
            const bottom = top + control.height + gap
            if (top - gap >= contentY && bottom <= contentY + height) return
            cancelFlick()
            const offset = top - gap < contentY || control.height > height ? top - gap : bottom - height
            contentY = Math.max(0, Math.min(contentHeight - height, offset))
        }
        Connections {
            target: view.opened && scroll.interactive ? view.Window.window : null
            function onActiveFocusItemChanged() { Qt.callLater(scroll.revealFocus) }
        }
        onHeightChanged: if (view.activeFocus) Qt.callLater(revealFocus)
        onContentHeightChanged: if (view.activeFocus) Qt.callLater(revealFocus)
        QQC.ScrollBar.vertical: PC3.ScrollBar {
            id: verticalBar
            policy: scroll.interactive ? QQC.ScrollBar.AsNeeded : QQC.ScrollBar.AlwaysOff
        }
        ColumnLayout {
            id: body
            readonly property real gutter: scroll.interactive ? verticalBar.width : 0
            x: verticalBar.mirrored ? gutter : 0
            y: 10
            width: Math.max(0, parent.width - gutter)
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                spacing: 4
                CenterButton {
                    id: back
                    visible: !!view.page
                    glyph: "go-previous-symbolic"
                    hint: Lang.pick("Назад", "Back")
                    onClicked: view.reset()
                }
                PC3.Label {
                    text: view.page === "timer" ? Lang.pick("Таймер", "Timer") : view.page === "outputs" ? Lang.pick("Выход звука", "Audio output")
                        : view.page === "modes" ? Lang.pick("Режим", "Mode") : Lang.pick("Управление", "Controls")
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize + 3
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    elide: Text.ElideRight
                }
                CenterButton {
                    id: settings
                    visible: !view.page
                    glyph: "configure-symbolic"
                    hint: Lang.pick("Настройки Saiko T1", "Saiko T1 Settings")
                    glyphSize: 19
                    enabled: !view.busy
                    onClicked: view.request("OpenSettings", [])
                }
            }
            GridLayout {
                visible: !view.page
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 8
                rowSpacing: 8
                Tile {
                    text: view.wifi?.title ?? "Wi-Fi"
                    detail: view.wifi?.detail ?? Lang.pick("Настройки", "Settings")
                    glyph: text !== "Wi-Fi" ? "network-wired-symbolic" : "network-wireless-symbolic"
                    radio: view.wifi
                    onClicked: view.details("org.kde.plasma.networkmanagement", "kcm_networkmanagement")
                }
                Tile {
                    text: "Bluetooth"
                    detail: view.bluetooth?.detail ?? Lang.pick("Настройки", "Settings")
                    glyph: "network-bluetooth-symbolic"
                    radio: view.bluetooth
                    onClicked: view.details("org.kde.plasma.bluetooth", "kcm_bluetooth")
                }
                Tile {
                    text: Lang.pick("Режим", "Mode")
                    detail: view.currentMode.name
                    glyph: "sliders-symbolic"
                    onClicked: view.page = "modes"
                }
                Tile {
                    text: Lang.pick("Тема", "Theme")
                    detail: view.dark ? Lang.pick("Тёмная", "Dark") : Lang.pick("Светлая", "Light")
                    glyph: view.dark ? "weather-clear-night-symbolic" : "weather-clear-symbolic"
                    hint: view.dark ? Lang.pick("Включить светлую тему", "Switch to the light theme") : Lang.pick("Включить тёмную тему", "Switch to the dark theme")
                    link: false
                    enabled: !view.busy
                    onClicked: view.request("Theme", [view.dark ? "light" : "dark"])
                }
            }
            ColumnLayout {
                visible: !view.page
                Layout.fillWidth: true
                spacing: 4
                CenterScale {
                    Layout.fillWidth: true
                    title: Lang.pick("Громкость", "Volume")
                    caption: Lang.pick("Звук", "Sound")
                    detail: view.audio?.title || Lang.pick("Выход звука", "Audio output")
                    onDetails: if (view.audio?.available) view.page = "outputs"
                               else view.details("org.kde.plasma.volume", "kcm_pulseaudio")
                    glyph: muted || percent === 0 ? "audio-volume-muted-symbolic" :
                        percent < 55 ? "audio-volume-medium-symbolic" : "audio-volume-high-symbolic"
                    interactive: available
                    hint: muted ? Lang.pick("Включить звук", "Unmute") : Lang.pick("Выключить звук", "Mute")
                    available: view.audio?.available ?? false
                    percent: view.audio?.percent ?? 0
                    muted: view.audio?.muted ?? false
                    onPressed: view.audio.mute()
                    onChanged: value => view.audio.volume(value)
                }
                Repeater {
                    id: screenRows
                    model: view.displays
                    readonly property var brands: Array.from({length: count}, (_, i) => (itemAt(i) as DisplayRow)?.brand)
                    component DisplayRow: CenterScale {
                        required property string displayName
                        required property string label
                        required property int brightness
                        required property int maxBrightness
                        Layout.fillWidth: true
                        title: label || displayName
                        // Shorten corporate EDID names. Keep the model for matching brands.
                        readonly property var parts: title.match(/^(.+?) Electric (?:Company|Co\.,? Ltd\.?)\s+(.+)$/i)
                        readonly property string brand: parts?.[1] ?? ""
                        caption: screenRows.count === 1 ? Lang.pick("Яркость", "Brightness")
                            : !brand ? title : screenRows.brands.filter(name => name === brand).length > 1
                                ? parts[2] : brand
                        glyph: "video-display-brightness-symbolic"
                        available: maxBrightness > 0
                        percent: maxBrightness ? Math.round(brightness * 100 / maxBrightness) : 0
                        onChanged: value => view.monitors?.setBrightness(displayName, Math.round(maxBrightness * value / 100))
                    }
                    delegate: DisplayRow {}
                }
                CenterButton {
                    visible: screenRows.count === 0
                    Layout.fillWidth: true
                    leading: true
                    glyph: "video-display-brightness-symbolic"
                    text: Lang.pick("Яркость и цвет экрана", "Brightness and color")
                    onClicked: view.details("org.kde.plasma.brightness", "kcm_kscreen")
                }
            }
            Rectangle {
                visible: !view.page
                Layout.fillWidth: true
                Layout.leftMargin: 4
                Layout.rightMargin: 4
                implicitHeight: 1
                color: Qt.alpha(view.ink, .10)
            }
            RowLayout {
                visible: !view.page
                Layout.fillWidth: true
                spacing: 4
                component Shortcut: CenterButton {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.minimumWidth: 0
                    stacked: true
                    implicitHeight: 46
                    glyphSize: 18
                }
                Shortcut {
                    glyph: "drive-removable-media-symbolic"
                    text: Lang.pick("Диски", "Disks")
                    Accessible.name: Lang.pick("Диски и устройства", "Disks and devices")
                    onClicked: view.details("org.kde.plasma.devicenotifier", "kcm_device_automounter")
                }
                Shortcut {
                    glyph: "edit-paste-symbolic"
                    text: Lang.pick("Буфер", "Clipboard")
                    Accessible.name: Lang.pick("Буфер обмена", "Clipboard")
                    onClicked: view.details("org.kde.plasma.clipboard", "")
                }
                Shortcut {
                    glyph: "chronometer-symbolic"
                    text: view.timerOn ? view.remaining : Lang.pick("Таймер", "Timer")
                    onClicked: view.page = "timer"
                }
                Shortcut {
                    visible: view.hasItems
                    glyph: "view-grid-symbolic"
                    text: Lang.pick("Все значки", "All icons")
                    onClicked: view.allItems()
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                visible: view.page === "modes"
                spacing: 4
                Repeater {
                    model: view.page === "modes" ? view.modes : null
                    delegate: Tile {
                        required property var modelData
                        choice: true
                        text: modelData.name
                        detail: modelData.detail
                        checked: view.currentMode.key === modelData.key
                        enabled: !view.busy && !view.options.gameRequest
                        Accessible.checkable: true
                        Accessible.checked: checked
                        onClicked: {
                            if (!checked) view.request("Mode", [modelData.key])
                            view.reset()
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                visible: view.page === "timer"
                spacing: 6
                Repeater {
                    model: [5, 15, 25]
                    CenterButton {
                        required property int modelData
                        Layout.fillWidth: true
                        glyph: "chronometer-symbolic"
                        text: modelData + Lang.pick(" мин", " min")
                        leading: true
                        surface: .025
                        enabled: !view.busy
                        onClicked: { view.request("Timer", [String(modelData * 60)]); view.reset() }
                    }
                }
                CenterButton {
                    Layout.fillWidth: true
                    visible: view.timerOn
                    glyph: "process-stop-symbolic"
                    text: Lang.pick("Отменить таймер · ", "Cancel timer · ") + view.remaining
                    leading: true
                    enabled: !view.busy
                    onClicked: { view.request("Timer", ["0"]); view.reset() }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                visible: view.page === "outputs"
                spacing: 5
                Repeater {
                    model: view.page === "outputs" ? view.audio?.outputs ?? null : null
                    delegate: CenterButton {
                        required property var model
                        readonly property var device: model.PulseObject
                        visible: !!device && device.name !== "auto_null"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: device?.description ?? ""
                        leading: true
                        selected: !!device?.default
                        glyph: selected ? "dialog-ok-apply-symbolic" : "audio-volume-high-symbolic"
                        onClicked: { device.default = true; view.reset() }
                    }
                }
                CenterButton {
                    leading: true
                    Layout.fillWidth: true
                    glyph: "configure-symbolic"
                    text: Lang.pick("Все настройки звука", "All sound settings")
                    onClicked: { view.reset(); view.details("org.kde.plasma.volume", "kcm_pulseaudio") }
                }
            }
            PC3.Label {
                visible: !!view.problem || !!view.options.gameRequest
                text: view.problem || Lang.pick("Переключается игровой режим…", "Switching Game Mode…")
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
        }
    }
}
