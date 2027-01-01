// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import "SaikoType.js" as T1
import "MaterialInk.js" as MaterialInk

// An inline chooser, never a second popup or a keyboard grab. The query
// editor remains focused and owns all text editing, including preedit.
Flickable {
    id: menu
    objectName: "searchCommands"
    property bool regularActive: false
    property bool materialLight: false
    required property bool russian
    required property color ink
    required property int fade
    required property string scope
    property bool capped: false
    signal chosen(string action)
    readonly property var options: [
        ["all", "search", russian ? "Везде на компьютере" : "This computer"],
        ["apps", "applications-all-symbolic", russian ? "Приложения" : "Applications"],
        ["files", "folder-symbolic", russian ? "Файлы" : "Files"],
        ["settings", "settings-configure-symbolic", russian ? "Настройки" : "Settings"],
        ["tabs", "internet-web-browser-symbolic", russian ? "Вкладки браузера" : "Browser tabs"],
        ["actions", "system-run-symbolic", russian ? "Действия системы" : "System actions"],
        ["copy", "edit-copy-symbolic", russian ? "Копировать результат" : "Copy result"]
    ]
    readonly property int activeIndex: Math.max(0, options.findIndex(item => item[0] === scope))
    readonly property string icon: options[activeIndex][1]
    readonly property string label: options[activeIndex][2]
    readonly property int step: 44
    property string copyId
    readonly property bool canCopy: !!copyId
    property int currentIndex: 0
    readonly property int count: options.length - (canCopy ? 0 : 1)
    implicitHeight: step * count + 20
    contentHeight: implicitHeight
    contentWidth: width
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    Controls.ScrollBar.vertical: Controls.ScrollBar {
        width: 7
        interactive: menu.interactive
        policy: menu.capped ? Controls.ScrollBar.AsNeeded : Controls.ScrollBar.AlwaysOff
    }

    function showIndex(index: int): void {
        cancelFlick()
        currentIndex = (index + count) % count
        revealCurrent()
    }
    function revealCurrent(): void {
        if (height <= 0) return
        const top = currentIndex * step + 10
        if (top < contentY) contentY = top - 10
        else if (top + step > contentY + height)
            contentY = Math.max(0, Math.min(top + step + 10 - height, contentHeight - height))
    }
    function hoverAt(position: point): void {
        if (moving) return
        const p = mapFromItem(parent, position)
        if (p.x < 12 || p.x >= width - 12 || p.y < 0 || p.y >= height) return
        const index = Math.floor((contentY + p.y - 10) / step)
        if (index >= 0 && index < count) currentIndex = index
    }
    // A shrinking viewport must not scroll towards the last hovered item.
    onHeightChanged: if (visible && interactive && capped && height > 0) revealCurrent()
    function navigate(event): void {
        switch (event.key) {
        case Qt.Key_Backtab:
        case Qt.Key_Up: showIndex(currentIndex - 1); break
        case Qt.Key_Tab: showIndex(currentIndex + (event.modifiers & Qt.ShiftModifier ? -1 : 1)); break
        case Qt.Key_Down: showIndex(currentIndex + 1); break
        case Qt.Key_PageUp: showIndex(0); break
        case Qt.Key_PageDown: showIndex(count - 1); break
        case Qt.Key_Enter:
        case Qt.Key_Return:
            if (!event.isAutoRepeat) chosen(options[currentIndex][0])
            break
        default: return
        }
        event.accepted = true
    }

    component Rule: Rectangle {
        x: 25
        width: menu.width - 50
        height: 1
        color: menu.ink
        opacity: .13
    }
    Rule {}
    Rule { y: 10 + menu.step * (menu.options.length - 1); visible: menu.canCopy }
    Repeater {
        model: menu.visible ? menu.count : 0
        delegate: Item {
            id: row
            required property int index
            readonly property var option: menu.options[index]
            readonly property bool highlighted: menu.currentIndex === index
            objectName: "command-" + option[0]
            x: 12
            y: 10 + menu.step * index
            width: menu.width - 24
            height: menu.step
            // The moving lower edge is the only clock, including on reversal.
            // Soften just the intersected row. Complete rows remain at full ink.
            opacity: menu.capped ? 1 : Math.max(0, Math.min(1,
                2 * (menu.height + menu.contentY - y) / height - 1))
            Accessible.ignored: !menu.interactive
            Accessible.role: Accessible.ListItem
            Accessible.name: option[2]
            Accessible.selected: highlighted
            Accessible.onPressAction: if (menu.interactive) menu.chosen(option[0])
            Rectangle {
                anchors.fill: parent
                anchors.margins: 2
                radius: 10
                color: MaterialInk.selection(menu.materialLight,menu.regularActive,menu.ink)
                opacity: highlight.value
                ButtonFade {
                    id: highlight
                    duration: menu.fade
                    level: pointer.pressed ? .14 : row.highlighted ? .08 : 0
                }
            }
            component Symbol: Kirigami.Icon {
                anchors.verticalCenter: parent.verticalCenter
                isMask: true
                roundToIconSize: false
                animated: false
                color: menu.ink
                height: width
            }
            Symbol {
                x: 16
                width: 20
                source: row.option[1]
                fallback: "system-search-symbolic"
            }
            SaikoText {
                renderType: Text.NativeRendering
                anchors.verticalCenter: parent.verticalCenter
                x: 54
                width: parent.width - x - 46
                textRole: T1.result
                color: menu.ink
                text: row.option[2]
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }
            Symbol {
                anchors.right: parent.right
                anchors.rightMargin: 16
                width: 17
                visible: menu.activeIndex === row.index
                source: "checkmark-symbolic"
            }
            MouseArea {
                id: pointer
                enabled: menu.interactive && row.opacity > 0
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: menu.chosen(row.option[0])
            }
        }
    }
}
