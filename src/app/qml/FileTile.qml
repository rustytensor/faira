// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// One tile of the grid view: a large icon, or the file's picture, with the name below it on up
// to two lines. A picture is fitted into the box of the thumbnail size, whole, in a thin frame
// so a dark one keeps its edge; it takes the icon's place once it is made (on worker threads; a
// tile scrolled away drops its request). A chosen tile, and the cursor's, are filled with the
// selection colour, a chosen one with a thin accent border too.
Item {
    id: tile
    objectName: "fileTile"

    required property Browser browser
    required property int index
    required property string name
    required property bool hidden
    required property string category
    required property string path
    required property bool isDir
    required property var modified
    required property bool selected

    readonly property bool current: GridView.isCurrentItem
    readonly property bool lit: selected || current
    // The box a picture is fitted into, and the size of the other icons.
    readonly property int pictureSize: browser.prefs.thumbnailSize
    readonly property int iconSize: browser.prefs.thumbnailIconSize

    Accessible.role: Accessible.ListItem
    Accessible.name: name
    Accessible.selected: selected || current
    Accessible.onPressAction: browser.clickRow(index)

    Rectangle {
        objectName: "tileFill"
        anchors { fill: parent; margins: 3 }
        radius: Theme.radiusSmall
        visible: tile.lit
        color: Theme.selectedRow
        border.width: tile.selected ? 1 : 0
        border.color: Theme.accent
    }
    Rectangle {
        anchors { fill: parent; margins: 3 }
        radius: Theme.radiusSmall
        visible: !tile.lit && mouse.containsMouse
        color: Theme.hoverRow
    }

    // The box of the thumbnail size, with the icon or the picture in its middle.
    Item {
        id: box
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 6 }
        width: tile.pictureSize
        height: tile.pictureSize

        FileIcon {
            id: icon
            anchors.centerIn: parent
            size: tile.iconSize
            category: tile.category
            customSource: tile.browser.customIconSource(tile.path, tile.browser.iconsRevision)
            themeSource: tile.browser.themeIconSource(tile.path, tile.isDir, tile.browser.iconsRevision)
            opacity: tile.hidden ? 0.55 : 1
            visible: !thumbnail.shown
        }

        Image {
            id: thumbnail
            objectName: "thumbnail"

            readonly property bool shown: status === Image.Ready && implicitWidth > 0

            anchors.fill: parent
            // A chosen icon is shown instead of the thumbnail, and none while thumbnails are off.
            source: icon.customSource.length > 0 || !tile.browser.prefs.thumbnails ? "" : tile.browser.thumbnailSource(tile.path, tile.isDir, tile.modified)
            sourceSize { width: tile.pictureSize * 2; height: tile.pictureSize * 2 }
            asynchronous: true
            fillMode: Image.PreserveAspectFit
            smooth: true
            opacity: tile.hidden ? 0.55 : 1
            visible: shown
        }

        // A thin frame around the picture as it is drawn.
        Rectangle {
            objectName: "thumbnailFrame"
            visible: thumbnail.shown
            x: Math.round((parent.width - thumbnail.paintedWidth) / 2) - 1
            y: Math.round((parent.height - thumbnail.paintedHeight) / 2) - 1
            width: Math.round(thumbnail.paintedWidth) + 2
            height: Math.round(thumbnail.paintedHeight) + 2
            radius: 4
            color: Theme.none
            border.width: 1
            border.color: Theme.divider
        }
    }

    // The name on up to two lines: the first as much as fits (broken after a space, a dot, a dash
    // or an underscore where there is one), the rest on the second, shortened in its middle.
    FontMetrics {
        id: metrics
        font.pixelSize: Theme.fontSmall
    }
    function nameLines(text, room) {
        if (metrics.advanceWidth(text) <= room)
            return [text, ""]
        let low = 1
        let high = text.length
        while (low < high) {
            const middle = Math.ceil((low + high) / 2)
            if (metrics.advanceWidth(text.slice(0, middle)) <= room)
                low = middle
            else
                high = middle - 1
        }
        const head = text.slice(0, low)
        const breakAt = Math.max(head.lastIndexOf(" "), head.lastIndexOf("."),
                                 head.lastIndexOf("-"), head.lastIndexOf("_"))
        const cut = breakAt >= low / 2 ? breakAt + 1 : low
        return [text.slice(0, cut), text.slice(cut)]
    }
    readonly property real nameRoom: width - Theme.spacing
    readonly property var lines: nameLines(name, nameRoom)

    Column {
        anchors { top: box.bottom; topMargin: 4; horizontalCenter: parent.horizontalCenter }
        width: tile.nameRoom

        Text {
            width: parent.width
            text: tile.lines[0]
            horizontalAlignment: Text.AlignHCenter
            color: tile.lit ? Theme.selectedText : tile.hidden ? Theme.textMuted : Theme.text
            font.pixelSize: Theme.fontSmall
        }
        Text {
            width: parent.width
            visible: text.length > 0
            text: tile.lines[1]
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideMiddle
            color: tile.lit ? Theme.selectedText : tile.hidden ? Theme.textMuted : Theme.text
            font.pixelSize: Theme.fontSmall
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        // The middle button opens a folder in a new tab, in the background.
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        onClicked: event => {
            if (event.button === Qt.MiddleButton)
                tile.browser.openRowInTab(tile.index)
            else
                tile.browser.clickRow(tile.index)
        }
        onDoubleClicked: event => {
            if (event.button === Qt.LeftButton)
                tile.browser.doubleClickRow(tile.index)
        }
    }
}
