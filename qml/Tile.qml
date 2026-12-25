// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

Rectangle {
    id: tile

    required property int mediaIndex
    required property real tileX
    required property real tileY
    required property real tileWidth
    required property real tileHeight
    required property url url
    required property string name
    required property bool isVideo
    required property bool isAnimated
    required property string thumbnail

    // On screen, so GIFs may move.
    property bool live: true
    // Starting a GIF takes a moment, so that waits until scrolling pauses.
    property bool scrolling: false
    property real volume: 1
    property bool highlighted: false

    // Whether this is the one video that plays inside the wall.
    property bool playingInline: false
    readonly property bool canStartGif: isAnimated && live && !scrolling
    property bool gifStarted: false
    readonly property bool videoRunning: inlineVideo.item !== null && inlineVideo.item.playing

    signal activated
    signal playRequested
    signal playbackFinished

    onCanStartGifChanged: {
        if (canStartGif)
            gifStarted = true
    }
    // Tiles are reused for other pictures while scrolling.
    onUrlChanged: {
        gifStarted = canStartGif
        if (playingInline)
            playbackFinished()
    }
    Component.onCompleted: gifStarted = canStartGif

    x: tileX
    y: tileY
    width: tileWidth
    height: tileHeight
    color: Qt.alpha(palette.text, 0.08)
    clip: playingInline // clipping every tile would slow down drawing

    Accessible.role: Accessible.Button
    Accessible.name: name
    Accessible.onPressAction: activated()

    Image {
        id: still
        anchors.fill: parent
        visible: gif.item?.status !== AnimatedImage.Ready
        source: tile.thumbnail
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }

    Loader {
        id: gif
        anchors.fill: parent
        active: tile.isAnimated && tile.gifStarted
        sourceComponent: AnimatedImage {
            source: tile.url
            fillMode: Image.PreserveAspectCrop
            cache: false // decoded frames of long GIFs would eat the memory
            mipmap: true
            paused: !tile.live
        }
    }

    Loader {
        id: inlineVideo
        anchors.fill: parent
        active: tile.playingInline
        sourceComponent: InlineVideo {
            source: tile.url
            volume: tile.volume
            onFinished: tile.playbackFinished()
        }
    }

    Rectangle {
        visible: tile.isVideo && (!tile.videoRunning || mouse.containsMouse)
        anchors.centerIn: parent
        width: Math.min(52, tile.height * 0.5)
        height: width
        radius: width / 2
        color: "#80000000"

        Image {
            anchors.centerIn: parent
            width: parent.width / 2
            height: width
            sourceSize: Qt.size(width, height)
            source: tile.videoRunning ? "../icons/pause.svg" : "../icons/play.svg"
        }
    }

    Rectangle {
        id: shade
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: caption.implicitHeight + 24
        opacity: mouse.containsMouse ? 1 : 0
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 1; color: "#b0000000" }
        }
        Behavior on opacity { NumberAnimation { duration: 120 } }

        Text {
            id: caption
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 8 }
            text: shade.opacity > 0 ? tile.name : ""
            textFormat: Text.PlainText
            color: "white"
            elide: Text.ElideMiddle
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border { width: 5; color: palette.highlight }
        opacity: tile.highlighted ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 400 } }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: {
            if (!tile.isVideo)
                tile.activated()
            else if (inlineVideo.item)
                inlineVideo.item.toggle()
            else
                tile.playRequested()
        }
        onDoubleClicked: {
            if (tile.isVideo)
                tile.activated()
        }
    }
}
