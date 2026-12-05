// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// One line over the bottom of the files while something is selected: "3 of 8 selected, 1.2 MB,
// 212 GB free". The page shows through it a little; a thin line above sets it off. With nothing
// selected it is not there (the header says how many items the folder holds).
Rectangle {
    id: line
    objectName: "statusLine"

    required property Browser browser
    // What it says, whole.
    readonly property string text: browser.statusText

    height: Theme.statusLineHeight
    color: Theme.statusLine

    Accessible.role: Accessible.StatusBar
    Accessible.name: text

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 1
        color: Theme.divider
    }

    Row {
        anchors { left: parent.left; leftMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }

        Text {
            objectName: "selectionCount"
            text: line.browser.selectionText
            color: Theme.text
            font.pixelSize: Theme.fontSmall
        }
        Text {
            visible: line.browser.selectionDetail.length > 0
            text: ", " + line.browser.selectionDetail
            color: Theme.textMuted
            font.pixelSize: Theme.fontSmall
        }
    }
}
