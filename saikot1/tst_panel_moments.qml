pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Item {
    width: 480
    height: 36
    SaikoT1.PanelPreferences { id: prefs }
    SaikoT1.PanelMoments {
        id: pulse
        observe: false
        center: true
        settings: prefs.values
    }
    QtObject {
        id: containment
        property rect screenGeometry: Qt.rect(0,0,1000,600)
        property var availableScreenRegion: [Qt.rect(100,0,300,52),Qt.rect(600,0,300,52)]
        signal availableRelativeScreenRegionChanged(var region)
    }
    QtObject {
        id: windowStub
        property bool visible: true
        property int x: 400
        property int y: 8
        property int width: 200
        property int height: 36
    }
    TestCase {
        name: "PanelMoments"
        when: windowShown
        function init() {
            prefs.update('{"mode":"normal"}')
            pulse.room = 244
        }
        function cleanup() {
            prefs.update('{"smartCenter":false}')
        }
        function test_timer_and_replacement() {
            prefs.update('{"timerRemaining":5012}')
            compare(pulse.caption, "1:23:32")
            const timerWidth = pulse.wanted
            prefs.update('{"timerRemaining":3600}')
            compare(pulse.wanted, timerWidth)
            pulse.notice("Артист", "media-playback-start-symbolic", "")
            compare(pulse.caption, "Артист")
            pulse.notice("Буклет\nк  \u202Eвыставке.pdf", "download-symbolic", "")
            compare(pulse.caption, "Буклет к выставке.pdf")
            pulse.notice("\u202E \u2069", "download-symbolic", "")
            compare(pulse.caption, "Буклет к выставке.pdf")
            prefs.update('{"mode":"focus","timerRemaining":70}')
            compare(pulse.caption, "01:10")
            pulse.notice("Тихо", "", "")
            compare(pulse.caption, "01:10")
            prefs.update('{"mode":"cinema","timerRemaining":70}')
            compare(pulse.wanted, 0)
            prefs.update('{"fullscreenGame":true,"timerRemaining":70}')
            compare(pulse.wanted, 0)
        }
        function test_deadline() {
            prefs.update(JSON.stringify({timerEnd: Date.now()/1000 + .6, timerRemaining: 2}))
            compare(pulse.caption, "00:01")
            tryCompare(pulse, "slot", 0, 2500)
            tryCompare(pulse, "caption", "", 2500)
        }
        function test_hidden_countdown() {
            const deadline = Date.now()/1000 + 1
            prefs.update(JSON.stringify({timerEnd: deadline, mode: "focus"}))
            verify(pulse.watchDeadline)
            compare(pulse.caption, "00:01")
            prefs.update(JSON.stringify({timerEnd: deadline, mode: "cinema"}))
            verify(!pulse.watchDeadline)
            const paused = pulse.now
            wait(1150)
            compare(pulse.now, paused)
            prefs.update(JSON.stringify({timerEnd: deadline, mode: "normal"}))
            compare(pulse.caption, "")
            verify(pulse.now >= deadline)
            prefs.update(JSON.stringify({timerEnd: deadline + 60, fullscreenGame: true}))
            verify(!pulse.watchDeadline)
            prefs.update(JSON.stringify({timerEnd: deadline + 60}))
            verify(pulse.watchDeadline)
            pulse.notice("Загрузка", "download-symbolic", "")
            verify(!pulse.watchDeadline)
        }
        function test_compact_screen() {
            const screen = Qt.rect(0,0,800,600)
            const regions = [Qt.rect(240,0,60,52),Qt.rect(500,0,130,52),Qt.rect(0,52,800,548)]
            tryCompare(pulse, "slot", 0)
            compare(pulse.freeRoom(screen,26,300,200,regions),94)
            compare(pulse.freeRoom(Qt.rect(-800,240,800,600),26,300,200,
                [Qt.rect(-560,240,60,52),Qt.rect(-300,240,130,52)]),94)
            compare(pulse.freeRoom(screen,26,300,200,[regions[1]]),0)
            pulse.room = 100
            pulse.notice("Длинное имя — " + "текст ".repeat(100), "download-symbolic", "")
            compare(pulse.wanted, 100)
            pulse.room = 28
            compare(pulse.wanted, 0)
        }
        function test_neighbour_grows() {
            pulse.panel = containment
            pulse.view = windowStub
            pulse.notice("Новая композиция", "media-playback-start-symbolic", "")
            tryCompare(pulse, "slot", pulse.wanted)
            // Native Plasma::Containment emits this signal when the tray expands.
            const regions = containment.availableScreenRegion
            regions[1] = Qt.rect(600,0,10,52)
            containment.availableRelativeScreenRegionChanged(regions)
            tryVerify(() => pulse.room < 244, 700)
            regions[1] = Qt.rect(600,0,300,52)
            containment.availableRelativeScreenRegionChanged(regions)
            tryCompare(pulse, "room", 244, 700)
            pulse.view = null
            pulse.panel = null
        }
        function test_short_notice() {
            pulse.panel = null
            pulse.view = null
            const content = pulse.children.find(item => item.children.some(c => c instanceof Text))
            const label = content.children.find(c => c instanceof Text)
            for (const title of ["I", "Я", "Й", "Hi", "01", "XY", "Ty"]) {
                pulse.textPixels = title === "XY" || title === "Ty" ? 16 : 13
                pulse.notice(title, "media-playback-start-symbolic", "")
                tryCompare(pulse, "slot", pulse.wanted)
                compare(label.text, title)
                verify(label.visible, "Even a one-letter song title must be visible")
                verify(!label.truncated)
            }
            pulse.textPixels = 13
            pulse.room = 54
            pulse.notice("Длинная композиция", "media-playback-start-symbolic", "")
            tryCompare(pulse, "slot", pulse.wanted)
            verify(!label.visible, "Do not draw a lone ellipsis with no space left")
            compare(pulse.width, 32)
            const icon = label.parent.children.find(c => c.width === 20)
            fuzzyCompare(icon.x + icon.width / 2, pulse.width / 2, .5)
        }
        function test_rapid_replacement() {
            const content = pulse.children.find(item => item.children.some(c => c instanceof Text))
            const label = content.children.find(c => c instanceof Text)
            pulse.notice("Первый", "download-symbolic", "")
            const transitions = []
            function record() { transitions.push(pulse.caption) }
            pulse.captionChanged.connect(record)
            try {
                for (const title of ["I", "Я", "Й", "Hi"]) {
                    pulse.notice(title, "download-symbolic", "")
                    compare(label.text, title)
                }
                compare(transitions, ["I", "Я", "Й", "Hi"])
                wait(180)
                compare(label.text, "Hi")
            } finally {
                pulse.captionChanged.disconnect(record)
            }
            prefs.update('{"mode":"focus"}')
            prefs.update('{"mode":"normal"}')
            pulse.notice("Новый", "download-symbolic", "")
            compare(label.text, "Новый")
            wait(180)
            compare(label.text, "Новый")
            prefs.update('{"mode":"focus"}')
            tryCompare(label, "text", "")
        }
        function test_opt_out() {
            prefs.update('{"smartCenter":false,"privacy":false}')
            prefs.update("not json")
            pulse.notice("Трек", "", "")
            compare(pulse.caption, "")
            compare(pulse.wanted, 0)
            compare(pulse.monitor, false)
            pulse.tray = true
            compare(pulse.monitor, false)
            prefs.update('{"privacy":true}')
            compare(pulse.monitor, true)
            pulse.tray = false
        }
    }
}
