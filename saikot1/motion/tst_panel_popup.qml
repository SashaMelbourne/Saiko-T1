pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import org.kde.plasma.core as PlasmaCore
import "../../org.saiko.paneltype/contents/ui" as SaikoT1

TestCase {
    id: test
    name: "PanelPopupMotion"
    QtObject {
        id: applet
        property string pluginName: "org.kde.plasma.weather"
        property string title: "Погода"
    }
    Item {
        id: compact
        property Item fullRepresentationItem: null
        property Item compactRepresentationItem: Item {}
    }
    QtObject {
        id: panel
        readonly property QtObject plasmoid: QtObject { property var applets: [] }
        function itemFor(a) { return a === applet ? compact : null }
    }
    PlasmaCore.AppletPopup {
        id: popup
        objectName: "popupWindow"
        title: "Original"
        animated: true
        visualParent: compact.compactRepresentationItem
        mainItem: Item { id: body }
    }
    SaikoT1.PanelPopupMotion { id: observer; host: panel }
    SaikoT1.PanelPopupMotion { id: fallback }
    Component { id: profile; QtObject { property bool enabled: false } }
    Item {
        id: solo
        property Item fullRepresentationItem: body
        property Item compactRepresentationItem: compact.compactRepresentationItem
        property QtObject plasmoid: QtObject {
            property string title: "Saiko T1 · Fortnite"
            property QtObject containment: QtObject {
                property string pluginName: "org.kde.panel"
                property var applets: []
            }
        }
    }

    function test_standalonePanel() {
        fallback.profile.sourceComponent = profile
        fallback.standalone = solo
        compare(popup.animated, true)
        fallback.profile.item.enabled = true
        tryCompare(popup, "animated", false)
        compare(popup.title, solo.plasmoid.title + " · Saiko T1")
        fallback.profile.item.enabled = false
        tryCompare(popup, "animated", true)
        compare(popup.title, "Original")
        fallback.profile.item.enabled = true
        solo.plasmoid.containment.applets = [{pluginName: "org.saiko.paneltype"}]
        compare(fallback.object.ownsPopup, false)
        compare(popup.animated, true)
        compare(popup.title, "Original")
        fallback.standalone = null
    }

    function test_lazyOpenAndRestore() {
        panel.plasmoid.applets = [applet]
        compare(popup.animated, true)
        compact.fullRepresentationItem = body
        compare(observer.count, 1)
        compare(observer.object.item, compact)
        compare(observer.object.window, popup)
        verify(observer.object.ownsPopup)
        tryCompare(popup, "animated", false)
        compare(popup.title, "Погода · Saiko T1")
        applet.title = "Weather"
        compare(popup.title, "Weather · Saiko T1")
        popup.visualParent = null
        compare(popup.animated, true)
        compare(popup.title, "Original")
        popup.visualParent = compact.compactRepresentationItem
        compare(popup.animated, false)
        panel.plasmoid.applets = []
        tryCompare(popup, "animated", true)
        compare(popup.title, "Original")
    }
}
