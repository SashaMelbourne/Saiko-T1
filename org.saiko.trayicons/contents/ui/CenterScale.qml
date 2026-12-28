pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PC3
import "Language.js" as Lang

RowLayout {
    id: row
    required property string title
    required property real percent
    required property string glyph
    property string hint: ""
    property bool muted: false
    property bool available: true
    property bool interactive: false
    property string caption: title
    property string detail: ""
    signal details()
    signal changed(real percent)
    signal pressed()
    spacing: 9
    CenterButton {
        id: muteButton
        glyph: row.glyph
        hint: row.hint || row.title
        glyphSize: 18
        visible: row.interactive
        onClicked: row.pressed()
        Layout.alignment: Qt.AlignVCenter
    }
    Item {
        visible: !row.interactive
        Layout.preferredWidth: muteButton.implicitWidth
        Layout.preferredHeight: muteButton.implicitHeight
        Kirigami.Icon {
            anchors.centerIn: parent
            width: 18
            height: 18
            source: row.glyph
            color: Qt.alpha(slider.ink, row.available ? .85 : .49)
            isMask: true
        }
    }
    Item {
        Layout.preferredWidth: 108
        Layout.minimumWidth: 64
        Layout.preferredHeight: 32
        PC3.Label {
            id: displayLabel
            visible: !row.detail
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            text: row.caption
            elide: Text.ElideRight
            textFormat: Text.PlainText
            HoverHandler { id: labelHover }
            CenterTip {
                visible: labelHover.hovered && text.length > 0
                text: displayLabel.truncated || row.caption !== row.title
                    ? Lang.pick("Яркость · ", "Brightness · ") + row.title : ""
            }
        }
        CenterButton {
            visible: !!row.detail
            anchors.fill: parent
            // Pad the hover surface into the gap, keeping all captions aligned.
            anchors.leftMargin: -leftPadding
            leftPadding: row.spacing
            rightPadding: arrow.width + arrow.anchors.rightMargin
            leading: true
            text: row.caption
            hint: Lang.pick("Выбрать устройство вывода · ", "Choose audio output · ") + row.detail
            onClicked: row.details()
            Kirigami.Icon {
                id: arrow
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 6
                source: "arrow-right-symbolic"
                color: Qt.alpha(slider.ink, .73)
                isMask: true
                width: 12
                height: 12
            }
        }
    }
    QQC.Slider {
        id: slider
        Accessible.name: row.detail ? row.title : Lang.pick("Яркость · ", "Brightness · ") + row.title
        enabled: row.available
        from: 0
        to: 100
        stepSize: 1
        value: row.percent
        Layout.fillWidth: true
        Layout.minimumWidth: 64
        implicitHeight: 32
        leftPadding: 0
        rightPadding: 0
        hoverEnabled: true
        activeFocusOnTab: true
        wheelEnabled: false
        readonly property color ink: Kirigami.Theme.textColor
        onMoved: row.changed(value)
        background: Rectangle {
            height: 6
            width: slider.availableWidth
            anchors.centerIn: parent
            radius: height / 2
            color: Qt.alpha(slider.ink, .12)
            Rectangle {
                height: parent.height
                width: slider.visualPosition * parent.width
                radius: parent.radius
                color: Qt.alpha(slider.ink, !slider.enabled || row.muted ? .28 : .70)
            }
        }
        handle: Rectangle {
            implicitWidth: 14
            implicitHeight: 14
            radius: height / 2
            x: slider.visualPosition * (slider.availableWidth - width)
            anchors.verticalCenter: parent.verticalCenter
            color: slider.ink
            visible: slider.enabled
            scale: slider.pressed || slider.hovered || slider.visualFocus ? 1.13 : 1
            Behavior on scale { NumberAnimation { duration: Kirigami.Units.veryShortDuration } }
            Rectangle {
                anchors.fill: parent
                anchors.margins: -3
                radius: height / 2
                visible: slider.visualFocus
                color: "transparent"
                border.color: slider.ink
            }
        }
    }
    PC3.Label {
        id: level
        Layout.preferredWidth: metrics.advanceWidth
        horizontalAlignment: Text.AlignRight
        color: Qt.alpha(slider.ink, .80)
        font.family: "Noto Sans"
        text: row.available ? Math.round(slider.pressed ? slider.value : row.percent) + " %" : "—"
        TextMetrics { id: metrics; font: level.font; text: "100 %" }
    }
}
