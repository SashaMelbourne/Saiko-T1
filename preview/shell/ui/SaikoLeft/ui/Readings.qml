// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import "ControlMetrics.js" as Metrics
import QtQuick.Controls as Controls
import QtQuick.Templates as T
import QtQuick.Shapes as Shapes
import org.kde.kirigami as Kirigami

// The row shares one glass surface with notifications and the tray.
// All readings share a single hit target and Plasma's live System popup.
T.AbstractButton {
    id: readings
    property bool sessionHud: false
    property int attention: 0
    objectName: "sideReadings"
    // The layer can move vertically without a resize or any new readings.
    // Request a frame for the new margins even when all labels stay still.
    Connections {
        target: readings.sessionHud ? null : readings.Window.window
        function onYChanged(): void {
            const view = readings.Window.window
            if (view?.visible) view.update()
        }
    }
    readonly property var source: lab?.thermalSource ?? null
    // The System popup reads the ink of its visual parent. Keep it
    // consistent with the desktop row. The gaming HUD uses its own role.
    readonly property color ink: T1.panelInk(profile)
    readonly property color rowInk: ink
    readonly property int temperatures: Number(cpu.available) + Number(gpu.available)
    readonly property bool graphs: !sessionHud && !!lab?.loadGraphs && !!lab?.readingsVisible
        && !!statusPanel?.monitorAvailable && temperatures > 0
    // The HUD has two stable temperature cells. Keep all desktop choices. A
    // missing sample is different from a real reading of zero.
    readonly property bool threeSlots: !sessionHud && !graphs && width >= 132
    readonly property bool showMemory: !sessionHud && (threeSlots || (!graphs && memory.available
        && (temperatures === 0 || width >= (temperatures === 1 ? 120 : 194))))
    readonly property int count: sessionHud ? 2 : threeSlots ? 3 : temperatures + Number(showMemory)
    readonly property bool narrow: width / Math.max(1, count) < 70
    readonly property bool tiny: count === 3 ? content.compact : count === 2 && width < 120
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    readonly property bool active: hovered || visualFocus || !!statusPanel?.monitorExpanded
    readonly property string hideText: russian ? "Скрыть виджет" : "Hide widget"
    implicitHeight: 44
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    Accessible.name: russian ? "Мониторинг системы" : "System monitor"
    Accessible.description: [cpu, gpu, memory].filter(field => field.visible)
        .map(field => field.label + " " + field.display).join(", ")
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onClicked: {
        if (statusPanel?.monitorAvailable) statusPanel.toggleMonitor()
        else showMenu()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: readings.showMenu()
    }
    Keys.onMenuPressed: showMenu()
    Item {
        id: menuAnchor
        x: readings.width + 10
        width: 1
        height: 1
    }
    function showMenu(): void {
        menu.height = menu.topPadding + menu.bottomPadding + menu.spacing
            + menu.itemAt(0).implicitHeight + menu.itemAt(1).implicitHeight
        menuAnchor.y = Math.round((height - menu.height) / 2) - 1
        menu.popup(menuAnchor, 0, 0)
    }
    Controls.Menu {
        id: menu
        parent: menuAnchor
        popupType: Controls.Popup.Window
        Controls.MenuItem {
            text: readings.russian ? "Графики нагрузки" : "Usage graphs"
            enabled: !!statusPanel?.monitorAvailable
            checkable: true
            checked: !!lab?.loadGraphs
            onTriggered: lab.loadGraphs = checked
        }
        Controls.MenuItem {
            text: readings.hideText
            icon.name: "window-unpin-symbolic"
            onTriggered: lab.sensors()
        }
    }

    readonly property var content: Metrics.content(width)
    // On very short outputs a compact notification shares this row.
    // Its half-width neighbour has only two temperatures and no divider.
    // HUD uses the same 6 px plate guard + 6 px card inset as the rule.
    leftPadding: sessionHud ? 12 : graphs || (!threeSlots && tiny) ? 0 : content.left
    rightPadding: leftPadding
    readonly property int feedback: (profile.motion ?? 100) > 0 ? Math.round(.8 * Kirigami.Units.shortDuration) : 0
    // RC2 presents the pinned row in a sibling layer. Match the same DS
    // envelope locally, without starting an animation on sensor changes.
    function syncEntry() {
        entry.stop()
        opacity = 1
        if (sessionHud && feedback > 0) entry.start()
    }
    NumberAnimation {
        id: entry
        target: readings; property: "opacity"; from: 0; to: 1
        duration: Math.round(Kirigami.Units.shortDuration * 1.4)
        easing.type: Easing.OutCubic
    }
    onSessionHudChanged: syncEntry()
    onFeedbackChanged: if (!feedback) syncEntry()
    Component.onCompleted: if (sessionHud) syncEntry()
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    component Reading: Item {
        id: unit
        required property string label
        required property real value
        readonly property string suffix: label === "RAM" ? "%" : "°"
        readonly property bool available: Number.isFinite(value)
        readonly property string display: available ? value + suffix : "—"
        readonly property bool mark: readings.sessionHud && readings.attention === (label==="CPU"?1:label==="GPU"?2:-1)
        // Only the explicit bright-text override uses an inverse warning.
        readonly property color warningInk: profile.theme === "light" && profile.leftBrightText
            ? "#fbdeb9" : Kirigami.Theme.neutralTextColor
        readonly property color valueInk: readings.sessionHud
            ? (mark ? (profile.theme==="light" ? "#703f00":"#f6bd73") : readings.rowInk)
            : label !== "RAM" && value >= 85 ? warningInk : readings.rowInk
        readonly property bool inlineChart: readings.graphs && width >= 98
        visible: readings.sessionHud || available || readings.threeSlots
        width: fields.width / Math.max(1, readings.count)
        height: fields.height

        Row {
            id: pair
            // End groups touch the guides. The centre is independent of
            // both neighbours and of the current number of digits.
            // Keep two-digit values stable. A third digit uses the extra
            // space in its own cell, including the wider percent sign.
            opacity: readings.sessionHud ? .78 : 1
            // On the tight rail RAM fills its cell. Start all three pairs
            // on the cell grid so GPU does not borrow half a pixel from RAM.
            x: readings.sessionHud ? Math.round((unit.width-width)/2)
                : readings.threeSlots && (unit.label === "CPU" || (unit.label === "GPU" && readings.width < 147)) ? 0
                : readings.threeSlots && unit.label === "RAM" ? unit.width - width
                : readings.threeSlots ? (unit.width - width) / 2 - (readings.tiny ? 1 : 2)
                : Math.round((unit.width - width - (unit.inlineChart ? chart.width + 7 : 0)) / 2)
            y: readings.sessionHud ? 3 : Math.round((unit.height - height) / 2) - (readings.graphs && !unit.inlineChart ? 4 : 0)
            spacing: readings.sessionHud ? 2 : readings.tiny ? 2 : readings.narrow ? 3 : 5
            Item {
                id: symbol
                visible: true
                // Release space between the three groups without shrinking the hit target.
                width: readings.tiny ? 13 : readings.threeSlots ? 15 : 18
                height: 18
                anchors.verticalCenter: parent.verticalCenter
                Kirigami.Icon {
                    id: sensor
                    anchors.centerIn: parent
                    width: readings.tiny ? 15 : readings.threeSlots ? 17 : 20
                    height: width
                    // Use Shell's three matched paths in the HUD. A symbolic name
                    // can resolve to a full-colour device icon under Breeze.
                    source: readings.sessionHud ? "" : unit.label === "CPU" ? "cpu-symbolic"
                          : unit.label === "RAM" ? "memory-symbolic" : ""
                    visible: !readings.sessionHud && unit.label !== "GPU" && status === Kirigami.Icon.Ready
                    roundToIconSize: false
                    animated: false
                    isMask: true
                    color: readings.rowInk
                }
                // The pack's GPU-effects glyph is not a GPU board.
                Shapes.Shape {
                    objectName: "shellPath"+unit.label
                    visible: !sensor.visible
                    anchors.centerIn: parent
                    width: 18
                    height: 18
                    scale: readings.sessionHud ? .92 : readings.tiny ? .82 : readings.threeSlots ? .94 : 1.09
                    preferredRendererType: Shapes.Shape.CurveRenderer
                    Shapes.ShapePath {
                        strokeColor: readings.rowInk
                        strokeWidth: 1.5
                        fillColor: "transparent"
                        capStyle: Shapes.ShapePath.RoundCap
                        joinStyle: Shapes.ShapePath.RoundJoin
                        PathSvg {
                            path: unit.label === "CPU"
                                ? "M5 3.5H13Q14.5 3.5 14.5 5V13Q14.5 14.5 13 14.5H5Q3.5 14.5 3.5 13V5Q3.5 3.5 5 3.5Z M6.5 6.5H11.5V11.5H6.5Z M6 1.5V3.5 M9 1.5V3.5 M12 1.5V3.5 M6 14.5V16.5 M9 14.5V16.5 M12 14.5V16.5 M1.5 6H3.5 M1.5 9H3.5 M1.5 12H3.5 M14.5 6H16.5 M14.5 9H16.5 M14.5 12H16.5"
                                : unit.label === "RAM"
                                ? "M2.5 4.5H15.5Q17 4.5 17 6V12H1V6Q1 4.5 2.5 4.5Z M4.5 7V9.5 M7.5 7V9.5 M10.5 7V9.5 M13.5 7V9.5 M3 12V14 M6 12V14 M12 12V14 M15 12V14"
                                : "M1.5 3V15 M1.5 4.5H15Q16.5 4.5 16.5 6V11Q16.5 12.5 15 12.5H1.5 M5 14.5H11 M8.1 8.5a1.85 1.85 0 1 1-3.7 0a1.85 1.85 0 1 1 3.7 0 M13.7 8.5a1.85 1.85 0 1 1-3.7 0a1.85 1.85 0 1 1 3.7 0"
                        }
                    }
                }
            }
            FortniteText {
                visible: readings.sessionHud
                objectName: "hudLabel"+unit.label
                compact: readings.width-12 < 155
                anchors.verticalCenter: parent.verticalCenter
                text: unit.label
                color: readings.rowInk
            }
            SaikoText {
                id: readingText
                // HorizontalFit changes baselineOffset. Align to the role's
                // nominal font so a digit change never moves another cell.
                FontMetrics { id: nominal; font: readingText.font }
                y: readings.threeSlots
                    ? (pair.height - Math.ceil(nominal.height)) / 2 + nominal.ascent - baselineOffset
                    : Math.round((pair.height - height) / 2)
                visible: !readings.sessionHud
                objectName: unit.label + "Value"
                text: unit.display
                textRole: T1.measurement
                renderType: readings.sessionHud ? Text.QtRendering : Text.CurveRendering
                font.pixelSize: readings.tiny ? (readings.width < 154 ? 10 : T1.caption.size) : textRole.size
                // Preserve both the last digit and its unit on a 134 px
                // rail at 2x. Keep the normal pair spacing for 1–2 digits.
                font.letterSpacing: readings.threeSlots && readings.width < 147 && unit.value >= 100 ? -.65 : 0
                width: readings.threeSlots
                    ? Math.min(unit.width - symbol.width - pair.spacing - (unit.label === "RAM" ? 0 : readings.tiny ? 3 : 4),
                        readings.width >= 147 && unit.value < 100
                            ? Math.ceil(nominal.advanceWidth("00" + unit.suffix))
                            : font.pixelSize * (unit.label === "RAM" ? 2.8 : 2.3)) : implicitWidth
                horizontalAlignment: Text.AlignLeft
                fontSizeMode: readings.threeSlots ? Text.HorizontalFit : Text.FixedSize
                minimumPixelSize: readings.threeSlots && readings.width < 147 ? 7 : 8
                font.underline: readings.visualFocus
                color: unit.valueInk
            }
        }
        FortniteText {
            visible: readings.sessionHud
            objectName: "hud"+unit.label
            compact: readings.width-12 < 155
            primary: true
            width: unit.width
            y: 24
            text:unit.display
            horizontalAlignment:Text.AlignHCenter
            color:unit.valueInk
        }
        Loader {
            id: chart
            active: readings.graphs && unit.visible && unit.label !== "RAM"
            width: unit.inlineChart ? Math.max(20, Math.min(46, unit.width - pair.width - 26)) : unit.width - 20
            height: unit.inlineChart ? 16 : 7
            x: unit.inlineChart ? pair.x + pair.width + 7 : 10
            y: Math.round(unit.height / 2 + (unit.inlineChart ? -height / 2 : 6))
            sourceComponent: LoadTrace {
                history: unit.label === "CPU" ? statusPanel.cpuSeries : statusPanel.gpuSeries
                ink: readings.rowInk
                opacity: readings.active ? 1 : .78
            }
        }
    }

    contentItem: Row {
        id: fields
        opacity: readings.down ? .72 : readings.active ? 1 : .94
        Behavior on opacity {
            enabled: readings.feedback > 0
            NumberAnimation { duration: readings.feedback; easing.type: Easing.OutCubic }
        }
        Reading { id: cpu; label: "CPU"; value: readings.source?.cpuTemperature ?? NaN }
        Reading { id: gpu; label: "GPU"; value: readings.source?.gpuTemperature ?? NaN }
        Reading {
            id: memory
            label: "RAM"
            value: readings.sessionHud ? NaN : (readings.source?.memoryPercent ?? NaN)
            visible: readings.showMemory
        }
        SaikoText {
            objectName: "monitorFallback"
            visible: readings.count === 0
            width: fields.width
            height: fields.height
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            textRole: T1.action
            color: readings.rowInk
            opacity: readings.active ? 1 : .82
            text: readings.russian ? "Система" : "System"
        }
    }
}
