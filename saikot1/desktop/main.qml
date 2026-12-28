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
    implicitWidth: Kirigami.Units.gridUnit * 40
    implicitHeight: Kirigami.Units.gridUnit * 37
    property var snapshot: ({})
    property string errorText: ""
    property int page: 0
    readonly property int defaultDensity: 75
    property int preview: defaultDensity
    property var pending: []
    readonly property string bus: "org.saiko.T1"
    readonly property var pages: ["Оформление", "Панели", "Окна", "Режимы", "Игры"]
    readonly property var modes: snapshot.modeOptions ?? []
    function ingest(raw) {
        try {
            snapshot=JSON.parse(String(raw?.value ?? raw))
            if (!density.pressed) preview=snapshot.glass ?? defaultDensity
            errorText=snapshot.error || ""
        } catch(e) { errorText="Не удалось прочитать настройки" }
    }
    function send(method, args=[]) {
        const call=DBus.SessionBus.asyncCall({service:bus, path:"/SaikoT1", iface:bus,member:method,arguments:args})
        pending=pending.concat([call])
        function done() {
            if (call.isError) errorText="Служба Saiko T1 недоступна"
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
            else win.errorText="Служба Saiko T1 недоступна"
        }
    }
    Component.onCompleted: {
        if (Qt.application.arguments.includes("saikot1-modes")) page = pages.indexOf("Режимы")
        else if (Qt.application.arguments.includes("saikot1-windows")) page = pages.indexOf("Окна")
        send("GetState")
    }
    onPageChanged: if(flickable) flickable.contentY=flickable.originY
    Connections {
        target: kcm
        function onConfirmReset() { confirmation.open() }
    }
    Kirigami.PromptDialog {
        id: confirmation
        title: "Вернуть настройки Saiko T1 по умолчанию?"
        subtitle: "Тема, обои и закреплённые приложения сохранятся."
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
        text: kind==="dark" ? "Тёмная" : "Светлая"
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
            text: win.errorText || "Выбери тему Saiko T1, чтобы применить настройки"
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
                Option { key: "autoTheme"; head: "Светлая днём, тёмная вечером"; info: "По расписанию дня и ночи KDE. Парные обои меняются вместе с темой." }
            }
            Section { title: "Стекло" }
            Group {
                Range { id: density; key: "glass"; head: "Плотность стекла"; start: 60;end: 140 }
                Option { key: "adaptiveGlass"; head: "Подстраивать контраст под фон" }
                Option { key: "glint"; head: "Мягкий блик у курсора" }
            }
            Group {
                id: optics
                readonly property bool available: win.snapshot.glassStatus==="ready"
                Option {
                    key: "opticalGlass"; head: "Оптическое стекло"
                    enabled: win.snapshot.opticalGlass!==undefined
                    info: !enabled ? "Параметры появятся после следующего входа в Plasma."
                        : win.snapshot.glassStatus==="relogin" ? "KWin увидит модуль стекла после следующего входа в Plasma."
                        : win.snapshot.glassStatus==="unavailable" ? "Эффект KWin недоступен. Используется обычное размытие."
                        : win.snapshot.glassStatus==="blur" ? "Включи эффект «Размытие» в KWin."
                        : win.snapshot.fullscreenGame ? "Приостановлено на время полноэкранной игры"
                        : "Преломление фона в окнах, на панелях, в доке и меню"
                }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "glassDepth"; head: "Ширина грани"; start: 0; end: 100 }
                Range { id: saturationControl; visible: win.snapshot.windowSaturation !== undefined; key: "windowSaturation"; head: "Насыщенность стекла"; start: 0; end: 160 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "refraction"; head: "Преломление панелей и меню"; start: 0; end: 100 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "glassBlur"; head: "Размытие панелей и меню"; start: 0; end: 100 }
                Range { visible: optics.available && win.snapshot.opticalGlass; key: "reflections"; head: "Отражения"; start: 0; end: 100 }
            }
            Section { title: "Движение" }
            Group { Range { key: "motion"; head: "Длительность анимаций";start: 0;end: 150 } }
            Section { title: "Обновления Saiko T1" }
            Group {
                FormCard.FormButtonDelegate {
                    objectName: "checkSaikoUpdates"
                    text: kcm.availableVersion ? "Скачать Saiko T1 " + kcm.availableVersion : "Проверить обновления"
                    description: kcm.updateStatus || "Проверить последнюю версию на GitHub"
                    icon.name: kcm.availableVersion ? "download" : "view-refresh"
                    enabled: !kcm.checkingUpdates
                    onClicked: kcm.checkUpdates()
                }
            }
        }
        ColumnLayout {
            visible: win.page===1; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Group {
                Option { key:"smartCenter";head:"События рядом с часами"; info:"Музыка, загрузки, устройства и таймер" }
                Option { key:"controlCenter";head:"Центр управления";info:"Открывать по стрелке в трее" }
                Option { key:"privacy";head:"Индикаторы камеры и микрофона" }
                Option { key:"playerWheel";head:"Менять громкость колёсиком над плеером" }
            }
            Section { title:"Док" }
            Group {
                Option { key:"dockHide";head:"Скрывать док при перекрытии окном" }
                Option { key:"downloads";head:"Последние загрузки в доке" }
                Option { key:"dockWheel";head:"Переключать окна приложения колёсиком" }
                Option { key:"dockStartup";head:"Анимация запуска приложений" }
            }
        }
        ColumnLayout {
            visible: win.page===2; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Section { title: "Стекло окон" }
            Loader {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.smallSpacing * 2
                Layout.rightMargin: Kirigami.Units.smallSpacing * 2
                Layout.bottomMargin: Kirigami.Units.smallSpacing
                Layout.preferredHeight: active ? Kirigami.Units.gridUnit * 6 : 0
                active: win.page===2 && windowGlass.available && !!kcm.hasGlassPreview
                        && GraphicsInfo.api !== GraphicsInfo.Software
                visible: active
                sourceComponent: ShaderEffect {
                    Accessible.role: Accessible.Graphic
                    Accessible.name: "Предпросмотр стекла окна на цветном фоне"
                    readonly property real power: refractionControl.currentValue/100
                    readonly property real bevel: (2 + 15 * (win.snapshot.glassDepth ?? 80) / 100) * (1 + .5*power)
                    readonly property vector2d sizePx: Qt.vector2d(width,height)
                    readonly property real pixel: 1 / Screen.devicePixelRatio
                    readonly property vector4d shape: Qt.vector4d(width*.32,height*.34,12,bevel)
                    readonly property vector4d lens: Qt.vector4d(bevel*16/14, 60*power, 0,
                                                                 saturationControl.currentValue/100)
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
                    key: "fullWindowGlass"; head: "Стекло по всей поверхности"
                    enabled: windowGlass.available
                    info: !win.snapshot.opticalGlass ? "Включи оптическое стекло в разделе «Оформление»."
                        : !enabled ? "Ожидание модуля стекла KWin"
                        : checked ? "Размытие и преломление по всей прозрачной части окна"
                        : "Стекло только по краям, в центре — матовый фон"
                }
                Range { id: blurControl; visible: windowGlass.available; key: "windowBlur"; head: "Размытие фона"; start: 0; end: 100 }
                Range { id: refractionControl; visible: windowGlass.available && win.snapshot.windowRefraction !== undefined; key: "windowRefraction"; head: "Преломление"; start: 0; end: 100 }
            }
            Section { title: "Поведение окон" }
            Group {
                Option { key:"quickLook";head:"Быстрый просмотр в Dolphin"; info:"Пробел открывает и закрывает просмотр выбранного файла" }
                Option { key:"switcher";head:"Переключатель окон Saiko T1"; info:"Alt + Tab" }
                Option { key:"osd";head:"Компактные системные индикаторы" }
                Option { key:"lockScreen";head:"Стеклянные часы на экране блокировки" }
                Option {
                    key: "loginScreen"
                    visible: !!win.snapshot.loginAvailable
                    head: "Оформление Plasma Login"
                    info: "Показывать обои и стекло Saiko T1 до входа в систему. Экран общий для всех пользователей."
                }
                Option { key:"splash";head:"Стеклянная заставка при запуске Plasma" }
            }
            Section { title:"Несколько мониторов" }
            Group {
                Option { key:"shortcuts";head:"Перенос окна между экранами";info:"Meta + Shift + ↑ или ↓" }
                Option { key:"rememberWindows";head:"Запоминать расположение окон";info:"Вернуть открытые окна на монитор после подключения" }
            }
        }
        ColumnLayout {
            visible: win.page===3; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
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
            QQC2.Label { text:"Выбери «Обычный», чтобы вернуть прежние настройки.";opacity:.8;wrapMode:Text.Wrap;Layout.fillWidth:true;Layout.margins:8 }
        }
        ColumnLayout {
            visible: win.page===4; Layout.fillWidth: true; Layout.maximumWidth: Kirigami.Units.gridUnit*38; Layout.alignment: Qt.AlignHCenter; spacing: Kirigami.Units.smallSpacing
            Group {
                Option { key:"pauseWallpaper"; head:"Останавливать живые обои в игре"; info:"Для полноэкранных игр в игровом режиме" }
                Option { key:"gameStats"; head:"Итоги игровой сессии"; info:"Сохранять последний отчёт на этом компьютере" }
            }
            Section { title:"Последняя сессия" }
            Group {
                QQC2.Label {
                    Layout.fillWidth:true;Layout.margins:14
                    property var dataRow: win.snapshot.stats ?? ({})
                    wrapMode: Text.Wrap;lineHeight:1.55
                    text: !dataRow.ended ? "После игры здесь появятся длительность и пиковые температуры." :
                        dataRow.ended+"    ·    "+Math.floor(dataRow.seconds/60)+" мин "+ dataRow.seconds%60+" с"+
                        (dataRow.cpu ? "\nCPU    "+dataRow.cpu+" °C":"")+(dataRow.gpu ? "    GPU    "+dataRow.gpu+" °C":"")+
                        (dataRow.throttle !==undefined ? "\nТроттлинг CPU    "+dataRow.throttle+" мс":"")+
                        (dataRow.fps ? "\nСредний FPS    "+dataRow.fps+"    ·    1% Low    "+dataRow.low:"")
                }
            }
            QQC2.Label { text:"Для замеров FPS нужен журнал MangoHud. В Steam укажи в параметрах запуска игры"; opacity:.8; wrapMode:Text.Wrap;Layout.fillWidth:true;Layout.margins:6 }
            QQC2.TextField { Layout.fillWidth: true;readOnly: true;selectByMouse:true;text:"~/.local/bin/saiko-t1-log %command%";font.family:"monospace" }
        }
    }
}
