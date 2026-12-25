// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtMultimedia

// Plays a video inside its tile, starting as soon as it is created.
Item {
    id: inline

    required property url source
    property real volume: 1
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState

    // Reached the end, or can't be played.
    signal finished

    function toggle() {
        if (playing)
            player.pause()
        else
            player.play()
    }

    MediaPlayer {
        id: player
        source: inline.source
        videoOutput: output
        audioOutput: AudioOutput { volume: inline.volume }
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.EndOfMedia)
                inline.finished()
        }
        onErrorOccurred: inline.finished()
        Component.onCompleted: play()
    }

    VideoOutput {
        id: output
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectCrop
    }
}
