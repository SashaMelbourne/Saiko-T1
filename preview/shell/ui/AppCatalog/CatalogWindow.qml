// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.core as Core
import org.kde.kirigami as K

// Separate transient window so this study never publishes size hints to Kickoff.
Core.AppletPopup {
    id: win
    required property Item sourceButton
    required property var launcher
    required property var prefs
    required property string fontMode
    property bool study: false
    property bool contrast: false
    // KWin may still be fading the last popup frame after visible turns false.
    // Keep the dock lens out of that frame. Do not animate the glass twice.
    property bool coversDock: false
    readonly property bool moving: (prefs?.motion ?? 100) > 0 && K.Units.shortDuration > 0
    Timer {
        id: restoreDock
        interval: win.moving ? K.Units.veryLongDuration : 0
        onTriggered: if (!win.visible && !showNext.running) win.coversDock = false
    }
    Timer {
        id: showNext
        interval: win.moving ? Math.round(K.Units.shortDuration/2) : 0
        onTriggered: {
            if (!win.sourceButton || !win.launcher || win.launcher.expanded) {
                win.coversDock = false
                return
            }
            win.show()
            win.requestActivate()
            Qt.callLater(function() {
                if (!win.visible && !restoreDock.running && !showNext.running) win.coversDock = false
            })
        }
    }
    readonly property Item anchorItem: Item {
        parent: win.sourceButton
        x: parent ? -Math.min(16,parent.x) - 1 : 0
        y: -4
        width: 1
        height: win.height
    }
    function toggle() {
        reopen.stop()
        if (showNext.running) { showNext.stop(); coversDock=false; return }
        if (visible) { hide(); return }
        if (!launcher || !sourceButton) return
        if (launcher.expanded) { launcher.expanded = false; return }
        if (!launcher.rootModel) { launcher.expanded = true; return }
        if (!launcher.rootModel.count) launcher.rootModel.refresh()
        content.reset()
        if (study) console.log("CAT timing",showNext.interval,restoreDock.interval)
        restoreDock.stop()
        coversDock = true
        showNext.restart()
    }
    function place() {
        if (visible && sourceButton && typeof queuePositionUpdate === "function") queuePositionUpdate()
    }
    FrameAnimation { id: next; running: false; onTriggered: {stop(); win.place()} }
    onHeightChanged: if (visible) {Qt.callLater(win.place);next.restart()}
    onWidthChanged: if (visible) Qt.callLater(win.place)
    onSourceButtonChanged: if (!sourceButton) {
        showNext.stop()
        reopen.stop()
        hide()
        coversDock = false
    }
    onVisibleChanged: {
        if (visible) {
            Qt.callLater(win.place)
            Qt.callLater(content.start)
        } else if (moving && sourceButton) restoreDock.restart()
        else coversDock = false
    }
    Connections {
        target: win.launcher
        function onExpandedChanged() {
            if (win.study) console.log("CAT nativeExpanded",win.launcher?.expanded,win.visible)
            if (win.launcher?.expanded) {
                reopen.stop()
                if (win.visible) win.hide()
            }
        }
    }
    Timer {
        id: reopen
        // KWin may still be deactivating the previous popup when motion is
        // disabled. Let that focus change settle before requesting Kickoff.
        // This only defers activation. No animation runs at zero duration.
        interval: Math.max(65, win.moving ? restoreDock.interval : 0)
        onTriggered: if (!win.visible && win.launcher && win.sourceButton) win.launcher.expanded = true
    }
    title: "Приложения · Saiko T1"
    visualParent: anchorItem
    popupDirection: Qt.RightEdge
    floating: true
    margin: 10
    animated: false
    hideOnWindowDeactivate: true
    removeBorderStrategy: Core.AppletPopup.AtScreenEdges
    visible: false
    mainItem: Catalog {
        id: content
        study: win.study
        launcher: win.launcher
        prefs: win.prefs
        contrast: win.contrast
        fontMode: win.fontMode
        anchorButton: win.sourceButton
        onDismiss: win.hide()
        onUseNative: {
            if (!win.launcher) return
            if (win.study) console.log("CAT native requested")
            win.hide()
            reopen.restart()
        }
        Layout.minimumWidth: implicitWidth
        Layout.maximumWidth: implicitWidth
        Layout.minimumHeight: implicitHeight
        Layout.maximumHeight: implicitHeight
    }
}
