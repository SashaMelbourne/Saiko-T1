pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtTest
import "../org.saiko.paneltype/contents/ui" as SaikoT1

Item {
    id: view
    width: 540
    height: 240

    // A native swipe delegate with the same public items as DelegatePopup.
    // No notification service, user history or window manager is involved.
    QtObject {
        id: dataModel
        property bool closable: true
        property bool dismissable: false
        property bool inHistory: false
        property bool configurable: true
        property string applicationName: "Почта"
        property string originName: ""
        property string summary: "Обновление"
        property string body: "Готово"
        property string icon: "mail-message"
        property string configureActionLabel: ""
        property int popupTopPadding: 10
        property int popupBottomPadding: 10
        property int urgency: 1
        property var urls: []
        signal closeClicked()
        signal configureClicked()
    }

    Item {
        id: popup
        x: 90
        y: 80
        width: 324
        height: 88
        property var mainItem: surface
        property var modelInterface: dataModel
        property bool hasSomeActions: false
        property bool isTransient: false
        property bool resident: false
        property string desktopEntry: "mail"
        property string notifyRcName: ""
        property var image: null
        property int effectiveTimeout: 5000
        property int modelTimeout: -1
        property real devicePixelRatio: 1
        signal expired()
        Item {
            id: surface
            anchors.fill: parent
            property bool containsMouse: false
            T.SwipeDelegate {
                id: card
                anchors.fill: parent
                property bool draggable: true
                contentItem: Item {
                    property var modelInterface: dataModel
                    property var body: message
                    property var icon: secondaryIcon
                    property int __firstColumn: 0
                    property bool menuOpen: false
                    implicitHeight: 72
                    T.Control {
                        id: heading
                        background: Rectangle {}
                        contentItem: Item {
                            property var modelInterface: dataModel
                            property string closeButtonTooltip: "Закрыть"
                        }
                    }
                    Item { id: secondaryIcon }
                    Item {
                        id: title
                        property var modelInterface: dataModel
                        property var metrics: null
                    }
                    Item { id: message; T.ScrollView {} }
                    Item {
                        implicitHeight: 2
                        Rectangle { id: stripe; property real completionFraction: 0.5 }
                    }
                }
            }
        }
    }
    SaikoT1.PanelBanner { id: banner; targetItem: popup }
    TestCase {
        name: "PanelBanner"
        when: windowShown
        SignalSpy { id: closeSpy; target: dataModel; signalName: "closeClicked" }
        function test_fractional_scale() {
            for (const scale of [1, 1.25, 1.5, 1.75, 2]) {
                popup.devicePixelRatio = scale
                verify(Number.isInteger((surface.implicitHeight + 20) * scale))
                for (const content of [55, 56, 57, 58, 72.5, 103]) {
                    const height = banner.alignedHeight(content, 20, scale)
                    verify(height >= content && height <= Math.ceil(content) + 4)
                    verify(Number.isInteger((height + 20) * scale))
                }
            }
            compare(banner.alignedHeight(55, 20, 1.25) + 20, 76)
            popup.devicePixelRatio = 1
        }
        function test_layout() {
            verify(banner.supported)
            verify(!heading.contentItem.visible && !heading.background.visible)
            compare(message.Layout.leftMargin, title.Layout.leftMargin)
            verify(title.Layout.leftMargin >= 48)
            verify(!secondaryIcon.visible)
            compare(stripe.opacity, 0)
            compare(popup.modelTimeout, -1)
            verify(card.swipe.enabled)
            const height = surface.implicitHeight
            const button = Array.from(banner.children).find(c => c instanceof T.ToolButton)
            mouseMove(view, 8, 8)
            tryCompare(button, "opacity", 0)
            mouseMove(banner, 44, 26)
            tryCompare(button, "opacity", 1)
            compare(surface.implicitHeight, height)
            mouseClick(button)
            compare(closeSpy.count, 1)
            mouseMove(view, 8, 8)
        }
        function test_native_fallback() {
            card.draggable = false
            verify(!banner.supported)
            verify(heading.contentItem.visible && heading.background.visible)
            compare(stripe.opacity, 1)
            compare(title.Layout.leftMargin, 0)
            verify(secondaryIcon.visible)
            card.draggable = true
            popup.mainItem = null
            verify(!banner.supported)
            popup.mainItem = surface
            verify(banner.supported)
        }
        function test_passive_repeats() {
            mouseMove(view, 8, 8)
            tryCompare(banner, "passive", true)
            const other = {passive: true, model: {
                applicationName: "Почта", originName: "", urgency: 1, icon: "mail-message",
                summary: "Обновление", body: "Готово"
            }, targetItem: popup}
            verify(banner.repeats(other))
            banner.bump()
            compare(banner.repetitions, 2)
            compare(popup.modelTimeout, 0)
            tryCompare(popup, "modelTimeout", -1)
            other.model.body = "Другое сообщение"
            verify(!banner.repeats(other))
            for (const key of ["hasSomeActions", "isTransient", "resident"]) {
                popup[key] = true
                verify(!banner.passive)
                popup[key] = false
            }
            surface.containsMouse = true
            verify(!banner.passive)
            surface.containsMouse = false
            card.contentItem.__firstColumn = 1
            verify(!banner.passive)
            card.contentItem.__firstColumn = 0
            banner.repetitions = 3
            dataModel.body = "Новый текст"
            compare(banner.repetitions, 1)
        }
    }
}
