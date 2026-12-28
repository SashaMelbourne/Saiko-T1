// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// This component contains no login content. Only the wallpaper texture is sampled.
Item {
    id: lens
    required property Item surface
    property real radius: Math.min(width, height) / 2
    property bool focused: false
    property real emphasis: 0
    readonly property real density: surface.density
    readonly property real depth: surface.optical ? surface.depth : 0
    readonly property real reflectivity: surface.optical ? surface.reflections : 0
    readonly property real glint: surface.optical && surface.glint ? 1 : 0
    readonly property real shine: reflectivity * (.36 + .64 * glint)
    readonly property real opaque: .69 + .18 * density
    readonly property real tint: .145 + .068 * emphasis
    Behavior on emphasis { NumberAnimation { duration: lens.surface.fade; easing.type: Easing.OutCubic } }

    Loader {
        id: refraction
        anchors.fill: parent
        active: !!lens.surface.wallpaperTexture && lens.visible && lens.opacity > 0 && width > 0 && height > 0
        sourceComponent: ShaderEffect {
            property var wallpaper: lens.surface.wallpaperTexture
            // The profile sits in a scaled ListView with a bottom pivot.
            // mapToItem handles both this and the separate login surface.
            readonly property rect bounds: {
                for (let item = lens; item; item = item.parent) {
                    // Track layout changes as mapToItem itself has no notifier.
                    if (!isFinite(item.x + item.y + item.width + item.height + item.scale + item.transformOrigin))
                        return Qt.rect(0, 0, width, height)
                }
                return lens.mapToItem(lens.surface, Qt.rect(0, 0, width, height))
            }
            property real radius: lens.radius * bounds.width / Math.max(1, width)
            property real emphasis: lens.emphasis
            property real density: lens.density
            property real depth: lens.depth
            property real bend: lens.surface.bend
            property real frost: lens.surface.frost
            property real saturation: lens.surface.saturation
            property real reflections: lens.reflectivity
            property real glint: lens.glint
            property vector2d paneSize: Qt.vector2d(bounds.width, bounds.height)
            property vector2d viewport: Qt.vector2d(Math.max(1, lens.surface.width), Math.max(1, lens.surface.height))
            property vector2d origin: Qt.vector2d(bounds.x, bounds.y)
            vertexShader: Qt.resolvedUrl("glass.vert.qsb")
            fragmentShader: Qt.resolvedUrl("form.frag.qsb")
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: !refraction.item || refraction.item.status === ShaderEffect.Error
        radius: lens.radius
        gradient: Gradient {
            GradientStop {
                position: 0
                readonly property real t: lens.tint + .065 * lens.shine
                color: Qt.rgba(t, t, t, lens.opaque)
            }
            GradientStop {
                position: .67
                color: Qt.rgba(lens.tint, lens.tint, lens.tint, lens.opaque)
            }
            GradientStop {
                position: 1
                readonly property real t: lens.tint + .036 * lens.depth * lens.reflectivity
                color: Qt.rgba(t, t, t, lens.opaque)
            }
        }
        border.color: Qt.rgba(1, 1, 1, .12 + .22 * lens.shine)
    }

    // Keep the optical edge identical during keyboard navigation.
    Rectangle {
        anchors.fill: parent
        radius: lens.radius
        color: "white"
        opacity: lens.focused ? .085 : 0
        Behavior on opacity { NumberAnimation { duration: lens.surface.fade; easing.type: Easing.OutCubic } }
    }
}
