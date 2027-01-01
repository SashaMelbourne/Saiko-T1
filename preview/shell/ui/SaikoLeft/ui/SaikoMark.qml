// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes as Shapes

// design/artwork/Saiko/mark.svg, centred viewBox 40 40 432 432.
// Keep the shape in scene coordinates through fractional DPR and hover zoom.
Item {
    id: mark
    required property color ink
    implicitWidth: 22
    implicitHeight: implicitWidth

    Shapes.Shape {
        anchors.centerIn: parent
        anchors.alignWhenCentered: false
        width: 512
        height: width
        scale: Math.min(mark.width, mark.height) / 432
        preferredRendererType: Shapes.Shape.CurveRenderer
        antialiasing: true

        Shapes.ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillColor: mark.ink
            PathSvg {
                path: "M 40 228 C 40 124 128 46 250 46 H 433 C 461 46 474 64 462 91 C 442 136 396 155 333 155 H 238 C 175 155 132 184 112 239 C 176 172 227 200 319 207 C 391 212 472 183 472 284 C 472 388 384 466 262 466 H 79 C 51 466 38 448 50 421 C 70 376 116 357 179 357 H 274 C 337 357 380 328 400 273 C 336 340 285 312 193 305 C 121 300 40 329 40 228 Z"
            }
        }
    }
}
