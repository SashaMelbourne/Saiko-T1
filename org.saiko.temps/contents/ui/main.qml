pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import "SaikoT1" as P
import org.kde.kirigami as Kirigami
import org.kde.plasma.extras as PlasmaExtras
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.ksysguard.sensors as Sensors
import "SaikoT1/Language.js" as Lang

PlasmoidItem {
    id: root
    PanelPopupMotion { standalone: root }
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: compactRepresentation
    toolTipItem: P.CompactTip {
        heading: root.toolTipMainText
        detail: root.toolTipSubText
    }
    toolTipMainText: Lang.pick("Мониторинг системы", "System Monitor")
    toolTipSubText: Lang.pick("Графики нагрузки за минуту, память и частоты", "Usage over the last minute, memory and clock speeds")

    // Use one size and baseline for the entire compact row.
    readonly property int digitPx: Math.max(12, Math.round(8.5 / 72 * Screen.pixelDensity * 25.4))
    readonly property font panelFont: Qt.font({
        family: "Inter", pixelSize: digitPx, weight: Font.Medium
    })
    readonly property font tabularFont: Qt.font({
        family: panelFont.family, pixelSize: panelFont.pixelSize, weight: panelFont.weight,
        features: { "tnum": 1 }
    })

    // Centre the usual two digits in a three-digit field. The spare digit
    // provides the gaps on both sides without moving either neighbour.
    readonly property int groupGap: 16
    readonly property int sidePadding: 8
    readonly property int rowWidth: Math.ceil(cpuWidth.advanceWidth) + Math.ceil(gpuWidth.advanceWidth)
                                  + 2 * Math.ceil(unitWidth.advanceWidth)
                                  + Math.ceil(cpuLabel.advanceWidth) + Math.ceil(gpuLabel.advanceWidth)
                                  + groupGap + 2 * sidePadding
    Layout.minimumWidth: rowWidth
    Layout.preferredWidth: rowWidth
    Layout.maximumWidth: rowWidth
    Layout.fillHeight: true

    TextMetrics { id: cpuWidth; font: root.tabularFont; text: (888.8).toLocaleString(Lang.locale, "f", 1) }
    TextMetrics { id: gpuWidth; font: root.tabularFont; text: (888).toLocaleString(Lang.locale, "f", 0) }
    TextMetrics { id: unitWidth; font: root.panelFont; text: "°C" }
    TextMetrics { id: cpuLabel; font: root.panelFont; text: "CPU" }
    TextMetrics { id: gpuLabel; font: root.panelFont; text: "GPU" }

    component ThermalProbe: Sensors.Sensor {
        id: probe
        updateRateLimit: 2000
        property bool observed: false
        function updateAvailability() {
            const n = root.sample(probe)
            if (!Number.isFinite(n)) observed = false
            else if (n !== 0) observed = true
        }
        // Status and value can change in either order during reconnection.
        onStatusChanged: {
            observed = false
            if (status === Sensors.Sensor.Status.Ready) Qt.callLater(updateAvailability)
        }
        onValueChanged: Qt.callLater(updateAvailability)
    }
    ThermalProbe { id: cpu; sensorId: "cpu/all/averageTemperature" }
    ThermalProbe { id: gpu; sensorId: "gpu/gpu0/temperature" }

    function sample(sensor) {
        return sensor.enabled && sensor.status === Sensors.Sensor.Status.Ready && Number.isFinite(sensor.value)
            ? sensor.value : NaN
    }

    // ksystemstats can report Ready, a default zero and an empty range for
    // a missing thermal probe. Keep real zero crossings on a known probe.
    function temperature(sensor) {
        const n = sample(sensor)
        return n === 0 && !sensor.observed && !(sensor.maximum > sensor.minimum) ? NaN : n
    }

    component Reading: Row {
        id: field
        required property string title
        required property int titleWidth
        required property TextMetrics slot
        required property int decimals
        required property var reading
        readonly property string valueText: Number.isFinite(reading)
            ? reading.toLocaleString(Lang.locale, "f", decimals) : "—"
        height: parent.height

        Text {
            text: field.title
            width: field.titleWidth
            height: parent.height
            font: root.panelFont
            color: Kirigami.Theme.textColor
            verticalAlignment: Text.AlignVCenter
        }
        Text {
            text: field.valueText
            width: Math.ceil(field.slot.advanceWidth)
            height: parent.height
            // Use Inter's natural narrow 1 in the hundreds place. Count the
            // formatted digits so rounding across 100 works for both sensors.
            font: text.length >= field.slot.text.length ? root.panelFont : root.tabularFont
            color: Kirigami.Theme.textColor
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        Text {
            text: "°C"
            width: Math.ceil(unitWidth.advanceWidth)
            height: parent.height
            font: root.panelFont
            color: Kirigami.Theme.textColor
            verticalAlignment: Text.AlignVCenter
        }
    }

    // Only the expansion mark of this wide temperature readout. Leave the dock,
    // the other panel items and Plasma's shared tabbar asset alone.
    readonly property var expansionMark: {
        const wrapper = root.compactRepresentationItem?.parent?.parent
        return wrapper?.objectName === "org.kde.desktop-CompactApplet" &&
            wrapper.plasmoidItem === root ? wrapper.expandedFeedback ?? null : null
    }
    Binding {
        target: root.expansionMark
        property: "visible"
        when: !!root.expansionMark
        value: false
        restoreMode: Binding.RestoreBindingOrValue
    }

    compactRepresentation: MouseArea {
        id: compact
        implicitWidth: root.rowWidth
        implicitHeight: 32
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.expanded = !root.expanded
        P.PanelHighlight {
            id: surface
            anchors.centerIn: parent
            width: parent.width
            pressed: compact.pressed || (root.expanded && compact.containsMouse)
            opacity: root.expanded || compact.containsMouse || compact.pressed ? 1 : 0
        }
        Row {
            id: readings
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: surface.contentOffset
            height: parent.height
            spacing: root.groupGap
            Reading {
                id: cpuReading
                title: cpuLabel.text
                titleWidth: Math.ceil(cpuLabel.advanceWidth)
                slot: cpuWidth
                decimals: 1
                reading: root.temperature(cpu)
            }
            Reading {
                title: gpuLabel.text
                titleWidth: Math.ceil(gpuLabel.advanceWidth)
                slot: gpuWidth
                decimals: 0
                reading: root.temperature(gpu)
            }
        }
        Rectangle {
            height: 3
            width: 3
            radius: 1.5
            color: root.palette.link
            opacity: 0.9
            x: readings.x + cpuReading.width + (root.groupGap - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            enabled: false
        }
    }
    // Keep a rolling minute even with the popup closed. Query details on demand.
    readonly property int historySize: 60
    readonly property var cpuHistory: new Array(historySize)
    readonly property var gpuHistory: new Array(historySize)
    property int historyOffset: 0
    property double lastSample: -1
    Sensors.Sensor { id: cpuLoad; sensorId: "cpu/all/usage"; updateRateLimit: 1000 }
    Sensors.Sensor { id: gpuLoad; sensorId: "gpu/gpu0/usage"; updateRateLimit: 1000 }
    // Both rings start at the next write position. Never connect points across
    // suspend or a long stall and never allocate a new array for a timer tick.
    function recordLoad(now) {
        let index = historyOffset
        let steps = lastSample < 0 ? 1 : Math.max(1, Math.round((now - lastSample) / 1000))
        if (now < lastSample || steps >= historySize) {
            cpuHistory.fill(NaN)
            gpuHistory.fill(NaN)
            steps = 1
        }
        for (let i=1; i<steps; ++i) {
            cpuHistory[index] = gpuHistory[index] = NaN
            index = (index + 1) % historySize
        }
        cpuHistory[index] = sample(cpuLoad)
        gpuHistory[index] = sample(gpuLoad)
        lastSample = now
        historyOffset = (index + 1) % historySize
    }
    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: root.recordLoad(Date.now())
    }

    component Detail: Sensors.Sensor {
        enabled: root.expanded
        updateRateLimit: 1000
    }
    Detail { id: cpuHz; sensorId: "cpu/all/averageFrequency" }
    Detail { id: gpuHz; sensorId: "gpu/gpu0/coreFrequency" }
    Detail { id: gpuPower; sensorId: "gpu/gpu0/power" }
    Detail { id: ram; sensorId: "memory/physical/used" }
    Detail { id: total; sensorId: "memory/physical/total" }
    Detail { id: vram; sensorId: "gpu/gpu0/usedVram" }
    Detail { id: vtotal; sensorId: "gpu/gpu0/totalVram" }

    function fmt(n, decimals, unit) {
        return Number.isFinite(n) ? n.toLocaleString(Lang.locale, "f", decimals) + " " + unit : "—"
    }
    component Hairline: Rectangle {
        id: rule
        height: 1
        color: Kirigami.Theme.textColor
        opacity: 0.105
        antialiasing: false
        // A 125% Wayland surface can report 2x on Screen. Keep each guide
        // one physical pixel high so adjacent charts never lose alternating rows.
        readonly property real density: Window.window?.devicePixelRatio ?? Screen.devicePixelRatio
        transform: Scale { yScale: 1 / rule.density }
    }
    component Graph: ColumnLayout {
        id: graph
        required property string title
        required property color tint
        required property var history
        required property var percent
        required property var temperature
        required property string detail
        spacing: 6
        Layout.fillWidth: true
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Rectangle { width: 7; height: 7; radius: 4; color: graph.tint }
            P.Label { text: graph.title; font.weight: Font.DemiBold; font.pixelSize: 14 }
            P.Label {
                Layout.fillWidth: true
                color: graph.temperature >= 85 ? Kirigami.Theme.neutralTextColor : Qt.alpha(Kirigami.Theme.textColor, 0.8)
                text: root.fmt(graph.temperature, 0, "°C")
            }
            P.Label { text: root.fmt(graph.percent, 0, "%"); font.pixelSize: 17; color: graph.tint }
        }
        Item {
            id: plot
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            Repeater {
                model: 3
                delegate: Hairline {
                    required property int index
                    width: plot.width
                    y: Math.round((plot.height - 2) * (index+1) / 3)
                }
            }
            Canvas {
                id: trace
                anchors.fill: parent
                readonly property color stroke: graph.tint
                readonly property int offset: root.expanded ? root.historyOffset : -1
                onStrokeChanged: if (visible && offset >= 0) requestPaint()
                onOffsetChanged: if (visible && offset >= 0) requestPaint()
                onVisibleChanged: if (visible && offset >= 0) requestPaint()
                onPaint: {
                    if (offset < 0) return
                    const c = getContext("2d")
                    c.reset()
                    const tint = trace.stroke
                    const g = c.createLinearGradient(0,0,0,height)
                    g.addColorStop(0,Qt.alpha(tint,.38)); g.addColorStop(1,Qt.alpha(tint,.03))
                    let start = -1
                    const samples = graph.history
                    const px = i => width * i / (samples.length - 1)
                    for (let i=0; i<=samples.length; ++i) {
                        const value = i < samples.length ? samples[(offset + i) % samples.length] : NaN
                        if (Number.isFinite(value)) {
                            const y = 2+(height-5)*(1-Math.max(0,Math.min(1,value/100)))
                            if (start < 0) { start = i; c.beginPath(); c.moveTo(px(i),y) }
                            else c.lineTo(px(i),y)
                        } else if (start >= 0) {
                            c.strokeStyle = tint; c.lineWidth = 1.8; c.lineJoin = "round"; c.stroke()
                            c.lineTo(px(i-1),height); c.lineTo(px(start),height); c.closePath()
                            c.fillStyle = g; c.fill(); start = -1
                        }
                    }
                }
            }
        }
        P.Label { text: graph.detail; font.pixelSize: 12; color: Qt.alpha(Kirigami.Theme.textColor, 0.72) }
    }
    component Memory: ColumnLayout {
        id: mem
        required property string title
        required property var used
        required property var capacity
        required property color tint
        Layout.fillWidth: true
        spacing: 7
        RowLayout {
            Layout.fillWidth: true
            P.Label { Layout.fillWidth: true; text: mem.title }
            P.Label {
                text: mem.capacity > 0 && Number.isFinite(mem.used)
                    ? root.fmt(mem.used / 1073741824, 1, "").trim() + "  /  " +
                      root.fmt(mem.capacity / 1073741824, 1, Lang.pick("ГиБ", "GiB")) : "—"
                color: Qt.alpha(Kirigami.Theme.textColor, 0.85)
            }
        }
        P.Meter {
            Layout.fillWidth: true
            tint: mem.tint
            fraction: mem.capacity > 0 && Number.isFinite(mem.used) ? mem.used/mem.capacity : 0
        }
    }
    fullRepresentation: P.Frame {
        id: card
        panelWidth: 324
        panelHeight: 386
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Kirigami.Units.smallSpacing
            spacing: 13
            RowLayout {
                Layout.fillWidth: true
                PlasmaExtras.Heading { text: Lang.pick("Система", "System"); level: 2; Layout.fillWidth: true }
                P.Label { text: Lang.pick("Последние 60 с", "Last 60 s"); color: card.sub; font.pixelSize: 12 }
            }
            Graph {
                title: "CPU"
                tint: card.accent
                history: root.cpuHistory
                percent: root.expanded ? root.sample(cpuLoad) : NaN
                temperature: root.expanded ? root.temperature(cpu) : NaN
                detail: "Средняя частота   " + root.fmt(root.sample(cpuHz) / 1000, 2, Lang.pick("ГГц", "GHz"))
            }
            Graph {
                title: "GPU"
                tint: card.accent
                history: root.gpuHistory
                percent: root.expanded ? root.sample(gpuLoad) : NaN
                temperature: root.expanded ? root.temperature(gpu) : NaN
                detail: "Ядро   " + root.fmt(root.sample(gpuHz), 0, Lang.pick("МГц", "MHz")) + "     ·     " + root.fmt(root.sample(gpuPower), 0, Lang.pick("Вт", "W"))
            }
            Hairline { Layout.fillWidth: true }
            Memory { title: "RAM"; used: root.sample(ram); capacity: root.sample(total); tint: card.accent }
            Memory { title: "VRAM"; used: root.sample(vram); capacity: root.sample(vtotal); tint: card.accent }
        }
    }
}
