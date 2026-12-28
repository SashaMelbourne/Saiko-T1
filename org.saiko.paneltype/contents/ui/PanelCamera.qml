pragma ComponentBehavior: Bound
import QtQuick
import org.kde.pipewire.monitor as PipeWire

Item {
    PipeWire.MediaMonitor {
        id: monitor
        role: PipeWire.MediaRole.Camera
    }
    readonly property bool recording: monitor.detectionAvailable && monitor.runningCount > 0
}
