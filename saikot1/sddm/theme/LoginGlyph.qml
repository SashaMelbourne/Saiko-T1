// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

// Shared by the two greeters. Resolve no icons from a user's home before login.
Item {
    id: mark
    required property string glyph
    property color ink: "#fafafa"
    property real side: 22
    implicitWidth: side
    implicitHeight: side

    // The snowflake and keyboard have more lines in the same optical area.
    readonly property real weight: glyph === "system-hibernate" ? 1.65
        : glyph.startsWith("input-keyboard") ? 1.8
        : glyph === "go-down" ? 2.45 : 2
    readonly property string drawing: {
        switch (glyph) {
        case "system-hibernate":
            return "M12 2v20M3.34 7l17.32 10M3.34 17L20.66 7" +
                "M9 4.5l3 2.4 3-2.4M9 19.5l3-2.4 3 2.4" +
                "M4 10.85l3.58-1.4-.58-3.8M20 13.15l-3.58 1.4.58 3.8" +
                "M4 13.15l3.58 1.4-.58 3.8M20 10.85l-3.58-1.4.58-3.8"
        case "system-suspend":
            return "M20.9 14.3A9.1 9.1 0 0 1 9.7 3.1a9.1 9.1 0 1 0 11.2 11.2Z"
        case "system-reboot":
            return "M20.3 9A8.8 8.8 0 1 0 20.5 14.4M20.3 3.7V9H15"
        case "system-shutdown":
            return "M12 2.3v9M6.6 5.65a8.7 8.7 0 1 0 10.8 0"
        case "system-user-prompt":
            return "M13 7.3a3.9 3.9 0 1 1-7.8 0 3.9 3.9 0 1 1 7.8 0Z" +
                "M2.5 20.5c0-4.1 2.8-6.3 6.6-6.3q1.25 0 2.3.32M14.4 17h7.1M18.5 14l3 3-3 3"
        case "system-user-list":
            return "M12.1 7.6a3.7 3.7 0 1 1-7.4 0 3.7 3.7 0 1 1 7.4 0Z" +
                "M2 20.2q0-6 6.4-6t6.4 6ZM15.6 4.3a3.5 3.5 0 0 1 0 6.7M17.3 14.4q4.7.7 4.7 5.8h-3.3"
        case "user-identity":
            return "M16.4 7.5a4.4 4.4 0 1 1-8.8 0 4.4 4.4 0 1 1 8.8 0ZM4 21q0-6.2 8-6.2t8 6.2Z"
        case "password-show-on":
            return "M1.8 12Q5.75 5 12 5t10.2 7Q18.25 19 12 19T1.8 12Z" +
                "M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0Z"
        case "password-show-off":
            return "M3 3l18 18M5.25 7.75Q3.3 9.4 1.8 12Q6.5 20.4 14.5 18.7" +
                "M9.5 5.3Q17 3.6 22.2 12q-1 1.8-2.8 3.6M9.9 9.9a3 3 0 0 0 4.2 4.2"
        case "go-next":
            return "M3.5 12h17M13.5 5l7 7-7 7"
        case "go-previous":
            return "M20.5 12h-17M10.5 5l-7 7 7 7"
        case "go-down":
            return "M5.5 9l6.5 6.5L18.5 9"
        case "input-keyboard":
            // Fallback when no language code is available.
            return "M21.3 12a9.3 9.3 0 1 1-18.6 0 9.3 9.3 0 1 1 18.6 0Z" +
                "M12 2.7C6.5 7 6.5 17 12 21.3C17.5 17 17.5 7 12 2.7ZM3 12h18"
        case "input-keyboard-virtual-show":
        case "input-keyboard-virtual-hide":
            return "M4.6 9h14.8q2.6 0 2.6 2.6v6.8q0 2.6-2.6 2.6H4.6Q2 21 2 18.4v-6.8Q2 9 4.6 9Z" +
                "M6 13h.12M10 13h.12M14 13h.12M18 13h.12M8 17h8" +
                (glyph.endsWith("show") ? "M8.5 5.3l3.5-3 3.5 3" : "M8.5 2.5l3.5 3 3.5-3")
        default:
            return ""
        }
    }

    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: Math.min(mark.side, mark.width, mark.height) / 24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: mark.ink
            strokeWidth: mark.weight
            joinStyle: ShapePath.RoundJoin
            capStyle: ShapePath.RoundCap
            fillColor: "transparent"
            PathSvg { path: mark.drawing }
        }
    }
}
