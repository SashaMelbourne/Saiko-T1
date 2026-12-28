// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtTest
import "../glass/contents/ui" as SaikoT1

Item {
    width: 640
    height: 360
    SaikoT1.Glass {
        id: backdrop
        anchors.fill: parent
        motion: 0
        styledLock: true
        photoUrl: Qt.resolvedUrl("../../kit/examples/GreenFeathers.webp").toString()
    }
    TestCase {
        name: "SaikoT1SplashMark"
        when: windowShown
        function sameBackdrop(reference) {
            const frame = grabImage(backdrop)
            if (frame.equals(reference)) return true
            // The software backend resamples the wallpaper at the edge of a
            // dirty rectangle. Allow 2/255 rounding only with that renderer.
            if (backdrop.GraphicsInfo.api !== GraphicsInfo.Software) return false
            if (frame.width !== reference.width || frame.height !== reference.height) return false
            for (let y = 0; y < frame.height; y += 3) {
                for (let x = 0; x < frame.width; x += 3) {
                    if (Math.abs(frame.red(x,y) - reference.red(x,y)) > 2
                        || Math.abs(frame.green(x,y) - reference.green(x,y)) > 2
                        || Math.abs(frame.blue(x,y) - reference.blue(x,y)) > 2) return false
                }
            }
            return true
        }
        function test_mark_data() {
            return [{tag: "dark", day: false}, {tag: "light", day: true}]
        }
        function test_mark(row) {
            backdrop.light = row.day
            backdrop.lockScreen = false
            backdrop.stage = 5
            tryCompare(backdrop, "hasPhoto", true)
            waitForRendering(backdrop)
            const wallpaper = grabImage(backdrop)
            backdrop.stage = 3
            tryVerify(() => !sameBackdrop(wallpaper), 3000, "KSplash must show the mark")
            backdrop.lockScreen = true
            for (const progress of [0, .35, 1, 0]) {
                backdrop.loginProgress = progress
                tryVerify(() => sameBackdrop(wallpaper), 3000, "Unexpected logo on login or lock")
            }
        }
    }
}
