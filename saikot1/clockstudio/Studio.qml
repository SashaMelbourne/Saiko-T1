// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as C
import QtQuick.Dialogs
import QtQuick.Effects

C.ApplicationWindow {
    id: win
    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    function ui(english, russianText) { return win.russian ? russianText : english }
    required property QtObject storage
    required property var photos
    required property var globals
    readonly property var installed: {
        const profile = digits.clockProfile, finish = digits.clockFinish
        return {glassDepth: Math.round(100*profile.x), refraction: Math.round(100*profile.y),
                glassBlur: Math.round(100*profile.z), reflections: Math.round(100*profile.w),
                relief: Math.round(100*finish.x), transmission: Math.round(100*finish.y),
                edge: Math.round(100*finish.z), brightness: Math.round(100*finish.w)}
    }
    required property int initialPhoto
    required property bool initialDay
    required property real density
    required property bool hasGlint
    title: win.ui("Saiko T1 · Clock glass", "Saiko T1 · Стекло часов")
    width: 1400
    height: 850
    minimumWidth: 1050
    minimumHeight: 650
    visible: true

    readonly property var flat: ({relief:0, glassDepth:30, refraction:51, glassBlur:35,
        reflections:65, transmission:52, edge:90, brightness:50})
    readonly property var fields: [
        ["relief", win.ui("Curvature", "Выпуклость"), win.ui("From flat glass on the left to a rounded lens on the right", "Слева плоское стекло, справа округлая линза")],
        ["glassDepth", win.ui("Edge width", "Ширина грани"), win.ui("Thickness of the refracting edge", "Толщина преломляющей кромки")],
        ["edge", win.ui("Edge highlight", "Свет на грани"), win.ui("Brightness of the thin highlight around the edge", "Яркость тонкого блика по контуру")],
        ["reflections", win.ui("Reflections", "Отражения"), win.ui("Intensity of reflected light", "Интенсивность отражённого света")],
        ["transmission", win.ui("Transparency", "Прозрачность"), win.ui("How much of the background shows through the glass", "Сколько фона пропускает стекло")],
        ["refraction", win.ui("Refraction", "Преломление"), win.ui("How far the wallpaper shifts at the edge", "Смещение рисунка обоев на кромке")],
        ["glassBlur", win.ui("Blur", "Размытие"), win.ui("Softness of details under the glass", "Мягкость деталей под стеклом")],
        ["brightness", win.ui("Digit brightness", "Яркость цифр"), win.ui("50 keeps the original brightness", "50 — исходная яркость материала")]
    ]
    property var chosen: storage.read(true)
    property var values: flat
    property int photoIndex: initialPhoto
    property bool day: initialDay
    property string userImage: ""
    property bool locked: false
    property int zoom: 2
    property int sample: 0
    property bool compare: false
    property bool ready: false
    property string message: ""
    property date now: new Date()
    readonly property var photo: photos[photoIndex] || photos[0]
    readonly property string sourceUrl: userImage || (day ? photo.light : photo.dark)
    readonly property bool failure: digits.shaderFailed || (ready && !digits.layer.enabled)
    readonly property bool loaded: !sourceUrl || image.status === Image.Ready
    readonly property var times: ["20:58","12:34","09:17","16:11","23:46",win.ui("Now", "Сейчас")]
    function data() {
        return {values:values, wallpaper:photo.name, customImage:userImage, light:day, lock:locked,
                time:sample, zoom:zoom, density:density, glint:hasGlint, baseline:installed}
    }
    function restore(state) {
        if (!state.values) return
        const safe = {}
        for (const [key] of fields) {
            const v = state.values[key]
            safe[key] = Number.isFinite(v) ? Math.min(100,Math.max(0,Math.round(v))) : flat[key]
        }
        values = safe
        const i = photos.findIndex(item => item.name === state.wallpaper)
        photoIndex = i < 0 ? initialPhoto : i
        userImage = String(state.customImage || "").startsWith("file:///") ? state.customImage : ""
        day = !!state.light
        locked = !!state.lock
        sample = Math.max(0,Math.min(times.length-1, state.time || 0))
        zoom = Math.max(0,Math.min(3,state.zoom ?? 2))
        compare = false
    }
    function change(key, value) {
        const copy = Object.assign({},values)
        copy[key] = Math.round(value)
        preset(copy)
    }
    function preset(settings) {
        compare = false
        values = settings
    }
    function save() {
        if (compare || failure || !loaded) return
        if (storage.write(true, data())) {
            chosen = storage.read(true)
            message = win.ui("Preset saved", "Вариант сохранён")
        } else message = win.ui("Could not save preset", "Ошибка сохранения")
    }
    function edited() {
        if (!ready) return
        message = ""
        draft.restart()
    }
    onValuesChanged: edited()
    onPhotoIndexChanged: edited()
    onUserImageChanged: edited()
    onDayChanged: edited()
    onZoomChanged: edited()
    onSampleChanged: edited()
    onLockedChanged: edited()
    Timer { id: draft; interval: 400; onTriggered: win.storage.write(false,win.data()) }
    Timer { interval: 1000; repeat: true; running: win.sample === win.times.length-1; onTriggered: win.now = new Date() }
    onClosing: if (ready) storage.write(false,data())
    Component.onCompleted: {
        const last = storage.read(false)
        restore(last.values ? last : chosen)
        ready = true
    }
    Shortcut { sequence: StandardKey.Save; onActivated: win.save() }
    Shortcut { sequence: "Ctrl+B"; onActivated: win.compare = !win.compare }
    FileDialog {
        id: picker
        title: win.ui("Choose a background to preview", "Выбери фон для проверки")
        nameFilters: [win.ui("Images (*.jpg *.jpeg *.png *.webp *.avif *.jxl *.bmp)", "Изображения (*.jpg *.jpeg *.png *.webp *.avif *.jxl *.bmp)")]
        onAccepted: win.userImage = selectedFile.toString()
    }

    readonly property alias canvas: canvas
    Rectangle {
        id: canvas
        anchors.fill: parent
        color: win.palette.window
        RowLayout {
            anchors.fill: parent
            anchors.margins: 22
            spacing: 26
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 16
                RowLayout {
                    spacing: 8
                    C.ComboBox {
                        Layout.preferredWidth: 217
                        Layout.minimumWidth: 140
                        model: win.photos
                        textRole: "name"
                        currentIndex: win.photoIndex
                        displayText: win.userImage ? win.ui("Custom background", "Свой фон") : win.photo.name
                        onActivated: index => { win.userImage = ""; win.photoIndex = index }
                    }
                    C.Button { icon.name: "document-open"; display: C.AbstractButton.IconOnly; text: win.ui("Custom wallpaper", "Свои обои"); onClicked: picker.open() }
                    C.ComboBox {
                        model: [win.ui("Dark", "Тёмная"), win.ui("Light", "Светлая")]
                        currentIndex: win.day ? 1 : 0
                        onActivated: index => win.day = !!index
                    }
                    Item { Layout.fillWidth: true }
                    C.ComboBox {
                        model: [win.ui("Login screen", "Экран входа"), win.ui("Lock screen", "Блокировка")]
                        currentIndex: win.locked ? 1 : 0
                        onActivated: index => win.locked = !!index
                    }
                }
                Rectangle {
                    id: preview
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#0d0e10"
                    clip: true
                    Item {
                        id: scene
                        width: 3072
                        height: 1728
                        visible: true
                        readonly property bool light: win.day
                        Item {
                            id: wall
                            anchors.fill: parent
                            Item {
                                id: raw
                                anchors.fill: parent
                                Image {
                                    id: image
                                    anchors.fill: parent
                                    source: win.sourceUrl
                                    asynchronous: true
                                    autoTransform: true
                                    fillMode: Image.PreserveAspectCrop
                                    cache: false
                                }
                                Row {
                                    visible: !win.sourceUrl
                                    Repeater {
                                        model: 96
                                        Rectangle {
                                            required property int index
                                            width: 32; height: scene.height
                                            color: index%2 ? (win.day ? "#f8f6ea" : "#547891") : (win.day ? "#94b6c8" : "#102036")
                                        }
                                    }
                                }
                            }
                            Rectangle {
                                anchors.fill: parent
                                gradient: Gradient {
                                    GradientStop { position: 0; color: win.day ? "#99000000" : "#63000000" }
                                    GradientStop { position: .25; color: win.day ? "#8a000000" : "#37000000" }
                                    GradientStop { position: .40; color: win.day ? "#78000000" : "#1c000000" }
                                    GradientStop { position: .50; color: win.day ? "#73000000" : "#2a000000" }
                                    GradientStop { position: .59; color: win.day ? "#76000000" : "#36000000" }
                                    GradientStop { position: 1; color: win.day ? "#a9000000" : "#65000000" }
                                }
                            }
                        }
                        ShaderEffectSource {
                            id: tex
                            anchors.fill: parent
                            visible: false
                            sourceItem: win.locked ? raw : wall
                            textureSize: win.locked ? Qt.size(3072,1728) : Qt.size(1920,1080)
                            smooth: true
                        }
                        Column {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: win.locked ? Math.round(scene.height*.084) : 100
                            spacing: -Math.round(digits.font.pixelSize * (win.locked ? .15 : .115))
                            layer.enabled: win.locked
                            layer.effect: MultiEffect {
                                shadowEnabled: true; shadowBlur: .72; shadowOpacity: .18; shadowVerticalOffset: 3
                            }
                            ClockDate {
                                objectName: "previewDate"
                                anchors.horizontalCenter: parent.horizontalCenter
                                day: win.now
                                screenHeight: scene.height
                            }
                            GlassClock {
                                id: digits
                                objectName: "previewDigits"
                                anchors.horizontalCenter: parent.horizontalCenter
                                surface: scene
                                wallpaper: tex
                                rawWallpaper: win.locked
                                text: win.sample === win.times.length-1 ? Qt.formatTime(win.now,"hh:mm") : win.times[win.sample]
                                color: win.locked ? "#e9ffffff" : "#fbffffff"
                                digitSize: win.locked ? 170 : 165
                                font.weight: 610
                                font.variableAxes: ({ "wght": 595 })
                                font.features: ({ "tnum": 1 })
                                renderType: win.locked ? Text.NativeRendering : Text.QtRendering
                                density: win.density
                                depth: win.globals.glassDepth / 100
                                bend: win.globals.refraction / 100
                                frost: win.globals.glassBlur / 100
                                glint: win.hasGlint
                                saturation: win.globals.windowSaturation / 100
                                reflections: win.globals.reflections / 100
                                lens: win.compare ? clockProfile : Qt.vector4d(win.values.glassDepth/100,
                                    win.values.refraction/100, win.values.glassBlur/100, win.values.reflections/100)
                                tuning: win.compare ? clockFinish : Qt.vector4d(win.values.relief/100,
                                    win.values.transmission/100, win.values.edge/100, win.values.brightness/100)
                            }
                        }
                    }
                    ShaderEffectSource {
                        anchors.centerIn: parent
                        readonly property real fit: Math.min(preview.width/scene.width,preview.height/scene.height)
                        readonly property real factor: win.zoom === 0 ? Math.max(.01,fit) : Math.max(.01, Math.min([0,1,1.5,2][win.zoom], preview.width/535,
                            preview.height/(win.locked ? 262 : 234)))
                        width: win.zoom === 0 ? scene.width*fit : Math.min(preview.width,scene.width*factor)
                        height: win.zoom === 0 ? scene.height*fit : Math.min(preview.height,scene.height*factor)
                        sourceItem: scene
                        hideSource: true
                        sourceRect: Qt.rect(Math.round((scene.width - width/factor)/2),
                            Math.max(0, Math.round((win.locked ? 241 : 194) - height/factor/2)),
                            Math.round(width/factor),Math.round(height/factor))
                        textureSize: Qt.size(sourceRect.width,sourceRect.height)
                        smooth: true
                        mipmap: win.zoom === 0
                        visible: win.loaded && !win.failure
                    }
                    C.Label {
                        anchors.centerIn: parent
                        visible: win.failure || !win.loaded
                        color: "white"
                        text: win.failure ? win.ui("Could not start the glass shader", "Не удалось запустить шейдер стекла") :
                            (image.status === Image.Error ? win.ui("Could not open the background. Choose another wallpaper.", "Не удалось открыть фон. Выбери другие обои.") : win.ui("Loading…", "Загрузка…"))
                    }
                }
                RowLayout {
                    spacing: 10
                    C.ComboBox {
                        model: win.times
                        currentIndex: win.sample
                        onActivated: index => win.sample = index
                    }
                    C.ComboBox {
                        model: [win.ui("Fit to screen", "Весь экран"), "100 %", "150 %", "200 %"]
                        currentIndex: win.zoom
                        onActivated: index => win.zoom = index
                    }
                    Item { Layout.fillWidth: true }
                    C.Button {
                        text: win.compare ? win.ui("Back to editing", "Вернуться к настройке") : win.ui("Compare with original", "Сравнить с оригиналом")
                        icon.name: "view-compare"
                        checked: win.compare
                        onClicked: win.compare = !win.compare
                        C.ToolTip.visible: hovered
                        C.ToolTip.text: "Ctrl+B"
                    }
                }
            }
            ColumnLayout {
                Layout.preferredWidth: 380
                Layout.maximumWidth: 410
                Layout.minimumWidth: 340
                Layout.fillHeight: true
                spacing: 12
                C.Label {
                    text: win.ui("Clock glass", "Стекло часов")
                    font.pixelSize: 24
                    font.weight: Font.DemiBold
                }
                RowLayout {
                    spacing: 6
                    C.Button { text: win.ui("Flat", "Плоское"); Layout.fillWidth: true; onClicked: win.preset(win.flat) }
                    C.Button { text: win.ui("Original", "Исходное"); Layout.fillWidth: true; onClicked: win.preset(win.installed) }
                    C.Button {
                        text: win.ui("Saved", "Сохранённое"); Layout.fillWidth: true
                        enabled: !!win.chosen.values
                        onClicked: win.restore(win.chosen)
                    }
                }
                C.ScrollView {
                    id: scroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    C.ScrollBar.horizontal.policy: C.ScrollBar.AlwaysOff
                    clip: true
                    Column {
                        width: scroll.availableWidth
                        spacing: Math.max(6, Math.floor((scroll.availableHeight-8*68)/7))
                        Repeater {
                            model: win.fields
                            delegate: Column {
                                id: row
                                required property var modelData
                                readonly property string key: modelData[0]
                                width: parent.width - 8
                                height: 68
                                RowLayout {
                                    width: parent.width
                                    height: 36
                                    C.Label { text: row.modelData[1]; Layout.fillWidth: true; font.weight: Font.Medium }
                                    C.SpinBox {
                                        from: 0; to: 100
                                        value: win.values[row.key]
                                        editable: true
                                        Layout.preferredWidth: 96
                                        leftPadding: 12
                                        Accessible.name: row.modelData[1]
                                        onValueModified: win.change(row.key, value)
                                    }
                                }
                                C.Slider {
                                    width: parent.width
                                    height: 30
                                    from: 0; to: 100; stepSize: 0
                                    value: win.values[row.key]
                                    Accessible.name: row.modelData[1]
                                    onMoved: win.change(row.key, value)
                                    C.ToolTip.delay: 750
                                    C.ToolTip.visible: hovered && !pressed
                                    C.ToolTip.text: row.modelData[2]
                                }
                            }
                        }
                    }
                }
                C.Label {
                    Layout.fillWidth: true
                    text: win.compare ? win.ui("Showing the original glass", "На экране исходное стекло") : win.message || win.ui("Preview only. Your theme will stay the same.", "Только предпросмотр. Тема не изменится.")
                    opacity: win.message || win.compare ? 1 : .72
                    wrapMode: Text.Wrap
                }
                C.Button {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    text: win.ui("Save preset", "Сохранить вариант")
                    highlighted: true
                    icon.name: "document-save"
                    enabled: !win.compare && win.loaded && !win.failure
                    onClicked: win.save()
                }
            }
        }
    }
}
