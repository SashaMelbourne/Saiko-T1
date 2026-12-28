// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// One calendar line across Plasma Login, the lock screen, SDDM and Studio.
Text {
    id: label
    required property date day
    required property real screenHeight
    readonly property var dateLocale: Qt.locale(Qt.locale().name.split("_")[0] === "ru" ? "ru_RU" : "en_US")
    readonly property string formatted: day.toLocaleDateString(dateLocale, "dddd, d MMMM")
    text: formatted.substring(0, 1).toLocaleUpperCase() + formatted.substring(1)
    textFormat: Text.PlainText
    FontLoader { id: regular; source: Qt.resolvedUrl("Inter-Regular.ttf") }
    font.family: regular.status === FontLoader.Ready ? regular.name : Qt.application.font.family
    font.weight: Font.Normal
    font.pixelSize: Math.round(Math.min(22, Math.max(15, screenHeight * .023)))
    color: "#99ffffff"
    style: Text.Normal
}
