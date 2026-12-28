// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtMultimedia

Video {
    id: player
    required property url localFile
    readonly property bool failed: error !== MediaPlayer.NoError
    readonly property string info: duration > 0 ? clock(position) + "  /  " + clock(duration) : ""
    function clock(ms) {
        const secs = Math.floor(ms / 1000)
        return Math.floor(secs / 60) + ":" + String(secs % 60).padStart(2, "0")
    }
    source: localFile
    muted: true
    autoPlay: true
    endOfStreamPolicy: VideoOutput.KeepLastFrame
    TapHandler { onTapped: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play() }
    Shortcut { sequence: "Left"; onActivated: player.seek(Math.max(0, player.position - 5000)) }
    Shortcut { sequence: "Right"; onActivated: player.seek(Math.min(player.duration, player.position + 5000)) }
}
