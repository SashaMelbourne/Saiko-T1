pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami

// Only the label. Plasma owns the translucent frame, blur, placement and delay.
Item {
    id: tip
    property string heading: ""
    property string detail: ""
    property int format: Text.PlainText
    readonly property int pointSize: Math.max(9, Kirigami.Theme.defaultFont.pointSize - 1)
    readonly property real textWidth: Math.ceil(Math.min(264,
        Math.max(headingLabel.implicitWidth, detailLabel.implicitWidth)))
    readonly property real gap: heading && detail ? 2 : 0
    implicitWidth: Math.max(28, textWidth + 12)
    implicitHeight: Math.ceil(headingLabel.height + detailLabel.height + gap + 6)
    Text {
        id: headingLabel
        x: 6; y: 3
        width: tip.textWidth
        height: text ? implicitHeight : 0
        font.family: "Inter"
        font.pointSize: tip.pointSize
        font.weight: 500
        color: Kirigami.Theme.textColor
        text: tip.heading
        textFormat: Text.PlainText
        maximumLineCount: 2
        elide: Text.ElideRight
        wrapMode: Text.Wrap
    }
    Text {
        id: detailLabel
        x: 6; y: headingLabel.y + headingLabel.height + tip.gap
        width: tip.textWidth
        height: text ? implicitHeight : 0
        font.family: "Inter"
        font.pointSize: tip.pointSize
        color: Kirigami.Theme.textColor
        opacity: tip.heading ? 0.86 : 1
        text: tip.detail
        textFormat: tip.format === Text.PlainText ? Text.PlainText : Text.StyledText
        maximumLineCount: 3
        elide: Text.ElideRight
        wrapMode: Text.Wrap
    }
}
