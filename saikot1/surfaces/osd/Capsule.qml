// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: capsule
    property var osdValue
    property int osdMaxValue: 100
    property string osdAdditionalText: ""
    property string icon
    property bool showingProgress: false
    readonly property bool dark: Kirigami.Theme.textColor.hslLightness > 0.5
    readonly property color ink: Kirigami.Theme.textColor
    readonly property real percent: Math.min(Math.max(0, Number(osdValue) || 0), Math.max(1, osdMaxValue))
    readonly property int duration: Math.min(150, Kirigami.Units.shortDuration)
    readonly property color meterColor: percent > 125 ? Kirigami.Theme.negativeTextColor
                                       : percent > 100 ? Kirigami.Theme.neutralTextColor : ink
    readonly property string title: String((showingProgress ? osdAdditionalText : osdValue) ?? "")
    implicitWidth: Math.round(Math.max(showingProgress ? 242 : 98,
                                       Math.min(410, titleText.implicitWidth + (glyph.visible ? 44 : 10))))
    implicitHeight: Math.ceil(Math.max(26, lines.implicitHeight) + 4)
    Accessible.role: showingProgress ? Accessible.ProgressBar : Accessible.StaticText
    Accessible.name: title || icon
    Accessible.description: showingProgress ? percentage.text : title
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 5
        anchors.rightMargin: 5
        spacing: 10
        Kirigami.Icon {
            id: glyph
            source: capsule.icon
            visible: valid
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            Layout.alignment: Qt.AlignVCenter
        }
        ColumnLayout {
            id: lines
            spacing: 4
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            Text {
                id: titleText
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: capsule.title
                visible: text.length > 0
                color: capsule.ink
                textFormat: Text.PlainText
                maximumLineCount: 4
                elide: Text.ElideRight
                font: Kirigami.Theme.defaultFont
                horizontalAlignment: capsule.showingProgress ? Text.AlignLeft : Text.AlignHCenter
            }
            RowLayout {
                Layout.fillWidth: true
                visible: capsule.showingProgress
                spacing: 10
                Rectangle {
                    id: track
                    Layout.fillWidth: true
                    Layout.minimumWidth: 16
                    Layout.preferredHeight: 5
                    radius: height / 2
                    color: capsule.dark ? Qt.rgba(1,1,1,0.19) : Qt.rgba(0,0,0,0.16)
                    Rectangle {
                        height: track.height
                        width: capsule.percent === 0 ? 0 : Math.min(track.width, Math.max(height,
                            track.width * capsule.percent / Math.max(1, capsule.osdMaxValue)))
                        radius: height / 2
                        color: capsule.meterColor
                        Behavior on width {
                            enabled: capsule.Window.window?.visible ?? false
                            NumberAnimation { duration: capsule.duration; easing.type: Easing.OutCubic }
                        }
                    }
                }
                Text {
                    id: percentage
                    text: Math.round(capsule.percent) + "%"
                    textFormat: Text.PlainText
                    color: capsule.meterColor
                    font.family: Kirigami.Theme.defaultFont.family
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize
                    font.features: ({ "tnum": 1 })
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: Math.ceil(maxWidth.advanceWidth)
                    TextMetrics { id: maxWidth; text: "100%"; font: percentage.font }
                }
            }
        }
    }
}
