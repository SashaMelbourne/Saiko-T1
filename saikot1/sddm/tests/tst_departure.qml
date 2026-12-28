// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtTest
import "../theme" as Login

TestCase {
    name: "SaikoT1LoginDeparture"
    Login.LoginDeparture { id: exitMotion; motion: 100; viewportHeight: 900 }

    function init() {
        exitMotion.leaving = false
        exitMotion.motion = 100
        compare(exitMotion.progress, 0)
    }

    function test_movement() {
        exitMotion.leaving = true
        verify(exitMotion.timeline.running)
        tryVerify(() => exitMotion.progress > 0 && exitMotion.progress < .7)
        verify(exitMotion.clockY < 0 && exitMotion.formY > 0)
        compare(exitMotion.formAlpha, exitMotion.clockAlpha)
        verify(exitMotion.clockAlpha < exitMotion.shadeAlpha)
        tryCompare(exitMotion, "progress", 1)
        compare(exitMotion.clockAlpha + exitMotion.formAlpha + exitMotion.shadeAlpha, 0)
    }

    function test_one_departure() {
        for (let frame = 0; frame <= 60; ++frame) {
            exitMotion.progress = frame / 60
            compare(exitMotion.clockAlpha, exitMotion.formAlpha)
            compare(exitMotion.pendingAlpha * exitMotion.formAlpha, 0)
            if (frame >= 30) compare(exitMotion.clockAlpha, 0)
        }
        compare(exitMotion.pendingAlpha, 1)
        exitMotion.progress = 0
    }

    function test_reset() {
        exitMotion.leaving = true
        tryVerify(() => exitMotion.progress > 0)
        exitMotion.leaving = false
        verify(!exitMotion.timeline.running)
        compare(exitMotion.clockAlpha, 1)
        compare(exitMotion.formAlpha, 1)
        compare(exitMotion.formY, 0)
    }

    function test_reduced_motion() {
        exitMotion.motion = 0
        exitMotion.leaving = true
        verify(!exitMotion.timeline.running)
        compare(exitMotion.progress, 1)
    }
}
