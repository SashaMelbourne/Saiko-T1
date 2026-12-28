pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import QtQuick.Layouts
import org.kde.plasma.core as PlasmaCore
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Item {
    id: panel
    width: 144
    height: 36
    property var plasmoid: ({
        pluginName: "org.kde.panel",
        location: PlasmaCore.Types.TopEdge, formFactor: PlasmaCore.Types.Horizontal,
        corona: { editMode: false }, applets: []
    })
    component Applet: Item {
        id: applet
        property alias compactRepresentationItem: content
        property bool expanded: false
        height: 22
        anchors.verticalCenter: parent.verticalCenter
        Item {
            objectName: "org.kde.desktop-CompactApplet"
            anchors.fill: parent
            property var plasmoidItem: applet
            property var expandedFeedback: native
            property bool containsMouse: true
            Rectangle { id: native }
            Item {
                anchors.fill: parent
                Item { id: content; anchors.fill: parent }
            }
        }
    }
    // At 36px the shell leaves a 5px gutter, then a 4px spacer and 4px gap.
    Applet { id: weatherApplet; x: 13; width: 73 }
    Applet { id: clockApplet; x: 95; width: 33 }
    Text {
        id: reading
        parent: weatherApplet.compactRepresentationItem
        x: 26
        width: 42
        horizontalAlignment: Text.AlignHCenter
        font.family: "Noto Sans"
        font.pixelSize: 13
        font.weight: Font.Medium
    }
    Text {
        id: timeText
        parent: clockApplet.compactRepresentationItem
        x: 0
        text: "14:57"
        font: reading.font
    }
    SaikoT1.PanelCenter {
        id: style
        host: panel
        clock: clockApplet
        weather: weatherApplet
        temperature: reading
        accent: "#48adab"
    }
    // A fit-to-content tray has a 5 px rim and one trailing grid gap.
    Item {
        id: strip
        property var plasmoid: panel.plasmoid
        width: trayItem.width + 2 * 5 + 4
        height: 36
        Item {
            id: trayItem
            property var plasmoid: ({pluginName: "org.kde.plasma.systemtray", location: PlasmaCore.Types.TopEdge})
            property bool vertical: false
            property bool oneRowOrColumn: true
            property alias visibleLayout: icons
            x: 5
            width: Layout.minimumWidth
            height: 22
            anchors.verticalCenter: parent.verticalCenter
            Layout.minimumWidth: row.implicitWidth + 4
            LayoutMirroring.childrenInherit: true
            Item {
                property var highlightedItem: null
                function updateHighlightedItem() {}
            }
            GridLayout {
                id: row
                anchors.fill: parent
                columnSpacing: 0
                GridView {
                    id: icons
                    cellWidth: 30
                    implicitWidth: cellWidth * 3
                    Layout.alignment: Qt.AlignCenter
                    Layout.column: 0
                    Layout.row: 0
                }
                PlasmaCore.ToolTipArea {
                    id: arrow
                    implicitWidth: 22
                    Layout.column: 1
                    Layout.row: 0
                    Layout.fillHeight: true
                    Layout.alignment: Qt.AlignHCenter
                }
            }
        }
        SaikoT1.PanelHighlight {
            id: first
            centerOnIcon: true
            width: trayStyle.trayHighlightWidth
            anchors.verticalCenter: parent.verticalCenter
            x: trayItem.x + row.x + icons.x + (trayItem.LayoutMirroring.enabled ? icons.width - icons.cellWidth : 0)
                + (icons.cellWidth - width) / 2
        }
        SaikoT1.PopupStyle {
            id: trayStyle
            tray: trayItem
            launcher: null
        }
        SaikoT1.PanelTips {
            id: tips
            host: null
            tray: trayItem
            modeTip: trayStyle.modeSlot.item as Item
        }
        Component {
            id: trayCell
            Loader {
                sourceComponent: PlasmaCore.ToolTipArea {
                    property Item iconContainer: Item {}
                    property Item applet: null
                    property bool inHiddenLayout: false
                }
            }
        }
        Component {
            id: trayApplet
            Item {
                id: applet
                property alias compactRepresentationItem: icon
                property Item toolTipItem: null
                property Item preview: Item {}
                property bool expanded: false
                PlasmaCore.ToolTipArea {
                    property Item plasmoidItem: applet
                    mainItem: applet.toolTipItem
                    Item { id: icon }
                }
            }
        }
    }
    TestCase {
        name: "PanelCenter"
        when: windowShown
        function test_endCaps() {
            reading.text = "-1 °C"
            const left = style.weatherMark.children[0]
            const right = style.timeMark.children[0]
            for (const h of [32, 36, 40]) {
                panel.height = h
                const gap = (h - left.height) / 2
                const outerRadius = Math.min(18, h / 2)
                fuzzyCompare(left.mapToItem(panel, 0, 0).x, gap, 0.01)
                fuzzyCompare(right.mapToItem(panel, right.width, 0).x, panel.width - gap, 0.01)
                for (const face of [left, right]) {
                    compare(face.radius, outerRadius - gap)
                    compare(face.topLeftRadius, face.radius)
                    compare(face.bottomLeftRadius, face.radius)
                    compare(face.topRightRadius, face.radius)
                    compare(face.bottomRightRadius, face.radius)
                }
            }
            panel.height = 36
            panel.width += 100
            compare(right.topRightRadius, 13)
            compare(right.topLeftRadius, 13)
            compare(right.width, style.timeMark.width)
            panel.width -= 100
            compare(right.topRightRadius, 13)
        }

        function test_iconCentre() {
            const face = first.children[0]
            const button = trayStyle.arrowFeedback.children[0]
            for (const pitch of [30, 26, 22, 30]) {
                icons.cellWidth = pitch
                for (const reverse of [false, true, false]) {
                    trayItem.LayoutMirroring.enabled = reverse
                    tryCompare(strip, "width", 3 * pitch + 38)
                    const left = reverse ? button : face
                    const right = reverse ? face : button
                    tryVerify(() => left.mapToItem(strip, 0, 0).x === 5)
                    tryVerify(() => right.mapToItem(strip, right.width, 0).x === strip.width - 5)
                    for (const mark of [face, button]) {
                        compare(mark.width, 28)
                        compare(mark.height, 26)
                        compare(mark.radius, 13)
                        compare(mark.mapToItem(strip, 0, 0).y, 5)
                    }
                    compare(button.mapToItem(arrow, button.width / 2, 0).x, arrow.width / 2)
                }
            }
            arrow.visible = false
            tryCompare(strip, "width", 2 * icons.cellWidth + 38)
            tryVerify(() => first.x === 5)
            compare(first.x + first.width + 2 * icons.cellWidth, strip.width - 5)
            arrow.visible = true
            trayItem.vertical = true
            tryCompare(row, "columnSpacing", 0)
            compare(row.anchors.leftMargin, 0)
            compare(row.anchors.rightMargin, 0)
            compare(trayItem.Layout.minimumWidth, row.implicitWidth + 4)
            trayItem.vertical = false
        }

        function test_modeSlot() {
            const options = [["normal","Обычный","","sliders-symbolic"],
                             ["game","Игровой","","input-gamepad-symbolic"]]
            const original = strip.width
            trayStyle.settings = {enabled: true, mode: "normal", modeOptions: options}
            tryVerify(() => !!trayStyle.modeSlot.item)
            const slot = trayStyle.modeSlot
            tryVerify(() => tips.items.includes(slot.item))
            const popup = slot.item.menu
            verify(popup instanceof PlasmaCore.AppletPopup)
            compare(popup.popupDirection, Qt.BottomEdge)
            verify(!popup.floating && popup.margin > 0)
            verify(!popup.animated && popup.title.endsWith(" · Saiko T1"))
            tryCompare(strip, "width", original + icons.cellWidth)
            for (const pitch of [30, 26, 22, 30]) {
                icons.cellWidth = pitch
                for (const reverse of [false, true, false]) {
                    trayItem.LayoutMirroring.enabled = reverse
                    for (const count of [3, 5, 2, 3]) {
                        icons.implicitWidth = count * pitch
                        tryCompare(strip, "width", (count + 1) * pitch + 38)
                        const end = reverse ? 19 : strip.width - 19
                        const expected = end + (reverse ? pitch : -pitch)
                        tryVerify(() => Math.abs(slot.mapToItem(strip, slot.width/2, 0).x - expected) < .51)
                        tryVerify(() => Math.abs(arrow.mapToItem(strip, arrow.width/2, 0).x - end) < .51)
                    }
                    arrow.visible = false
                    tryCompare(strip, "width", 3 * pitch + 38)
                    tryVerify(() => Math.abs(slot.mapToItem(strip, slot.width/2, 0).x -
                                              (reverse ? 19 : strip.width - 19)) < .51)
                    arrow.visible = true
                }
            }
            trayStyle.settings = {enabled: true, mode: "game", modeOptions: options}
            tryCompare(slot.item, "current", 1)
            trayStyle.settings = {enabled: false, modeOptions: options}
            tryCompare(strip, "width", original)
            tryCompare(slot, "item", null)
            icons.implicitWidth = Qt.binding(() => icons.cellWidth * 3)
            trayStyle.settings = {}
        }

        function test_tray_tooltip_handoff() {
            const cell = createTemporaryObject(trayCell, icons.contentItem).item
            tryVerify(() => cell.mainItem instanceof SaikoT1.CompactTip)
            // Plasma can attach the compact applet after the cell already exists.
            cell.applet = createTemporaryObject(trayApplet, cell.iconContainer)
            const inner = cell.applet.compactRepresentationItem.parent
            for (const area of [cell, inner]) {
                area.mainText = "Содержимое буфера обмена"
                area.subText = "Длинная строка для проверки переноса. ".repeat(4)
                area.textFormat = Text.PlainText
            }
            tryVerify(() => inner.mainItem instanceof SaikoT1.CompactTip)
            verify(tips.spacedAreas.includes(inner))
            compare(inner.mainItem.implicitWidth, cell.mainItem.implicitWidth)
            compare(inner.mainItem.implicitHeight, cell.mainItem.implicitHeight)
            compare(inner.mainItem.detail, cell.subText)

            cell.applet.toolTipItem = cell.applet.preview
            tryCompare(inner, "mainItem", cell.applet.preview)
            cell.applet.toolTipItem = null
            tryVerify(() => inner.mainItem instanceof SaikoT1.CompactTip)
        }

        function test_tray_delegate_reuse() {
            const firstCell = createTemporaryObject(trayCell, icons.contentItem)
            tryCompare(trayStyle.itemFeedback, "count", 1)
            const mark = trayStyle.itemFeedback.objectAt(0)
            compare(mark.parent, firstCell.item)
            const second = createTemporaryObject(trayCell, icons.contentItem)
            tryCompare(trayStyle.itemFeedback, "count", 2)
            compare(trayStyle.itemFeedback.objectAt(0), mark)
            second.item.inHiddenLayout = true
            tryCompare(trayStyle.itemFeedback, "count", 1)
            compare(trayStyle.itemFeedback.objectAt(0), mark)
            firstCell.destroy()
            tryCompare(trayStyle.itemFeedback, "count", 0)
        }

        function test_spacing() {
            const digitOrigin = timeText.mapToItem(panel, 0, 0).x
            for (const time of ["14:57", "00:11", "21:43"]) {
                timeText.text = time
                for (const value of ["-2 °C", "7 °C", "15 °C", "-28 °C"]) {
                    reading.text = value
                    tryCompare(style.dot, "visible", true)
                    const start = timeText.mapToItem(panel, 0, 0).x
                    const end = reading.mapToItem(panel, (reading.width + reading.contentWidth) / 2, 0).x
                    const x = style.dot.mapToItem(panel, 0, 0).x
                    const left = style.weatherMark.mapToItem(panel, style.weatherMark.width, 0).x
                    const right = style.timeMark.mapToItem(panel, 0, 0).x
                    compare(start, digitOrigin)
                    verify(Math.abs((x - end) - (start - x - style.dot.width)) <= 1.5)
                    fuzzyCompare(x - left, right - x - style.dot.width, 0.01)
                    verify(x - left >= 1.24 && x - left <= 5.01)
                    const weatherFace = style.weatherMark.children[0]
                    const clockFace = style.timeMark.children[0]
                    const outerLeft = style.weatherMark.origin + 1.5 - weatherFace.mapToItem(panel, 0, 0).x
                    const outerRight = clockFace.mapToItem(panel, clockFace.width, 0).x
                        - (start + timeText.contentWidth - 0.5)
                    fuzzyCompare(left - style.weatherEnd, outerLeft, 1)
                    fuzzyCompare(style.timeStart - right, outerRight, 1)
                    compare(style.weatherMark.height, 26)
                    compare(style.timeMark.height, 26)
                }
            }
            reading.visible = false
            tryCompare(style.dot, "visible", false)
            reading.visible = true
            tryCompare(style.dot, "visible", true)
            const before = style.dot.mapToItem(panel, 0, 0).x
            clockApplet.x += 4
            fuzzyCompare(style.dot.mapToItem(panel, 0, 0).x, before + 2, 0.01)
            clockApplet.x -= 4
        }

        function test_verticalFit() {
            // The clock also uses this layout with the date hidden.
            reading.text = "-1 °C"
            timeText.text = "14:57"
            timeText.x = 0
            timeText.height = 22
            timeText.fontSizeMode = Text.VerticalFit
            timeText.font.pixelSize = 1024
            tryVerify(() => timeText.fontInfo.pixelSize > 0 && timeText.fontInfo.pixelSize < 32)
            tryCompare(style.dot, "visible", true)
            compare(style.digitInk.font.pixelSize, timeText.fontInfo.pixelSize)
            const start = timeText.mapToItem(panel, 0, 0).x
            const end = reading.mapToItem(panel, (reading.width + reading.contentWidth) / 2, 0).x
            const middle = style.dot.mapToItem(panel, style.dot.width / 2, 0).x
            fuzzyCompare(middle, (start + end) / 2, 1)
        }
    }
}
