pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.private.volume as Pulse

// Observe recording metadata only. Exclude playback monitors and corked streams.
Item {
    id: microphone
    function current(source: var, stream: var): bool {
        return !!source?.available && source.device.index === stream.deviceIndex
    }
    function active(client: var): bool { return !!client?.live }
    Instantiator {
        id: sources
        model: Pulse.SourceModel {}
        delegate: QtObject {
            required property var model
            readonly property var device: model.PulseObject
            readonly property bool available: !!device && !device.muted
                && !String(device.name).endsWith(".monitor")
        }
    }
    Instantiator {
        id: clients
        model: Pulse.SourceOutputModel {}
        delegate: QtObject {
            required property var model
            readonly property var stream: model.PulseObject
            readonly property bool live: {
                if (!stream || stream.virtualStream || stream.corked || stream.muted) return false
                for (let i = 0; i < sources.count; ++i) {
                    if (microphone.current(sources.objectAt(i), stream)) return true
                }
                return false
            }
        }
    }
    readonly property bool recording: {
        for (let i = 0; i < clients.count; ++i) {
            if (active(clients.objectAt(i))) return true
        }
        return false
    }
}
