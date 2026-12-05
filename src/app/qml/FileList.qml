// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes

// The list view, on the window's one surface: a header of column names to sort by (Name, Size,
// Modified), then one row per item with its icon, name, size and when it changed; in a git
// repository a line above the rows names the branch and the latest commit, and each row the
// commit that last touched it. When the folder has a README, a box under the rows shows it. With
// the tree on, folders open in place below their row. The rows keep clear of the status line at
// the bottom.
Item {
    id: list

    required property Browser browser
    // The size column shows when the window is wide enough for it.
    readonly property bool wide: list.Window.width >= 700
    // Where the rows' columns are, from their right edge: the date, then the size before it.
    readonly property real rightPad: Theme.spacing * 1.5
    readonly property real dateLeft: rowsView.width - rightPad - Theme.dateColumn
    readonly property real sizeLeft: dateLeft - Theme.spacing - Theme.sizeColumn

    // A column's name in the header: a click sorts by it, a second click the other way. The
    // column sorted by shows a small chevron, up while it runs from the smallest, the oldest or
    // the first name.
    component ColumnLabel: Item {
        id: label

        property string column
        property string title
        property bool alignRight: false
        readonly property bool sorted: list.browser.sortColumn === column

        Accessible.role: Accessible.ColumnHeader
        Accessible.name: title
        Accessible.description: sorted ? (list.browser.sortDescending ? qsTr("Sorted down") : qsTr("Sorted up")) : ""
        Accessible.onPressAction: list.browser.sortByColumn(column)

        height: Theme.columnHeaderHeight

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusSmall
            color: labelMouse.containsMouse ? Theme.hoverRow : Theme.none
            Behavior on color { ColorAnimation { duration: Theme.quick } }
        }

        Row {
            anchors {
                verticalCenter: parent.verticalCenter
                left: label.alignRight ? undefined : parent.left
                right: label.alignRight ? parent.right : undefined
            }
            layoutDirection: label.alignRight ? Qt.RightToLeft : Qt.LeftToRight
            spacing: Theme.spaceSmall

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: label.title
                color: Theme.textMuted
                font.pixelSize: Theme.fontTiny
                font.weight: Font.DemiBold
            }

            Item {
                objectName: "sortChevron"
                visible: label.sorted
                anchors.verticalCenter: parent.verticalCenter
                width: 10
                height: 10

                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    rotation: list.browser.sortDescending ? 180 : 0

                    ShapePath {
                        strokeColor: Theme.accent
                        strokeWidth: 1.5
                        fillColor: Theme.none
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        PathSvg { path: "M1.5 6.5 L5 3 L8.5 6.5" }
                    }
                }
            }
        }

        MouseArea {
            id: labelMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: list.browser.sortByColumn(label.column)
        }
    }

    Item {
        id: columnHeader
        objectName: "listHeader"

        anchors { left: rowsView.left; right: rowsView.right; top: parent.top }
        height: Theme.columnHeaderHeight
        // Nothing to sort: the empty state says so instead.
        visible: rowsView.count > 0

        ColumnLabel {
            objectName: "headerName"
            column: "name"
            title: qsTr("Name")
            x: Theme.spacing * 1.5 - Theme.spaceSmall
            width: (list.wide ? list.sizeLeft : list.dateLeft) - Theme.spacing - x
        }
        ColumnLabel {
            objectName: "headerSize"
            visible: list.wide
            column: "size"
            title: qsTr("Size")
            alignRight: true
            x: list.sizeLeft
            width: Theme.sizeColumn
        }
        ColumnLabel {
            objectName: "headerModified"
            column: "modified"
            title: qsTr("Modified")
            alignRight: true
            x: list.dateLeft
            width: Theme.dateColumn
        }

        // A line under the names only while rows have scrolled under them.
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 1
            visible: !rowsView.atYBeginning
            color: Theme.divider
        }
    }

    ListView {
        id: rowsView
        objectName: "list"

        anchors {
            top: columnHeader.bottom; topMargin: Theme.spaceSmall
            bottom: parent.bottom; bottomMargin: Theme.statusLineHeight
            left: parent.left; leftMargin: Theme.spaceSmall
            right: parent.right; rightMargin: Theme.spaceSmall
        }
        clip: true
        model: list.browser.model
        reuseItems: true
        boundsBehavior: Flickable.StopAtBounds
        // The browser moves the cursor; the view only follows it.
        keyNavigationEnabled: false
        highlightFollowsCurrentItem: false
        currentIndex: -1

        // In a git repository: the branch, then the latest commit that touched the folder, who
        // made it and how long ago. Nothing outside one.
        header: Item {
            id: band
            objectName: "tableHeader"

            readonly property bool inRepository: list.browser.model.inRepository

            width: rowsView.width
            height: inRepository ? Theme.rowHeight : 0
            visible: inRepository

            Row {
                id: commitLine
                anchors {
                    left: parent.left; leftMargin: Theme.spacing * 1.5
                    verticalCenter: parent.verticalCenter
                }
                spacing: Theme.spacing * 1.5
                width: Math.max(0, band.width - Theme.spacing * 3)
                clip: true

                Text {
                    id: branchText
                    objectName: "tableBranch"
                    text: list.browser.model.branch
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                }
                Text {
                    id: commitAuthor
                    objectName: "tableCommitAuthor"
                    text: list.browser.model.latestCommitAuthor
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                    color: Theme.text
                    font.pixelSize: Theme.fontSmall
                }
                Text {
                    objectName: "tableCommit"
                    width: Math.min(implicitWidth, Math.max(0, commitLine.width - branchText.implicitWidth
                                                            - commitAge.implicitWidth - Theme.spacing * 6
                                                            - commitAuthor.implicitWidth))
                    elide: Text.ElideRight
                    text: list.browser.model.latestCommitSubject
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSmall
                }
                Text {
                    id: commitAge
                    objectName: "tableCommitAge"
                    text: list.browser.model.latestCommitAgeText
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSmall
                }
            }
        }

        delegate: FileRow {
            browser: list.browser
            width: rowsView.width
            sizeShown: list.wide
        }

        // The README, under the rows.
        footer: Item {
            width: rowsView.width
            height: readme.visible ? readme.height + Theme.spaceHuge * 2 : Theme.spacing

            Rectangle {
                id: readme
                objectName: "readme"

                visible: list.browser.readmeName.length > 0
                anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Theme.spaceHuge }
                height: readmeTitle.height + readmeText.height + Theme.spaceHuge * 2
                radius: Theme.radius
                color: Theme.none
                border.color: Theme.divider
                border.width: 1

                Item {
                    id: readmeTitle
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 1 }
                    height: Theme.rowHeight + Theme.spaceMedium

                    Rectangle {
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        height: 1
                        color: Theme.divider
                    }
                    Text {
                        objectName: "readmeTitle"
                        anchors {
                            left: parent.left; leftMargin: Theme.spacing * 1.5
                            verticalCenter: parent.verticalCenter
                        }
                        text: list.browser.readmeName
                        Accessible.role: Accessible.Heading
                        Accessible.name: text
                        color: Theme.text
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                    }
                }

                TextEdit {
                    id: readmeText
                    objectName: "readmeText"

                    anchors {
                        top: readmeTitle.bottom; topMargin: Theme.spaceLarge
                        left: parent.left; leftMargin: Theme.spaceHuge
                    }
                    width: Math.min(parent.width - Theme.spaceHuge * 2, Theme.readableWidth)
                    readOnly: true
                    // The keys stay with the files; a click on a link still follows it.
                    activeFocusOnPress: false
                    selectByMouse: true
                    textFormat: TextEdit.RichText
                    wrapMode: TextEdit.Wrap
                    text: list.browser.readmeHtml
                    color: Theme.text
                    selectionColor: Theme.selection
                    selectedTextColor: Theme.text
                    font.pixelSize: Theme.fontNormal

                    Accessible.role: Accessible.Document
                    Accessible.name: list.browser.readmeName

                    onLinkActivated: link => list.browser.openReadmeLink(link)

                    // The pointing hand over a link.
                    HoverHandler {
                        cursorShape: readmeText.hoveredLink.length > 0 ? Qt.PointingHandCursor : Qt.IBeamCursor
                    }
                }
            }
        }

        function followCursor() {
            if (currentIndex !== list.browser.cursor)
                currentIndex = list.browser.cursor
            if (currentIndex >= 0)
                positionViewAtIndex(currentIndex, ListView.Contain)
        }

        // The view also moves its current row on its own when rows come and go; the browser's
        // cursor always wins.
        onCurrentIndexChanged: if (currentIndex !== list.browser.cursor) currentIndex = list.browser.cursor
        function tellRows() {
            list.browser.pageRows = Math.max(1, Math.floor(height / Theme.rowHeight) - 2)
        }
        onHeightChanged: tellRows()
        // The other views set the page size their own way; the list says its own when it shows.
        onVisibleChanged: if (visible) tellRows()
        Component.onCompleted: followCursor()

        Connections {
            target: list.browser
            function onCursorChanged() { rowsView.followCursor() }
        }

        // The tree lines, over the rows.
        TreeLines {
            objectName: "treeLines"
            parent: rowsView.contentItem
            view: rowsView
            tree: list.browser.tree
            style: list.browser.lineStyle
        }
    }

    // A right click opens the context menu: for the row under it, or for the folder when it
    // is on the empty space around the rows. Other buttons go on to the rows below.
    MouseArea {
        objectName: "listContextArea"
        anchors.fill: rowsView
        acceptedButtons: Qt.RightButton
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Files in “%1”").arg(list.browser.folderName)
        onPressed: mouse => {
            const row = rowsView.indexAt(mouse.x + rowsView.contentX, mouse.y + rowsView.contentY)
            const at = mapToItem(null, mouse.x, mouse.y)
            list.browser.contextMenuAt(row, at.x, at.y)
        }
    }

    // The name of the cursor's row, being edited in place.
    RenameField {
        readonly property FileRow row: rowsView.currentItem as FileRow

        ops: list.browser.ops
        active: rowsView.visible && row !== null
        x: rowsView.x + (row ? row.textLeft + Theme.iconSize + Theme.spacing - 6 : 0)
        y: rowsView.y + (row ? row.y - rowsView.contentY : 0) + (Theme.rowHeight - height) / 2
        width: Math.min(naturalWidth, Math.max(160, rowsView.x + (list.wide ? list.sizeLeft : list.dateLeft) - x))
        height: 24
    }

    // Why the folder cannot be shown (an empty one is said by the content area's empty state).
    Text {
        anchors.centerIn: rowsView
        visible: rowsView.count === 0 && !list.browser.model.loading && list.browser.model.error.length > 0
        width: Math.min(rowsView.width - Theme.spacing * 4, 420)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: list.browser.model.error
        color: Theme.textMuted
        font.pixelSize: Theme.fontNormal
    }
}
