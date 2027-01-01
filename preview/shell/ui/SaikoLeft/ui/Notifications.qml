// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import "SaikoType.js" as T1
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

// Only the tray knows about messages. The rail receives a count and two
// state flags, never notification text, thumbnails or a second history.
T.AbstractButton {
    id: notices
    objectName: "sideNotices"
    readonly property color ink: T1.panelInk(profile)
    readonly property bool russian: Qt.locale().name.startsWith("ru")
    readonly property bool quiet: !!trayPanel?.quiet
    readonly property int unread: Math.max(0, trayPanel?.unread ?? 0)
    readonly property bool expanded: !!trayPanel?.historyOpen
    readonly property bool active: hovered || visualFocus || expanded
    // motion.feedback is 80 ms at KDE's nominal 100 ms short duration.
    readonly property int feedback: (profile.motion ?? 100) > 0 ? Math.round(.8 * Kirigami.Units.shortDuration) : 0
    readonly property real inkOpacity: down ? .68 : active ? 1 : unread ? .96 : .84
    readonly property real bellScale: !feedback ? 1 : down ? .92 : active ? 1.08 : 1
    readonly property bool compact: width < 100
    readonly property int inset: Math.min(24, Math.floor(width / 8))
    readonly property string title: russian ? "Уведомления" : "Notifications"
    readonly property string silence: russian ? "Не беспокоить" : "Do not disturb"
    property bool wasOpen: false
    property bool autoHide: false
    property real reveal: 1
    property int lastCount: 0
    onUnreadChanged: if (unread > 0) lastCount = unread
    Component.onCompleted: lastCount = unread
    implicitHeight: 44
    enabled: !autoHide || reveal > .75
    Accessible.ignored: !enabled
    opacity: autoHide ? Math.max(0,(reveal - .42)/.58) : 1
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: title
    Accessible.description: (quiet ? silence + ". " : "") + (russian ? "Непрочитанных " : "Unread ") + unread
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    // A native popup may already have dismissed itself by the release.
    onPressed: wasOpen = expanded
    onClicked: if (!wasOpen || expanded) trayPanel?.toggleHistory()

    contentItem: Item {
        id: content
        opacity: notices.inkOpacity
        Behavior on opacity {
            enabled: notices.feedback > 0
            onEnabledChanged: if (!enabled) content.opacity = Qt.binding(() => notices.inkOpacity)
            NumberAnimation { duration: notices.feedback; easing.type: Easing.OutCubic }
        }
        Kirigami.Icon {
            id: bell
            objectName: "noticeBell"
            visible: notices.width > 40 || !notices.unread
            y: (parent.height-height)/2
            x: Math.round((notices.compact ? (notices.unread ? 16 : parent.width / 2) : notices.inset) - width / 2)
            width: notices.width < 170 ? 18 : 20
            height: width
            scale: notices.bellScale
            Behavior on scale {
                enabled: notices.feedback > 0
                onEnabledChanged: if (!enabled) bell.scale = Qt.binding(() => notices.bellScale)
                NumberAnimation { duration: notices.feedback; easing.type: Easing.OutCubic }
            }
            source: notices.quiet ? "notifications-disabled-symbolic"
                : notices.unread ? "notification-active-symbolic" : "notification-inactive-symbolic"
            color: notices.ink
            isMask: true
            roundToIconSize: false
            animated: false
        }
        SaikoText {
            objectName: "noticeTitle"
            visible: !notices.compact
            y: (parent.height-height)/2
            x: bell.x + bell.width + (notices.width < 160 ? 5 : 8)
            width: Math.max(1, parent.width - notices.inset - x - 14)
            horizontalAlignment: Text.AlignLeft
            font.underline: notices.visualFocus
            text: notices.quiet ? notices.silence : notices.title
            color: notices.ink
            textRole: T1.action
            minimumPixelSize: 10
            fontSizeMode: Text.HorizontalFit
        }
        SaikoText {
            objectName: "noticeCount"
            visible: notices.unread > 0 || (notices.autoHide && !notices.quiet && notices.reveal > 0)
            y: (parent.height-height)/2
            x: Math.round(parent.width - (notices.compact ? 18 : notices.inset) - width / 2)
            text: notices.lastCount > 99 ? "99+" : String(notices.lastCount)
            color: notices.ink
            textRole: T1.badge
            font.pixelSize: notices.width < 170 ? T1.caption.size : textRole.size
        }
    }
}
