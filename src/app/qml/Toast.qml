// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// A short note after an action (moved to the trash, pasted, a new folder, restored), with Undo:
// a card at the bottom of the files, in the middle. It stays six seconds, longer while the pointer
// is on it; a new one takes its place. Undo undoes that action (Edit > Undo for a file
// operation; a pin is unpinned).
Rectangle {
    id: toast
    objectName: "toast"

    required property Browser browser
    // Raised and not yet gone (it fades in and out; `visible` follows the fade).
    property bool shown: false
    // Something before it in the bottom slot (the error band, the progress strip) holds the
    // slot: the toast waits, and its six seconds start once it shows.
    property bool held: false

    function dismiss() { shown = false }
    function undoIt() {
        dismiss()
        browser.ops.undoToast()
    }

    // The widest it may be: the files less a margin on each side.
    readonly property real room: parent ? parent.width - Theme.spacing * 2 : 0

    width: row.implicitWidth + Theme.spacing * 2
    height: Theme.toastHeight
    radius: Theme.radius
    color: Theme.card
    border.color: Theme.cardBorder
    border.width: 1
    opacity: shown && !held ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Theme.appear; easing.type: Easing.OutCubic } }

    Accessible.role: Accessible.AlertMessage
    Accessible.name: message.text

    Connections {
        target: toast.browser.ops
        function onToastChanged() {
            if (toast.browser.ops.toastText.length === 0)
                return
            toast.shown = true
            stay.restart()
        }
    }

    onHeldChanged: if (!held && shown) stay.restart()

    Timer {
        id: stay
        interval: Theme.toastTime
        onTriggered: {
            if (hover.hovered || toast.held)
                restart()
            else
                toast.dismiss()
        }
    }

    HoverHandler { id: hover }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.spacing

        Text {
            id: message
            objectName: "toastText"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, Math.min(implicitWidth, toast.room - undo.implicitWidth - Theme.spacing * 3))
            text: toast.browser.ops.toastText
            elide: Text.ElideMiddle
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        Text {
            id: undo
            objectName: "toastUndo"
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Undo")
            color: Theme.cardLink
            font.pixelSize: Theme.fontNormal
            font.weight: Font.DemiBold
            font.underline: undoMouse.containsMouse

            Accessible.role: Accessible.Button
            Accessible.name: text
            Accessible.onPressAction: toast.undoIt()

            MouseArea {
                id: undoMouse
                anchors { fill: parent; margins: -6 }
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: toast.undoIt()
            }
        }
    }
}
