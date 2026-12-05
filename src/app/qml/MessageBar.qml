// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// The error band, first in the bottom slot of the files: what could not be done, and why, on a
// wash of the danger colour. It goes by itself, with Escape, or with Dismiss.
Rectangle {
    id: bar
    objectName: "message"

    required property FileOps ops
    readonly property bool wanted: ops.message.length > 0

    height: Theme.slotHeight
    color: Theme.dangerWash
    opacity: wanted ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Theme.appear; easing.type: Easing.OutCubic } }

    Accessible.role: Accessible.AlertMessage
    Accessible.name: ops.message

    Text {
        id: text
        objectName: "messageText"
        anchors {
            left: parent.left; leftMargin: Theme.spacing * 1.5
            right: dismiss.left; rightMargin: Theme.spacing
            verticalCenter: parent.verticalCenter
        }
        text: bar.ops.message
        elide: Text.ElideRight
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    Rectangle {
        id: dismiss
        objectName: "messageDismiss"
        anchors { right: parent.right; rightMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }
        width: dismissLabel.implicitWidth + Theme.spacing * 2
        height: 28
        radius: Theme.radiusSmall
        color: dismissMouse.containsMouse ? Theme.hoverRow : Theme.none
        border.width: 1
        border.color: Theme.outline

        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Dismiss the message")
        Accessible.onPressAction: bar.ops.dismissMessage()

        Text {
            id: dismissLabel
            anchors.centerIn: parent
            text: qsTr("Dismiss")
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        MouseArea {
            id: dismissMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: bar.ops.dismissMessage()
        }
    }
}
