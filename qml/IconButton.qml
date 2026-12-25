// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

// Round white-on-dark button for use on top of pictures.
Rectangle {
    id: button

    property url icon
    property string label
    signal clicked

    implicitWidth: 40
    implicitHeight: 40
    radius: width / 2
    color: mouse.pressed ? "#c0000000" : mouse.containsMouse ? "#a0000000" : "#70000000"

    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: clicked()

    Image {
        anchors.centerIn: parent
        width: Math.round(button.width * 0.55)
        height: width
        sourceSize: Qt.size(width, height)
        source: button.icon
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: button.clicked()
    }
}
