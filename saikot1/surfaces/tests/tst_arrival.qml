// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtTest
import "../glass/contents/ui" as SaikoT1

Item {
    width: 900
    height: 720
    SaikoT1.GlassProfile {
        id: lockProfile
        location: Qt.resolvedUrl("optics.ini")
        category: "Clock"
    }
    SaikoT1.GlassProfile {
        id: loginProfile
        location: Qt.resolvedUrl("optics.ini")
        category: "Material"
    }
    SaikoT1.LoginBackdrop {
        id: scene
        anchors.fill: parent
        active: true
        clockEnabled: true
        profileUrl: "file:///dev/null"
        photoUrl: Qt.resolvedUrl("../../kit/examples/GreenFeathers.webp").toString()
    }
    TestCase {
        name: "SaikoT1Arrival"
        when: windowShown
        function test_materialOnFirstFrame() {
            compare(lockProfile.saturation, 0)
            compare(loginProfile.saturation, 1.6)
            for (const [profile, expected] of [
                [lockProfile, [false, .7, .25, 0, .65, .1, false]],
                [loginProfile, [true, 0, .5, 1, 0, .9, true]]
            ]) {
                compare([profile.optical, profile.density, profile.depth, profile.bend,
                         profile.frost, profile.reflections, profile.glint], expected)
            }
        }
        function test_continuity() {
            const wall = scene.children[0].children[0]
            const clock = scene.children.find(obj => obj instanceof Loader && obj.visible)
            tryCompare(wall, "hasPhoto", true)
            verify(clock && clock.item)
            compare(wall.photoScale, scene.moving ? 1.25 : 1)
            const width = clock.width
            scene.exitShade = .5
            scene.exitAlpha = 0
            compare(clock.opacity, 0)
            compare(clock.width, width)
            compare(wall.photoScale, scene.moving ? 1.125 : 1)
            scene.exitShade = 0
            compare(wall.photoScale, 1)
            // Even the old splash template requests a clock. It must not
            // allocate one or reapply the sign-in crop on a slow desktop.
            scene.continuing = true
            scene.exitShade = 1
            scene.exitAlpha = 1
            for (const stage of [0, 1, 4, 5, 6]) {
                scene.stage = stage
                compare(clock.item, null)
                compare(wall.photoScale, 1)
            }
            scene.speed = 0
            scene.continuing = false
            compare(wall.photoScale, 1)
            verify(!scene.handoff)
        }
    }
}
