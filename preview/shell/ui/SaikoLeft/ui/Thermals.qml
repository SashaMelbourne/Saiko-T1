// SPDX-License-Identifier: GPL-2.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import org.kde.ksysguard.sensors as Sensors

// One pair of native probes per launcher. Both surfaces read the same values.
Item {
    id: source
    objectName: "thermalSource"
    visible: false
    required property bool active
    required property bool monitorMemory
    readonly property real cpuTemperature: cpu.available ? Math.round(cpu.sample) : NaN
    readonly property real gpuTemperature: gpu.available ? Math.round(gpu.sample) : NaN
    readonly property string cpuText: cpu.display
    readonly property string gpuText: gpu.display
    readonly property real memoryPercent: memory.enabled && memory.status === Sensors.Sensor.Status.Ready
        && Number.isFinite(memory.value) && memory.value >= 0 && memory.value <= 100
        ? Math.round(memory.value) : NaN

    Sensors.Sensor {
        id: memory
        sensorId: "memory/physical/usedPercent"
        enabled: source.active && source.monitorMemory
        updateRateLimit: 2000
    }

    component Probe: Sensors.Sensor {
        enabled: source.active
        updateRateLimit: 2000
        property bool observed: false
        readonly property real sample: enabled && status === Sensors.Sensor.Status.Ready && Number.isFinite(value)
            ? value : NaN
        // Match org.saiko.temps. An empty sensor can briefly have a 0 value
        // and no range, while a known probe can genuinely cross zero.
        readonly property bool available: Number.isFinite(sample) && (sample !== 0 || observed || maximum > minimum)
        readonly property string display: available ? Math.round(sample) + " °C" : "—"
        onSampleChanged: {
            if (!Number.isFinite(sample)) observed = false
            else if (sample !== 0) observed = true
        }
    }

    Probe { id: cpu; sensorId: "cpu/all/averageTemperature" }
    Probe { id: gpu; sensorId: "gpu/gpu0/temperature" }
}
