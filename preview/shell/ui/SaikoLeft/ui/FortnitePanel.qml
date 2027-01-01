// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes as Shapes
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import "SaikoType.js" as T1
import "FortniteAssets.js" as Assets
import "Gaming" as Gaming

Item {
    id: card
    required property var session
    required property var theme
    property Item slot: null
    property bool readingsPinned: false
    property bool discordLaunchAvailable: false
    signal openDiscord()
    readonly property var s: session
    readonly property bool ru: s.russian
    readonly property color ink: T1.panelInk(theme)
    readonly property bool slim: width < 155
    readonly property int room: s.availableHeight
    readonly property bool shortView: room < 308
    readonly property bool history: s.historyShown
    readonly property int historyBodyHeight: room >= 192 && (historyBody.item?.hasChart || (historyBody.item?.hasFps && historyBody.item?.hasThrottle && s.historySnapshot.throttle>0)) ? 142 : 112
    readonly property bool waiting: s.waiting && s.canWait
    readonly property bool hasSensors: Number.isFinite(s.cpu) || Number.isFinite(s.gpu)
    readonly property bool hasMetricSpace: room >= 110
    readonly property bool metrics: !history && readingsPinned && hasMetricSpace
    readonly property bool showVoice: !history && discordLaunchAvailable && room >= (metrics?144:86)
    readonly property bool actions: !history && (showVoice || s.canWait)
    readonly property int actionsY: metrics ? 100 : 42
    readonly property int contextTop: height+8
    readonly property int contextHeight: s.shown ? Math.round(context.extent) : 0
    readonly property int inset: Math.round(width*.0125*(1-context.reveal))
    readonly property bool animate: (theme.motion ?? 100) > 0 && Kirigami.Units.shortDuration>0
    readonly property string elapsed: s.minutes < 1 ? (ru?"<1 мин":"<1 min")
        : s.minutes<60 ? s.minutes+(ru?" мин":" min")
        : Math.floor(s.minutes/60)+(ru?" ч ":" h ")+String(s.minutes%60).padStart(2,"0")
    visible:s.shown || history
    implicitHeight: !visible?0:history?50+historyBodyHeight:actions?actionsY+44:metrics?104:48
    height:implicitHeight
    Accessible.role:Accessible.Grouping
    Accessible.name:"Fortnite · "+(history?(ru?"Последняя сессия":"Last session"):((s.manual ? s.actionText : elapsed) + " · " + s.profileText))
    opacity: 1
    onVisibleChanged: {
        entrance.stop()
        opacity = visible && animate ? .26 : 1
        if (visible && animate) entrance.start()
    }
    onAnimateChanged: if (!animate) { entrance.stop(); opacity = 1 }
    NumberAnimation {
        id: entrance; target: card; property: "opacity"; from: .26; to: 1
        duration: Math.round(Kirigami.Units.shortDuration * 1.4); easing.type: Easing.OutCubic
    }
    component Ink: FortniteText { color:card.ink; compact:card.slim }
    component Hairline: Rectangle {
        readonly property real dpr: Window.window?.devicePixelRatio ?? Screen.devicePixelRatio
        x:6; width:parent.width-12; height:1/dpr; color:card.ink; opacity:.2; antialiasing:false
    }
    component Button: Item {
        id:button
        property string title:""
        property string symbol:""
        property string arrow:""
        signal chosen()
        height:36
        opacity:feedback
        property real feedback:!enabled ? .45 : press.pressed ? .58 : hover.hovered ? 1 : .86
        Behavior on feedback {
            enabled:card.animate
            NumberAnimation { duration:Math.min(80,Kirigami.Units.shortDuration); easing.type:Easing.OutCubic }
        }
        Accessible.role:Accessible.Button
        Accessible.name:button.title
        Accessible.onPressAction:if (visible && enabled) chosen()
        HoverHandler {id:hover;cursorShape:Qt.PointingHandCursor}
        TapHandler {id:press;onTapped:button.chosen()}
        Row {
            spacing:4
            x:button.symbol!==""?(button.width-width)/2:0
            anchors.verticalCenter:parent.verticalCenter
            GameGlyph { visible:button.symbol!==""; size:21; ink:card.ink; glyph:button.symbol; anchors.verticalCenter:parent.verticalCenter }
            Ink {
                visible:button.title!==""
                objectName:"actionText"; text:button.title
                anchors.verticalCenter:parent.verticalCenter
            }
            GameGlyph {visible:button.arrow!==""; size:14; ink:card.ink; glyph:button.arrow; anchors.verticalCenter:parent.verticalCenter}
        }
    }
    GameGlyph {
        id:mark; x:card.slim?1:3; y:card.slim?12:11; size:card.slim?18:22; glyph:"fortnite"; ink:card.ink
    }
    Ink {
        id:title; objectName:"heading"; x:mark.x+mark.size+3; y:card.slim?12:11; width:stamp.x-x-3
        text:"Fortnite"
        primary:true
    }
    Ink {
        id:stamp; anchors.right:parent.right; anchors.rightMargin:card.history?30:6; y:13
        objectName:"stamp"
        readonly property bool emergency:card.s.hot && !card.metrics && card.room<230
        text:card.history ? (card.ru?"Итоги":"Recap") : emergency ? (card.s.cpuHot?"CPU ↑":"GPU ↑") : card.s.manual ? (card.ru ? (card.slim ? "1 ч" : "Просмотр") : "Preview") : card.slim ? Math.floor(card.s.minutes/60)+":"+String(card.s.minutes%60).padStart(2,"0") : card.elapsed
        color:emergency?Assets.palettes[card.theme.theme==="light"?1:0].warning:card.ink
        opacity:emergency?1:.82
    }
    Item {
        id: closeHistory; objectName:"closeHistory"
        anchors.right:parent.right; y:4; width:26; height:36
        visible:card.history; enabled:visible; activeFocusOnTab:visible
        Accessible.role:Accessible.Button; Accessible.name:card.ru?"Скрыть итоги":"Hide recap"
        Accessible.onPressAction:if(visible) card.s.toggleHistory()
        Keys.onSpacePressed:card.s.toggleHistory()
        Keys.onReturnPressed:card.s.toggleHistory()
        Keys.onEnterPressed:card.s.toggleHistory()
        GameGlyph { anchors.centerIn:parent; size:17; ink:card.ink; glyph:"close"; opacity:closeTap.pressed?.58:closeHover.hovered||closeHistory.activeFocus?1:.75 }
        HoverHandler {id:closeHover;cursorShape:Qt.PointingHandCursor}
        TapHandler {id:closeTap;onTapped:card.s.toggleHistory()}
    }
    Loader {
        id: historyBody
        objectName: "fortniteHistory"
        active:card.history
        x:-6; y:42; width:card.width+12; height:card.historyBodyHeight
        sourceComponent: Gaming.SessionHistoryCard {
            snapshot: card.s.historySnapshot
            light: card.theme.theme === "light"
            russian: card.ru
            embedded: true
        }
    }
    Hairline {visible:card.actions; y:card.actionsY}
    Button {
        objectName:"wait"; x:6; y:card.actionsY+2
        width:parent.width-12-(card.showVoice?34:0)
        visible:!card.history && card.s.canWait; enabled:!card.s.hot
        title:card.waiting?(card.ru?"К игре":"Back"):card.slim?(card.ru?"Советы":"Tips"):(card.ru?"Ожидание":"Waiting")
        arrow:card.waiting?"up":"down"
        onChosen:card.waiting?card.s.clearPause():card.s.waitHere()
    }
    Button {
        objectName:"discord"; y:card.actionsY+2
        anchors.right:parent.right; width:card.s.canWait?34:parent.width
        title:card.s.canWait?"":"Discord"
        visible:card.showVoice; symbol:"discord"
        Accessible.name:card.ru?"Открыть Discord":"Open Discord"
        onChosen:card.openDiscord()
    }
    Item {
        id:context
        objectName:"gameContext"
        parent:card.slot ?? card
        y:card.slot?0:card.contextTop
        width:card.width; height:card.contextHeight; clip:true; visible:height>0
        readonly property bool wanted:card.s.shown && card.room>=230 && (card.waiting || card.s.hot)
        readonly property bool brief:card.shortView
        readonly property bool opening:track.running
        property var pages:[]
        property bool warning:false
        property string sensor:""
        property real extent:0
        property int full:110
        readonly property real reveal:Math.max(0,Math.min(1,extent/full))
        function updateView() {
            if (wanted) {
                warning=card.s.hot
                sensor=card.s.cpuHot?"CPU":"GPU"
                pages=card.s.cards
            }
            // Keep the accepted context geometry: prior two-page heights
            // including the dots were 64 / 120 / 110.
            const target = !wanted ? 0 : warning ? (brief ? 78 : 98)
                : brief ? 64 : card.slim ? 120 : 110
            if (target>0) full=target
            if (!card.animate || !card.s.shown || card.room<230) {
                track.stop()
                extent=target
                return
            }
            if (track.running && track.to===target) return
            track.stop()
            if (extent===target) return
            track.to=target
            track.duration=Math.max(1,Math.round(Kirigami.Units.shortDuration*(target>extent?1.4:.95)*Math.min(1,Math.abs(target-extent)/full)))
            track.easing.type=target>extent?Easing.OutCubic:Easing.InOutSine
            track.start()
        }
        onWantedChanged:updateView()
        onBriefChanged:updateView()
        Connections { target:card; function onSlimChanged(){ context.updateView() } }
        Component.onCompleted:updateView()
        Connections {
            target:card
            function onAnimateChanged(){context.updateView()}
        }
        Connections {
            target:card.s
            function onShownChanged(){context.updateView()}
            function onCardsChanged(){if(context.wanted && card.waiting)context.updateView()}
            function onHotChanged(){if(context.wanted)context.updateView()}
            function onCpuHotChanged(){if(context.warning && (card.s.cpuHot || card.s.gpuHot))context.sensor=card.s.cpuHot?"CPU":"GPU"}
        }
        NumberAnimation {id:track; target:context; property:"extent"}
        Item {
            id:page
            x:6; width:parent.width-12; height:context.full
            opacity:context.reveal
            transform:Translate {y:-5*(1-context.reveal)}
            enabled:context.wanted && context.reveal>.96
            Ink {
                visible:context.warning; primary:true
                y:context.brief?5:11; width:parent.width
                text:context.sensor+" ≥ 85° · 20 "+(card.ru?"с":"s")
            }
            Ink {
                y:context.warning?(context.brief?26:35):Math.round((parent.height-height)/2)
                width:parent.width
                visible:context.warning || !context.pages.length
                text:context.warning?(card.ru?"Снизь лимит FPS и проверь нагрев.":"Lower the FPS cap and recheck heat."):(card.ru?"Нет свежих новостей":"No recent updates")
                maximumLineCount:3; wrapMode:Text.WordWrap
            }
            Item {
                id:tipsList
                anchors.fill:parent
                visible:!context.warning
                readonly property bool compact:context.brief || card.width<170
                readonly property real headerHeight:context.brief?16:20
                readonly property real rowHeight:(height-headerHeight)/3
                SaikoText {
                    x:0; y:0; width:parent.width-30; height:tipsList.headerHeight
                    color:card.ink; opacity:.72; textRole:T1.caption
                    text:card.s.tips.pending?(card.ru?"Обновление…":"Refreshing…")
                        : ["offline","invalid","auth","cache_error","config_error","limit","unavailable","busy"].includes(card.s.tips.status)
                            ? (card.ru?"Не обновлено":"Not refreshed") : card.s.tips.sourceLabel
                }
                Item {
                    id:refreshButton
                    objectName:"refreshTips"
                    x:parent.width-28; y:0; width:28; height:tipsList.headerHeight
                    visible: false
                    enabled: false
                    activeFocusOnTab:enabled
                    Accessible.role:Accessible.Button
                    Accessible.name:card.ru?"Обновить три совета DeepSeek":"Refresh three DeepSeek tips"
                    Accessible.description:card.s.tips.actionText
                    Accessible.onPressAction:if(enabled)card.s.tips.refresh()
                    Keys.onSpacePressed:if(enabled)card.s.tips.refresh()
                    Keys.onReturnPressed:if(enabled)card.s.tips.refresh()
                    Keys.onEnterPressed:if(enabled)card.s.tips.refresh()
                    HoverHandler {id:refreshHover;cursorShape:refreshButton.enabled?Qt.PointingHandCursor:Qt.ArrowCursor}
                    TapHandler {id:refreshTap;enabled:refreshButton.enabled;onTapped:card.s.tips.refresh()}
                    Kirigami.Icon {
                        anchors.centerIn:parent; width:15; height:15
                        source:"view-refresh"; isMask:true; color:card.ink
                        opacity:!refreshButton.enabled?.35:refreshTap.pressed?.58:refreshHover.hovered||refreshButton.activeFocus?1:.82
                    }
                    Rectangle {anchors.fill:parent;color:"transparent";radius:4;border.color:card.ink;border.width:1;visible:refreshButton.activeFocus}
                    QQC2.ToolTip.visible:refreshHover.hovered
                    QQC2.ToolTip.text:card.s.tips.actionText
                    QQC2.ToolTip.delay:550
                }
                Repeater {
                    model:context.pages.length
                    delegate:Item {
                        id:tipRow
                        required property int index
                        readonly property var advice:context.pages[index]
                        objectName:"tipRow"+index
                        x:0; y:tipsList.headerHeight+index*tipsList.rowHeight
                        width:parent.width; height:tipsList.rowHeight
                        Rectangle {x:1;y:Math.round((parent.height-height)/2);width:3;height:3;radius:1.5;color:card.ink;opacity:.65}
                        // SaikoText intentionally defaults to a one-line box. Use a
                        // multiline native Text with the shared micro role here: two
                        // 14dp lines fit inside the unchanged 30dp row. If a long
                        // sentence would need a third line, show the complete brief.
                        Text {
                            id:measureLine
                            visible:false
                            text:tipRow.advice?.line??""
                            width:tipText.width
                            font:tipText.font
                            textFormat:Text.PlainText
                            wrapMode:Text.WordWrap
                            lineHeightMode:Text.FixedHeight;lineHeight:T1.micro.line
                        }
                        Text {
                            id:tipText
                            objectName:"tipText"+tipRow.index
                            x:10;width:parent.width-x;height:parent.height
                            color:card.ink
                            font.family:T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                            font.pixelSize:T1.micro.size; font.weight:T1.micro.weight
                            text:(tipsList.compact||measureLine.lineCount>2||measureLine.contentHeight>height)
                                ?tipRow.advice?.brief??"":tipRow.advice?.line??""
                            textFormat:Text.PlainText
                            verticalAlignment:Text.AlignVCenter
                            wrapMode:Text.Wrap
                            maximumLineCount:tipsList.compact?1:2
                            lineHeightMode:Text.FixedHeight;lineHeight:T1.micro.line
                            elide:Text.ElideRight
                            Accessible.name:tipRow.advice?.line??text
                        }
                        HoverHandler {id:tipHover}
                        QQC2.ToolTip.visible:tipHover.hovered
                        QQC2.ToolTip.text:tipRow.advice?.line??""
                        QQC2.ToolTip.delay:550
                    }
                }
            }
        }
    }
}
