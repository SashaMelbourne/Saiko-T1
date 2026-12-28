pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.private.volume as PA
import "Language.js" as Lang

QtObject {
    readonly property PA.SinkModel outputs: PA.SinkModel {}
    readonly property var sink: PA.PreferredDevice.sink
    readonly property bool available: !!sink && sink.name !== "auto_null"
    readonly property bool muted: !!sink?.muted
    readonly property string title: available ? sink.description : Lang.pick("Аудиовыход", "Audio output")
    // The volume plugin registers its constants at runtime, outside .qmltypes.
    // qmllint disable unresolved-type missing-property
    readonly property int normalVolume: PA.PulseAudio.NormalVolume
    // qmllint enable unresolved-type missing-property
    readonly property real percent: available ? Math.round(100 * sink.volume / normalVolume) : 0
    function mute() { if (available) sink.muted = !sink.muted }
    function volume(value) {
        if (!available) return
        sink.volume = Math.round(value * normalVolume / 100)
        if (value > 0 && sink.muted) sink.muted = false
    }
}
