// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls.Basic as C
import "Features.js" as Features

Item {
    id: screen
    width: 1600
    height: 900
    focus: true
    readonly property bool russian: Qt.locale().name.split("_")[0] === "ru"
    readonly property bool light: config.Palette === "Light"
    function bounded(value, fallback, low, high) {
        const numeric = Number(value)
        return value === undefined || value === null || String(value).trim() === "" || !isFinite(numeric)
            ? fallback : Math.max(low, Math.min(high, numeric))
    }
    function flag(value, fallback) {
        const text = String(value).trim().toLowerCase()
        if (text === "true" || text === "1") return true
        if (text === "false" || text === "0") return false
        return fallback
    }
    readonly property real density: (bounded(config.Glass, 75, 60, 140) - 60) / 80
    readonly property bool optical: flag(config.OpticalGlass, true)
    readonly property real depth: bounded(config.GlassDepth, 80, 0, 100) / 100
    readonly property real bend: bounded(config.Refraction, 90, 0, 100) / 100
    readonly property real frost: bounded(config.GlassBlur, 35, 0, 100) / 100
    readonly property real saturation: bounded(config.WindowSaturation, 120, 0, 160) / 100
    readonly property real reflections: bounded(config.Reflections, 65, 0, 100) / 100
    readonly property bool glint: flag(config.Glint, true)
    readonly property Item wallpaperTexture: capture.item
    readonly property int motion: bounded(config.Motion, 100, 0, 150)
    readonly property int fade: motion ? Math.round(160 * motion / 100) : 0
    property bool idle: false
    property bool busy: false
    property bool manual: userModel.count === 0 || userModel.count > (userModel.disableAvatarsThreshold || 20)
    property bool failed: false
    property date now: new Date()
    readonly property bool showingKeyboard: keypad.item?.opened ?? false
    readonly property int visualHeight: Math.max(260, height - (showingKeyboard ? keypad.item.panelHeight : 0))
    readonly property bool compact: visualHeight < 610 || width < 670
    readonly property int inset: Math.max(12, Math.min(34, width * .018))
    readonly property string user: manual ? loginName.text : String(accounts.currentValue || "")
    readonly property string displayName: accounts.currentText || user
    readonly property bool usableSession: sessions.currentIndex >= 0 && sessions.currentIndex < sessions.count
    readonly property string enterTitle: russian ? "Войти" : "Log in"
    readonly property string secretTitle: russian ? "Пароль" : "Password"

    function focusInput() {
        if (manual && loginName.text.length === 0) loginName.forceActiveFocus()
        else secret.forceActiveFocus()
    }
    function resetInput() {
        secret.clear()
        failed = false
        idleTimer.restart()
    }
    function wake() {
        if (idle) {
            idle = false
            focusInput()
        }
        idleTimer.restart()
    }
    function submit() {
        if (busy || !usableSession || !user.length) return
        busy = true
        failed = false
        sddm.login(user, secret.text, sessions.currentIndex)
        secret.clear()
    }
    Component.onCompleted: Qt.callLater(focusInput)
    Keys.onPressed: event => {
        if (event.key !== Qt.Key_Escape) wake()
        if (event.key === Qt.Key_Escape) {
            resetInput()
            keypad.item?.dismiss()
            Qt.inputMethod.hide()
            screen.forceActiveFocus()
            idle = true
            event.accepted = true
        }
    }
    LoginDeparture {
        id: departure
        viewportHeight: screen.height
        motion: wall.animate ? screen.motion : 0
    }
    Connections {
        target: sddm
        function onLoginFailed() {
            departure.leaving = false
            screen.busy = false
            secret.clear()
            screen.failed = true
            screen.wake()
            screen.focusInput()
        }
        function onLoginSucceeded() {
            secret.clear()
            screen.busy = true
            departure.leaving = true
        }
    }
    Timer { interval: 1000; repeat: true; running: true; onTriggered: screen.now = new Date() }
    Timer {
        id: idleTimer
        interval: 60000
        running: true
        onTriggered: {
            if (screen.busy || shutdown.visible || accounts.popup.visible || sessions.popup.visible || layouts.popup.visible) restart()
            else {
                secret.clear()
                screen.failed = false
                screen.idle = true
                keypad.item?.dismiss()
                Qt.inputMethod.hide()
                screen.forceActiveFocus()
            }
        }
    }
    HoverHandler {
        // Qt can re-send a stationary pointer when the form or an overlay fades.
        // Do not restart the idle timer or wake the screen on those deliveries.
        property point previous: Qt.point(-1, -1)
        onPointChanged: {
            const here = point.scenePosition
            if (here.x < 0 || here.y < 0 || here.x >= screen.width || here.y >= screen.height) return
            const moved = previous.x >= 0 && (here.x !== previous.x || here.y !== previous.y)
            previous = here
            if (moved) screen.wake()
        }
    }

    Item {
        id: backdrop
        anchors.fill: parent
        Glass {
            id: wall
            anchors.fill: parent
            light: screen.light
            lockScreen: true
            styledLock: true
            motion: screen.motion
            depthProgress: departure.shadeAlpha
            photoUrl: String(Qt.resolvedUrl(config.background))
        }
        Rectangle {
            anchors.fill: parent
            opacity: departure.shadeAlpha
            gradient: Gradient {
                GradientStop { position: 0; color: screen.light ? "#99000000" : "#63000000" }
                GradientStop { position: .25; color: screen.light ? "#8a000000" : "#37000000" }
                GradientStop { position: .40; color: screen.light ? "#78000000" : "#1c000000" }
                GradientStop { position: .50; color: screen.light ? "#73000000" : "#2a000000" }
                GradientStop { position: .59; color: screen.light ? "#76000000" : "#36000000" }
                GradientStop { position: 1; color: screen.light ? "#a9000000" : "#65000000" }
            }
        }
    }

    // Only the backdrop is sampled. Freeze it while the form is hidden.
    Loader {
        id: capture
        anchors.fill: parent
        visible: false
        active: screen.optical && Features.shaderReady && (activeLayer.opacity > 0 || timeDisplay.visible)
            && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
        sourceComponent: ShaderEffectSource {
            sourceItem: backdrop
            hideSource: false
            smooth: true
            live: activeLayer.opacity > 0 || !wall.hasPhoto
            onLiveChanged: if (!live) scheduleUpdate()
            onTextureSizeChanged: if (!live) scheduleUpdate()
            readonly property real ratio: Math.min(1, 1920 / Math.max(1, width), 1200 / Math.max(1, height))
            textureSize: Qt.size(Math.max(1, Math.round(width * ratio)), Math.max(1, Math.round(height * ratio)))
        }
    }
    Column {
        id: timeDisplay
        opacity: departure.clockAlpha
        transform: Translate { y: departure.clockY }
        visible: screen.flag(config.showClock, true) && !screen.showingKeyboard && (screen.visualHeight >= 480 || screen.idle)
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.min(screen.height * .085, 104)
        spacing: -Math.round(digits.font.pixelSize * .13)
        ClockDate {
            anchors.horizontalCenter: parent.horizontalCenter
            day: screen.now
            screenHeight: screen.height
        }
        GlassClock {
            id: digits
            anchors.horizontalCenter: parent.horizontalCenter
            surface: screen
            wallpaper: screen.wallpaperTexture
            optical: screen.optical
            density: screen.density
            depth: screen.depth
            bend: screen.bend
            frost: screen.frost
            saturation: screen.saturation
            reflections: screen.reflections
            glint: screen.glint
            text: Qt.formatTime(screen.now, "hh:mm")
            color: "#fbffffff"
            digitSize: Math.min(170, screen.height * .169, screen.width * .18)
            font.weight: 610
            font.variableAxes: ({ "wght": 595 })
            font.features: ({ "tnum": 1 })
        }
    }
    MouseArea {
        anchors.fill: parent
        enabled: screen.idle
        onPressed: screen.wake()
    }
    Item {
        id: activeLayer
        width: screen.width
        height: screen.visualHeight
        opacity: screen.idle ? 0 : departure.formAlpha
        transform: Translate { y: departure.formY }
        enabled: !screen.idle && !screen.busy
        Behavior on opacity {
            enabled: !departure.leaving
            NumberAnimation { duration: screen.fade; easing.type: Easing.OutCubic }
        }
        Row {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: screen.inset
            spacing: 6
            KeyButton {
                surface: screen
                visible: keypad.item?.supported ?? false
                width: 38
                height: 38
                subtle: true
                glyph: screen.showingKeyboard ? "input-keyboard-virtual-hide" : "input-keyboard-virtual-show"
                label: screen.russian ? "Экранная клавиатура" : "On-screen keyboard"
                onClicked: {
                    if (screen.showingKeyboard) keypad.item.dismiss()
                    else { screen.focusInput(); keypad.item.present() }
                }
            }
            Choice {
                surface: screen
                id: layouts
                model: keyboard.layouts
                textRole: "longName"
                currentIndex: keyboard.currentLayout
                labelOnly: true
                width: 64
                visible: count > 0
                displayText: String(keyboard.layouts[currentIndex]?.shortName ?? currentText).toUpperCase()
                Accessible.name: screen.russian ? "Раскладка" : "Keyboard layout"
                onActivated: index => { keyboard.currentLayout = index; screen.focusInput() }
            }
        }
        Column {
            id: login
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: screen.compact ? 70 : Math.round(parent.height * .116)
            width: Math.min(parent.width - 34, Math.max(278, parent.width * .149))
            spacing: 6
            FormGlass {
                surface: screen
                visible: !screen.manual && !screen.showingKeyboard && screen.visualHeight > 500
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.round(Math.min(82, Math.max(52, screen.height * .075)))
                height: width
                radius: width / 2
                emphasis: .36
                Text {
                    anchors.centerIn: parent
                    text: screen.displayName.trim().substring(0,1).toLocaleUpperCase()
                    color: "white"
                    font.pixelSize: parent.width * .42
                    font.weight: Font.DemiBold
                    textFormat: Text.PlainText
                }
            }
            Choice {
                surface: screen
                id: accounts
                visible: !screen.manual
                width: Math.min(login.width, Math.max(110, implicitWidth + 24))
                height: 32
                strong: true
                upward: true
                labelOnly: true
                anchors.horizontalCenter: parent.horizontalCenter
                model: userModel
                textRole: "realName"
                valueRole: "name"
                currentIndex: userModel.lastIndex >= 0 ? userModel.lastIndex : 0
                Accessible.name: screen.russian ? "Пользователь" : "User"
                onActivated: { screen.resetInput(); screen.focusInput() }
            }
            component Pill: C.TextField {
                width: login.width
                height: screen.compact ? 40 : 46
                leftPadding: 17
                color: "#ffffff"
                placeholderTextColor: "#ddffffff"
                font.pixelSize: 16
                selectionColor: "#6dffffff"
                selectedTextColor: "#111111"
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                background: FormGlass {
                    surface: screen
                    focused: parent.activeFocus
                    emphasis: focused ? .34 : .06
                }
                onTextEdited: { screen.failed = false; screen.wake() }
            }
            Pill {
                id: loginName
                visible: screen.manual
                placeholderText: screen.russian ? "Имя пользователя" : "Username"
                Accessible.name: placeholderText
                onAccepted: secret.forceActiveFocus()
            }
            Pill {
                id: secret
                placeholderText: screen.secretTitle
                Accessible.name: placeholderText
                rightPadding: height + 8
                echoMode: TextInput.Password
                passwordMaskDelay: 0
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                onAccepted: screen.submit()
                KeyButton {
                    surface: screen
                    anchors.right: parent.right
                    anchors.rightMargin: 5
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.height - 10
                    height: width
                    glyph: mirrored ? "go-previous" : "go-next"
                    label: screen.enterTitle
                    enabled: screen.user.length > 0 && screen.usableSession
                    onClicked: screen.submit()
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                color: "#ffffff"
                font.pixelSize: 14
                font.weight: Font.Medium
                style: Text.Raised
                styleColor: "#9e000000"
                text: !screen.usableSession ? (screen.russian ? "Нет доступных сеансов" : "No available sessions")
                    : screen.failed ? (screen.russian ? "Не удалось войти" : "Login failed")
                    : keyboard.capsLock ? "Caps Lock" : ""
                Accessible.role: Accessible.StaticText
            }
        }
        Row {
            id: power
            spacing: 10
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: screen.inset
            KeyButton {
                surface: screen
                visible: sddm.canHibernate
                glyph: "system-hibernate"
                label: screen.russian ? "Гибернация" : "Hibernate"
                onClicked: { screen.resetInput(); sddm.hibernate() }
            }
            KeyButton {
                surface: screen
                visible: sddm.canSuspend
                glyph: "system-suspend"
                label: screen.russian ? "Сон" : "Sleep"
                onClicked: { screen.resetInput(); sddm.suspend() }
            }
            KeyButton {
                surface: screen
                visible: sddm.canReboot
                glyph: "system-reboot"
                label: screen.russian ? "Перезагрузить" : "Restart"
                onClicked: shutdown.ask(false)
            }
            KeyButton {
                surface: screen
                visible: sddm.canPowerOff
                glyph: "system-shutdown"
                label: screen.russian ? "Выключить" : "Shut down"
                onClicked: shutdown.ask(true)
            }
        }
        Row {
            id: bottomLeft
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: screen.inset
            spacing: 8
            Choice {
                surface: screen
                id: sessions
                upward: true
                model: sessionModel
                textRole: "name"
                currentIndex: sessionModel.lastIndex >= 0 ? sessionModel.lastIndex : 0
                visible: count > 0
                width: Math.min(implicitWidth, Math.max(68, screen.width - 2*screen.inset - power.width - 66))
                Accessible.name: screen.russian ? "Сеанс" : "Desktop session"
                onActivated: screen.focusInput()
            }
            KeyButton {
                surface: screen
                visible: userModel.count > 0
                glyph: screen.manual ? "system-user-list" : "system-user-prompt"
                label: screen.manual ? (screen.russian ? "Список пользователей" : "List users")
                                     : (screen.russian ? "Другой пользователь" : "Other user")
                onClicked: {
                    screen.resetInput()
                    screen.manual = !screen.manual
                    loginName.clear()
                    screen.focusInput()
                }
            }
        }
    }
    Loader {
        id: keypad
        opacity: departure.formAlpha
        transform: Translate { y: departure.formY }
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(screen.width, screen.height * 1.28)
        source: Qt.platform.pluginName.includes("wayland") ? "KWinKeyboard.qml" : "PanelKeyboard.qml"
    }
    component PowerButton: C.Button {
        id: action
        hoverEnabled: true
        horizontalPadding: 20
        implicitHeight: 40
        contentItem: Text {
            text: action.text
            textFormat: Text.PlainText
            font.pixelSize: 15
            font.weight: Font.Medium
            color: "#ffffff"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: FormGlass {
            surface: screen
            focused: action.visualFocus
            emphasis: action.down ? 1 : action.hovered || focused ? .8 : .38
        }
    }
    C.Popup {
        id: shutdown
        property bool poweringOff: false
        modal: true
        focus: true
        anchors.centerIn: parent
        padding: 16
        function ask(off) {
            screen.resetInput()
            poweringOff = off
            open()
        }
        background: Rectangle {
            radius: 22
            color: "#bc181818"
            FormGlass {
                surface: screen
                anchors.fill: parent
                radius: parent.radius
            }
        }
        contentItem: Row {
            spacing: 12
            PowerButton {
                text: screen.russian ? "Отмена" : "Cancel"
                onClicked: shutdown.close()
            }
            PowerButton {
                text: shutdown.poweringOff ? (screen.russian ? "Выключить" : "Shut down")
                                           : (screen.russian ? "Перезагрузить" : "Restart")
                onClicked: {
                    if (shutdown.poweringOff) sddm.powerOff()
                    else sddm.reboot()
                    shutdown.close()
                }
            }
        }
    }
}
