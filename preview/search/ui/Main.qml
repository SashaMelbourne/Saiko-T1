// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk
import org.kde.kirigami as Kirigami

// A single transparent layer surface. KWin supplies the glass and outer edge.
Item {
    id: root
    objectName: "saikoSearch"
    readonly property var engine: searchEngine
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    readonly property bool light: engine.light
    // Explicit, local to this window. The scene never participates in this choice.
    property bool brightText: false
    readonly property color ink: T1.foreground(light, brightText)
    readonly property color accent: light ? "#00655f" : "#64dbce"
    property bool systemMotion: true
    readonly property bool motion: systemMotion && engine.motion > 0 && Kirigami.Units.shortDuration > 0
    readonly property int fade: motion ? Math.round(Kirigami.Units.shortDuration * .85) : 0
    readonly property int topHeight: assistant ? 62 : 72
    readonly property int maximum: Math.max(220, Math.min(540, Screen.height - 64))
    readonly property int localLimit: Math.min(maximum, 430)
    readonly property bool compact: width < 616
    readonly property bool assistant: pane.active
    readonly property bool answering: !!quick.page
    readonly property bool composing: field.inputMethodComposing || field.preeditText.length > 0
    readonly property string scope: engine.scope ?? "all"
    property bool commandsOpen: false
    property var mediaCatalog: engine.mediaCatalog ?? null
    // Qt native QVariantList is a sequence wrapper, not always a JS Array.
    // Normalize only this bounded catalog list; keep ordinary local results independent.
    readonly property var catalogItems: {
        const source = mediaCatalog?.items
        if (!source || typeof source.length !== "number") return []
        const result = []
        for (let i=0; i<Math.min(3, source.length); ++i) result.push(source[i])
        return result
    }
    signal catalogChosen(string id, string catalogUrl)
    onCatalogChosen:(id,url)=>{if(engine.openCatalogResult)engine.openCatalogResult(id,url)}
    readonly property bool mediaMatch: !assistant && !answering && !engine.busy && scope === "all"
        && mediaCatalog?.query === field.text && mediaCatalog?.source === "TVmaze" && catalogItems.length > 0
    readonly property bool mediaActive: mediaMatch && !commandsOpen
    // One outer material across local results, commands, catalog and AI;
    // manual bright-text remains a deliberate non-Regular exception.
    readonly property bool regularEligible: !brightText
    readonly property bool regularActive: regularEligible && typeof searchMaterial !== "undefined" && searchMaterial.active === true
    onRegularEligibleChanged: if (typeof searchMaterial !== "undefined") searchMaterial.setEligible(regularEligible)

    readonly property var activeResults: mediaMatch ? catalog : results
    // Escape returns the keyboard immediately. Keep the existing delegates only
    // until the lower edge reaches the field or a result takes over.
    property bool commandsPainted: false
    property real pendingCommandHeight: -1
    readonly property bool keepCommands: commandsOpen || (motion && !assistant && !answering
        && activeResults.implicitHeight === 0 && height > topHeight)
    onKeepCommandsChanged: if (!keepCommands) {
        commandsPainted = false
        commands.copyId = ""
    }
    onCommandsOpenChanged: {
        if (commandsOpen) commandsPainted = true
        else commands.cancelFlick()
    }
    implicitWidth: Math.max(300, Math.min(636, Screen.width - 44))
    // Loader clears item before active changes. Never publish an invented
    // intermediate height on the way back to local results.
    implicitHeight: assistant ? maximum : quick.page
        ? Math.min(maximum, topHeight + quick.page.implicitHeight)
        : Math.min(localLimit, topHeight + (commandsOpen ? commands.implicitHeight : activeResults.implicitHeight))
    width: implicitWidth
    height: implicitHeight

    function focusLocal(): void {
        field.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function present(): void {
        commandsOpen = false
        pane.active = false
        quick.active = false
        // A second presentation may reverse a dismissal during an edit.
        // Keep the cursor, selection and committed row until a new query.
        if (field.text !== engine.query) {
            field.text = engine.query
            field.cursorPosition = field.length
            results.present()
        }
        focusLocal()
    }

    function leaveAgent(): void {
        // Unloading the answer cancels an outstanding request. Keep the
        // original field, cursor position and local selection throughout.
        quick.active = false
        pane.active = false
        focusLocal()
    }

    function startAnswer(): void {
        if (assistant || answering || !activeResults.canAsk || field.text !== engine.query) return
        quick.active = true
        focusLocal()
    }

    function continueChat(question: string, answer: string): void {
        if (!answering || !answer) return
        pane.active = true
        quick.active = false
        if (pane.page) {
            pane.page.resume(question, answer)
            pane.page.focusPrompt()
        }
    }

    function toggleCommands(): void {
        if (assistant || answering || composing) return
        if (!commandsOpen) {
            commands.copyId = activeResults.copyId
            if (!commandsPainted) {
                commands.contentY = 0
                commands.currentIndex = commands.activeIndex
            }
        }
        commandsOpen = !commandsOpen
        focusLocal()
        if (commandsOpen && commands.capped) commands.revealCurrent()
    }

    function openActions(): void {
        if (assistant || answering || composing) return
        commandsOpen = false
        engine.scope = "all"
        field.text = "/"
        field.cursorPosition = field.length
        engine.query = field.text
        focusLocal()
    }

    function runCommand(action: string): void {
        if (!commandsOpen || composing) return
        if (action === "copy") {
            if (commands.copyId && commands.copyId === activeResults.copyId) {
                copyBuffer.text = activeResults.selectedTitle
                copyBuffer.selectAll()
                copyBuffer.copy()
                copyBuffer.text = ""
            }
        } else if (action === "actions") {
            openActions()
        } else {
            engine.scope = action
        }
        commandsOpen = false
        focusLocal()
    }
    TextEdit {
        id: copyBuffer
        textFormat: TextEdit.PlainText
        visible: false
        readOnly: true
    }

    // A row appearing under the cursor receives a synthetic hover even
    // when the mouse hasn't moved. Track the point on the fixed surface
    // instead, so a resize or a menu opening can't steal keyboard selection.
    HoverHandler {
        property point previous: Qt.point(-1, -1)
        onPointChanged: {
            const pos = point.scenePosition
            if ((previous.x === pos.x && previous.y === pos.y) || (!pos.x && !pos.y)) return
            const known = previous.x >= 0
            previous = pos
            if (!known || point.pressedButtons) return
            if (root.commandsOpen) commands.hoverAt(point.position)
            else if (root.activeResults.current) root.activeResults.hoverAt(point.position)
        }
    }

    Component.onCompleted: { present(); if (typeof searchMaterial !== "undefined") searchMaterial.setEligible(regularEligible) }
    Connections {
        target: root.engine
        function onQueryRequested(text: string, cursor: int) {
            if (root.assistant || root.answering) return
            root.commandsOpen = false
            field.text = text
            field.cursorPosition = cursor < 0 ? field.length : Math.min(field.length, cursor)
            root.engine.query = text
            root.focusLocal()
        }
    }
    Connections {
        target: root.Window.window
        function onVisibleChanged() {
            if (!root.Window.window?.visible) {
                root.commandsOpen = false
                pane.active = false
                quick.active = false
            }
        }
    }
    Keys.onEscapePressed: event => {
        if (event.isAutoRepeat || composing) return
        if (commandsOpen) toggleCommands()
        else if (assistant || answering) leaveAgent()
        else if (scope !== "all") {
            engine.scope = "all"
            focusLocal()
        }
        else engine.close()
    }
    Keys.onPressed: event => {
        if (assistant || composing || event.modifiers !== Qt.ControlModifier) return
        if (!answering && event.key === Qt.Key_K) {
            event.accepted = true
            if (!event.isAutoRepeat) toggleCommands()
        } else if (!answering && event.key === Qt.Key_3) {
            event.accepted = true
            if (!event.isAutoRepeat) openActions()
        } else if (event.key === Qt.Key_U) {
            event.accepted = true
            reset.clearQuery()
        }
    }

    component Symbol: Kirigami.Icon {
        anchors.verticalCenter: parent.verticalCenter
        isMask: true
        color: root.ink
        roundToIconSize: false
        animated: false
        smooth: true
        height: width
    }
    component Label: SaikoText {
        // Qt Quick can switch between LCD and gray coverage as delegates
        // come and go on the translucent layer. Keep text rasterization
        // consistent across the Search pages without changing the font.
        renderType: Text.NativeRendering
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        textRole: T1.action
        color: root.ink
    }
    component Tool: SearchButton {
        id: tool
        ink: root.ink
        regularActive: root.regularActive
        materialLight: root.light
        fade: root.fade
        height: 40
        anchors.verticalCenter: parent.verticalCenter
        focusPolicy: Qt.TabFocus
        opacity: MaterialInk.textOpacity(root.regularActive,feedback.value)
        ButtonFade {
            id: feedback
            duration: tool.visible ? root.fade : 0
            easing.type: Easing.Linear
            level: tool.down ? .62 : tool.hovered || tool.visualFocus ? 1 : .82
        }
    }

    Item {
        id: header
        width: parent.width
        height: root.topHeight
        Item {
            visible: !root.assistant
            anchors.fill: parent
            Tool {
                id: magnifier
                objectName: "commandButton"
                x: 18
                width: 40
                focusPolicy: Qt.NoFocus
                enabled: !root.answering && !root.composing
                Accessible.name: (root.russian ? "Команды поиска" : "Search commands") + " (Ctrl+K)"
                Accessible.description: commands.label
                onClicked: root.toggleCommands()
                Symbol {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 26
                    source: commands.icon
                    fallback: "system-search-symbolic"
                }
            }
            SaikoInput {
                id: field
                renderType: TextInput.NativeRendering
                objectName: "queryField"
                anchors.left: magnifier.right
                anchors.leftMargin: 8
                anchors.right: reset.left
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                height: 44
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                color: root.ink
                selectionColor: root.accent
                selectedTextColor: root.light ? "#ffffff" : "#151515"
                textRole: root.compact ? T1.queryCompact : T1.query
                selectByMouse: true
                activeFocusOnTab: true
                Accessible.name: root.scope === "all" ? (root.russian ? "Поиск на компьютере" : "Search this computer")
                    : commands.label
                onTextEdited: {
                    root.commandsOpen = false
                    if (root.answering) root.leaveAgent()
                    root.engine.query = text
                }
                Keys.onPressed: event => {
                    if (inputMethodComposing || preeditText.length) return
                    if (root.commandsOpen) {
                        commands.navigate(event)
                        if (event.accepted) return
                    }
                    if (root.answering && event.key !== Qt.Key_U) {
                        if (event.key === Qt.Key_PageUp || event.key === Qt.Key_PageDown) {
                            quick.page?.scrollPage(event.key === Qt.Key_PageDown)
                            event.accepted = true
                        }
                        return
                    }
                    switch (event.key) {
                    case Qt.Key_Return:
                    case Qt.Key_Enter:
                        if (!event.isAutoRepeat) root.activeResults.openCurrent()
                        break
                    case Qt.Key_Up: root.activeResults.moveBy(-1); break
                    case Qt.Key_Down: root.activeResults.moveBy(1); break
                    case Qt.Key_PageUp: root.activeResults.moveBy(-root.activeResults.page); break
                    case Qt.Key_PageDown: root.activeResults.moveBy(root.activeResults.page); break
                    case Qt.Key_K:
                        if (event.modifiers !== Qt.ControlModifier) return
                        if (!event.isAutoRepeat) root.toggleCommands()
                        break
                    case Qt.Key_U:
                        if (event.modifiers !== Qt.ControlModifier) return
                        reset.clearQuery()
                        break
                    default: return
                    }
                    event.accepted = true
                }
                HoverHandler { cursorShape: Qt.IBeamCursor }
            }
            Label {
                anchors.left: field.left
                width: field.width - (commandHint.visible ? 32 : 0)
                visible: !field.length && !field.preeditText.length
                opacity: MaterialInk.searchAlpha(root.regularActive,{detail:.62}).detail
                font: field.font
                elide: Text.ElideRight
                text: root.scope !== "all" ? commands.label
                    : root.compact ? (root.russian ? "Поиск" : "Search")
                    : (root.russian ? "Приложения, файлы и настройки" : "Apps, files and settings")
            }
            Tool {
                id: commandHint
                visible: !field.length && !root.composing && !root.answering && !root.compact
                anchors.right: reset.right
                width: 66
                focusPolicy: Qt.NoFocus
                Accessible.name: magnifier.Accessible.name
                onClicked: root.toggleCommands()
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textRole: T1.navigation
                    text: root.commandsOpen ? "Esc" : "Ctrl K"
                }
            }
            Tool {
                id: reset
                objectName: "clearQuery"
                function clearQuery(): void {
                    root.commandsOpen = false
                    if (root.answering) root.leaveAgent()
                    field.clear()
                    root.engine.clear()
                    root.focusLocal()
                }
                Accessible.name: root.russian ? "Очистить поиск" : "Clear search"
                visible: field.length > 0
                anchors.right: parent.right
                anchors.rightMargin: 18
                width: 36
                height: width
                onClicked: clearQuery()
                // Keep both strokes independent of the installed icon theme.
                Repeater {
                    model: 2
                    Rectangle {
                        required property int index
                        anchors.centerIn: parent
                        width: 18
                        height: 2
                        radius: 1
                        rotation: index ? 45 : -45
                        antialiasing: true
                        color: root.ink
                    }
                }
            }
        }
        Tool {
            visible: root.assistant
            x: 17
            width: title.width + 46
            text: root.russian ? "К поиску" : "Back to search"
            onClicked: root.leaveAgent()
            Symbol { x: 7; width: 20; source: "go-previous-symbolic" }
            Label { id: title; x: 33; text: parent.text }
        }
    }

    SearchResults {
        id: results
        regularActive: root.regularActive
        visible: !root.assistant && !root.answering && !root.commandsPainted && !root.mediaActive
        y: root.topHeight
        width: root.width
        height: Math.max(0, root.height - y)
        limit: root.localLimit - root.topHeight
        clip: true
        engine: root.engine
        composing: root.composing
        scope: root.scope
        russian: root.russian
        ink: root.ink
        fade: root.fade
        onFocusQuery: root.focusLocal()
        onAskAgent: root.startAnswer()
    }

    CatalogResults {
        id: catalog
        visible: root.mediaActive
        y: root.topHeight; width: root.width; height: Math.max(0,root.height-y); clip: true
        items: root.catalogItems
        regularActive: root.regularActive; materialLight: root.light
        ink: root.ink; russian: root.russian; composing: root.composing
        onFocusQuery: root.focusLocal()
        onActivated: (id,url)=>root.catalogChosen(id,url)
    }

    SearchCommands {
        id: commands
        regularActive: root.regularActive
        materialLight: root.light
        visible: root.commandsPainted
        interactive: root.commandsOpen
        capped: implicitHeight > root.localLimit - root.topHeight
        y: root.topHeight
        width: root.width
        height: Math.max(0, (root.pendingCommandHeight >= 0 ? root.pendingCommandHeight : root.height) - y)
        scope: root.scope
        russian: root.russian
        ink: root.ink
        fade: root.fade
        onChosen: action => root.runCommand(action)
    }

    Loader {
        id: quick
        objectName: "quickAnswerPage"
        y: root.topHeight
        width: root.width
        height: root.height - y
        active: false
        readonly property var page: item
        sourceComponent: QuickAnswer {
            regularActive: root.regularActive
            light: root.light
            ink: root.ink
            motion: root.motion ? root.engine.motion : 0
            targetHeight: root.implicitHeight - root.topHeight
        }
        onLoaded: page.ask(field.text)
    }
    Connections {
        target: quick.item
        function onBackRequested() { root.leaveAgent() }
        function onCloseRequested() { root.engine.close() }
        function onContinueRequested(question: string, answer: string) {
            root.continueChat(question, answer)
        }
    }
    Loader {
        id: pane
        objectName: "agentChatPage"
        y: root.topHeight
        width: root.width
        height: root.height - y
        active: false
        readonly property var page: item
        sourceComponent: DeepSeekPane { regularActive: root.regularActive; light: root.light; ink: root.ink; motion: root.motion ? root.engine.motion : 0 }
    }
    Connections {
        target: pane.item
        function onBackRequested() { root.leaveAgent() }
        function onCloseRequested() { root.engine.close() }
    }
}
