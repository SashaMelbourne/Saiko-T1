// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import "AgentPolicy.js" as AgentPolicy

Item {
    id: root
    required property var engine
    required property bool russian
    required property color ink
    readonly property color divider: T1.foreground(engine.light)
    property bool regularActive: false
    readonly property var textAlpha: MaterialInk.searchAlpha(regularActive,{
        title:.76,detail:engine.light?.66:.58,activeDetail:.80,section:.70,hint:.72
    })
    required property int fade
    required property int limit
    required property bool composing
    required property string scope
    signal focusQuery()
    signal askAgent()
    readonly property int page: Math.max(1, Math.floor(list.height / 54) - 1)
    readonly property bool searching: committedQuery.trim().length > 0
    readonly property bool failed: !!engine.errorText
    readonly property bool populated: searching && !failed && list.count > 0
    readonly property int footer: width >= 480 ? 46 : 38
    readonly property int contentSpace: Math.max(0, height - footer - 14)
    readonly property int listSpace: Math.max(0, contentSpace - agent.height)
    readonly property bool settled: !composing && !engine.busy && !failed
        && scope === committedScope && committedQuery === engine.query
    readonly property bool current: enabled && visible && settled
    readonly property string selectedTitle: settled && populated && !agentSelected
        && list.currentItem?.available && list.currentItem.resultId === engine.idAt(list.currentIndex)
        ? list.currentItem.title : ""
    readonly property string copyId: selectedTitle ? list.currentItem.resultId : ""
    readonly property bool canAsk: current && offered && agent.y >= 0
        && agent.y + agent.height <= height && scope === "all"
    readonly property string loadingText: russian ? "Идёт поиск…" : "Searching…"
    readonly property bool loading: waiting && engine.busy
    property string committedScope: "all"
    property string selectedId: ""
    property string manualChoiceId: ""
    property string manualChoiceQuery: ""
    // Keep only an explicit local selection while narrowing the same
    // query. Never remember a tab title or a previous query here.
    property string unfilteredId: ""
    property string committedQuery: ""
    property bool offered: false
    property bool agentSelected: false
    property bool waiting: false
    property int bodyHeight: 0
    property bool singleGroup: false
    // Commit one geometry even with animations off. Binding this to the
    // query first would briefly publish an empty state before the rows.
    implicitHeight: !bodyHeight && !waiting && !failed ? 0
        : Math.min(limit, footer + 14 + (failed || !bodyHeight ? 54 : bodyHeight))

    function present(): void {
        selectedId = ""
        manualChoiceId = ""
        manualChoiceQuery = ""
        unfilteredId = ""
        agentSelected = false
        offered = false
        list.positionViewAtBeginning()
        if (!engine.busy) commit()
    }
    function commit(): void {
        // Only a completed local search may suggest a draft. Query changes
        // during the debounce never clear a still-visible row or select AI.
        const count = engine.count
        const retained = committedScope === scope ? selectedId : scope === "all" ? unfilteredId : ""
        const local = retained ? engine.indexForId(retained) : -1
        if (scope === "all") unfilteredId = ""
        const same = committedScope === scope && committedQuery === engine.query
        committedScope = scope
        committedQuery = engine.query
        offered = scope === "all" && searching && !failed
            && AgentPolicy.offer(engine.query, count, engine.strongMatch)
        // The entire native list has committed. Count section headers once,
        // without polling ListView.contentHeight during delegate incubation.
        const headers = engine.sections ?? (count ? 1 : 0)
        singleGroup = headers === 1
        bodyHeight = !searching ? 0
            : count > 0 ? 54 * count + 28 * headers + (offered ? 52 : 0) : offered ? 52 : 54
        agentSelected = offered && !engine.strongMatch && (same && agentSelected || local < 0
            && AgentPolicy.prefer(engine.query, count, engine.strongMatch))
        if (local < 0) {
            selectedId = ""
            list.currentIndex = count > 0 ? 0 : -1
            if (!same) list.positionViewAtBeginning()
        } else {
            selectedId = retained
            // A moved row can retain its currentIndex and still sit outside
            // the viewport. Only scroll as far as the retained row needs.
            if (list.currentIndex !== local) list.currentIndex = local
            if (!local) list.positionViewAtBeginning()
            else list.positionViewAtIndex(local, ListView.Contain)
        }
        settle.stop()
        waiting = false
    }
    function choose(index: int, explicitChoice: bool): void {
        if (!current) return
        if (index === list.count && canAsk) {
            selectedId = ""
            agentSelected = true
        } else if (index >= 0 && index < list.count) {
            selectedId = engine.idAt(index)
            if (explicitChoice) { manualChoiceId = selectedId; manualChoiceQuery = engine.query }
            agentSelected = false
            list.currentIndex = index
        }
    }
    function hoverAt(position: point): void {
        if (list.moving || !current) return
        const p = list.mapFromItem(parent, position)
        if (p.x < 0 || p.x >= list.width - 7 || p.y < 0 || p.y >= list.height) return
        const index = list.indexAt(p.x, list.contentY + p.y)
        if (index >= 0 && list.itemAtIndex(index)?.available) choose(index, false)
    }
    function openCurrent(): void {
        if (!current) return
        if (agentSelected) {
            if (canAsk) askAgent()
        } else if (populated && list.currentIndex >= 0
                   && list.currentItem?.available && list.currentItem.resultId === engine.idAt(list.currentIndex)) {
            if (list.currentItem.runnerId === "saiko_manual_action") {
                if (manualChoiceId === list.currentItem.resultId && manualChoiceQuery === engine.query) engine.activateExplicit(list.currentIndex)
            } else engine.activate(list.currentIndex)
        }
    }
    function moveBy(step: int): void {
        const count = list.count + (canAsk ? 1 : 0)
        if (!count || !current) return
        const n = (agentSelected && canAsk ? list.count : list.currentIndex) + step
        choose(Math.abs(step) > 1 ? Math.max(0, Math.min(count - 1, n)) : (n + count) % count, true)
        if (agentSelected) return
        if (!list.currentIndex) list.positionViewAtBeginning()
        else list.positionViewAtIndex(list.currentIndex, ListView.Contain)
    }
    function countLabel(n: int): string {
        if (!russian) return n + (n === 1 ? " result" : " results")
        if (n % 100 >= 11 && n % 100 <= 14) return n + " результатов"
        return n + (n % 10 === 1 ? " результат"
            : n % 10 >= 2 && n % 10 <= 4 ? " результата" : " результатов")
    }

    function delayFeedback(): void {
        settle.stop()
        if (!visible || !enabled || !engine.busy || !engine.query.trim()) {
            waiting = false
            return
        }
        if (!waiting)
            settle.start()
    }
    Component.onCompleted: delayFeedback()
    onEnabledChanged: delayFeedback()
    onVisibleChanged: delayFeedback()
    onScopeChanged: {
        if (committedScope === "all" && scope !== "all" && committedQuery === engine.query)
            unfilteredId = selectedId
        offered = false
        agentSelected = false
        delayFeedback()
    }
    Connections {
        target: root.engine
        function onQueryChanged() {
            root.manualChoiceId = ""
            root.manualChoiceQuery = ""
            root.unfilteredId = ""
            root.delayFeedback()
        }
        function onResultsCommitted() { root.commit() }
    }
    Timer {
        id: settle
        interval: 320
        onTriggered: if (root.engine.busy && root.enabled && root.visible) root.waiting = true
    }

    FontMetrics {
        id: selectedMetrics
        font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
        font.pixelSize: T1.selectedResult.size
        font.weight: T1.selectedResult.weight
    }
    component Copy: SaikoText {
        renderType: Text.NativeRendering
        textRole: T1.navigation
        color: root.ink
        textFormat: Text.PlainText
        maximumLineCount: 1
        elide: Text.ElideRight
    }

    Rectangle {
        visible: root.height > 0
        x: 25
        width: parent.width - 50
        height: 1
        color: root.divider
        opacity: .13
    }
    component SectionTitle: Item {
        required property string section
        width: list.width
        height: section.length ? 28 : 0
        Copy {
            x: 14
            width: parent.width - 28
            anchors.verticalCenter: parent.verticalCenter
            text: parent.section
            textRole: T1.section
            opacity: root.textAlpha.section
        }
    }

    // One section system owns all labels. Swapping the delegate to null
    // when the results shrink retains a stale section item in Qt's cache;
    // an independent pinned title then duplicates it and clips a 54px row.
    ListView {
        id: list
        objectName: "localResults"
        visible: !root.failed
        x: 12
        y: 6
        width: parent.width - 24
        height: root.listSpace
        clip: true
        model: root.engine.model
        currentIndex: -1
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: false
        highlightMoveDuration: 0
        highlightResizeDuration: 0
        reuseItems: true
        cacheBuffer: 400
        Controls.ScrollBar.vertical: Controls.ScrollBar {
            policy: Controls.ScrollBar.AsNeeded
            width: 7
        }
        section.property: "category"
        section.criteria: ViewSection.FullString
        section.delegate: inlineHeader
        section.labelPositioning: root.singleGroup ? ViewSection.InlineLabels | ViewSection.CurrentLabelAtStart : ViewSection.InlineLabels
        Component { id: inlineHeader; SectionTitle {} }

        delegate: Item {
            id: hit
            required property int index
            required property string title
            required property string subtitle
            required property string iconName
            required property string resultId
            required property string runnerId
            required property var iconSource
            required property bool available
            readonly property bool chosen: ListView.isCurrentItem && !root.agentSelected
            readonly property bool secondary: subtitle.length && subtitle !== title
            readonly property real emphasis: selection.value
            property bool pooled: false
            ListView.onPooled: pooled = true
            ListView.onReused: pooled = false
            ButtonFade {
                id: selection
                level: hit.chosen ? 1 : 0
                duration: root.current && !hit.pooled ? root.fade : 0
            }
            width: list.width
            height: 54
            opacity: !available ? .45 : root.regularActive ? 1 : pointer.pressed ? .7 : 1
            Accessible.role: Accessible.ListItem
            Accessible.name: title
            Accessible.description: subtitle
            Accessible.selected: chosen
            Accessible.onPressAction: if (available && root.current && resultId === root.engine.idAt(index))
                hit.runnerId === "saiko_manual_action" ? root.engine.activateExplicit(index) : root.engine.activate(index)

            Rectangle {
                anchors.fill: parent
                radius: 12
                color: MaterialInk.selection(root.engine.light,root.regularActive,root.ink)
                opacity: pointer.pressed ? .14 : .08 * hit.emphasis
            }
            Kirigami.Icon {
                id: symbol
                x: 15
                anchors.verticalCenter: parent.verticalCenter
                width: 38
                height: width
                scale: .86 + .05 * hit.emphasis
                opacity: .84 + .16 * hit.emphasis
                source: hit.iconSource
                fallback: "system-search-symbolic"
                roundToIconSize: false
                animated: false
                smooth: true
                isMask: hit.iconName.endsWith("-symbolic") || hit.iconSource === "system-search-symbolic"
                color: root.ink
            }
            Column {
                x: 66
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(1, parent.width - x - 20)
                spacing: 0
                Copy {
                    text: hit.title
                    width: parent.width
                    // Keep the original weight if switching it would move an ellipsis.
                    textRole: hit.chosen && selectedMetrics.advanceWidth(hit.title) <= width - 1
                              ? T1.selectedResult : T1.result
                    opacity: root.textAlpha.title + (1-root.textAlpha.title) * hit.emphasis
                }
                Copy {
                    visible: hit.secondary
                    text: hit.subtitle
                    width: parent.width
                    textRole: T1.resultDetail
                    opacity: root.textAlpha.detail + (root.textAlpha.activeDetail-root.textAlpha.detail) * hit.emphasis
                    elide: Text.ElideMiddle
                }
            }
            MouseArea {
                id: pointer
                anchors.fill: parent
                hoverEnabled: true
                enabled: hit.available && root.current
                cursorShape: Qt.PointingHandCursor
                property string pressedId
                onPressed: pressedId = hit.resultId
                onCanceled: pressedId = ""
                onClicked: {
                    if (!root.current || !pressedId || pressedId !== hit.resultId
                        || hit.resultId !== root.engine.idAt(hit.index)) return
                    root.focusQuery()
                    root.choose(hit.index, true)
                    root.openCurrent()
                }
            }
        }
    }

    Item {
        // Keep the last empty state until a search actually takes long enough
        // to need a loading message. Short requests must not flash the label.
        visible: root.implicitHeight > 0 && !root.populated
            && (root.committedScope === root.scope || root.loading || root.failed)
            && (!root.offered || root.failed) && root.height > root.footer
        width: root.width
        y: 6
        height: root.contentSpace
        Copy {
            anchors.centerIn: parent
            width: parent.width - 54
            horizontalAlignment: Text.AlignHCenter
            objectName: "queryStatus"
            maximumLineCount: 2
            wrapMode: Text.Wrap
            textRole: T1.title
            color: root.failed ? MaterialInk.role(root.engine.light,root.regularActive,"danger",root.engine.light ? "#90202c" : "#ff868e") : root.ink
            opacity: root.failed ? 1 : root.textAlpha.hint
            text: root.failed ? root.engine.errorText
                : root.loading ? root.loadingText
                : root.committedScope === "tabs" ? (root.russian
                    ? "Нет совпадений или браузер не подключён к Plasma"
                    : "No matches or browser not connected to Plasma")
                : root.committedScope !== "all" ? (root.russian ? "Нет совпадений" : "No matches")
                : (root.russian ? "На компьютере ничего не найдено" : "No results on this computer")
        }
    }

    Item {
        id: agent
        objectName: "askAgent"
        visible: root.offered && !root.failed
        width: root.width - 24
        x: 12
        y: root.height - root.footer - height - 6
        implicitHeight: 52
        height: visible ? implicitHeight : 0
        Accessible.role: Accessible.ListItem
        Accessible.name: ask.text
        Accessible.selected: root.agentSelected
        Accessible.onPressAction: if (root.canAsk) root.askAgent()
        Rectangle {
            anchors.fill: parent
            radius: 12
            color: MaterialInk.selection(root.engine.light,root.regularActive,root.ink)
            opacity: feedback.value
            ButtonFade {
                id: feedback
                duration: root.canAsk ? root.fade : 0
                level: agentPointer.pressed ? .14 : root.agentSelected ? .08 : agentPointer.containsMouse ? .05 : 0
            }
        }
        Image {
            objectName: "agentLogo"
            x: 20
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 23
            source: AgentPolicy.provider.icon
            sourceSize: Qt.size(56, 46)
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
        Copy {
            id: ask
            x: 66
            width: parent.width - x - 16
            anchors.verticalCenter: parent.verticalCenter
            textRole: root.agentSelected ? T1.selectedResult : T1.result
            opacity: root.regularActive ? 1 : agentPointer.pressed ? .56 : root.agentSelected || agentPointer.containsMouse ? .94 : .68
            text: root.russian ? "Спросить у агента" : "Ask the agent"
        }
        MouseArea {
            id: agentPointer
            anchors.fill: parent
            enabled: root.canAsk
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            // Hover must not change the destination of Enter to the agent.
            onClicked: {
                root.choose(list.count, false)
                root.openCurrent()
            }
        }
    }

    Item {
        objectName: "queryFooter"
        visible: root.implicitHeight > 0
        y: root.height - root.footer
        height: root.footer
        width: root.width
        Rectangle { x: 25; width: parent.width - 50; height: 1; color: root.divider; opacity: .12 }
        Copy {
            objectName: "resultCount"
            x: 28
            anchors.verticalCenter: parent.verticalCenter
            visible: root.width >= 520 && root.populated || root.loading && (root.populated || root.offered)
            text: root.loading ? root.loadingText : root.countLabel(list.count)
            textRole: T1.caption
            opacity: root.regularActive ? 1 : .68
            font.features: ({ "tnum": 1 })
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: 28
            anchors.verticalCenter: parent.verticalCenter
            spacing: 20
            opacity: root.regularActive ? 1 : .77
            Copy {
                visible: root.width >= 480 && (!root.loading || root.width >= 520)
                opacity: !root.failed && (list.count > 1 || root.offered && !root.agentSelected) ? 1 : 0
                text: root.russian ? "↑ ↓  Навигация" : "↑ ↓  Navigate"
            }
            Copy {
                id: enterHint
                objectName: "enterHint"
                readonly property string selectLabel: root.russian ? "Enter  Выбрать" : "Enter  Select"
                readonly property string askLabel: root.russian ? "Enter  Спросить" : "Enter  Ask"
                FontMetrics { id: metrics; font: enterHint.font }
                width: Math.ceil(Math.max(metrics.advanceWidth(selectLabel), metrics.advanceWidth(askLabel)))
                enabled: root.current
                opacity: !root.loading && (root.populated || root.agentSelected && !root.failed) ? 1 : 0
                text: root.agentSelected && !root.failed ? askLabel : selectLabel
            }
            Copy {
                text: root.scope === "all" ? (root.russian ? "Esc  Закрыть" : "Esc  Close")
                    : (root.russian ? "Esc  Назад" : "Esc  Back")
            }
        }
    }
}
