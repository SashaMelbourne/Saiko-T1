// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Templates as T
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

T.AbstractButton {
    id: line
    objectName: "sideWeather"
    required property var weather
    property color ink: palette.windowText
    readonly property string forecast: Qt.locale().name.startsWith("ru") ? "Прогноз погоды" : "Weather forecast"
    text: weather?.weatherText ?? ""
    visible: !!text || !!weather?.weatherIcon
    implicitHeight: visible ? 36 : 0
    padding: 0
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    opacity: down ? .7 : 1
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    Accessible.name: text ? forecast + " · " + text : forecast
    Item {
        id: tipAnchor
        x: line.width + 10
        y: Math.round((line.height - hint.implicitHeight) / 2) - 1
        width: 1
        height: 1
    }
    Controls.ToolTip {
        id: hint
        popupType: Controls.Popup.Window
        parent: tipAnchor
        x: 0
        y: 0
        delay: 450
        visible: line.visible && line.enabled && !line.down
            && !line.weather?.clockPopupOpen && (line.hovered || line.visualFocus)
        text: line.forecast
    }
    onClicked: weather?.openWeather()

    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: 4
            Kirigami.Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: !!line.weather?.weatherIcon
                id: symbol
                width: line.width >= 70 ? 17 : 15
                height: width
                source: line.weather?.weatherIcon ?? ""
                fallback: line.weather?.weatherFallback ?? ""
                isMask: true
                color: line.ink
                roundToIconSize: false
                active: line.hovered || line.visualFocus
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: !!text
                text: line.text
                color: line.ink
                font.family: T1.interfaceFamily(typeof profile === "undefined" ? "sans" : profile.uiFontMode)
                font.pixelSize: T1.calendar.size
                font.weight: T1.calendar.weight
                font.features: ({ "tnum": 1 })
                width: Math.min(implicitWidth, Math.max(1, line.availableWidth - (symbol.visible ? symbol.width + 4 : 0)))
                minimumPixelSize: 11
                fontSizeMode: Text.HorizontalFit
            }
        }
    }
}
