// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Controls.Basic as C

C.ComboBox {
    id: selector
    required property Item surface
    property bool labelOnly: false
    property bool upward: false
    property bool strong: false
    property color ink: "#fafafa"
    readonly property int pad: labelOnly ? 6 : 14
    hoverEnabled: true
    focusPolicy: count > 1 ? Qt.StrongFocus : Qt.NoFocus
    implicitWidth: Math.max(50, Math.round(textItem.implicitWidth) + 2 * pad + (count > 1 ? 14 : 0))
    implicitHeight: 38
    leftPadding: pad + (labelOnly && count > 1 ? 14 : 0)
    rightPadding: pad + (count > 1 ? 14 : 0)
    displayText: currentText || String(currentValue ?? "")
    contentItem: Text {
        id: textItem
        text: selector.displayText
        textFormat: Text.PlainText
        color: selector.ink
        style: selector.labelOnly ? Text.Raised : Text.Normal
        styleColor: "#78000000"
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: selector.strong ? 18 : 15
        font.weight: selector.strong ? Font.DemiBold : Font.Medium
    }
    indicator: LoginGlyph {
        glyph: "go-down"
        ink: selector.ink
        side: 15
        visible: selector.count > 1
        anchors.right: parent.right
        anchors.rightMargin: selector.pad - 2
        anchors.verticalCenter: parent.verticalCenter
        rotation: (selector.upward !== selector.popup.visible) ? 180 : 0
    }
    background: FormGlass {
        surface: selector.surface
        focused: selector.visualFocus
        emphasis: selector.popup.visible ? .94 : selector.hovered ? .64 : 0
        opacity: !selector.labelOnly || selector.popup.visible || focused || (selector.hovered && selector.count > 1) ? 1 : 0
    }
    enabled: count > 1
    popup: C.Popup {
        id: choices
        x: selector.strong ? Math.round((selector.width - width) / 2)
                           : selector.upward ? 0 : selector.width - width
        y: selector.upward ? -height - 6 : selector.height + 6
        margins: 10
        padding: 6
        width: Math.min(selector.Window.width - 24, Math.max(selector.width, 212))
        implicitHeight: Math.min(260, Math.ceil(selector.Window.height * .44), list.contentHeight + 12)
        background: Rectangle {
            radius: 16
            color: "#f21a1a1a"
            FormGlass {
                surface: selector.surface
                anchors.fill: parent
                radius: parent.radius
            }
        }
        contentItem: ListView {
            id: list
            model: choices.visible ? selector.delegateModel : null
            currentIndex: selector.highlightedIndex
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollBar.vertical: C.ScrollBar {}
        }
    }
    delegate: C.ItemDelegate {
        id: row
        width: choices.availableWidth
        height: 38
        highlighted: selector.highlightedIndex === index
        contentItem: Text {
            color: "#f9f9f9"
            textFormat: Text.PlainText
            text: selector.textAt(index) || String(selector.valueAt(index) ?? "")
            elide: Text.ElideMiddle
            font.pixelSize: 15
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: row.highlighted || row.hovered ? "#20ffffff" : "transparent"
            radius: 10
        }
    }
}
