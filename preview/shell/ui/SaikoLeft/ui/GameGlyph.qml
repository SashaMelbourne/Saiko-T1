// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

Item {
    id: item
    required property string glyph
    required property color ink
    property real size: 20
    width: size
    height: size
    readonly property var paths: ({
        fortnite: "M12 2L22 12L12 22L2 12Z M7 12H17M12 7V17",
        pad: "M8 5.5H16C19 5.5 20.1 8 21 12L22 16Q22.7 21 18.5 18.5L15 15.5H9L5.5 18.5Q1 21 2 16L3 12C3.9 8 5 5.5 8 5.5Z M6 10.6H10M8 8.6V12.6M15 11.6h.1M17.5 9.3h.1",
        net: "M5 8V3h14v5h2v9H3V8ZM8 3v4m4-4v4m4-4v4M12 17v4M8 21h8",
        wifi: "M2 8q10-9 20 0M5 12q7-6 14 0M8 16q4-3 8 0M12 19h.1",
        up: "M5 15l7-7 7 7",
        down: "M5 9l7 7 7-7",
        back: "M10 5l-7 7 7 7M3 12h17",
        arrow: "M9 5l7 7-7 7",
        out: "M6 18L18 6M7 6h11v11",
        close: "M6 6L18 18M18 6L6 18",
        alert: "M10 4q2-3 4 0l8 14q1 2-2 2H4q-3 0-2-2ZM12 9v4m0 3v.2",
        wait: "M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0M12 6v6l4 2",
        book: "M4 3h16v16H6a2 2 0 0 0-2 2Zm0 18q0 1 2 1h14M8 7h8M8 11h6",
        discord: "M5 4H19Q22 4 22 7V15Q22 18 19 18H14L8 22V18H5Q2 18 2 15V7Q2 4 5 4Z M7 11H17"
    })
    Shape {
        width: 24; height: 24
        transformOrigin: Item.TopLeft
        scale: item.size/24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillRule: ShapePath.WindingFill
            strokeWidth: 1.8
            strokeColor: item.ink
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: item.paths[item.glyph] ?? "" }
        }
    }
}
