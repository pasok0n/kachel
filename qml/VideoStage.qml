// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia

// Shows a still frame until the user presses play.
Item {
    id: stage

    required property var media
    property real volume: 1
    property real volumeLevel: 1 // slider position belonging to `volume`
    property bool started: false
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState

    signal volumeLevelMoved(real level)

    function toggle() {
        if (playing) {
            player.pause()
        } else {
            started = true
            player.play()
        }
    }

    function clock(ms) {
        const total = Math.floor(ms / 1000)
        const pad = n => String(n).padStart(2, "0")
        const hours = Math.floor(total / 3600)
        const minutes = Math.floor(total / 60) % 60
        return hours > 0 ? `${hours}:${pad(minutes)}:${pad(total % 60)}` : `${minutes}:${pad(total % 60)}`
    }

    MediaPlayer {
        id: player
        source: stage.media.url
        videoOutput: output
        audioOutput: AudioOutput {
            id: audio
            volume: stage.volume
        }
    }

    VideoOutput {
        id: output
        anchors.fill: parent
        visible: stage.started
    }

    Image {
        anchors.fill: parent
        visible: !stage.started
        source: stage.media.thumbnail
        fillMode: Image.PreserveAspectFit
        asynchronous: true
    }

    MouseArea {
        anchors.fill: parent
        onClicked: stage.toggle()
    }

    IconButton {
        anchors.centerIn: parent
        width: 72
        height: 72
        visible: !stage.playing && player.error === MediaPlayer.NoError
        icon: "../icons/play.svg"
        label: qsTr("Play")
        onClicked: stage.toggle()
    }

    Text {
        anchors.centerIn: parent
        width: parent.width * 0.8
        visible: player.error !== MediaPlayer.NoError
        text: qsTr("This video can't be played.") + "\n" + player.errorString
        textFormat: Text.PlainText
        color: "white"
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 16 }
        height: 56
        radius: height / 2
        color: "#a0000000"

        // Swallow clicks next to the controls so they don't toggle playback.
        MouseArea { anchors.fill: parent }

        RowLayout {
            anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
            spacing: 12

            IconButton {
                icon: stage.playing ? "../icons/pause.svg" : "../icons/play.svg"
                label: stage.playing ? qsTr("Pause") : qsTr("Play")
                onClicked: stage.toggle()
            }
            Text {
                text: stage.clock(player.position)
                color: "white"
                font.features: { "tnum": 1 }
            }
            Slider {
                Layout.fillWidth: true
                focusPolicy: Qt.NoFocus // arrow keys belong to the viewer
                enabled: player.seekable
                to: Math.max(1, player.duration)
                value: player.position
                onMoved: {
                    stage.started = true
                    if (player.playbackState === MediaPlayer.StoppedState)
                        player.pause()
                    player.position = value
                }
            }
            Text {
                text: stage.clock(player.duration)
                color: "white"
                font.features: { "tnum": 1 }
            }
            IconButton {
                icon: audio.muted ? "../icons/sound-off.svg" : "../icons/sound-on.svg"
                label: audio.muted ? qsTr("Unmute") : qsTr("Mute")
                onClicked: audio.muted = !audio.muted
            }
            Slider {
                Layout.preferredWidth: stage.width > 640 ? 110 : 70
                Layout.rightMargin: 12
                focusPolicy: Qt.NoFocus
                opacity: audio.muted ? 0.5 : 1
                value: stage.volumeLevel
                Accessible.name: qsTr("Volume")
                onMoved: {
                    audio.muted = false
                    stage.volumeLevelMoved(value)
                }
            }
        }
    }
}
