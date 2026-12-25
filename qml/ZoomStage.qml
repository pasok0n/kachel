// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

// A picture fitted to the window. Wheel zooms at the cursor, dragging pans,
// double-click switches between fitted and 100 %.
Item {
    id: stage

    required property var media

    readonly property real fitWidth: Math.min(width, height * media.aspect)
    readonly property real maximumZoom: 20
    property real zoom: 1
    property real panX: 0
    property real panY: 0

    function zoomAt(point, wanted) {
        const target = Math.max(1, Math.min(maximumZoom, wanted))
        const ratio = target / zoom
        const dx = point.x - width / 2
        const dy = point.y - height / 2
        zoom = target
        moveTo(dx - (dx - panX) * ratio, dy - (dy - panY) * ratio)
    }

    // Keeps the picture from being dragged out of the window.
    function moveTo(x, y) {
        const limitX = Math.max(0, (picture.width * zoom - width) / 2)
        const limitY = Math.max(0, (picture.height * zoom - height) / 2)
        panX = Math.max(-limitX, Math.min(limitX, x))
        panY = Math.max(-limitY, Math.min(limitY, y))
    }

    onWidthChanged: moveTo(panX, panY)
    onHeightChanged: moveTo(panX, panY)

    Item {
        id: picture

        // Pictures smaller than the window are shown at their own size.
        readonly property real naturalWidth: full.item && full.item.implicitWidth > 0
                                             ? full.item.implicitWidth / Screen.devicePixelRatio : 0

        width: naturalWidth > 0 ? Math.min(stage.fitWidth, naturalWidth) : stage.fitWidth
        height: width / stage.media.aspect
        x: (stage.width - width) / 2 + stage.panX
        y: (stage.height - height) / 2 + stage.panY
        scale: stage.zoom

        Image {
            anchors.fill: parent
            visible: !full.item || full.item.status !== Image.Ready
            source: stage.media.thumbnail
            asynchronous: true
        }

        Loader {
            id: full
            anchors.fill: parent
            sourceComponent: stage.media.animated ? animated : still
        }

        Component {
            id: still
            Image {
                source: stage.media.url
                asynchronous: true
                autoTransform: true
                cache: false
                mipmap: true
            }
        }

        Component {
            id: animated
            AnimatedImage {
                source: stage.media.url
                cache: false
                mipmap: true
            }
        }
    }

    Text {
        anchors.centerIn: parent
        visible: full.item && full.item.status === Image.Error
        text: qsTr("This picture can't be displayed.")
        color: "white"
    }

    MouseArea {
        anchors.fill: parent

        property point pressedAt
        property point panAtPress

        cursorShape: stage.zoom > 1 ? (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
        onPressed: mouse => {
            pressedAt = Qt.point(mouse.x, mouse.y)
            panAtPress = Qt.point(stage.panX, stage.panY)
        }
        onPositionChanged: mouse => stage.moveTo(panAtPress.x + mouse.x - pressedAt.x,
                                                 panAtPress.y + mouse.y - pressedAt.y)
        onDoubleClicked: mouse => {
            const actualSize = picture.naturalWidth > 0 ? picture.naturalWidth / picture.width : 1
            stage.zoomAt(Qt.point(mouse.x, mouse.y), stage.zoom > 1 ? 1 : Math.max(2, actualSize))
        }
        onWheel: wheel => stage.zoomAt(Qt.point(wheel.x, wheel.y),
                                       stage.zoom * Math.pow(1.0015, wheel.angleDelta.y))
    }
}
