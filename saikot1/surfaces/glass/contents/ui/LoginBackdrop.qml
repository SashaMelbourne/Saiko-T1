// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick

// Shared by the greeter and KSplash. No account data, login objects or
// screen captures cross the session boundary. Only the local still
// and numeric material settings are needed for the same composition.
Item {
    id: scene
    required property bool active
    required property bool clockEnabled
    required property string photoUrl
    required property url profileUrl
    property bool continuing: false
    property int stage: 0
    property int speed: optics.setting("motion", 100)
    property bool light: !!optics.setting("light", 0)
    property real exitOffset: 0
    property real exitAlpha: 1
    property real exitShade: 1
    readonly property bool moving: wall.animate && speed > 0
    // "joinClock" is the original name of the SP02 compatibility bit.
    // KSplash and the desktop continue the remaining zoom together.
    readonly property bool handoff: (continuing || optics.setting("joinClock", 0) === 1) && moving
    property real pendingAlpha: 0
    GlassProfile {
        id: optics
        location: scene.profileUrl
        category: scene.continuing ? "Clock" : "Material"
    }
    readonly property alias optical: optics.optical
    readonly property alias density: optics.density
    readonly property alias depth: optics.depth
    readonly property alias bend: optics.bend
    readonly property alias frost: optics.frost
    readonly property alias saturation: optics.saturation
    readonly property alias reflections: optics.reflections
    readonly property alias glint: optics.glint
    readonly property Item wallpaperTexture: capture.item
    readonly property bool narrow: height < 680 || width < 600
    property date now: new Date()
    Timer { interval: 1000; repeat: true; running: !scene.continuing && scene.clockEnabled && scene.exitAlpha > 0; onTriggered: scene.now = new Date() }

    Item {
        id: backdrop
        anchors.fill: parent
        Glass {
            id: wall
            anchors.fill: parent
            light: scene.light
            lockScreen: true
            styledLock: true
            motion: scene.speed
            depthProgress: scene.continuing ? 0 : scene.handoff
                ? .84 + .16 * scene.exitShade : scene.exitShade
            photoUrl: scene.photoUrl
            immediatePhoto: scene.continuing
        }
        Rectangle {
            anchors.fill: parent
            opacity: scene.continuing ? 0 : scene.exitShade
            gradient: Gradient {
                GradientStop { position: 0; color: scene.light ? "#99000000" : "#63000000" }
                GradientStop { position: .25; color: scene.light ? "#8a000000" : "#37000000" }
                GradientStop { position: .40; color: scene.light ? "#78000000" : "#1c000000" }
                GradientStop { position: .50; color: scene.light ? "#73000000" : "#2a000000" }
                GradientStop { position: .59; color: scene.light ? "#76000000" : "#36000000" }
                GradientStop { position: 1; color: scene.light ? "#a9000000" : "#65000000" }
            }
        }
    }
    // A single backdrop texture for the visible controls. The form itself
    // and account data are siblings and never part of this source.
    Loader {
        id: capture
        anchors.fill: parent
        visible: false
        active: !scene.continuing && scene.optical && (scene.active || scene.clockEnabled)
            && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
        sourceComponent: ShaderEffectSource {
            sourceItem: backdrop
            // Freeze the idle clock backdrop once the wallpaper has loaded.
            live: scene.active || !wall.hasPhoto || scene.exitShade < 1
            onLiveChanged: if (!live) scheduleUpdate()
            smooth: true
            readonly property real ratio: Math.min(1, 1920 / Math.max(1,width), 1200 / Math.max(1,height))
            textureSize: Qt.size(Math.max(1,Math.round(width*ratio)), Math.max(1,Math.round(height*ratio)))
        }
    }
    Loader {
        id: timeDisplay
        active: !scene.continuing && scene.clockEnabled
        visible: !scene.active || !scene.narrow
        opacity: scene.exitAlpha
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.min(100, scene.height * .064) + scene.exitOffset
        sourceComponent: Column {
            spacing: -Math.round(digits.font.pixelSize * .115)
            ClockDate {
                anchors.horizontalCenter: parent.horizontalCenter
                day: scene.now
                screenHeight: scene.height
            }
            GlassClock {
                id: digits
                wallpaper: scene.wallpaperTexture
                surface: scene
                optical: scene.optical
                depth: scene.depth
                bend: scene.bend
                frost: scene.frost
                saturation: scene.saturation
                reflections: scene.reflections
                glint: scene.glint
                density: scene.density
                anchors.horizontalCenter: parent.horizontalCenter
                text: Qt.formatTime(scene.now, "hh:mm")
                color: "#fbffffff"
                digitSize: Math.min(165, scene.height * .152, scene.width * .185)
                font.weight: 610
                font.variableAxes: ({ "wght": 595 })
                font.features: ({ "tnum": 1 })
            }
        }
    }

    // Continue the spinner phase in KSplash without sharing a clock item,
    // a screenshot, or any of the user's data between the two processes.
    Item {
        id: pending
        width: 28
        height: width
        anchors.horizontalCenter: parent.horizontalCenter
        // KWin scales the entire splash surface, including this item. Undo
        // its camera move here so the spinner stays in the password row.
        property real camera: scene.continuing ? 1.21 : 1
        NumberAnimation on camera {
            running: scene.continuing && scene.handoff
            from: 1.21
            to: 1.11
            duration: Math.max(1, Math.round(4560 * scene.speed / 100))
            easing.type: Easing.OutQuad
        }
        scale: 1 / camera
        y: scene.height * (.5 + .18 * scale) - height / 2
        visible: scene.handoff && opacity > 0
        opacity: scene.continuing ? 1 : scene.pendingAlpha
        property int tick: Math.floor(Date.now() / 76) % 10
        Timer {
            running: pending.visible
            repeat: true
            interval: 38
            triggeredOnStart: true
            onTriggered: pending.tick = Math.floor(Date.now() / 76) % 10
        }
        Repeater {
            model: pending.visible ? 10 : 0
            delegate: Item {
                required property int index
                anchors.fill: parent
                rotation: index * 36
                opacity: .16 + .84 * (1 - ((pending.tick - index + 10) % 10) / 9)
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 3
                    height: 7.5
                    radius: width / 2
                    color: scene.light ? "#212123" : "#f8f8fa"
                    antialiasing: true
                }
            }
        }
    }
}
