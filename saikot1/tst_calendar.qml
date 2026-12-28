pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import org.kde.kirigami as K
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.workspace.calendar as PC
import "../org.saiko.paneltype/contents/ui" as Panel
import "../org.saiko.calendar/contents/ui/Calendar" as UI
import "../org.saiko.calendar/contents/ui/Calendar/Dates.js" as Dates

Item {
    id: screen
    width: 490
    height: 408

    PC.Calendar {
        id: dates
        days: 7
        weeks: 6
        today: Dates.date(2026, 11, 27)
        firstDayOfWeek: 1
    }
    UI.CalendarPane {
        id: pane
        anchors.fill: parent
        backend: dates
    }
    Item {
        id: clock
        property Item fullRepresentationItem: null
        property Item compactRepresentationItem: Item {}
    }
    PlasmaCore.AppletPopup {
        id: popup
        visualParent: clock.compactRepresentationItem
        mainItem: Item {
            id: original
            implicitWidth: 430
            implicitHeight: 395
            readonly property alias monthView: month
            PC.MonthView {
                id: month
                anchors.fill: parent
                today: dates.today
                eventPluginsManager: PC.EventPluginsManager { enabledPlugins: [] }
            }
        }
    }
    Panel.PanelCalendar {
        id: bridge
        applet: clock
        enabled: true
        accent: "#fc8490"
    }
    TestCase {
        name: "SaikoT1Calendar"
        when: windowShown
        function init() {
            pane.reset()
            wait(10)
        }
        function test_clock() {
            verify(!bridge.ready)
            clock.fullRepresentationItem = original
            tryCompare(bridge, "ready", true)
            compare(month.visible, false)
            compare(bridge.presentation.item.backend.daysModel, month.daysModel)
            bridge.presentation.item.choose(Dates.date(2024,1,29), "Праздник")
            compare(month.currentDate.getDate(), 29)
            compare(month.selectedYear, 2024)
            compare(month.currentDateAuxilliaryText, "Праздник")
            bridge.presentation.item.browse(12)
            compare(month.selectedYear, 2025)
            compare(month.currentDate.getDate(), 28)
            bridge.enabled = false
            tryCompare(month, "visible", true)
            verify(!bridge.ready)
            bridge.enabled = true
            tryCompare(bridge, "ready", true)
            clock.fullRepresentationItem = null
            tryCompare(month, "visible", true)
        }
        function test_monthLanguage() {
            compare(pane.heading, Qt.locale().name.startsWith("ru_") ? "Декабрь" : "December")
        }
        function test_grid() {
            const next = findChild(pane, "date-2027-1-2")
            verify(!!next)
            mouseClick(next)
            compare(pane.month, 0)
            compare(pane.year, 2027)
            compare(pane.selected.getDate(), 2)
            compare(Dates.week(pane.selected), 53)
            keyClick(Qt.Key_Left)
            compare(pane.selected.getDate(), 1)
            keyClick(Qt.Key_Down)
            compare(pane.selected.getDate(), 8)
            keyClick(Qt.Key_Home)
            verify(Dates.same(pane.selected, dates.today))
            keyClick(Qt.Key_PageUp)
            compare(pane.month, 10)
            keyClick(Qt.Key_PageDown)
            compare(pane.month, 11)
        }
        function test_secondary_contrast() {
            mouseMove(screen, 1, 1)
            const next = findChild(pane, "date-2027-1-2")
            const numeral = next.contentItem.children.find(c => c.text === "2")
            function luminance(gray) {
                return Math.pow((gray / 255 + .055) / 1.055, 2.4)
            }
            try {
                for (const [ink, base] of [["#f3f3f3", 83], ["#202020", 188]]) {
                    pane.K.Theme.textColor = ink
                    const color = numeral.color
                    fuzzyCompare(color.a, pane.muted.a, 1 / 255)
                    fuzzyCompare(color.r, pane.ink.r, 1 / 255)
                    verify(color.a < 1)
                    const text = Math.round(base + (color.r * 255 - base) * color.a)
                    const ratio = (luminance(Math.max(base, text)) + .05)
                        / (luminance(Math.min(base, text)) + .05)
                    verify(ratio >= 4.5, "Adjacent date and week labels: " + ratio)
                }
            } finally {
                pane.K.Theme.textColor = undefined
            }
        }
        function test_navigation() {
            pane.overview()
            compare(pane.page, 1)
            pane.overview()
            compare(pane.page, 2)
            pane.pick(2024-pane.firstYear)
            compare(pane.page, 1)
            pane.pick(1)
            compare(pane.month, 1)
            compare(pane.year, 2024)
            const leap = findChild(pane, "date-2024-2-29")
            verify(!!leap)
            mouseClick(leap)
            compare(pane.selected.getDate(), 29)
            mouseWheel(pane, 50, 90, 0, -120)
            tryCompare(pane, "month", 2)
            compare(pane.selected.getDate(), 29)
        }
        function test_rollover() {
            dates.today = Dates.date(2027, 0, 1)
            compare(pane.year, 2027)
            compare(pane.month, 0)
            compare(pane.selected.getDate(), 1)
            pane.choose(Dates.date(2026, 8, 3), "")
            dates.today = Dates.date(2026, 11, 27)
            compare(pane.month, 8)
            compare(pane.selected.getDate(), 3)
        }
        function test_week() {
            compare(Dates.week(Dates.date(2021,0,1)), 53)
            compare(Dates.week(Dates.date(2021,0,4)), 1)
            compare(Dates.week(Dates.date(2024,11,30)), 1)
            compare(Dates.inMonth(31, 2023, 1).getDate(), 28)
            compare(Dates.date(42,0,1).getFullYear(), 42)
        }
    }
}
