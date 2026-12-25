// SPDX-License-Identifier: GPL-2.0-or-later

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Gallery

ApplicationWindow {
    id: window

    required property MediaLibrary library
    property int visibilityBefore: Window.Windowed
    // The tile whose video plays inside the wall. Null again once it is gone.
    property Tile playingTile: null
    // Loudness is perceived roughly logarithmically; squaring makes the slider feel even.
    readonly property real videoVolume: volumeSlider.value * volumeSlider.value

    function toggleFullScreen() {
        if (visibility === Window.FullScreen) {
            visibility = visibilityBefore
        } else {
            visibilityBefore = visibility
            visibility = Window.FullScreen
        }
    }

    function scrollTo(y) {
        wheelGlide.stop()
        wall.contentY = Math.max(0, Math.min(wall.contentHeight - wall.height, y))
    }

    width: 1200
    height: 800
    minimumWidth: 560
    minimumHeight: 320
    visible: true
    title: viewer.open ? viewer.media.name : library.folder
    color: palette.base

    Settings {
        id: settings
        property bool showHidden: false
        property alias mode: wallModel.mode
        property alias tileSize: sizeSlider.value
        property alias volume: volumeSlider.value
        property alias windowWidth: window.width
        property alias windowHeight: window.height
    }

    Shortcut {
        sequences: [StandardKey.Refresh]
        enabled: !viewer.open
        onActivated: window.library.refresh()
    }
    Shortcut {
        sequence: "Ctrl+H"
        enabled: !viewer.open
        onActivated: settings.showHidden = !settings.showHidden
    }
    Shortcut {
        sequences: [StandardKey.Quit]
        onActivated: Qt.quit()
    }

    Binding {
        target: window.library
        property: "showHidden"
        value: settings.showHidden
    }

    Binding {
        target: window.library
        property: "acceptUpdates"
        value: wall.contentY < 1 && !wall.scrolling && !viewer.open
    }

    // New pictures wait here, because adding them would move everything in view.
    Rectangle {
        id: news

        readonly property int count: window.library.newCount
        readonly property bool open: count > 0 && !viewer.open
        property bool jumping: false
        // Indexes of the items to point out after jumping to them.
        property var highlighted: []

        // Items count as seen once they are on screen.
        function checkSeen() {
            if (jumping || viewer.open || count === 0)
                return
            for (const index of wallModel.itemsInView())
                window.library.markSeen(index)
        }

        anchors.horizontalCenter: parent.horizontalCenter
        // Always clear of the area that opens the toolbar, so it never moves
        // away from the cursor.
        y: open ? barArea.height + 8 : -height
        visible: y > -height
        z: 1
        width: newsRow.implicitWidth
        height: 40
        radius: height / 2
        color: newsMouse.containsMouse ? Qt.lighter(palette.highlight, 1.1) : palette.highlight
        Behavior on y { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

        Accessible.role: Accessible.Button
        Accessible.name: newsText.text
        Accessible.onPressAction: showNews()

        function showNews() {
            jumping = true
            window.library.applyUpdate()
            const index = window.library.firstNew
            const tile = wallModel.tileRect(index)
            const atTop = tile.y < wall.height / 2
            wall.cancelFlick()
            window.scrollTo(atTop ? 0 : tile.y + tile.height / 2 - wall.height / 2)
            highlighted = window.library.markSeen(index)
            highlightTime.restart()
            jumping = false
            checkSeen()
        }

        Timer {
            id: highlightTime
            interval: 2500
            onTriggered: news.highlighted = []
        }

        Connections {
            target: window.library
            function onItemsReplaced() { news.highlighted = [] }
            function onUpdateApplied() { news.checkSeen() }
        }

        MouseArea {
            id: newsMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: news.showNews()
        }

        Row {
            id: newsRow
            height: parent.height
            leftPadding: 18
            rightPadding: 6
            spacing: 10

            Text {
                id: newsText
                // Keeps the last number while sliding away.
                property int shown: 0
                property bool atTop: true
                Binding on shown {
                    when: news.count > 0
                    value: news.count
                    restoreMode: Binding.RestoreNone
                }
                Binding on atTop {
                    when: news.count > 0
                    // Mentions contentHeight to follow changes of the layout.
                    value: wallModel.contentHeight >= 0
                           && wallModel.tileRect(window.library.firstNew).y < wall.height / 2
                    restoreMode: Binding.RestoreNone
                }
                anchors.verticalCenter: parent.verticalCenter
                text: (shown === 1 ? qsTr("1 new item added") : qsTr("%1 new items added").arg(shown))
                      + "  ·  " + (atTop ? qsTr("Go to top") : qsTr("Show"))
                color: palette.highlightedText
                font.bold: true
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                width: 28
                height: 28
                icon: "../icons/close.svg"
                label: qsTr("Dismiss")
                onClicked: window.library.dismissNews()
            }
        }
    }

    // The toolbar hides above the window until the cursor reaches the top edge.
    Item {
        id: barArea

        readonly property bool open: (barHover.hovered && !scrollBar.pressed)
                                     || introduction.running
                                     || sizeSlider.pressed || volumeSlider.pressed

        // Leaves the scroll bar free, so it can be grabbed at the very top.
        anchors { left: parent.left; right: scrollBar.left; top: parent.top }
        height: bar.height
        z: 1
        visible: !viewer.open

        HoverHandler { id: barHover }

        // Show it briefly at startup, so people know it is there.
        Timer {
            id: introduction
            interval: 2500
            running: true
        }

        ToolBar {
            id: bar
            width: parent.width
            y: barArea.open ? 0 : -height
            visible: y > -height
            Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 8

                ButtonGroup { id: modes }
                ToolButton {
                    text: qsTr("Masonry")
                    checkable: true
                    checked: wallModel.mode === WallModel.Masonry
                    ButtonGroup.group: modes
                    focusPolicy: Qt.NoFocus
                    onClicked: wallModel.mode = WallModel.Masonry
                }
                ToolButton {
                    text: qsTr("Justified")
                    checkable: true
                    checked: wallModel.mode === WallModel.Justified
                    ButtonGroup.group: modes
                    focusPolicy: Qt.NoFocus
                    onClicked: wallModel.mode = WallModel.Justified
                }
                CheckBox {
                    text: window.width > 760 ? qsTr("Hidden files") : qsTr("Hidden")
                    checked: settings.showHidden
                    focusPolicy: Qt.NoFocus
                    onToggled: settings.showHidden = checked
                }

                Item { Layout.fillWidth: true }

                BusyIndicator {
                    running: window.library.scanning
                    visible: running
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                }
                Label {
                    visible: window.width > 760
                    text: qsTr("%n item(s)", "", window.library.count)
                }
                Label {
                    text: qsTr("Size")
                    Layout.leftMargin: 12
                }
                Slider {
                    id: sizeSlider
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    Layout.maximumWidth: 150
                    focusPolicy: Qt.NoFocus
                    from: 120
                    to: 520
                    value: 260
                }
                Label {
                    text: qsTr("Volume")
                    Layout.leftMargin: 12
                }
                Slider {
                    id: volumeSlider
                    Layout.fillWidth: true
                    Layout.minimumWidth: 40
                    Layout.maximumWidth: 120
                    focusPolicy: Qt.NoFocus
                    value: 1
                }
            }
        }
    }

    Flickable {
        id: wall

        anchors { left: parent.left; right: scrollBar.left; top: parent.top; bottom: parent.bottom }
        contentWidth: width
        contentHeight: wallModel.contentHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        focus: true
        ScrollBar.vertical: scrollBar

        // Not simply scrollPause.running: restart() turns that off for a moment.
        property bool scrolling: false
        onScrollingChanged: {
            window.library.holdWork = scrolling
            if (!scrolling)
                news.checkSeen()
        }
        onContentYChanged: {
            scrolling = true
            scrollPause.restart()
        }

        // Flickable treats the wheel like a finger flicking the page, which only
        // feels right with the scroll events macOS sends. Elsewhere, a touchpad
        // moves the wall directly and a wheel notch glides a fixed distance.
        WheelHandler {
            enabled: Qt.platform.os !== "osx"
            target: null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => {
                const end = Math.max(0, wall.contentHeight - wall.height)
                const limit = y => Math.max(0, Math.min(end, y))
                wall.cancelFlick()
                // Since Qt 6.12, mouse wheels report a few pixels per notch on
                // Wayland as well, and Plasma's gesture support makes Qt label
                // every mouse as a touchpad there. Only the scroll phase, which
                // wheels lack, is reliable. X11 has no phases but correct types.
                const touchpad = Qt.platform.pluginName === "xcb"
                               ? event.device.type === PointerDevice.TouchPad
                               : event.phase !== Qt.NoScrollPhase
                if (touchpad && event.pixelDelta.y !== 0) {
                    wheelGlide.stop()
                    wall.contentY = limit(wall.contentY - event.pixelDelta.y)
                    return
                }
                const notch = 50 * Application.styleHints.wheelScrollLines
                const from = wheelGlide.running ? wheelGlide.to : wall.contentY
                const to = limit(from - event.angleDelta.y / 120 * notch)
                wheelGlide.stop()
                wheelGlide.from = wall.contentY
                wheelGlide.to = to
                wheelGlide.start()
            }
        }

        NumberAnimation {
            id: wheelGlide
            target: wall
            property: "contentY"
            duration: 160
            easing.type: Easing.OutCubic
        }
        onMovementStarted: wheelGlide.stop()

        Timer {
            id: scrollPause
            interval: 200
            onTriggered: wall.scrolling = false
        }

        Keys.onPressed: event => {
            event.accepted = true
            switch (event.key) {
            case Qt.Key_Down: window.scrollTo(contentY + 120); break
            case Qt.Key_Up: window.scrollTo(contentY - 120); break
            case Qt.Key_Space:
            case Qt.Key_PageDown: window.scrollTo(contentY + height * 0.9); break
            case Qt.Key_PageUp: window.scrollTo(contentY - height * 0.9); break
            case Qt.Key_Home: window.scrollTo(0); break
            case Qt.Key_End: window.scrollTo(contentHeight); break
            case Qt.Key_F11: window.toggleFullScreen(); break
            default: event.accepted = false
            }
        }

        Repeater {
            model: WallModel {
                id: wallModel
                library: window.library
                width: wall.width
                tileSize: sizeSlider.value
                pixelRatio: window.Screen.devicePixelRatio
                viewportY: wall.contentY
                viewportHeight: wall.height
                onScrollRequested: y => {
                    wheelGlide.stop()
                    wall.contentY = y
                }
            }

            Tile {
                live: !viewer.open && window.visibility !== Window.Minimized
                      && y < wall.contentY + wall.height && y + height > wall.contentY
                scrolling: wall.scrolling
                highlighted: news.highlighted.includes(mediaIndex)
                volume: window.videoVolume
                playingInline: window.playingTile === this
                onActivated: viewer.show(mediaIndex)
                onPlayRequested: window.playingTile = this
                onPlaybackFinished: window.playingTile = null
                // Scrolled out of view, or the viewer was opened.
                onLiveChanged: {
                    if (!live && playingInline)
                        window.playingTile = null
                }
            }
        }
    }

    ScrollBar {
        id: scrollBar
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        policy: ScrollBar.AlwaysOn
        onPressedChanged: wheelGlide.stop()
        visible: wall.contentHeight > wall.height
    }

    Label {
        anchors.centerIn: parent
        visible: !window.library.scanning && window.library.count === 0
        text: qsTr("No images or videos in %1").arg(window.library.folder)
        textFormat: Text.PlainText
        opacity: 0.7
    }

    Viewer {
        id: viewer
        anchors.fill: parent
        library: window.library
        volume: window.videoVolume
        volumeLevel: volumeSlider.value
        onVolumeLevelMoved: level => volumeSlider.value = level
        z: 2

        onFullScreenToggled: window.toggleFullScreen()
        onIndexChanged: {
            // Follow along, so closing returns to the picture just viewed.
            if (index < 0) {
                wall.forceActiveFocus()
                news.checkSeen()
                return
            }
            const tile = wallModel.tileRect(index)
            if (tile.y < wall.contentY || tile.y + tile.height > wall.contentY + wall.height)
                window.scrollTo(tile.y + tile.height / 2 - wall.height / 2)
        }
    }
}
