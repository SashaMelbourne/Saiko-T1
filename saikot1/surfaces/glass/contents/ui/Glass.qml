// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import "Features.js" as Features

Rectangle {
    id: scene
    property string photoUrl
    property bool immediatePhoto: false
    property int motion: 100
    property real saturation: 1.2
    property bool lockScreen: false
    property bool styledLock: false
    // Scale only the photo, inside the texture sampled by the glass.
    // Never scale the login field, clock or controls with the wallpaper.
    property real depthProgress: 0
    readonly property real photoScale: lockScreen && animate
        ? 1 + .25 * Math.max(0, Math.min(1, depthProgress)) : 1
    clip: photoScale > 1
    property real loginProgress: 0
    property bool light: Kirigami.Theme.textColor.hslLightness < .5
    property int stage: 3
    property real phase: 0
    readonly property bool animate: motion > 0 && Kirigami.Units.longDuration > 0
    readonly property bool hasPhoto: photo.status === Image.Ready
    readonly property bool render: Features.shaderReady && hasPhoto
        && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
    readonly property int transition: animate ? Math.round(Math.min(360, Kirigami.Units.longDuration * motion / 100)) : 0
    color: light ? "#e9e9eb" : "#1d1d1e"
    Image {
        id: photo
        anchors.fill: parent
        source: scene.photoUrl.startsWith("file:///") && !scene.photoUrl.startsWith("file:////") ? scene.photoUrl : ""
        fillMode: Image.PreserveAspectCrop
        scale: scene.photoScale
        transformOrigin: Item.Center
        autoTransform: true
        cache: false
        asynchronous: !scene.immediatePhoto
    }
    // Preserve native login contrast without changing the source wallpaper.
    Rectangle {
        anchors.fill: parent
        visible: scene.lockScreen && !scene.styledLock
        gradient: Gradient {
            GradientStop { position: 0; color: scene.light ? "#7dffffff" : "#69000000" }
            GradientStop { position: .39; color: scene.light ? "#32ffffff" : "#24000000" }
            GradientStop { position: .78; color: scene.light ? "#1affffff" : "#14000000" }
            GradientStop { position: 1; color: scene.light ? "#38ffffff" : "#33000000" }
        }
    }
    // The native light greeter boosts intensity by 1.6 and saturation by
    // 1.5 during sign-in. Compress the wallpaper range as that fade begins.
    Rectangle {
        anchors.fill: parent
        visible: scene.lockScreen && !scene.styledLock && scene.light && opacity > 0
        opacity: .46 * scene.loginProgress
        color: "#575757"
    }
    // Only KSplash draws the brand mark. Login and lock screens never
    // instantiate the shader, the fallback SVG or the animation timer.
    Loader {
        id: mark
        active: !scene.lockScreen
        width: Math.min(500, Math.round(Math.min(scene.width, scene.height) * .435))
        height: width
        anchors.centerIn: parent
        opacity: scene.stage >= 5 ? 0 : 1
        Behavior on opacity {
            NumberAnimation { duration: scene.transition; easing.type: Easing.OutCubic }
        }
        sourceComponent: Item {
            Loader {
                id: crystal
                active: scene.render
                anchors.fill: parent
                sourceComponent: ShaderEffect {
                    property var backdrop: photo
                    property real phase: scene.phase
                    property real pixelWidth: 29 / Math.max(1, width * Screen.devicePixelRatio)
                    property real extent: width
                    property real saturation: scene.saturation
                    property real veil: 0
                    property vector2d viewport: Qt.vector2d(scene.width, scene.height)
                    property vector2d origin: Qt.vector2d(scene.width / 2, scene.height / 2)
                    property vector2d crop: {
                        const scale = Math.max(scene.width / Math.max(1, photo.sourceSize.width),
                                               scene.height / Math.max(1, photo.sourceSize.height))
                        return Qt.vector2d(photo.sourceSize.width * scale, photo.sourceSize.height * scale)
                    }
                    vertexShader: Qt.resolvedUrl("glass.vert.qsb")
                    fragmentShader: Qt.resolvedUrl("crystal.frag.qsb")
                }
            }
            Image {
                anchors.fill: parent
                visible: !crystal.item || crystal.item.status === ShaderEffect.Error
                source: visible ? Qt.resolvedUrl("Cachy.svg") : ""
                smooth: true
                mipmap: true
                sourceSize: Qt.size(1024, 1024)
            }
            Timer {
                interval: 40
                running: scene.animate && scene.render && mark.visible && mark.opacity > 0
                repeat: true
                onTriggered: scene.phase = (scene.phase + interval * .0006544984695 * 100
                    / Math.max(scene.motion, 50)) % (Math.PI * 2)
            }
        }
    }
}
