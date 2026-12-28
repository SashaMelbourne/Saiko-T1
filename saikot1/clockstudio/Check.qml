// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// Loaded only with --check. Its Store is rooted inside the test output path.
Timer {
    id: test
    required property var studio
    required property string output
    property int step: 0
    property int attempts: 0
    interval: 450
    running: true
    function fail(msg) {
        console.error(msg)
        console.warn("FAIL",msg,step,attempts,studio.loaded,studio.failure,studio.visible,studio.width,studio.height)
        Qt.exit(5)
    }
    function capture(name) {
        studio.canvas.grabToImage(result => {
            if (!result.saveToFile(output + "/" + name + ".png")) return fail("image")
            ++step
            advance()
        })
    }
    function advance() {
        const s = studio
        switch (step) {
        case 1: s.compare = true; break
        case 2:
            s.compare = false
            s.change("relief",24)
            s.change("brightness",55)
            s.day = true; s.photoIndex = 1; s.locked = true
            break
        case 3: {
            s.save()
            const stored = s.storage.read(true)
            if (!stored.values || stored.values.relief !== 24 || stored.values.brightness !== 55 ||
                !stored.light || !stored.lock) return fail("save")
            s.preset(s.installed)
            s.restore(stored)
            if (s.values.relief !== 24) return fail("restore")
            s.zoom = 0
            break
        }
        case 4:
            s.photoIndex = s.photos.length - 1
            s.day = false; s.locked = false; s.zoom = 1
            s.preset(s.installed); s.change("refraction",90); s.change("glassDepth",80)
            break
        case 5: s.change("refraction",0); break
        case 6:
            s.width = s.minimumWidth; s.height = s.minimumHeight
            s.zoom = 3; s.sample = 1
            break
        default:
            if (s.storage.read(true).values.relief !== 24) return fail("draft changed selection")
            console.log("PASS clock studio")
            Qt.exit(0)
            return
        }
        restart()
    }
    onTriggered: {
        if (++attempts > 45 || studio.failure) return fail("render")
        if (step === 0 && attempts === 1) {
            studio.preset(studio.flat)
            studio.userImage = ""
            studio.day = studio.initialDay; studio.photoIndex = studio.initialPhoto
            studio.zoom = 2; studio.locked = false; studio.sample = 0
            restart()
            return
        }
        if (!studio.loaded) { restart(); return }
        capture(["flat","installed","light","fit","bend","straight","minimum"][step])
    }
}
