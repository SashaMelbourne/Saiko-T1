pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import org.kde.ksvg as KSvg
import org.kde.plasma.components as Plasma
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Item {
    id: view
    width: 140
    height: 48
    property alias taskList: list
    property bool dragSource: false
    property bool starting: false
    property bool grouped: true
    property string appId: "org.kde.dolphin"
    readonly property TestTasks tasksModel: TestTasks {}
    component TestTasks: QtObject {
        property var activeTask: ({row: 2, parent: {row: 4}})
        property int changes: 0
        function makeModelIndex(group: int, child: int): var {
            return {valid: true, row: child, parent: {row: group}}
        }
        function requestActivate(item: var) {
            activeTask = item
            changes++
        }
    }
    Item {
        id: list
        anchors.fill: parent
        Item {
            id: row
            width: 48
            height: 48
            readonly property int index: 4
            readonly property var model: ({AppId: view.appId, IsStartup: view.starting,
                IsGroupParent: view.grouped, ChildCount: view.grouped ? 3 : 0})
            property bool inPopup: false
            property bool highlighted: false
            KSvg.FrameSvgItem {
                id: frame
                property string basePrefix: "focus"
                prefix: basePrefix
                anchors.fill: parent
                imagePath: Qt.resolvedUrl("../saiko-t1-dock/widgets/tasks.svg").toString()
            }
            Loader {
                id: box
                width: Math.min(48, row.width)
                height: row.height
                anchors.horizontalCenter: parent.horizontalCenter
                function adjustMargin(): int { return 0 }
                Kirigami.Icon {
                    id: icon
                    anchors.fill: parent
                    source: view.appId === "org.kde.plasmashell" ? "plasma-symbolic" : view.appId
                }
                Loader {
                    id: spinner
                    anchors.fill: parent
                    active: row.model.IsStartup
                    sourceComponent: Plasma.BusyIndicator {}
                }
            }
            MouseArea {
                id: click
                anchors.fill: parent
                property int clicks: 0
                onClicked: clicks++
            }
        }
    }
    SaikoT1.DockStartup { id: style; dock: view }
    SaikoT1.DockPreviews { id: previews; dock: view; launcher: null }
    Component {
        id: extra
        Item {
            property bool inPopup: false
            property bool highlighted: false
            property var model: ({IsStartup: false, IsGroupParent: false})
        }
    }
    TestCase {
        name: "DockActions"
        when: windowShown
        function init() {
            view.appId = "org.kde.dolphin"
            row.width = 48
            frame.basePrefix = "focus"
            row.inPopup = false
            row.highlighted = false
            view.starting = false
            view.grouped = true
            view.dragSource = false
            view.tasksModel.activeTask = {row: 2, parent: {row: 4}}
            view.tasksModel.changes = 0
            style.settings = ({})
            style.editing = false
        }
        function test_task_change_preserves_hover() {
            tryCompare(style.launchers, "count", 1)
            tryCompare(previews.taskLights, "count", 1)
            const delegate = style.launchers.objectAt(0)
            const glow = previews.taskLights.objectAt(0)
            compare(glow.source, "")
            row.highlighted = true
            tryCompare(glow, "source", icon.source)
            const other = createTemporaryObject(extra, list)
            tryCompare(style.launchers, "count", 2)
            tryCompare(previews.taskLights, "count", 2)
            compare(style.launchers.objectAt(0), delegate)
            compare(previews.taskLights.objectAt(0), glow)
            other.destroy()
            tryCompare(style.launchers, "count", 1)
            tryCompare(previews.taskLights, "count", 1)
            compare(style.launchers.objectAt(0), delegate)
            compare(previews.taskLights.objectAt(0), glow)
            row.highlighted = false
            tryCompare(glow, "source", "")
        }
        function test_desktop_settings_icon() {
            view.appId = "org.kde.plasmashell"
            tryCompare(icon, "source", "start-here-kde")
            row.inPopup = true
            tryCompare(icon, "source", "plasma-symbolic")
            row.inPopup = false
            tryCompare(icon, "source", "start-here-kde")
            view.appId = "org.kde.plasma-systemmonitor"
            tryCompare(icon, "source", view.appId)
            view.appId = "org.kde.dolphin"
            tryCompare(icon, "source", view.appId)
        }
        function test_center_mark() {
            const delegate = style.launchers.objectAt(0)
            const mark = Array.from(delegate.children).find(c => c instanceof KSvg.SvgItem)
            verify(!!mark)
            for (const prefix of ["focus", "normal", "minimized", "attention"]) {
                for (const suffix of ["", "-hover"]) {
                    frame.basePrefix = prefix + suffix
                    tryCompare(mark, "elementId", "saikot1-" + frame.basePrefix + "-mark")
                    tryCompare(mark, "visible", true)
                    compare(frame.opacity, 0)
                    for (const w of [29, 42, 48, 56, 64]) {
                        row.width = w
                        compare(mark.x + mark.width / 2, box.x + box.width / 2)
                        compare(frame.width, w)
                        compare(frame.x, 0)
                    }
                }
            }
            frame.basePrefix = "hover"
            tryCompare(mark, "visible", false)
            tryCompare(frame, "opacity", 1)
            frame.basePrefix = "focus"
            tryCompare(frame, "opacity", 0)
            row.inPopup = true
            tryCompare(frame, "opacity", 1)
        }
        function test_group() {
            mouseWheel(row,24,24,0,-120)
            compare(view.tasksModel.activeTask.row, 0)
            compare(view.tasksModel.activeTask.parent.row, 4)
            mouseWheel(row,24,24,0,120)
            compare(view.tasksModel.activeTask.row, 2)
            mouseWheel(row,24,24,0,120)
            compare(view.tasksModel.activeTask.row, 1)
            compare(view.tasksModel.changes, 3)
            mouseClick(row,24,24)
            compare(click.clicks, 1)
        }
        function test_respect_native_input() {
            mouseWheel(row,24,24,0,-120,Qt.NoButton,Qt.ControlModifier)
            view.dragSource = true
            mouseWheel(row,24,24,0,-120)
            view.dragSource = false
            style.editing = true
            mouseWheel(row,24,24,0,-120)
            style.editing = false
            style.settings = {dockWheel: false}
            mouseWheel(row,24,24,0,-120)
            style.settings = ({})
            view.grouped = false
            mouseWheel(row,24,24,0,-120)
            compare(view.tasksModel.changes, 0)
        }
        function test_launch() {
            view.starting = true
            tryCompare(spinner, "visible", false)
            if (style.motion > 0) {
                tryVerify(() => icon.y < 0)
                fuzzyCompare(icon.height, 48, .01)
                tryCompare(icon, "y", 0)
            }
            view.starting = false
            style.settings = {dockStartup: false}
            view.starting = true
            tryCompare(spinner, "visible", false)
            wait(65)
            compare(icon.y, 0)
        }
    }
}
