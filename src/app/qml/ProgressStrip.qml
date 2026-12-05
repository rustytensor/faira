// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// The bottom slot while a file operation has run more than a second: one line on the page's
// colour, with a thin line above: what it does ("Copying 3 items to “Backup”"), the track, how
// far and how long is left ("42 %, 3 s left"), and Stop. Work that ends within a second never
// shows it.
Rectangle {
    id: strip
    objectName: "progress"

    required property FileOps ops
    // Wanted now; the error band, before it in the slot, may hold the slot meanwhile.
    readonly property bool wanted: ops.showProgress
    property bool held: false

    height: Theme.slotHeight
    color: Theme.background
    opacity: wanted && !held ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Theme.appear; easing.type: Easing.OutCubic } }

    Accessible.role: Accessible.ProgressBar
    Accessible.name: ops.progressTitle
    Accessible.description: ops.progressDetail

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Text {
        id: title
        anchors { left: parent.left; leftMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }
        width: Math.min(implicitWidth, strip.width * 0.4)
        text: strip.ops.progressTitle
        elide: Text.ElideMiddle
        color: Theme.text
        font.pixelSize: Theme.fontNormal
    }

    Rectangle {
        id: track
        objectName: "progressTrack"
        anchors {
            left: title.right; leftMargin: Theme.spacing
            right: detail.left; rightMargin: Theme.spacing
            verticalCenter: parent.verticalCenter
        }
        height: 6
        radius: 3
        color: Theme.track

        Rectangle {
            width: parent.width * strip.ops.progressFraction
            height: parent.height
            radius: parent.radius
            color: Theme.accent
            Behavior on width { NumberAnimation { duration: Theme.appear } }
        }
    }

    Text {
        id: detail
        objectName: "progressDetail"
        anchors { right: stop.left; rightMargin: Theme.spacing; verticalCenter: parent.verticalCenter }
        text: strip.ops.progressDetail
        color: Theme.textMuted
        font.pixelSize: Theme.fontSmall
    }

    Rectangle {
        id: stop
        objectName: "stopButton"

        anchors { right: parent.right; rightMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }
        width: stopLabel.implicitWidth + Theme.spacing * 2
        height: 28
        radius: Theme.radiusSmall
        color: stopMouse.containsMouse ? Theme.hoverRow : Theme.background
        border.width: 1
        border.color: Theme.outline
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        opacity: strip.ops.stopping ? 0.55 : 1

        Accessible.role: Accessible.Button
        Accessible.name: stopLabel.text
        Accessible.onPressAction: if (!strip.ops.stopping) strip.ops.stop()

        Text {
            id: stopLabel
            anchors.centerIn: parent
            text: strip.ops.stopping ? qsTr("Stopping") : qsTr("Stop")
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        MouseArea {
            id: stopMouse
            anchors.fill: parent
            hoverEnabled: true
            enabled: !strip.ops.stopping
            onClicked: strip.ops.stop()
        }
    }
}
