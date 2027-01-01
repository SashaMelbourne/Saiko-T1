pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.plasma.workspace.dbus as DBus

KCM.SimpleKCM {
    id: win
    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    function ui(english, russianText) { return win.russian ? russianText : english }
    implicitWidth: Kirigami.Units.gridUnit * 40
    implicitHeight: Kirigami.Units.gridUnit * 37
    property var snapshot: ({})
    property string errorText: ""
    readonly property int windowsPage: 2
    readonly property int modesPage: 3
    property int page: 0
    readonly property int defaultDensity: 75
    property int preview: defaultDensity
    property var pending: []
    readonly property string bus: "org.saiko.T1"
    readonly property var pages: [
        win.ui("Appearance", "Оформление"), win.ui("Panels", "Панели"),
        win.ui("Windows", "Окна"), win.ui("Modes", "Режимы"), win.ui("Games", "Игры")
    ]
    readonly property var modes: snapshot.modeOptions ?? []
    function ingest(raw) {
        try {
            snapshot=JSON.parse(String(raw?.value ?? raw))
            if (!density.pressed) preview=snapshot.glass ?? defaultDensity
            errorText=snapshot.error || ""
        } catch(e) { errorText=win.ui("Could not read settings", "Не удалось прочитать настройки") }
    }
    function send(method, args=[]) {
        const call=DBus.SessionBus.asyncCall({service:bus, path:"/SaikoT1", iface:bus,member:method,arguments:args})
        pending=pending.concat([call])
        function done() {
            if (call.isError) errorText=win.ui("The Saiko T1 service is unavailable", "Служба Saiko T1 недоступна")
            else if (method==="GetState") ingest(call.value)
            else if (String(call.value).startsWith("error")) errorText=String(call.value).slice(7)
            pending=pending.filter(c=>c!==call)
        }
        if(call.isFinished) done()
        else call.finished.connect(done)
    }
    function setValue(k,v) { send("Set",[k,JSON.stringify(v)]) }
    DBus.Properties {
        busType: DBus.BusType.Session
        service: win.bus
        path: "/SaikoT1"
        iface: win.bus
        onPropertiesChanged: (iface,changed) => {
            if (changed.State!==undefined) win.ingest(changed.State)
        }
    }
    DBus.DBusServiceWatcher {
        busType: DBus.BusType.Session
        watchedService: win.bus
        onRegisteredChanged: {
            if (registered) win.send("GetState")
            else win.errorText=win.ui("The Saiko T1 service is unavailable", "Служба Saiko T1 недоступна")
        }
    }
    Component.onCompleted: {
        if (Qt.application.arguments.includes("saikot1-modes")) page = modesPage
        else if (Qt.application.arguments.includes("saikot1-windows")) page = windowsPage
        send("GetState")
    }
    onPageChanged: if(flickable) flickable.contentY=flickable.originY
    Connections {
        target: kcm
        function onConfirmReset() { confirmation.open() }
    }
    Kirigami.PromptDialog {
        id: confirmation
        title: win.ui("Reset Saiko T1 settings to their defaults?", "Вернуть настройки Saiko T1 по умолчанию?")
        subtitle: win.ui("Your theme, wallpaper and pinned apps will stay the same.", "Тема, обои и закреплённые приложения сохранятся.")
        standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel
        onAccepted: win.send("Reset")
    }
    component Option: FormCard.FormSwitchDelegate {
        required property string key
        required property string head
        property string info: ""
        id: option
        // Kirigami wraps the native switch in FormDelegateLayout on newer
        // versions. The switch indicator owns a separate Button color set.
        readonly property var toggle: Array.from(contentItem?.content ?? contentItem?.children ?? [])
            .find(item => item.objectName === "checkControl")
        Binding {
            target: option.toggle?.indicator?.Kirigami.Theme ?? null
            property: "highlightColor"
            value: win.Kirigami.Theme.linkColor
            when: !!option.toggle?.indicator
        }
        text: head
        description: info
        checked: !!win.snapshot[key]
        onToggled: win.setValue(key,checked)
    }
    component Range: RowLayout {
        id: range
        required property string key
        required property string head
        required property int start
        required property int end
        readonly property alias pressed: slider.pressed
        readonly property alias currentValue: slider.value
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing * 1.5
        spacing: Kirigami.Units.largeSpacing
        QQC2.Label { text: range.head; Layout.preferredWidth: Kirigami.Units.gridUnit*11.5; wrapMode: Text.Wrap }
        QQC2.Slider {
            id: slider
            from: range.start; to: range.end; stepSize: 5; live: true
            readonly property int saved: win.snapshot[range.key] ?? (range.key==="glass" ? win.defaultDensity : 100)
            value: saved
            property int previewValue: -1
            readonly property bool previewing: previewValue >= 0
            Accessible.name: range.head
            Layout.fillWidth: true
            Layout.minimumWidth: Kirigami.Units.gridUnit*3
            // Coalesce pointer events to the latest value on the next frame.
            Timer {
                id: previewFrame
                interval: 16
                onTriggered: {
                    const next=Math.round(slider.value)
                    if (!slider.pressed || next===(slider.previewing ? slider.previewValue : slider.saved)) return
                    slider.previewValue=next
                    win.send("PreviewGlass",[range.key,JSON.stringify(next)])
                }
            }
            onMoved: {
                if (range.key==="glass") win.preview=Math.round(value)
                if(!pressed)win.setValue(range.key,Math.round(value))
                else if (range.key!=="motion" && win.snapshot.opticalGlass && !previewFrame.running)
                    previewFrame.start()
            }
            onPressedChanged: {
                if (pressed) return
                previewFrame.stop()
                if (Math.round(value)!==saved) win.setValue(range.key,Math.round(value))
                else if (previewing) win.send("CancelPreview")
                previewValue=-1
            }
            Component.onDestruction: if (previewing && win) win.send("CancelPreview")
        }
        QQC2.Label {
            text: Math.round(slider.value)+" %"; font.features: {"tnum":1}
            horizontalAlignment: Text.AlignRight; Layout.preferredWidth: Kirigami.Units.gridUnit*3
        }
    }
    component Section: FormCard.FormHeader { Layout.fillWidth: true; maximumWidth: width - 2*Kirigami.Units.largeSpacing }
    component Group: FormCard.FormCard {
        Layout.fillWidth: true
        maximumWidth: width - 2 * Kirigami.Units.largeSpacing
    }
    component Variant: QQC2.AbstractButton {
        id: variant
        required property string kind
        readonly property bool selected: win.snapshot.theme===kind
        Layout.fillWidth: true
        Layout.preferredWidth: Kirigami.Units.gridUnit*15
        padding: Kirigami.Units.smallSpacing
        text: kind==="dark" ? win.ui("Dark", "Тёмная") : win.ui("Light", "Светлая")
        Accessible.role: Accessible.RadioButton
        Accessible.checked: selected
        onClicked: win.send("Theme",[kind])
        background: Kirigami.ShadowedRectangle {
            radius: Kirigami.Units.cornerRadius*2
            color: Qt.alpha(Kirigami.Theme.textColor,variant.hovered || variant.selected ? .07 : 0)
            border.color: variant.visualFocus ? Kirigami.Theme.focusColor : (variant.selected ? Kirigami.Theme.linkColor : "transparent")
            border.width: 2
        }
        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: width*.448
                clip: true
                Kirigami.ShadowedImage {
                    anchors.fill: parent
                    radius: Kirigami.Units.cornerRadius
                    fillMode: Image.PreserveAspectCrop
                    source: variant.kind==="dark" ? "qrc:/kcm/kcm_saikot1/Dark.jpg" : "qrc:/kcm/kcm_saikot1/Light.jpg"
                }
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom; anchors.bottomMargin: parent.height*.15
                    color: variant.kind==="dark" ? Qt.rgba(.06,.06,.06,win.preview*.0056) : Qt.rgba(1,1,1,win.preview*.0059)
                    width: metrics.implicitWidth+Kirigami.Units.largeSpacing*2
                    height: metrics.implicitHeight+Kirigami.Units.smallSpacing*2
                    visible: parent.width>width && parent.height>height*1.35
                    radius: height/2
                    RowLayout {
                        id: metrics
                        anchors.centerIn: parent
                        spacing: Kirigami.Units.smallSpacing*1.5
                        Kirigami.Icon { source:"weather-clouds-symbolic"; isMask: true; color: label.color; implicitWidth: Kirigami.Units.iconSizes.small; implicitHeight: width }
                        QQC2.Label { id: label; text: "−1 °C";font: Kirigami.Theme.smallFont;color: variant.kind==="dark" ? "white" : "#151516" }
                        Rectangle { implicitWidth: 3; implicitHeight: 3; radius: 2; color: label.color; opacity: .7 }
                        QQC2.Label { text: "14:57"; font: Kirigami.Theme.smallFont; color: label.color }
                    }
                }
            }
            QQC2.RadioButton {
                Layout.alignment: Qt.AlignHCenter
                text: variant.text
                checked: variant.selected
                focusPolicy: Qt.NoFocus
                onClicked: variant.click()
            }
        }
    }
    header: QQC2.TabBar {
        id: tabs
        currentIndex: win.page
        Kirigami.Theme.inherit: false
        Kirigami.Theme.highlightColor: win.Kirigami.Theme.linkColor
        Repeater {
            model: win.pages
            delegate: QQC2.TabButton {
                required property string modelData
                required property int index
                text: modelData
                width: Math.max(implicitWidth,(tabs.availableWidth-tabs.spacing*(win.pages.length-1))/win.pages.length)
                onClicked: win.page=index
            }
        }
        onCurrentIndexChanged: if (currentIndex>=0 && currentIndex<win.pages.length) win.page=currentIndex
    }
    ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
        Kirigami.InlineMessage {
            visible: !!win.errorText || win.snapshot.enabled===false
            text: win.errorText || win.ui("Select a Saiko T1 theme to apply these settings", "Выбери тему Saiko T1, чтобы применить настройки")
            Layout.fillWidth: true
        }
        ColumnLayout {
            visible: win.page===0; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            RowLayout {
                Layout.fillWidth: true; spacing: 14
                Variant { kind: "light" }
                Variant { kind: "dark" }
            }
            Group {
                Option { key: "autoTheme"; head: win.ui("Light by day, dark at night", "Светлая днём, тёмная вечером"); info: win.ui("Follow KDE’s day and night schedule. Paired wallpapers switch with the theme.", "По расписанию дня и ночи KDE. Парные обои меняются вместе с темой.") }
            }
            Section { title: win.ui("Glass", "Стекло") }
            Group {
                Range { id: density; key: "glass"; head: win.ui("Glass density", "Плотность стекла"); start: 60;end: 140 }
                Option { key: "adaptiveGlass"; head: win.ui("Adjust contrast to the background", "Подстраивать контраст под фон") }
                Option { key: "glint"; head: win.ui("Soft highlight near the pointer", "Мягкий блик у курсора") }
            }
            Group {
                id: optics
                readonly property bool available: win.snapshot.glassStatus==="ready"
                Option {
                    key: "opticalGlass"; head: win.ui("Optical glass", "Оптическое стекло")
                    enabled: win.snapshot.opticalGlass!==undefined
                    info: !enabled ? win.ui("These options will appear the next time you sign in to Plasma.", "Параметры появятся после следующего входа в Plasma.")
                        : win.snapshot.glassStatus==="relogin" ? win.ui("KWin will detect the glass plugin the next time you sign in to Plasma.", "KWin увидит модуль стекла после следующего входа в Plasma.")
                        : win.snapshot.glassStatus==="unavailable" ? win.ui("The KWin effect is unavailable. Using standard blur.", "Эффект KWin недоступен. Используется обычное размытие.")
                        : win.snapshot.glassStatus==="blur" ? win.ui("Enable the Blur effect in KWin.", "Включи эффект «Размытие» в KWin.")
                        : win.snapshot.fullscreenGame ? win.ui("Paused during fullscreen games", "Приостановлено на время полноэкранной игры")
                        : win.ui("Refract the background in windows, panels, the dock and menus", "Преломление фона в окнах, на панелях, в доке и меню")
                }
                Option { key:"rcLeft"; head:win.ui("Left panel", "Левая панель"); enabled: win.snapshot.leftAvailable === true
                    info:win.ui("Use the existing dock and top panels when disabled. Requires the Saiko layout.", "При отключении останутся док и верхние панели. Нужна раскладка Saiko.") }
                Option { key:"rcRegular"; head:win.ui("Regular glass", "Стекло Regular")
                    info:win.ui("Turn off for Clear. Reopen applications to refresh supported surfaces.", "Отключи для Clear. Открой приложения заново для обновления поддерживаемых поверхностей.") }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "glassDepth"; head: win.ui("Edge width", "Ширина грани"); start: 0; end: 100 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "refraction"; head: win.ui("Panel and menu refraction", "Преломление панелей и меню"); start: 0; end: 100 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "glassBlur"; head: win.ui("Panel and menu blur", "Размытие панелей и меню"); start: 0; end: 100 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "reflections"; head: win.ui("Reflections", "Отражения"); start: 0; end: 100 }
            }
            Section { title: win.ui("Motion", "Движение") }
            Group { Range { key: "motion"; head: win.ui("Animation duration", "Длительность анимаций");start: 0;end: 150 } }
            Section { title: win.ui("Saiko T1 updates", "Обновления Saiko T1") }
            Group {
                FormCard.FormButtonDelegate {
                    objectName: "checkSaikoUpdates"
                    text: kcm.availableVersion ? win.ui("Download Saiko T1 ", "Скачать Saiko T1 ") + kcm.availableVersion : win.ui("Check for updates", "Проверить обновления")
                    description: kcm.updateStatus || win.ui("Check GitHub for the latest release", "Проверить последнюю версию на GitHub")
                    icon.name: kcm.availableVersion ? "download" : "view-refresh"
                    enabled: !kcm.checkingUpdates
                    onClicked: kcm.checkUpdates()
                }
            }
        }
        ColumnLayout {
            visible: win.page===1; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Group {
                Option { key:"smartCenter";head:win.ui("Activity next to the clock", "События рядом с часами"); info:win.ui("Music, downloads, devices and the timer", "Музыка, загрузки, устройства и таймер") }
                Option { key:"controlCenter";head:win.ui("Control Center", "Центр управления");info:win.ui("Open with the arrow in the system tray", "Открывать по стрелке в трее") }
                Option { key:"privacy";head:win.ui("Camera and microphone indicators", "Индикаторы камеры и микрофона") }
                Option { key:"playerWheel";head:win.ui("Scroll over the player to adjust volume", "Менять громкость колёсиком над плеером") }
            }
            Section { title:win.ui("Dock", "Док") }
            Group {
                Option { key:"dockHide";head:win.ui("Hide the dock when a window overlaps it", "Скрывать док при перекрытии окном") }
                Option { key:"downloads";head:win.ui("Recent downloads in the dock", "Последние загрузки в доке") }
                Option { key:"dockWheel";head:win.ui("Scroll to switch between windows of the same app", "Переключать окна приложения колёсиком") }
                Option { key:"dockStartup";head:win.ui("Animate app launches", "Анимация запуска приложений") }
            }
        }
        ColumnLayout {
            visible: win.page===win.windowsPage; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Section { title: win.ui("Window glass", "Стекло окон") }
            Loader {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing * 2
                Layout.rightMargin: Kirigami.Units.smallSpacing * 2
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                Layout.preferredHeight: active ? Kirigami.Units.gridUnit * 6 : 0
                active: win.page===win.windowsPage && windowGlass.available && !!kcm.hasGlassPreview
                        && GraphicsInfo.api !== GraphicsInfo.Software
                visible: active
                sourceComponent: ShaderEffect {
                    Accessible.role: Accessible.Graphic
                    Accessible.name: win.ui("Preview of window glass on a colorful background", "Предпросмотр стекла окна на цветном фоне")
                    readonly property real power: refractionControl.currentValue/100
                    readonly property real bevel: (2 + 15 * (win.snapshot.glassDepth ?? 80) / 100) * (1 + .5*power)
                    readonly property vector2d sizePx: Qt.vector2d(width,height)
                    readonly property real pixel: 1 / Screen.devicePixelRatio
                    readonly property vector4d shape: Qt.vector4d(width*.32,height*.34,12,bevel)
                    readonly property vector4d lens: Qt.vector4d(bevel*16/14, 60*power, 0,
                                                                 1.0)
                    readonly property real blurAmount: blurControl.currentValue/35
                    readonly property real light: win.snapshot.theme==="light" ? 1 : 0
                    readonly property real matte: win.snapshot.fullWindowGlass ? 0 : 1
                    fragmentShader: Qt.resolvedUrl("preview.frag.qsb")
                }
            }
            Group {
                id: windowGlass
                readonly property bool available: optics.available && !!win.snapshot.opticalGlass
                    && win.snapshot.fullWindowGlass !== undefined
                Option {
                    key: "fullWindowGlass"; head: win.ui("Full-window glass", "Стекло по всей поверхности")
                    enabled: windowGlass.available
                    info: !win.snapshot.opticalGlass ? win.ui("Enable optical glass under Appearance.", "Включи оптическое стекло в разделе «Оформление».")
                        : !enabled ? win.ui("Waiting for the KWin glass plugin", "Ожидание модуля стекла KWin")
                        : checked ? win.ui("Blur and refraction across the transparent area of the window", "Размытие и преломление по всей прозрачной части окна")
                        : win.ui("Glass around the edges with a matte center", "Стекло только по краям, в центре — матовый фон")
                }
                Range { id: blurControl; visible: windowGlass.available; key: "windowBlur"; head: win.ui("Background blur", "Размытие фона"); start: 0; end: 100 }
                Range { id: refractionControl; visible: windowGlass.available && win.snapshot.windowRefraction !== undefined; key: "windowRefraction"; head: win.ui("Refraction", "Преломление"); start: 0; end: 100 }
            }
            Section { title: win.ui("Window behavior", "Поведение окон") }
            Group {
                Option { key:"quickLook";head:win.ui("Quick Look in Dolphin", "Быстрый просмотр в Dolphin"); info:win.ui("Press Space to open or close a preview of the selected file", "Пробел открывает и закрывает просмотр выбранного файла") }
                Option { key:"switcher";head:win.ui("Saiko T1 window switcher", "Переключатель окон Saiko T1"); info:"Alt + Tab" }
                Option { key:"osd";head:win.ui("Compact on-screen displays", "Компактные системные индикаторы") }
                Option { key:"lockScreen";head:win.ui("Glass clock on the lock screen", "Стеклянные часы на экране блокировки") }
                Option {
                    key: "loginScreen"
                    visible: !!win.snapshot.loginAvailable
                    head: win.ui("Plasma Login appearance", "Оформление Plasma Login")
                    info: win.ui("Show Saiko T1 wallpaper and glass before sign-in. All users see this screen.", "Показывать обои и стекло Saiko T1 до входа в систему. Экран общий для всех пользователей.")
                }
                Option { key:"splash";head:win.ui("Glass splash screen when Plasma starts", "Стеклянная заставка при запуске Plasma") }
            }
            Section { title:win.ui("Multiple displays", "Несколько мониторов") }
            Group {
                Option { key:"shortcuts";head:win.ui("Move a window between displays", "Перенос окна между экранами");info:win.ui("Meta + Shift + ↑ or ↓", "Meta + Shift + ↑ или ↓") }
                Option { key:"rememberWindows";head:win.ui("Remember window positions", "Запоминать расположение окон");info:win.ui("Return open windows to a display when it reconnects", "Вернуть открытые окна на монитор после подключения") }
            }
        }
        ColumnLayout {
            visible: win.page===win.modesPage; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Group {
                Repeater {
                    model: win.modes.length
                    delegate: FormCard.FormRadioDelegate {
                        required property int index
                        readonly property var modelData: win.modes[index]
                        text: modelData[1]
                        description: modelData[2]
                        icon.name: modelData[3]
                        autoExclusive: true
                        checked: win.snapshot.mode===modelData[0]
                        enabled: win.snapshot.enabled===true && !win.snapshot.gameRequest
                        onClicked: if(win.snapshot.mode!==modelData[0]) win.send("Mode",[modelData[0]])
                    }
                }
            }
            QQC2.Label { text:win.ui("Select Normal to restore your previous settings.", "Выбери «Обычный», чтобы вернуть прежние настройки.");opacity:.8;wrapMode:Text.Wrap;Layout.fillWidth:true;Layout.margins:8 }
        }
        ColumnLayout {
            visible: win.page===4; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Group {
                Option { key:"pauseWallpaper"; head:win.ui("Pause live wallpapers while gaming", "Останавливать живые обои в игре"); info:win.ui("For fullscreen games in Gaming mode", "Для полноэкранных игр в игровом режиме") }
                Option { key:"gameStats"; head:win.ui("Local game history", "Локальная история игр"); info:win.ui("Check game processes every 2 seconds in all modes and keep up to 20 summaries on this device. Turning this off stops recording and keeps history.", "Проверять игровые процессы каждые 2 секунды во всех режимах и хранить до 20 сводок на устройстве. После отключения запись остановится, история сохранится.") }
            }
            Section { title:win.ui("Last session", "Последняя сессия") }
            Group {
                QQC2.Label {
                    Layout.fillWidth:true;Layout.margins:14
                    property var dataRow: win.snapshot.stats ?? ({})
                    wrapMode: Text.Wrap;lineHeight:1.55
                    text: !dataRow.ended ? win.ui("Session length and peak temperatures will appear here after you play.", "После игры здесь появятся длительность и пиковые температуры.") :
                        dataRow.ended+"    ·    "+Math.floor(dataRow.seconds/60)+win.ui(" min ", " мин ")+ dataRow.seconds%60+win.ui(" s", " с")+
                        (dataRow.cpu ? "\nCPU    "+dataRow.cpu+" °C":"")+(dataRow.gpu ? "    GPU    "+dataRow.gpu+" °C":"")+
                        (dataRow.throttle !==undefined ? win.ui("\nCPU throttling    ", "\nТроттлинг CPU    ")+dataRow.throttle+win.ui(" ms", " мс"):"")+
                        (dataRow.fps ? win.ui("\nAverage FPS    ", "\nСредний FPS    ")+dataRow.fps+"    ·    1% Low    "+dataRow.low:"")
                }
            }
            QQC2.Label { text:win.ui("FPS tracking requires a MangoHud log. In Steam, add this to the game’s launch options", "Для замеров FPS нужен журнал MangoHud. В Steam укажи в параметрах запуска игры"); opacity:.8; wrapMode:Text.Wrap;Layout.fillWidth:true;Layout.margins:6 }
            QQC2.TextField { Layout.fillWidth: true;readOnly: true;selectByMouse:true;text:"~/.local/bin/saiko-t1-log %command%";font.family:"monospace" }
        }
    }
}
