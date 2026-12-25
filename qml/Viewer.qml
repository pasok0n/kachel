// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import Gallery

// Full-window view of a single picture or video.
Rectangle {
    id: viewer

    required property MediaLibrary library
    property real volume: 1
    property real volumeLevel: 1
    property int index: -1
    readonly property bool open: index >= 0

    signal fullScreenToggled
    signal volumeLevelMoved(real level)

    // Not a binding: a late change to the library must not restart a video.
    property var media: ({})

    function show(newIndex) {
        if (newIndex < 0 || newIndex >= library.count)
            return
        stage.sourceComponent = undefined
        media = library.get(newIndex)
        index = newIndex
        stage.sourceComponent = media.video ? video : picture
        forceActiveFocus()
    }

    function close() {
        stage.sourceComponent = undefined
        index = -1
    }

    visible: open
    color: "#101010"

    Keys.onPressed: event => {
        event.accepted = true
        switch (event.key) {
        case Qt.Key_Left: show(index - 1); break
        case Qt.Key_Right: show(index + 1); break
        case Qt.Key_Escape: close(); break
        case Qt.Key_F:
        case Qt.Key_F11: fullScreenToggled(); break
        case Qt.Key_Space:
            if (media.video)
                stage.item.toggle()
            else
                show(index + 1)
            break
        default: event.accepted = false
        }
    }

    // Keep hover and clicks away from the wall underneath.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    Loader {
        id: stage
        anchors.fill: parent
    }

    Component {
        id: picture
        ZoomStage { media: viewer.media }
    }

    Component {
        id: video
        VideoStage {
            media: viewer.media
            volume: viewer.volume
            volumeLevel: viewer.volumeLevel
            onVolumeLevelMoved: level => viewer.volumeLevelMoved(level)
        }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 72
        gradient: Gradient {
            GradientStop { position: 0; color: "#a0000000" }
            GradientStop { position: 1; color: "transparent" }
        }

        Text {
            anchors { left: parent.left; right: closeButton.left; verticalCenter: closeButton.verticalCenter; margins: 16 }
            text: qsTr("%1  (%2 of %3)").arg(viewer.media.name ?? "").arg(viewer.index + 1).arg(viewer.library.count)
            textFormat: Text.PlainText
            color: "white"
            elide: Text.ElideMiddle
        }
        IconButton {
            id: closeButton
            anchors { right: parent.right; top: parent.top; margins: 12 }
            icon: "../icons/close.svg"
            label: qsTr("Close")
            onClicked: viewer.close()
        }
    }

    IconButton {
        anchors { left: parent.left; verticalCenter: parent.verticalCenter; margins: 12 }
        visible: viewer.index > 0
        icon: "../icons/previous.svg"
        label: qsTr("Previous")
        onClicked: viewer.show(viewer.index - 1)
    }
    IconButton {
        anchors { right: parent.right; verticalCenter: parent.verticalCenter; margins: 12 }
        visible: viewer.index + 1 < viewer.library.count
        icon: "../icons/next.svg"
        label: qsTr("Next")
        onClicked: viewer.show(viewer.index + 1)
    }
}
