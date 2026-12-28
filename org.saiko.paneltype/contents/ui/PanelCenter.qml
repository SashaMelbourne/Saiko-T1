pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.core as PlasmaCore

// Leave the native content, popup, focus chain and pointer handling in Plasma.
QtObject {
    id: center
    required property var host
    required property var clock
    required property var weather
    required property var temperature
    required property color accent
    property int extensionWidth: 0
    readonly property bool active: host?.plasmoid?.location === PlasmaCore.Types.TopEdge
        && host.plasmoid.formFactor === PlasmaCore.Types.Horizontal
        && !host.plasmoid.corona?.editMode && host.height >= 30
    // Keep the native fixed-width slots and the overall strip width.
    readonly property bool paired: active && !!weather && !!clock &&
        host.plasmoid.applets.every(a => ["org.kde.plasma.panelspacer", "org.kde.plasma.weather", "org.saiko.weather",
            "org.kde.plasma.digitalclock", "org.saiko.paneltype"].includes(a.pluginName))

    function firstLabel(item: var): var {
        if (!item?.visible) return null
        if (item instanceof Text && item.text.length) return item
        for (const child of item.children) {
            const label = firstLabel(child)
            if (label) return label
        }
        return null
    }

    // Read each x so changes to the native grid and its spacers update the
    // binding as well. The compact items share the panel's coordinate system.
    function panelX(item: var): real {
        let x = 0
        for (let it = item; it && it !== host; it = it.parent) x += it.x
        return x
    }
    function textStart(label: var): real {
        const room = label.width - label.leftPadding - label.rightPadding - label.contentWidth
        const align = label.effectiveHorizontalAlignment
        return panelX(label) + label.leftPadding +
            (align === Text.AlignHCenter ? room / 2 : align === Text.AlignRight ? room : 0)
    }
    readonly property var digits: firstLabel(clock?.compactRepresentationItem)
    // VerticalFit can start from 1024 px. Use the font that Qt actually drew.
    function renderedFont(label: var): font {
        const info = label?.fontInfo
        if (!info || info.pixelSize < 1) return Qt.font({family: "Noto Sans"})
        return Qt.font({family: info.family, pixelSize: info.pixelSize, weight: info.weight, italic: info.italic})
    }
    // Measure only the two glyphs facing the dot. Tabular 1 has more leading
    // space than 0 or 2 even though their advance widths are identical.
    property TextMetrics unitInk: TextMetrics {
        font: center.renderedFont(center.temperature)
        text: center.temperature?.text.slice(-1) ?? ""
    }
    property TextMetrics digitInk: TextMetrics {
        font: center.renderedFont(center.digits)
        text: center.digits?.text.slice(0, 1) ?? ""
    }
    readonly property real weatherEnd: temperature?.visible ? textStart(temperature) + temperature.contentWidth
        - unitInk.advanceWidth + unitInk.tightBoundingRect.right : 0
    readonly property real timeStart: digits ? textStart(digits) + digitInk.tightBoundingRect.x : 0
    readonly property bool divided: weatherMark.live && timeMark.live && !!temperature?.visible
        && !!digits && timeStart - weatherEnd >= 12 && timeStart - weatherEnd < 50
    readonly property real middle: (weatherEnd + timeStart) / 2
    // Measure both ends independently of the feedback bounds. The icon
    // carries about 1.5px of transparent space and the last digit about
    // 0.5px of side bearing. Split the remaining room equally at the dot.
    // Only the paint changes as the temperature gains or loses a digit.
    readonly property real outerPadding: paired && divided && !!host && !!digits
        ? (weatherMark.origin - weatherMark.rimInset + host.width - extensionWidth - timeMark.rimInset
            - textStart(digits) - digits.contentWidth + 2) / 2 : 0
    readonly property real clearance: dot.width / 2 + (paired && divided
        ? Math.max(1.25, Math.min(5, middle - weatherEnd - outerPadding - dot.width / 2)) : 3)
    // Some clock layouts have a built-in 4 px margin, others use the entire slot.
    readonly property real clockPadding: digits && clock
        ? Math.max(0, Math.min(4, (clock.width - digits.contentWidth) / 2)) : 0

    component Feedback: PanelHighlight {
        id: mark
        required property var applet
        property bool forecast: false
        readonly property var wrapper: applet?.compactRepresentationItem?.parent?.parent
        readonly property var nativeMark: wrapper?.objectName === "org.kde.desktop-CompactApplet"
            && wrapper.plasmoidItem === applet ? wrapper.expandedFeedback ?? null : null
        readonly property bool live: center.active && !!nativeMark
        parent: live ? wrapper : null
        enabled: false
        z: -100
        readonly property real origin: center.panelX(parent)
        readonly property real shift: (forecast ? -1 : 3) + center.clockPadding / 2
        readonly property real inset: center.paired ? (forecast ? 7 : 7 - center.clockPadding) : 2
        x: !forecast && center.divided ? center.middle + center.clearance - origin : -Math.min(inset, origin)
        width: !parent || !center.host ? 0 : Math.max(0, (forecast && center.divided
            ? center.middle - center.clearance - origin
            : Math.min(parent.width + inset, center.host.width - origin)) - x)
        height: live && center.host ? Math.min(implicitHeight, center.host.height - 10) : 0
        anchors.verticalCenter: parent?.verticalCenter
        pressed: !!applet?.expanded && !!wrapper?.containsMouse
        opacity: live && (applet.expanded || wrapper.containsMouse) ? 1 : 0
        Binding {
            target: mark.nativeMark
            property: "visible"
            value: false
            when: mark.live
            restoreMode: Binding.RestoreBindingOrValue
        }
        Binding {
            target: mark.wrapper ?? null
            property: "anchors.leftMargin"
            value: mark.shift
            when: mark.live && center.paired
            restoreMode: Binding.RestoreBindingOrValue
        }
        Binding {
            target: mark.wrapper ?? null
            property: "anchors.rightMargin"
            value: -mark.shift
            when: mark.live && center.paired
            restoreMode: Binding.RestoreBindingOrValue
        }
    }

    property Feedback timeMark: Feedback { applet: center.clock }
    property Feedback weatherMark: Feedback { applet: center.weather; forecast: true }
    property Rectangle dot: Rectangle {
        parent: center.timeMark.parent
        visible: center.divided
        width: 3
        height: 3
        radius: 1.5
        color: center.accent
        opacity: 0.9
        x: center.middle - center.timeMark.origin - width / 2
        anchors.verticalCenter: parent?.verticalCenter
        enabled: false
    }
}
