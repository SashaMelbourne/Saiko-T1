// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "Features.js" as Features

Item {
    id: lens
    required property Item wallpaper
    required property QtObject settings
    required property point origin
    property real radius: Math.min(width, height) / 2
    property real emphasis: 0

    Loader {
        id: refraction
        anchors.fill: parent
        active: Features.shaderReady && lens.settings.optical && !!lens.wallpaper
                && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
                && lens.visible && lens.opacity > 0 && width > 0 && height > 0
        sourceComponent: ShaderEffect {
            property var wallpaper: lens.wallpaper
            property real radius: lens.radius
            property real emphasis: lens.emphasis
            property real density: lens.settings.density
            property real depth: lens.settings.depth
            property real bend: lens.settings.bend
            property real frost: lens.settings.frost
            property real saturation: lens.settings.saturation
            property real reflections: lens.settings.reflections
            property real glint: lens.settings.glint ? 1 : 0
            property vector2d paneSize: Qt.vector2d(width, height)
            property vector2d origin: Qt.vector2d(lens.origin.x, lens.origin.y)
            property vector2d viewport: Qt.vector2d(Math.max(1, lens.wallpaper.width), Math.max(1, lens.wallpaper.height))
            vertexShader: Qt.resolvedUrl("glass.vert.qsb")
            fragmentShader: Qt.resolvedUrl("lens.frag.qsb")
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: !(refraction.item instanceof ShaderEffect) || (refraction.item as ShaderEffect).status === ShaderEffect.Error
        radius: lens.radius
        color: Qt.rgba(.15, .15, .15, .69 + .18 * lens.settings.density)
        border.color: Qt.alpha("white", .12)
    }
}
