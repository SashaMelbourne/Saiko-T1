pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import QtTest
import org.kde.kirigami as Kirigami
import "../../org.saiko.trayicons/contents/ui" as Controls
import "../../org.saiko.player/contents/ui" as Music

TestCase {
    id: test
    name: "SaikoT1Controls"
    width: 460
    height: 640
    visible: true
    when: windowShown

    function expected(ru, en) {
        return Qt.locale().name.startsWith("ru_") ? ru : en
    }
    property var sent: []
    QtObject {
        id: radio
        property bool available: true
        property bool active: false
        property string detail: "Связь"
        function toggle() { active = !active }
    }
    ListModel {
        id: screens
        ListElement { displayName: "Display0"; label: "Monitor"; brightness: 250; maxBrightness: 500 }
        ListElement { displayName: "Display1"; label: "Monitor with a very long name"; brightness: 75; maxBrightness: 100 }
    }
    QtObject {
        id: sound
        property bool available: true
        property string title: "Speakers"
        property bool muted: false
        property int percent: 64
        function volume(value) { percent = value }
        function mute() { muted = !muted }
    }
    Controls.QuickSettings {
        id: center
        width: 444
        height: implicitHeight
        options: ({theme: "light", mode: "normal"})
        problem: ""
        busy: false
        opened: true
        fixtures: ({
            audio: sound, displays: screens, wifi: radio, bluetooth: radio,
            setBrightness: (name, value) => test.sent = [name, value]
        })
        onRequest: (method, args) => test.sent = [method, ...args]
        onDetails: (id, fallback) => test.sent = [id, fallback]
        onAllItems: test.sent = ["all"]
    }
    Item {
        id: player
        y: 565
        width: 180
        height: 32
        property bool canControl: true
        function changeVolume(delta, osd) { test.sent = [delta, osd] }
        Music.MediaWheel { id: wheel; player: player }
    }

    function locate(parent, predicate) {
        for (const child of parent.children) {
            if (!child.visible) continue
            if (predicate(child)) return child
            const match = locate(child, predicate)
            if (match) return match
        }
        return null
    }
    function findButton(label) {
        verify(waitForPolish(center.Window.window))
        const button = locate(center, child => (child.hint === label || child.text === label)
            && typeof child.click === "function")
        verify(!!button, "Missing " + label)
        verify(button.width > 0 && button.height > 0, "Invalid size for " + label)
        return button
    }
    function press(label) {
        mouseClick(findButton(label))
        verify(waitForPolish(center.Window.window))
    }
    function init() {
        sent = []
        center.opened = true
        center.options = {mode: "normal", theme: "light"}
        center.hasItems = true
        sound.available = true
        sound.muted = false
        radio.active = false
        center.reset()
        wheel.enabled = true
        player.canControl = true
        wheel.fraction = 0
        wait(20)
    }
    function test_icon_highlights() {
        for (const label of [test.expected("Настройки Saiko T1", "Saiko T1 Settings"), test.expected("Выключить звук", "Mute"), test.expected("Назад", "Back")]) {
            if (label === test.expected("Назад", "Back")) press(test.expected("Таймер", "Timer"))
            const button = findButton(label)
            mouseMove(button, button.width / 2, button.height / 2)
            tryCompare(button, "hovered", true)
            compare(button.background.width, 32)
            compare(button.background.height, 32)
            compare(button.background.radius, 10)
        }
    }
    function test_hover_contrast() {
        const dark = center.ink.hslLightness > .5
        const hover = dark ? .085 : .06
        function checkAlpha(button, alpha) {
            tryVerify(() => Math.abs(button.background.color.a - alpha) < .003, 1000, button.text)
        }
        function point(button) {
            mouseMove(button, button.width / 2, button.height / 2)
            tryCompare(button, "hovered", true)
        }
        for (const label of ["Wi-Fi", "Bluetooth", test.expected("Режим", "Mode"), test.expected("Тема", "Theme"), test.expected("Таймер", "Timer"), test.expected("15 мин", "15 min")]) {
            if (label === test.expected("15 мин", "15 min")) press(test.expected("Таймер", "Timer"))
            const button = findButton(label)
            mouseMove(test, 454, 520)
            tryCompare(button, "hovered", false)
            const base = label === test.expected("15 мин", "15 min") ? .025 : label === test.expected("Таймер", "Timer") ? 0 : .04
            checkAlpha(button, base)
            point(button)
            checkAlpha(button, base + (1 - base) * hover)
        }
        press(test.expected("Назад", "Back"))
        point(findButton(test.expected("Включить Wi-Fi", "Turn on Wi-Fi")))
        checkAlpha(findButton("Wi-Fi"), .04)
        press(test.expected("Режим", "Mode"))
        const normal = findButton(test.expected("Обычный", "Normal"))
        const focus = findButton(test.expected("Фокус", "Focus"))
        point(focus)
        checkAlpha(focus, hover)
        checkAlpha(normal, dark ? .135 : .11)
        point(normal)
        checkAlpha(normal, dark ? .175 : .145)
        checkAlpha(focus, 0)
    }
    function test_tile_contrast_data() {
        return [{tag: "dark", ink: "#f3f3f3", base: 83, hover: .085, pressed: .21},
                {tag: "light", ink: "#202020", base: 188, hover: .06, pressed: .17}]
    }
    function test_tile_contrast(data) {
        const tile = findButton("Bluetooth")
        const detail = locate(tile, c => c.text === tile.detail)
        const toggle = findButton(test.expected("Включить Bluetooth", "Turn on Bluetooth"))
        function luminance(gray) {
            return Math.pow((gray / 255 + .055) / 1.055, 2.4)
        }
        function check(strength) {
            const alpha = .04 + .96 * strength
            tryVerify(() => Math.abs(tile.background.color.a - alpha) < .003)
            const wash = tile.background.color
            const base = Math.round(data.base + (wash.r * 255 - data.base) * wash.a)
            for (const ink of [center.ink, detail.color]) {
                const text = Math.round(base + (ink.r * 255 - base) * ink.a)
                const ratio = (luminance(Math.max(base, text)) + .05)
                    / (luminance(Math.min(base, text)) + .05)
                verify(ratio >= 4.5, "Tile contrast at " + strength + ": " + ratio)
            }
        }
        try {
            center.Kirigami.Theme.textColor = data.ink
            mouseMove(test, 454, 520)
            check(0)
            compare(toggle.background.wash.r, data.tag === "dark" ? 1 : 0)
            const x = tile.width * .65
            const y = tile.height / 2
            mouseMove(tile, x, y)
            check(data.hover)
            mousePress(tile, x, y)
            check(data.pressed)
        } finally {
            if (tile.pressed) mouseRelease(test, 454, 520)
            center.Kirigami.Theme.textColor = undefined
        }
    }
    function test_commands() {
        press(test.expected("Включить тёмную тему", "Switch to the dark theme"))
        compare(sent, ["Theme", "dark"])
        center.options = {theme: "dark"}
        press(test.expected("Включить светлую тему", "Switch to the light theme"))
        compare(sent, ["Theme", "light"])
        press(test.expected("Настройки Saiko T1", "Saiko T1 Settings"))
        compare(sent, ["OpenSettings"])
        press(test.expected("Диски", "Disks"))
        compare(sent, ["org.kde.plasma.devicenotifier", "kcm_device_automounter"])
        press(test.expected("Режим", "Mode"))
        compare(center.page, "modes")
        press(test.expected("Игровой", "Gaming"))
        compare(sent, ["Mode", "game"])
        compare(center.page, "")
        press(test.expected("Режим", "Mode"))
        press(test.expected("Фокус", "Focus"))
        compare(sent, ["Mode", "focus"])
        press(test.expected("Режим", "Mode"))
        press(test.expected("Назад", "Back"))
        compare(center.page, "")
        press("Wi-Fi")
        compare(sent, ["org.kde.plasma.networkmanagement", "kcm_networkmanagement"])
        press("Bluetooth")
        compare(sent, ["org.kde.plasma.bluetooth", "kcm_bluetooth"])
        press(test.expected("Буфер", "Clipboard"))
        compare(sent, ["org.kde.plasma.clipboard", ""])
        press(test.expected("Все значки", "All icons"))
        compare(sent, ["all"])
    }
    function tipOf(control) {
        const tip = Array.from(control.data).find(item => item instanceof Controls.CenterTip)
        verify(!!tip, "Missing control center tooltip")
        return tip
    }
    function test_contextual_tips() {
        for (const [label, name] of [[test.expected("Буфер", "Clipboard"), test.expected("Буфер обмена", "Clipboard")], [test.expected("Диски", "Disks"), test.expected("Диски и устройства", "Disks and devices")]]) {
            const button = locate(center, child => child.stacked && child.text === label)
            compare(button.Accessible.name, name)
            compare(tipOf(button).text, "")
        }
        const settings = locate(center, child => child.hint === test.expected("Настройки Saiko T1", "Saiko T1 Settings"))
        const tip = tipOf(settings)
        compare(tip.text, settings.hint)
        verify(tip.contentItem instanceof Controls.CompactTip)
        compare(tip.contentItem.heading, settings.hint)
        const soundButton = locate(center, child => child.text === test.expected("Звук", "Sound") && !!child.contentItem)
        verify(tipOf(soundButton).text.includes(sound.title))
        const first = locate(center, child => child.title === "Monitor")
        const label = locate(first, child => child.text === first.caption)
        compare(tipOf(label).text, "")
        const fullName = "Acme Electric Company Model A"
        try {
            screens.setProperty(0, "label", fullName)
            tryCompare(tipOf(label), "text", test.expected("Яркость · ", "Brightness · ") + fullName)
        } finally {
            screens.setProperty(0, "label", "Monitor")
        }
    }
    Component {
        id: audioRow
        Controls.CenterButton { leading: true; text: "Длинное название устройства вывода" }
    }
    function test_elided_device_tip() {
        const button = createTemporaryObject(audioRow, test)
        button.width = test.width
        tryCompare(tipOf(button), "text", "")
        button.width = 112
        tryCompare(tipOf(button), "text", button.text)
        button.width = test.width
        tryCompare(tipOf(button), "text", "")
    }
    function test_radio_detail_tip() {
        const tile = findButton("Bluetooth")
        const toggle = findButton(test.expected("Включить Bluetooth", "Turn on Bluetooth"))
        const tip = tipOf(tile)
        const original = radio.detail
        try {
            mouseMove(tile, tile.width * .65, tile.height / 2)
            compare(tip.text, "")
            radio.detail = "Длинное имя устройства Bluetooth"
            tryCompare(tip, "text", radio.detail)
            compare(tile.Accessible.name, tile.text + " · " + radio.detail)
            mouseMove(toggle, toggle.width / 2, toggle.height / 2)
            tryCompare(toggle, "hovered", true)
            tryCompare(tip, "text", "")
            compare(tipOf(toggle).text, toggle.hint)
            mouseMove(tile, tile.width * .65, tile.height / 2)
            tryCompare(tip, "text", radio.detail)
            radio.detail = original
            tryCompare(tip, "text", "")
        } finally {
            radio.detail = original
            mouseMove(test, 454, 520)
        }
    }
    function test_fallbacks() {
        sound.available = false
        center.hasItems = false
        wait(20)
        press(test.expected("Звук", "Sound"))
        compare(sent, ["org.kde.plasma.volume", "kcm_pulseaudio"])
        verify(!locate(center, child => child.text === test.expected("Все значки", "All icons")))
    }
    function test_pending_mode() {
        center.options = {theme: "light", mode: "normal", gameRequest: "on-42"}
        press(test.expected("Режим", "Mode"))
        press(test.expected("Игровой", "Gaming"))
        compare(sent, [])
        compare(center.page, "modes")
        center.options = {theme: "light", mode: "game", gameRequest: ""}
        press(test.expected("Игровой", "Gaming"))
        compare(sent, [])
        press(test.expected("Режим", "Mode"))
        press(test.expected("Обычный", "Normal"))
        compare(sent, ["Mode", "normal"])
    }
    function test_timer() {
        for (const preset of [5, 15, 25]) {
            press(test.expected("Таймер", "Timer"))
            compare(center.page, "timer")
            press(preset + test.expected(" мин", " min"))
            compare(sent, ["Timer", String(preset * 60)])
            compare(center.page, "")
        }
        center.options = {timerEnd: Math.floor(Date.now() / 1000) + 600}
        center.page = "timer"
        wait(20)
        press(test.expected("Отменить таймер · ", "Cancel timer · ") + center.remaining)
        compare(sent, ["Timer", "0"])
    }
    function test_hidden_center() {
        verify(center.devicesNeeded)
        center.opened = false
        verify(center.devicesNeeded)
        center.opened = true
        verify(center.devicesNeeded)
        center.opened = false
        tryCompare(center, "devicesNeeded", false, 2500)
        // Simulate an interrupted service that left an expired deadline.
        center.options = {timerEnd: Math.floor(Date.now() / 1000) - 1}
        center.opened = true
        verify(center.devicesNeeded)
        verify(!center.timerOn)
        tryCompare(center, "secondsLeft", 0)
    }
    function test_display_rows_and_scrollbar() {
        const scroll = locate(center, child => child instanceof Flickable)
        const bar = scroll.QQC.ScrollBar.vertical
        const footer = locate(center, child => child.text === test.expected("Все значки", "All icons"))
        const first = locate(center, child => child.title === "Monitor")
        verify(!!bar && !!footer && !!first)
        const fullHeight = center.implicitHeight
        const fullWidth = first.width
        const second = {displayName: "Display1", label: "Monitor with a very long name",
                        brightness: 75, maxBrightness: 100}
        try {
            screens.remove(1)
            tryVerify(() => center.height < fullHeight)
            compare(first.caption, test.expected("Яркость", "Brightness"))
            const shortHeight = center.height
            screens.append(second)
            tryCompare(center, "height", fullHeight)
            compare(first.caption, "Monitor")
            tryCompare(bar, "visible", false)
            verify(footer.mapToItem(center, 0, footer.height).y <= center.height)

            // Simulate a screen that cannot accommodate the extra row.
            center.height = shortHeight
            tryCompare(bar, "visible", true)
            tryVerify(() => first.mapToItem(scroll, first.width, 0).x <= bar.x)
            scroll.contentY = scroll.contentHeight - scroll.height
            verify(footer.mapToItem(center, 0, footer.height).y <= center.height)
        } finally {
            if (screens.count < 2) screens.append(second)
            center.height = Qt.binding(() => center.implicitHeight)
            center.reset()
        }
        tryCompare(bar, "visible", false)
        tryCompare(first, "width", fullWidth)
    }
    function test_scroll_keyboard_focus() {
        const first = findButton(test.expected("Настройки Saiko T1", "Saiko T1 Settings"))
        const last = findButton(test.expected("Таймер", "Timer"))
        function walk(target, reverse) {
            for (let i = 0; i < 24; ++i) {
                keyClick(reverse ? Qt.Key_Backtab : Qt.Key_Tab)
                const item = center.Window.window.activeFocusItem
                verify(center.activeFocus && item.visualFocus)
                tryVerify(() => {
                    const y = item.mapToItem(center, 0, 0).y
                    return y >= 0 && y + item.height <= center.height
                }, 1000, "Clipped control: " + item.Accessible.name)
                if (item === target) return
            }
            fail("Cannot reach " + target.Accessible.name)
        }
        try {
            center.height = 218
            verify(waitForPolish(center.Window.window))
            center.focusFirst()
            compare(center.Window.window.activeFocusItem, first)
            walk(last, false)
            walk(first, true)
        } finally {
            center.height = Qt.binding(() => center.implicitHeight)
            center.reset()
        }
    }
    function test_display_names() {
        const first = locate(center, child => child.title === "Monitor")
        const second = locate(center, child => child.title === "Monitor with a very long name")
        try {
            screens.setProperty(0, "label", "Acme Electric Co., Ltd. Model A")
            screens.setProperty(1, "label", "Example Electric Company Model B")
            tryCompare(first, "caption", "Acme")
            tryCompare(second, "caption", "Example")
            screens.setProperty(1, "label", "Acme Electric Company Model B")
            tryCompare(first, "caption", "Model A")
            tryCompare(second, "caption", "Model B")
        } finally {
            screens.setProperty(0, "label", "Monitor")
            screens.setProperty(1, "label", "Monitor with a very long name")
        }
    }
    function test_sound_padding() {
        const button = locate(center, child => child.text === test.expected("Звук", "Sound") && !!child.contentItem)
        const soundLabel = locate(button.contentItem, child => child.text === test.expected("Звук", "Sound"))
        const monitorLabel = locate(center, child => child.text === "Monitor")
        const inset = soundLabel.mapToItem(button, 0, 0).x
        verify(inset >= 8)
        verify(button.rightPadding >= 18)
        fuzzyCompare(soundLabel.mapToItem(center, 0, 0).x, monitorLabel.mapToItem(center, 0, 0).x, 1)
        press(test.expected("Звук", "Sound"))
        compare(center.page, "outputs")
        press(test.expected("Назад", "Back"))
        compare(center.page, "")
    }
    function test_sliders() {
        for (const [label, expected] of [["Monitor", ["Display0", 200]], ["Monitor with a very long name", ["Display1", 40]]]) {
            const row = locate(center, child => child.title === label)
            verify(!!row)
            row.changed(40)
            compare(sent, expected)
        }
        press(test.expected("Выключить звук", "Mute"))
        verify(sound.muted)
        press(test.expected("Включить звук", "Unmute"))
        verify(!sound.muted)
        press(test.expected("Включить Wi-Fi", "Turn on Wi-Fi"))
        verify(radio.active)
        press(test.expected("Выключить Bluetooth", "Turn off Bluetooth"))
        verify(!radio.active)
    }
    function test_wheel() {
        mouseWheel(player, 10, 10, 0, 120)
        compare(sent, [.04, true])
        mouseWheel(player, 10, 10, 0, -120)
        compare(sent, [-.04, true])
        sent = []
        wheel.adjust(15, 0, false)
        compare(sent, [])
        wheel.adjust(15, 0, false)
        compare(sent, [.01, true])
        wheel.adjust(0, 40, true)
        compare(sent, [-.04, true])
        wheel.adjust(2400, 0, false)
        compare(sent, [.12, true])
        sent = []
        wheel.enabled = false
        mouseWheel(player, 10, 10, 0, 120)
        compare(sent, [])
        wheel.enabled = true
        player.canControl = false
        mouseWheel(player, 10, 10, 0, 120)
        compare(sent, [])
    }
}
