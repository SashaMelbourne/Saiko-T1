// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk
import org.kde.kirigami as Kirigami
import "AgentPolicy.js" as AgentPolicy

FocusScope {
    id: pane
    property bool light: false
    property bool regularActive: false
    property int motion: 100
    property QtObject provider: typeof deepSeekProvider === "undefined" ? null : deepSeekProvider
    readonly property var agent: AgentPolicy.provider
    readonly property bool ru: Qt.locale().name.startsWith("ru")
    property color ink: T1.foreground(light)
    readonly property int inset: Math.min(28, Math.round(width / 12))
    readonly property bool animate: motion > 0 && Kirigami.Units.shortDuration > 0
    signal backRequested()
    signal closeRequested()

    function setDraft(query: string): void {
        if (session.busy) return
        prompt.text = query
        prompt.cursorPosition = prompt.length
    }
    function resume(question: string, answer: string): void {
        session.setConversation(question, answer)
    }
    function focusPrompt(): void { prompt.forceActiveFocus(Qt.ShortcutFocusReason) }
    function send(): void {
        if (session.submit(prompt.text)) {
            prompt.clear()
            // The previous answer just moved into the history repeater.
            // Read the new question's position only after the column reflows.
            result.forceLayout()
            output.contentY = Math.max(0, Math.min(current.y, output.contentHeight - output.height))
        }
        focusPrompt()
    }
    function leave(): void {
        session.clear()
        prompt.clear()
    }
    onVisibleChanged: if (!visible) leave()
    Connections {
        target: pane.Window.window
        function onVisibleChanged() { if (!pane.Window.window?.visible) pane.leave() }
    }
    Keys.onEscapePressed: event => {
        event.accepted = true
        if (event.isAutoRepeat || prompt.inputMethodComposing) return
        if (session.busy) session.cancel()
        else { leave(); backRequested() }
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_W && event.modifiers === Qt.ControlModifier) {
            event.accepted = true
            if (event.isAutoRepeat || prompt.inputMethodComposing) return
            leave()
            closeRequested()
        }
    }

    DeepSeekSession { id: session; provider: pane.provider }

    component Label: Text {
        renderType: Text.NativeRendering
        color: pane.ink
        font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
        font.pixelSize: 14
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }
    Item {
        id: body
        x: pane.inset
        width: pane.width - 2 * x
        height: Math.max(0, composer.y - 16)
        clip: true
        Column {
            width: parent.width
            anchors.verticalCenter: parent.verticalCenter
            spacing: 9
            visible: !session.question
            Label {
                objectName: "deepSeekStatus"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: T1.heading.size
                font.weight: T1.heading.weight
                text: !session.ready ? (pane.ru ? "Агент не подключён" : "Agent not connected")
                    : session.mode === "local" ? (pane.ru ? "Локальная модель" : "Local model") : pane.agent.name + " API"
            }
            Label {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                opacity: MaterialInk.textOpacity(pane.regularActive,.8)
                text: !session.ready
                    ? (pane.ru ? "Для ответов нужен доступ к API или локальной модели.\nЧерновик останется в этом окне."
                               : "Replies require an API connection or a local model.\nYour draft stays in this window.")
                    : session.mode === "local"
                        ? (pane.ru ? "Запрос обработает модель на этом компьютере." : "A model on this computer will process your prompt.")
                        : (pane.ru ? "После отправки текст получит API " + pane.agent.name + "."
                                   : "Sending shares your prompt with the " + pane.agent.name + " API.")
            }
        }
        Flickable {
            id: output
            anchors.fill: parent
            visible: !!session.question
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: width
            // Reserve half a viewport for the next answer. Short exchanges
            // stay together and the reader can still scroll back while streaming.
            contentHeight: Math.max(result.height, current.y + current.height + height / 2)
            interactive: contentHeight > height
            Column {
                id: result
                width: output.width
                spacing: 12
                Repeater {
                    model: session.history
                    delegate: Label {
                        required property var modelData
                        width: result.width
                        font.weight: modelData.role === "user" ? T1.heading.weight : Font.Normal
                        font.pixelSize: modelData.role === "user" ? 14 : 15
                        text: modelData.content
                    }
                }
                Label {
                    id: current
                    objectName: "chatQuestion"
                    width: parent.width
                    text: session.question
                    font.weight: T1.heading.weight
                }
                TextEdit {
                    renderType: TextEdit.NativeRendering
                    objectName: "deepSeekAnswer"
                    visible: !!text
                    width: parent.width
                    readOnly: true
                    selectByMouse: true
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    color: pane.ink
                    font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                    font.pixelSize: T1.body.size
                    text: session.answer
                }
                Label {
                    visible: !!text
                    width: parent.width
                    opacity: MaterialInk.textOpacity(pane.regularActive,.82)
                    Accessible.role: Accessible.StaticText
                    color: session.errorCode ? MaterialInk.role(pane.light,pane.regularActive,"danger",pane.ink) : pane.ink
                    text: session.status(pane.ru)
                }
            }
        }
    }

    Item {
        id: composer
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        x: pane.inset
        width: pane.width - 2 * x
        height: Math.min(Math.max(44, editor.contentHeight + 20), Math.max(44, pane.height * .32))
        Flickable {
            id: editor
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(1, action.x - 12)
            height: Math.min(parent.height - 16, contentHeight)
            contentWidth: width
            contentHeight: Math.max(24, prompt.contentHeight)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Label {
                visible: !prompt.text && !prompt.preeditText
                width: editor.width
                opacity: MaterialInk.textOpacity(pane.regularActive,.62)
                font.pixelSize: T1.editor.size
                text: pane.ru ? "Задайте вопрос…" : "Ask a question…"
            }
            TextEdit {
                renderType: TextEdit.NativeRendering
                id: prompt
                objectName: "deepSeekPrompt"
                width: editor.width
                height: editor.contentHeight
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                color: pane.ink
                font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                font.pixelSize: T1.editor.size
                selectByMouse: true
                inputMethodHints: Qt.ImhNoPredictiveText
                Accessible.name: pane.ru ? "Сообщение агенту" : "Message to the agent"
                onCursorRectangleChanged: {
                    const pos = cursorRectangle
                    if (pos.y < editor.contentY) editor.contentY = pos.y
                    else if (pos.y + pos.height > editor.contentY + editor.height)
                        editor.contentY = pos.y + pos.height - editor.height
                }
                Keys.onPressed: event => {
                    if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                        && event.modifiers === Qt.ControlModifier && !inputMethodComposing) {
                        event.accepted = true
                        if (!event.isAutoRepeat && action.enabled && !session.busy) pane.send()
                    }
                }
            }
        }
        SearchButton {
            id: action
            objectName: "deepSeekSubmit"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            implicitWidth: caption.implicitWidth + 18
            implicitHeight: 40
            ink: pane.ink
            regularActive: pane.regularActive
            materialLight: pane.light
            fade: pane.animate ? Kirigami.Units.shortDuration : 0
            primary: true
            enabled: session.busy || (session.ready && prompt.text.trim().length > 0)
            Accessible.name: caption.text
            onClicked: {
                if (session.busy) { session.cancel(); pane.focusPrompt() }
                else pane.send()
            }
            contentItem: Label {
                id: caption
                text: session.busy ? (pane.ru ? "Остановить" : "Stop")
                    : session.mode === "api" ? (pane.ru ? "Отправить в API" : "Send to API")
                    : (pane.ru ? "Отправить" : "Send")
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.weight: T1.heading.weight
                opacity: MaterialInk.textOpacity(pane.regularActive && action.enabled,feedback.value)
                ButtonFade {
                    id: feedback
                    duration: action.visible ? action.fade : 0
                    level: !action.enabled ? .42 : action.down ? .62 : action.hovered ? 1 : .86
                }
            }
        }
    }
}
