// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk
import org.kde.kirigami as Kirigami
import "AgentPolicy.js" as AgentPolicy

// The search field remains the sole editor. There is deliberately no binding
// to its text: only an explicit activation calls ask() on a fresh page.
FocusScope {
    id: pane
    property bool light: false
    property bool regularActive: false
    property int motion: 100
    property QtObject provider: typeof deepSeekProvider === "undefined" ? null : deepSeekProvider
    readonly property var agent: AgentPolicy.provider
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    property color ink: T1.foreground(light)
    readonly property bool compact: width < 568
    readonly property int margin: compact ? 22 : 28
    readonly property int titleHeight: 36
    // Measure against the destination, including on short screens.
    property real targetHeight: height
    readonly property bool finished: session.complete
    // Keep Stop fixed throughout a stream. Fit a finished answer once;
    // long answers scroll inside the panel instead of growing the window.
    implicitHeight: !session.ready ? Math.max(130, Math.ceil(result.implicitHeight) + 82) : !finished ? 236
        : Math.min(346, Math.max(202, titleHeight + 78 + result.implicitHeight))
    signal backRequested()
    signal closeRequested()
    signal continueRequested(string question, string answer)

    function ask(text: string): void {
        if (session.ready && !session.question) session.submit(text)
    }
    function stop(): void { session.clear() }
    function focusAnswer(): void { output.forceActiveFocus(Qt.ShortcutFocusReason) }
    function scrollPage(forward: bool): void {
        const dy = (forward ? 1 : -1) * output.height * .9
        output.contentY = Math.max(0, Math.min(output.contentHeight - output.height, output.contentY + dy))
    }
    function back(): void { stop(); backRequested() }
    onVisibleChanged: if (!visible) stop()
    Connections {
        target: pane.Window.window
        function onVisibleChanged() { if (!pane.Window.window?.visible) pane.stop() }
    }
    Keys.onEscapePressed: event => { if (!event.isAutoRepeat) back() }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_W && event.modifiers === Qt.ControlModifier) {
            event.accepted = true
            if (event.isAutoRepeat) return
            stop()
            closeRequested()
        }
    }
    DeepSeekSession { id: session; provider: pane.provider }

    component Label: Text {
        renderType: Text.NativeRendering
        color: pane.ink
        font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
        font.pixelSize: T1.body.size
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }

    Label {
        visible: session.ready
        x: pane.margin
        width: parent.width - 2 * x
        height: pane.titleHeight
        verticalAlignment: Text.AlignVCenter
        font.weight: T1.heading.weight
        font.pixelSize: pane.compact ? 15 : 17
        text: session.mode === "local" ? (pane.ru ? "Локальная модель" : "Local model") : pane.agent.name + " API"
    }

    Rectangle {
        visible: !session.ready
        x: 25
        width: parent.width - 50
        height: 1
        color: T1.foreground(pane.light)
        opacity: .13
    }
    Flickable {
        id: output
        objectName: "quickScroll"
        x: pane.margin
        y: session.ready ? pane.titleHeight + 4 : 0
        width: pane.width - x - pane.margin
        height: Math.max(0, actions.y - y - 4)
        clip: true
        contentWidth: width
        contentHeight: result.height
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        Keys.onPressed: event => {
            if (event.key !== Qt.Key_PageUp && event.key !== Qt.Key_PageDown) return
            event.accepted = true
            pane.scrollPage(event.key === Qt.Key_PageDown)
        }
        Column {
            id: result
            width: parent.width
            y: session.ready ? 0 : Math.max(0, Math.round((output.height - height) / 2))
            spacing: session.ready ? 10 : 5
            Label {
                objectName: "quickStatus"
                visible: !session.ready
                width: parent.width
                font.pixelSize: pane.compact ? T1.editor.size : T1.heading.size
                font.weight: T1.heading.weight
                text: pane.ru ? "Агент не подключён" : "Agent not connected"
            }
            TextEdit {
                renderType: TextEdit.NativeRendering
                id: answer
                objectName: "quickAnswerText"
                width: parent.width
                visible: !!text
                readOnly: true
                selectByMouse: true
                activeFocusOnTab: true
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                color: pane.ink
                font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                font.pixelSize: T1.editor.size
                text: session.answer
            }
            Label {
                objectName: "quickMessage"
                width: parent.width
                visible: !!text
                opacity: MaterialInk.textOpacity(pane.regularActive,.8)
                color: session.errorCode ? MaterialInk.role(pane.light,pane.regularActive,"danger",pane.ink) : pane.ink
                Accessible.role: Accessible.StaticText
                font.pixelSize: pane.compact ? 14 : 15
                text: !session.ready
                    ? (pane.ru ? "Для ответа нужен API или локальная модель.\nВопрос не отправлен."
                               : "Replies require an API connection or a local model.\nYour question was not sent.")
                    : !session.question ? (pane.ru ? "Выберите вопрос в поиске ещё раз." : "Select your question in search again.")
                    : session.status(pane.ru)
            }
        }
    }

    component Action: SearchButton {
        id: action
        // Qt can keep keyboard focus on a hidden button. A finished request
        // must never be resubmitted by Enter hitting a stale Retry action.
        enabled: visible
        onVisibleChanged: if (!visible && activeFocus && pane.visible) pane.focusAnswer()
        property string symbol
        property bool iconOnly: pane.compact && !!symbol
        property int captionSize: 14
        property string reserveText
        FontMetrics { id: metrics; font: caption.font }
        height: 40
        width: iconOnly ? 40 : Math.ceil(Math.max(caption.implicitWidth, metrics.advanceWidth(reserveText))) + 16
        ink: pane.ink
        regularActive: pane.regularActive
        materialLight: pane.light
        fade: pane.motion > 0 ? Kirigami.Units.shortDuration : 0
        opacity: MaterialInk.textOpacity(pane.regularActive && action.enabled,feedback.value)
        ButtonFade {
            id: feedback
            duration: action.visible ? action.fade : 0
            level: action.down ? .58 : action.hovered || action.visualFocus ? 1 : .82
        }
        Kirigami.Icon {
            visible: action.iconOnly
            anchors.centerIn: parent
            width: 19
            height: width
            isMask: true
            color: pane.ink
            source: action.symbol
            roundToIconSize: false
            animated: false
        }
        Label {
            id: caption
            anchors.centerIn: parent
            font.pixelSize: action.captionSize
            font.weight: Font.Medium
            visible: !action.iconOnly
            text: action.text
        }
    }
    Item {
        id: actions
        x: pane.margin - 8
        width: pane.width - x - pane.margin + 8
        y: pane.height - height - (session.ready ? (pane.targetHeight < 172 ? 12 : 18) : 3)
        height: 40
        Rectangle {
            x: 25 - actions.x
            y: session.ready ? -6 : -3
            width: pane.width - 50
            height: 1
            color: T1.foreground(pane.light)
            opacity: .12
        }
        Action {
            objectName: "quickBack"
            x: session.ready ? 0 : parent.width - width
            symbol: session.ready ? "go-previous-symbolic" : ""
            captionSize: session.ready ? 14 : 12
            text: (session.ready ? "" : "Esc  ") + (pane.ru ? "К результатам" : "Back to results")
            onClicked: pane.back()
        }
        Row {
            anchors.right: parent.right
            spacing: 8
            Action {
                objectName: "quickCopy"
                visible: !!session.answer
                reserveText: pane.ru ? "Скопировано" : "Copied"
                symbol: copied.running ? "dialog-ok-symbolic" : "edit-copy-symbolic"
                text: copied.running ? (pane.ru ? "Скопировано" : "Copied")
                                     : (pane.ru ? "Копировать" : "Copy")
                Timer { id: copied; interval: 1400 }
                onClicked: {
                    const start = answer.selectionStart
                    const end = answer.selectionEnd
                    answer.selectAll()
                    answer.copy()
                    answer.select(start, end)
                    copied.restart()
                }
            }
            Action {
                objectName: "quickStop"
                visible: session.busy
                text: pane.ru ? "Остановить" : "Stop"
                onClicked: session.cancel()
            }
            Action {
                objectName: "quickRetry"
                visible: !session.busy && session.ready && !!session.errorCode
                text: pane.ru ? "Повторить" : "Retry"
                onClicked: {
                    if (!visible || !session.errorCode) return
                    output.contentY = 0
                    copied.stop()
                    session.submit(session.question)
                }
            }
            Action {
                objectName: "quickContinue"
                visible: pane.finished
                primary: true
                text: pane.compact ? (pane.ru ? "Продолжить" : "Continue")
                                   : (pane.ru ? "Продолжить разговор" : "Continue conversation")
                onClicked: if (pane.finished) pane.continueRequested(session.question, session.answer)
            }
        }
    }
}
