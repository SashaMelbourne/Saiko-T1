pragma ComponentBehavior: Bound
import QtQuick
import org.kde.plasma.private.mpris as Mpris

Item {
    id: media
    signal notice(string title, string icon, string art)
    Mpris.Mpris2Model { id: model }
    readonly property var player: model.currentPlayer
    readonly property string title: player?.track?.trim() ?? ""
    readonly property string artist: player?.artist?.trim() ?? ""
    readonly property bool playing: player?.playbackStatus === Mpris.PlaybackStatus.Playing
    readonly property string key: title ? title + "\n" + artist : ""
    property string last: ""
    property bool ready: false
    onKeyChanged: settle.restart()
    onPlayingChanged: if (playing) settle.restart()
    Timer {
        // Ignore the track already playing when Plasma or the preference starts.
        interval: 1350
        running: true
        onTriggered: { media.last = media.key; media.ready = true }
    }
    Timer {
        id: settle
        interval: 320
        onTriggered: {
            if (!media.ready || !media.playing || !media.key || media.last === media.key) return
            media.last = media.key
            const text = media.title + (media.artist && media.artist !== media.title ? "  ·  " + media.artist : "")
            // Never fetch a remote cover on behalf of an untrusted player.
            const art = String(media.player?.artUrl ?? "")
            media.notice(text, "media-playback-start-symbolic", /^file:\/\/\//i.test(art) ? art : "")
        }
    }
}
