// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// The trash, in the folder's place, drawn as the plain list: everything in the home trash and in
// each drive's own, with the folder it came from and when it was deleted. With a row chosen,
// Restore and Delete for Good show in the bottom slot (Return and Delete do the same, and the
// context menu has both); Empty Trash is in the header while the trash holds anything.
Rectangle {
    id: view
    objectName: "trashView"

    required property Browser browser

    color: Theme.content

    // A button of the bottom slot: its label on the page, a thin outline.
    component SlotButton: Rectangle {
        id: button

        property string label
        property bool danger: false
        signal clicked()

        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: button.clicked()

        width: text.implicitWidth + Theme.spacing * 2
        height: Theme.buttonHeight
        radius: Theme.radiusSmall
        color: mouse.containsMouse ? Theme.hoverRow : Theme.background
        border.width: 1
        border.color: danger ? Theme.danger : Theme.outline
        Behavior on color { ColorAnimation { duration: Theme.quick } }

        Text {
            id: text
            anchors.centerIn: parent
            text: button.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: button.clicked()
        }
    }

    Item {
        objectName: "trashCard"
        anchors { fill: parent; topMargin: Theme.spaceSmall; bottomMargin: Theme.slotHeight }

        ListView {
            id: list
            objectName: "trash"

            anchors { fill: parent; leftMargin: Theme.spaceSmall; rightMargin: Theme.spaceSmall }
            clip: true
            model: view.browser.trash
            boundsBehavior: Flickable.StopAtBounds
            keyNavigationEnabled: false
            highlightFollowsCurrentItem: false
            currentIndex: -1

            delegate: PlaceRow {
                required property int index
                required property string name
                required property string originalFolder
                required property string deletedText
                required property bool isDir

                browser: view.browser
                width: list.width
                rowIndex: index
                title: name
                where: originalFolder
                whereName: "trashOrigin"
                when: deletedText
                whenName: "trashDeleted"
                isFolder: isDir
                chosen: view.browser.placeChosen
            }

            function followCursor() {
                if (currentIndex !== view.browser.placeRow)
                    currentIndex = view.browser.placeRow
                if (currentIndex >= 0)
                    positionViewAtIndex(currentIndex, ListView.Contain)
            }

            onCountChanged: followCursor()
            onCurrentIndexChanged: if (currentIndex !== view.browser.placeRow) currentIndex = view.browser.placeRow
            onHeightChanged: if (visible) view.browser.pageRows = Math.max(1, Math.floor(height / Theme.rowHeight) - 1)
            Component.onCompleted: followCursor()

            Connections {
                target: view.browser
                function onPlaceRowChanged() { list.followCursor() }
            }
        }
    }

    // The chosen row's actions, in the bottom slot.
    Row {
        anchors {
            right: parent.right; rightMargin: Theme.spacing * 1.5
            bottom: parent.bottom; bottomMargin: (Theme.slotHeight - Theme.buttonHeight) / 2
        }
        spacing: Theme.spaceMedium
        visible: view.browser.placeChosen

        SlotButton {
            objectName: "restoreButton"
            label: qsTr("Restore")
            onClicked: view.browser.restoreRow(view.browser.placeRow)
        }
        SlotButton {
            objectName: "deleteForGoodButton"
            label: qsTr("Delete for Good")
            danger: true
            onClicked: view.browser.deleteRowForGood(view.browser.placeRow)
        }
    }
}
