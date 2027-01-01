// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Shapes

Item {
    id: icon
    required property string glyph
    required property color ink
    property real chargeFraction: 0
    width: 18
    height: width
    // Keep the receiver silhouette fixed. Add waves only for a confirmed link.
    readonly property string donglePath: "M5.5 14h13v5q0 2-2 2h-9q-2 0-2-2ZM8 14V4h8v10M10.5 7.5v1M13.5 7.5v1"
    readonly property string wavePath: "M5 6q-1.6 2.4 0 4.8M19 6q1.6 2.4 0 4.8M2.8 4q-3 4.4 0 8.8M21.2 4q3 4.4 0 8.8"
    readonly property var paths: ({
        // Bluetooth from Saiko outline.mjs. USB and receiver share its grid.
        bolt: "M14 2 5 14h6l-1 8 9-12h-6Z",
        usb: "M12 18V3M9 6l3-3 3 3M12 13l6-3V8M16.8 5h2.5v3h-2.5ZM12 16l-6-3v-2M6 8a1.4 1.4 0 1 1-.01 0M12 18a1.75 1.75 0 1 1-.01 0",
        bluetooth: "M5 6l13.5 11L11 22V2l7.5 5L5 18",
        receiver: icon.donglePath,
        radio: icon.donglePath + icon.wavePath,
        unknown: "M21.5 12a9.5 9.5 0 1 1-19 0a9.5 9.5 0 1 1 19 0M8 12h8",
        battery: "M4.5 6h12q2.5 0 2.5 2.5v7q0 2.5-2.5 2.5h-12Q2 18 2 15.5v-7Q2 6 4.5 6ZM22.5 10v4",
        back: "M14.5 5l-7 7 7 7",
        next: "M9 5l7 7-7 7",
        gear: "M10.2 2h3.6l.6 2.3 1.5.7 2.1-1.2 2.2 2.3-1.1 2.2.6 1.5 2.3.6v3.2l-2.3.6-.6 1.5 1.1 2.2-2.2 2.3-2.1-1.2-1.5.7-.6 2.3h-3.6l-.6-2.3-1.5-.7L6 20.2l-2.2-2.3 1.1-2.2-.6-1.5-2.3-.6v-3.2l2.3-.6.6-1.5-1.1-2.2L6 3.8 8.1 5l1.5-.7Z M15.4 12a3.4 3.4 0 1 1-6.8 0 3.4 3.4 0 1 1 6.8 0",
        mouse: "M12 2.25C7.2 2.25 5.5 5.6 5.5 10.1v4.7c0 4.2 2.8 7 6.5 7s6.5-2.8 6.5-7v-4.7C18.5 5.6 16.8 2.25 12 2.25ZM12 6.2v2.9",
        generic: "M8 5.5H16C19 5.5 20.1 8 21 12L22 16Q22.7 21 18.5 18.5L15 15.5H9L5.5 18.5Q1 21 2 16L3 12C3.9 8 5 5.5 8 5.5Z M6 10.6H10M8 8.6V12.6M15 11.6h.1M17.5 9.3h.1"
    })
    Shape {
        width: 24; height: 24
        scale: icon.width / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: 1.8
            strokeColor: icon.ink
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: icon.paths[icon.glyph] ?? "" }
        }
        // Share the outline transform. Inset from the stroke centre by 0.9 + 1.8
        // on all four sides. The terminal is outside the 17 × 12 cell.
        ShapePath {
            strokeColor: "transparent"
            strokeWidth: -1
            fillColor: icon.ink
            PathSvg {
                path: icon.glyph === "battery" && icon.chargeFraction > 0
                    ? "M4.7 8.7h" + (11.6 * Math.min(1, icon.chargeFraction)) + "V15.3H4.7Z" : ""
            }
        }
    }
}
