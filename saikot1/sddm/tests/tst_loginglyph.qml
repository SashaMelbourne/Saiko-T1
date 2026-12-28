// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtTest
import "../theme"

Rectangle {
    id: tile
    color: "black"
    width: 42
    height: 42
    LoginGlyph {
        id: mark
        anchors.centerIn: parent
        glyph: "system-suspend"
    }

    TestCase {
        name: "LoginGlyph"
        when: windowShown
        function test_icons_data() {
            return [
                "system-hibernate", "system-suspend", "system-reboot", "system-shutdown",
                "system-user-prompt", "system-user-list", "user-identity",
                "go-next", "go-previous", "go-down", "password-show-on", "password-show-off",
                "input-keyboard", "input-keyboard-virtual-show", "input-keyboard-virtual-hide"
            ].map(name => ({tag: name}))
        }
        function test_icons(data) {
            mark.glyph = data.tag
            mark.side = data.tag === "go-down" ? 16 : 22
            verify(mark.drawing.length > 0)
            waitForRendering(tile)
            const frame = grabImage(tile)
            let left = frame.width, right = 0, top = frame.height, bottom = 0
            for (let y = 0; y < frame.height; ++y) {
                for (let x = 0; x < frame.width; ++x) {
                    if (frame.red(x, y) < 70) continue
                    left = Math.min(left, x)
                    right = Math.max(right, x)
                    top = Math.min(top, y)
                    bottom = Math.max(bottom, y)
                }
            }
            verify(right - left > 6 && bottom - top > 2, "Empty icon")
            verify(Math.abs(left + right + 1 - frame.width) <= 3, "Horizontal offset")
            verify(Math.abs(top + bottom + 1 - frame.height) <= 3, "Vertical offset")
        }
    }
}
