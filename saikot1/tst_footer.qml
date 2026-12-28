pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtTest
import org.kde.plasma.components as PC
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Rectangle {
    id: scene
    width: 724
    height: 112
    color: "#191919"
    SaikoT1.PopupStyle {
        id: style
        tray: null
        launcher: QtObject {
            readonly property var footer: QtObject {
                readonly property var tabBar: tabs
                readonly property var leaveButtons: leave
            }
        }
    }
    PC.TabBar {
        id: tabs
        position: PC.TabBar.Footer
        x: 8; y: 8; width: 276; height: 48
        PC.TabButton { id: apps; text: "Приложения"; icon.name: "applications-all-symbolic"; height: 48 }
        PC.TabButton { id: places; text: "Точки входа"; icon.name: "go-jump"; height: 48 }
    }
    RowLayout {
        id: leave
        x: 298; y: 16
        RowLayout {
            spacing: parent.spacing
            PC.ToolButton { id: sleepButton; text: "Сон"; icon.name: "system-suspend"; display: PC.AbstractButton.TextBesideIcon }
            PC.ToolButton { id: restartButton; text: "Перезагрузка"; icon.name: "system-reboot"; display: PC.AbstractButton.TextBesideIcon }
            PC.ToolButton { id: shutdownButton; text: "Выключение"; icon.name: "system-shutdown"; display: PC.AbstractButton.TextBesideIcon }
        }
        PC.ToolButton { id: moreButton; icon.name: "system-log-out"; display: PC.AbstractButton.IconOnly }
    }
    TestCase {
        name: "MenuFooter"
        when: windowShown
        function test_pointer() {
            tryCompare(style.footerButtons, "count", 6)
            mouseMove(scene, 10, 100)
            wait(140)
            for (const button of [apps, places, sleepButton, restartButton, shutdownButton, moreButton]) {
                const surface = Array.from(button.children).find(c => c.button === button && "over" in c)
                verify(!!surface)
                verify(button.icon.width === 19 && button.icon.height === 19)
                const rest = surface.opacity
                mouseMove(button, 2, button.height/2)
                tryCompare(surface, "over", true, 500)
                tryVerify(() => surface.opacity > rest + .02, 500)
                mouseMove(button, button.width-2, button.height/2)
                verify(surface.over)
                mouseMove(scene, 8, 100)
                tryCompare(surface, "over", false, 500)
                tryVerify(() => Math.abs(surface.opacity - rest) < .001, 500)
            }
            mouseClick(places, 45, 22)
            compare(tabs.currentIndex, 1)
            compare(tabs.contentItem.highlightItem.opacity, 0)
            mouseClick(apps, 40, 22)
            compare(tabs.currentIndex, 0)
        }
    }
}
