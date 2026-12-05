// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// One row of a column in the columns view: icon and name, and a mark for folders.
Rectangle {
    id: row
    objectName: "columnRow"

    required property Browser browser
    required property int index
    required property string name
    required property bool isDir
    required property bool hidden
    required property string category
    required property string path
    required property bool selected

    // Whether the keys are in this row's column.
    property bool active: false

    readonly property bool current: ListView.isCurrentItem
    // Chosen rows, and the cursor in the column the keys are in, are filled alike.
    readonly property bool lit: selected || (current && active)

    Accessible.role: Accessible.ListItem
    Accessible.name: name
    Accessible.selected: selected || current

    height: Theme.rowHeight
    color: row.lit ? Theme.none
                   : current ? Theme.restingRow : (mouse.containsMouse ? Theme.hoverRow : Theme.none)
    Behavior on color { ColorAnimation { duration: Theme.quick } }

    Rectangle {
        objectName: "rowFill"
        anchors.fill: parent
        visible: row.lit
        color: Theme.selectedRow
    }
    Rectangle {
        objectName: "rowStripe"
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
        width: Theme.stripe
        visible: row.lit
        color: Theme.selectedStripe
    }

    FileIcon {
        id: icon
        x: Theme.spacing
        anchors.verticalCenter: parent.verticalCenter
        category: row.category
        customSource: row.browser.customIconSource(row.path, row.browser.iconsRevision)
        themeSource: row.browser.themeIconSource(row.path, row.isDir, row.browser.iconsRevision)
        opacity: row.hidden ? 0.55 : 1
    }

    Text {
        anchors {
            left: icon.right; leftMargin: Theme.spacing * 0.75
            right: mark.left; rightMargin: Theme.spacing / 2
            verticalCenter: parent.verticalCenter
        }
        text: row.name
        elide: Text.ElideMiddle
        color: row.lit ? Theme.selectedText : row.hidden ? Theme.textMuted : Theme.text
        font.pixelSize: Theme.fontNormal
    }

    // A folder's mark: a small drawn chevron.
    ChromeIcon {
        id: mark
        objectName: "folderMark"
        anchors { right: parent.right; rightMargin: Theme.spacing - 4; verticalCenter: parent.verticalCenter }
        name: "chevron"
        opacity: row.isDir ? 1 : 0
        color: row.lit ? Theme.selectedText : Theme.textMuted
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
    }
}
