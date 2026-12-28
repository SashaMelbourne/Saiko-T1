// SPDX-License-Identifier: LGPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.breeze.components as BreezeComponents
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

// Retain the Breeze action, shortcuts, accessible text and large click target.
BreezeComponents.ActionButton {
    id: action
    required property Item surface
    icon.width: 22
    icon.height: 22
    topPadding: (implicitBackgroundHeight - icon.height) / 2
    spacing: topPadding + (surface.narrow ? 4 : 7)
    Layout.alignment: Qt.AlignTop | Qt.AlignHCenter
    font.pointSize: Kirigami.Theme.defaultFont.pointSize
    opacity: activeFocus || hovered ? 1 : .94

    background: FormGlass {
        surface: action.surface
        implicitWidth: action.surface.narrow ? 38 : 42
        implicitHeight: implicitWidth
        width: implicitWidth
        height: implicitHeight
        x: (action.width - width) / 2
        focused: action.visualFocus
        emphasis: action.hovered ? .8 : .12
    }

    contentItem: Column {
        spacing: action.spacing
        LoginGlyph {
            anchors.horizontalCenter: parent.horizontalCenter
            side: action.icon.width
            glyph: action.icon.name
        }
        PlasmaComponents.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(implicitWidth, parent.width)
            text: action.Kirigami.MnemonicData.richTextLabel
            textFormat: Text.StyledText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            style: action.softwareRendering ? Text.Outline : Text.Normal
            styleColor: Kirigami.Theme.backgroundColor
        }
    }
}
