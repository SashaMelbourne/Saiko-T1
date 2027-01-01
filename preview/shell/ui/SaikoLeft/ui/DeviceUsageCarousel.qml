// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.kirigami as Kirigami
import "SaikoType.js" as T1

FocusScope {
    id: root
    objectName: "deviceUsageCarousel"
    readonly property var theme: parent?.theme ?? ({})
    readonly property int room: parent?.room ?? 0
    readonly property bool light: theme.theme === "light" && !theme.leftBrightText
    readonly property bool motion: (theme.motion ?? 100) > 0 && Kirigami.Units.shortDuration > 0
    readonly property color ink: T1.panelInk(theme)
    readonly property color accent: parent?.accent ?? Kirigami.Theme.highlightColor
    readonly property int footerHeight: 24
    readonly property int reservedFooter: 14
    readonly property int pageGap: 12
    readonly property bool wholeCards: (parent?.carouselReady ?? false) && separateBackings && carouselEnabled
    readonly property real travel: width+pageGap
    readonly property bool separateBackings: parent?.separateBackings ?? true
    readonly property real progress: separateBackings && motion && carouselEnabled
        ? Math.max(0, Math.min(1, slide)) : (usageActive ? 1 : 0)
    readonly property int devicesHeight: Math.max(64, devicesLoader.item?.implicitHeight ?? 0)
    // Both carousel pages own an identical square R24 glass rectangle.
    // At 125% this also prevents separately rounded top + size from
    // clipping a shorter device plate's last optical pixel.
    // Keep the original measured foreground; center rather than stretch it.
    readonly property int deviceGlassHeight: carouselEnabled ? usageHeight : devicesHeight
    readonly property real deviceContentY: carouselEnabled ? Math.max(0,(usageHeight-devicesHeight)/2) : 0
    // Stable complete R24 mask. A clipped plate changes glass classification
    // inside KWin; spring only the foreground. Each settled card retains its
    // own full geometry, and the backing changes at the halfway boundary.
    readonly property int visualPage: carouselEnabled && progress >= 0.5 ? 1 : 0
    readonly property rect devicePlate: visualPage === 0
        ? (carouselEnabled ? Qt.rect(0,usageHeight-deviceGlassHeight,width,deviceGlassHeight) : Qt.rect(0,0,width,height))
        : Qt.rect(0,0,0,0)
    readonly property rect usagePlate: carouselEnabled && visualPage === 1
        ? Qt.rect(0,0,width,usageHeight) : Qt.rect(0,0,0,0)
    readonly property rect activePlate: visualPage === 1 ? usagePlate : devicePlate
    // Full virtual rectangles are authoritative geometry; only the custom
    // compositor clips them to the viewport after R24 classification.
    readonly property rect wholeDevicePlate: Qt.rect(-travel*progress, usageHeight-deviceGlassHeight, width, deviceGlassHeight)
    readonly property rect wholeUsagePlate: Qt.rect(travel*(1-progress),0,width,usageHeight)
    readonly property var wholePlates: wholeCards ? [wholeDevicePlate,wholeUsagePlate].filter(r=>r.x<width&&r.x+r.width>0) : [activePlate]
    // Match the native compositor's integer geometry and 12 dp edge taper.
    // The mask stays allocated for the whole wholeCards capability lifetime.
    readonly property real leftPenetration: wholeCards ? Math.max(0, ...wholePlates.map(r => -Math.round(r.x))) : 0
    readonly property real rightPenetration: wholeCards ? Math.max(0, ...wholePlates.map(r => Math.round(r.x)+Math.round(r.width)-width)) : 0
    readonly property int usageHeight: Math.round(width)
    readonly property bool carouselEnabled: false
    property int currentPage: 0
    property bool feedStarted: false
    onUsageActiveChanged: if (usageActive) feedStarted = true
    readonly property bool usageActive: carouselEnabled && currentPage === 1
    property real slide: usageActive ? 1 : 0
    Behavior on slide {
        enabled: root.carouselEnabled && root.motion && root.separateBackings
        SpringAnimation { id: pageSpring; spring: 4; damping: 0.52; epsilon: 0.002 }
    }
    implicitHeight: carouselEnabled ? usageHeight + footerHeight : devicesLoader.item?.implicitHeight ?? 0
    onCarouselEnabledChanged: if (!carouselEnabled) currentPage = 0
    function selectPage(page: int): void {
        if (carouselEnabled && (page === 0 || page === 1)) currentPage = page
    }
    Accessible.role: Accessible.Grouping
    Accessible.name: usageActive ? "AI Usage" : "Устройства"
    Item {
        id: viewport
        width: root.width
        height: root.carouselEnabled ? root.usageHeight : root.height
        clip: root.carouselEnabled
        // The two card interiors and the compositor's glass share precisely
        // the same horizontal edge transfer function; no fade at rest.
        layer.enabled: root.wholeCards && pageSpring.running
        layer.smooth: false
        layer.effect: ShaderEffect {
            property variant source
            readonly property real viewportWidth: viewport.width
            readonly property real leftPen: root.leftPenetration
            readonly property real rightPen: root.rightPenetration
            fragmentShader: Qt.resolvedUrl("CarouselEdgeFade.frag.qsb")
        }
        Loader {
            id: devicesLoader
            objectName: "carouselDevicesPage"
            readonly property var theme: root.theme
            readonly property int room: root.carouselEnabled ? root.usageHeight : root.room
            x: root.wholeCards ? root.wholeDevicePlate.x : -6 * Math.min(1, 2 * root.progress)
            opacity: root.wholeCards ? 1 : 1 - 0.35 * Math.min(1, 2 * root.progress)
            y: root.deviceContentY
            width: viewport.width
            height: item?.implicitHeight ?? 0
            active: true
            visible: !root.carouselEnabled || (root.wholeCards ? x+width>0 : root.visualPage === 0)
            enabled: !root.usageActive && root.visualPage === 0
            source: "DeviceCard.qml"
        }
        Text {
            x: devicesLoader.x
            y: (viewport.height-height)/2
            width: viewport.width
            horizontalAlignment: Text.AlignHCenter
            visible: root.carouselEnabled && devicesLoader.visible && devicesLoader.height === 0
            text: Qt.locale().name.startsWith("ru") ? "Нет устройств" : "No devices"
            color: Qt.alpha(root.ink, 0.65)
            font.pixelSize: 13
        }
    }
    Item {
        id: footer
        objectName: "carouselDots"
        visible: root.carouselEnabled
        y: root.usageHeight
        anchors.horizontalCenter: parent.horizontalCenter
        width: 40
        height: root.footerHeight
        focusPolicy: Qt.TabFocus
        Keys.onLeftPressed: root.selectPage(0)
        Keys.onRightPressed: root.selectPage(1)
        Keys.onSpacePressed: root.selectPage(1-root.currentPage)
        DragHandler {
            target: null
            xAxis.enabled: true
            yAxis.enabled: false
            // The first move can already cross the grab threshold. The
            // handler's translation is then zero, even though the pointer
            // travelled far enough to swipe. Measure press→release instead.
            onActiveChanged: if (!active) {
                const dx=centroid.position.x-centroid.pressPosition.x
                if (Math.abs(dx) > 12) root.selectPage(dx < 0 ? 1 : 0)
            }
        }
        Repeater {
            model: 2
            delegate: Item {
                id: dot
                required property int index
                objectName: "usagePageDot" + index
                x: index * 20
                width: 20; height: footer.height
                Accessible.role: Accessible.Button
                Accessible.name: index === 0 ? "Устройства" : "AI Usage"
                Accessible.selected: root.currentPage === index
                Accessible.onPressAction: root.selectPage(index)
                Rectangle {
                    objectName: "usageDotMark" + dot.index
                    x: dot.index === 0 ? 11 : 3
                    y: (parent.height-height)/2
                    width: 6; height: 6; radius: 3
                    color: Qt.alpha(root.ink, root.currentPage === dot.index ? 0.93 : over.hovered ? 0.65 : 0.42)
                    antialiasing: true
                }
                TapHandler {
                    onTapped: root.selectPage(dot.index)
                }
                HoverHandler { id: over; cursorShape: Qt.PointingHandCursor }
            }
        }
    }
}
