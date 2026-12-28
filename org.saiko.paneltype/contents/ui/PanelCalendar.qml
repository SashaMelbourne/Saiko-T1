pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import org.kde.plasma.core as PlasmaCore
import "Calendar"

// Use the same DaysModel as Plasma's agenda. If KDE changes its MonthView,
// leave the native calendar in place, including the original focus chain.
QtObject {
    id: bridge
    required property var applet
    required property bool enabled
    required property color accent
    readonly property var nativeView: applet?.fullRepresentationItem ?? null
    readonly property var popup: nativeView?.Window.window ?? null
    readonly property bool attached: enabled && !!applet && popup instanceof PlasmaCore.AppletPopup &&
        (popup.appletInterface === applet ||
          (!!applet.compactRepresentationItem && popup.visualParent === applet.compactRepresentationItem))
    readonly property var month: !attached ? null : nativeView.monthView ??
        Array.from(nativeView.children).find(item => !!item.daysModel && !!item.viewHeader) ?? null
    readonly property var calendar: {
        const pages = month?.viewHeader?.swipeView
        const backend = pages?.count ? pages.itemAt(0)?.backend : null
        return backend && backend.daysModel === month.daysModel ? backend : null
    }

    property Loader presentation: Loader {
        parent: bridge.calendar ? bridge.month.parent : null
        anchors.fill: parent
        z: 1
        active: !!parent && !!bridge.calendar
        sourceComponent: CalendarPane {
            backend: bridge.calendar
            monthView: bridge.month
            accent: bridge.accent
            configAction: bridge.applet?.plasmoid?.internalAction("configure") ?? null
            pinConfig: bridge.month?.showDigitalClockHeader ? bridge.applet?.plasmoid?.configuration ?? null : null
        }
        onLoaded: Qt.callLater(bridge.focusCalendar)
    }
    readonly property bool ready: !!calendar && presentation.status === Loader.Ready
    property Binding hideDefault: Binding {
        target: bridge.month
        property: "visible"
        value: false
        when: bridge.ready
        restoreMode: Binding.RestoreBindingOrValue
    }

    function focusCalendar(): void {
        const pane = presentation.item as CalendarPane
        if (!ready || !popup?.visible || !pane) return
        pane.page = 0
        pane.forceActiveFocus(Qt.OtherFocusReason)
    }
    property Connections opening: Connections {
        target: bridge.attached ? bridge.popup : null
        function onVisibleChanged(): void { if (bridge.popup?.visible) Qt.callLater(bridge.focusCalendar) }
    }
}
