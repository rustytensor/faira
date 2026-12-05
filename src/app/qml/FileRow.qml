// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick
import QtQuick.Shapes

// One row of the list view: the icon, the name, and on the right its size and when it changed.
// In a git repository, the subject of the last commit that touched it sits between the name and
// the size.
Rectangle {
    id: row
    objectName: "fileRow"

    required property Browser browser
    required property int index
    required property string name
    required property bool isDir
    required property bool hidden
    required property string sizeText
    required property string modifiedText
    required property string ageText
    required property string commitSubject
    required property string category
    required property int depth
    required property bool open
    required property string path
    required property var modified
    required property bool selected
    // The size column shows (the window is wide enough for it).
    property bool sizeShown: true

    readonly property bool current: ListView.isCurrentItem
    // Chosen rows and the cursor's are filled alike; their text takes a colour made to read on
    // the fill.
    readonly property bool lit: selected || current
    readonly property color primary: lit ? Theme.selectedText : Theme.text
    readonly property color secondary: lit ? Theme.selectedText : Theme.textMuted
    // How far the row is pushed in by the tree; 0 with the tree off.
    readonly property int indent: browser.tree ? depth * Theme.indent : 0
    readonly property int textLeft: Theme.spacing * 1.5 + indent + (browser.tree ? Theme.indent : 0)
    // The commit column shows in a repository, at the same place on every row.
    readonly property bool inRepository: browser.model.inRepository

    Accessible.role: Accessible.ListItem
    Accessible.name: name
    Accessible.description: (isDir ? [commitSubject, ageText] : [sizeText, commitSubject, ageText])
                                .filter(s => s.length > 0).join(", ")
    Accessible.selected: selected || current
    Accessible.onPressAction: browser.clickRow(index)

    height: Theme.rowHeight
    color: mouse.containsMouse && !lit ? Theme.hoverRow : Theme.none
    Behavior on color { ColorAnimation { duration: Theme.quick } }

    // A chosen row (or the cursor's): the fill; the cursor's alone has its left edge in the
    // stripe colour, so a long selection shows one stripe, where the keys are.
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
        visible: row.current
        color: Theme.selectedStripe
    }
    // The cursor inside a selection of two or more: a thin ring, so it shows among the others.
    Rectangle {
        objectName: "cursorRing"
        anchors { fill: parent; leftMargin: Theme.stripe }
        visible: row.current && row.browser.model.selectedCount >= 2
        color: Theme.none
        border.width: 1
        border.color: Theme.focusRing
    }

    // The tree's open and close mark for folders: a drawn chevron, pointing right while the folder
    // is closed and down while it is open, turning between the two. Clicking anywhere in its
    // column opens or closes the folder; under the pointer it takes the accent.
    Item {
        id: disclosure
        objectName: "treeMark"
        visible: row.browser.tree && row.isDir
        x: Theme.spacing * 1.5 + row.indent
        width: Theme.indent
        height: parent.height

        // The chevron's long side grows with the small text size: 9 px at the default.
        readonly property real size: Math.round(Theme.fontSmall * 0.75)
        readonly property color color: markMouse.containsMouse ? Theme.treeMarkHover : Theme.treeMark

        Accessible.role: Accessible.Button
        Accessible.name: row.open ? qsTr("Close “%1”").arg(row.name) : qsTr("Open “%1” in place").arg(row.name)
        Accessible.onPressAction: {
            row.browser.cursor = row.index
            row.browser.model.toggleOpen(row.index)
        }

        Shape {
            id: chevron
            objectName: "treeMarkShape"
            // Drawn pointing right, half as wide as it is tall; turned a quarter for open.
            width: disclosure.size / 2
            height: disclosure.size
            anchors.centerIn: parent
            rotation: row.open ? 90 : 0
            Behavior on rotation { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
            preferredRendererType: Shape.CurveRenderer

            ShapePath {
                strokeColor: disclosure.color
                strokeWidth: 1.5
                fillColor: Theme.none
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                startX: 0
                startY: 0
                PathLine { x: chevron.width; y: chevron.height / 2 }
                PathLine { x: 0; y: chevron.height }
            }
        }

        MouseArea {
            id: markMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                row.browser.cursor = row.index
                row.browser.model.toggleOpen(row.index)
            }
        }
    }

    FileIcon {
        id: icon
        x: row.textLeft
        anchors.verticalCenter: parent.verticalCenter
        category: row.category
        customSource: row.browser.customIconSource(row.path, row.browser.iconsRevision)
        themeSource: row.browser.themeIconSource(row.path, row.isDir, row.browser.iconsRevision)
        opacity: row.hidden ? 0.55 : 1
        visible: !thumbnail.shown
    }

    // A file's small thumbnail takes the icon's place once it is made.
    Image {
        id: thumbnail
        objectName: "thumbnail"

        readonly property bool shown: status === Image.Ready && implicitWidth > 0

        anchors.fill: icon
        // A chosen icon is shown instead of the thumbnail; none is asked for while thumbnails are off
        // or the list is hidden behind another view (it stays made under the others).
        source: icon.customSource.length > 0 || !row.browser.prefs.thumbnails || !row.visible ? "" : row.browser.thumbnailSource(row.path, row.isDir, row.modified)
        sourceSize { width: Theme.iconSize * 2; height: Theme.iconSize * 2 }
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        smooth: true
        opacity: row.hidden ? 0.55 : 1
        visible: shown
    }

    Text {
        anchors {
            left: icon.right; leftMargin: Theme.spacing
            right: row.inRepository ? commit.left : (size.visible ? size.left : date.left)
            rightMargin: Theme.spacing
            verticalCenter: parent.verticalCenter
        }
        text: row.name
        // While the name is edited, the field over it shows it instead.
        visible: !(row.current && row.browser.ops.editing)
        elide: Text.ElideMiddle
        color: row.hidden ? row.secondary : row.primary
        font.pixelSize: Theme.fontNormal
    }

    Text {
        id: commit
        objectName: "commit"
        visible: row.inRepository
        x: Math.round(Math.max(row.width * 0.38, Theme.spacing * 1.5 + Theme.tileWidth + Theme.iconSize))
        width: Math.max(0, (size.visible ? size.x : date.x) - Theme.spacing - x)
        anchors.verticalCenter: parent.verticalCenter
        elide: Text.ElideRight
        text: row.commitSubject
        color: row.secondary
        font.pixelSize: Theme.fontSmall
    }

    // The size of a file (a folder's is not counted), right aligned under the column's name.
    Text {
        id: size
        objectName: "size"
        visible: row.sizeShown
        anchors { right: date.left; rightMargin: Theme.spacing; verticalCenter: parent.verticalCenter }
        width: Theme.sizeColumn
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideLeft
        text: row.isDir ? "" : row.sizeText
        color: row.secondary
        font.pixelSize: Theme.fontSmall
    }

    Text {
        id: date
        objectName: "age"
        anchors { right: parent.right; rightMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }
        width: Theme.dateColumn
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideLeft
        text: row.ageText
        color: row.secondary
        font.pixelSize: Theme.fontSmall

        // The exact date and time, under the pointer.
        HoverHandler { id: ageHover }
        HoverTip {
            target: date
            shown: ageHover.hovered
            text: row.modifiedText
        }
    }

    MouseArea {
        id: mouse
        anchors { fill: parent; leftMargin: disclosure.visible ? disclosure.x + disclosure.width : 0 }
        hoverEnabled: true
        // The middle button opens a folder in a new tab, in the background.
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        onClicked: event => {
            if (event.button === Qt.MiddleButton)
                row.browser.openRowInTab(row.index)
            else
                row.browser.clickRow(row.index)
        }
        onDoubleClicked: event => {
            if (event.button === Qt.LeftButton)
                row.browser.doubleClickRow(row.index)
        }
    }
}
