// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// The header's view button opens this: a card under the button with the three views on top, one
// segment each (the one shown lit), then the view's other choices: Sort by and Tree lines (each
// opens its menu), Details and Show hidden files (each a switch, ticked while on). Every one
// keeps its key (Ctrl+1, 2, 3, Ctrl+I, Ctrl+H) and its place in the View menu. A click outside
// or Escape closes it.
Item {
    id: popover

    required property Browser browser
    property bool open: false
    // Where it hangs from, in this item's coordinates: its right edge and its top.
    property real hangRight: width
    property real hangTop: 0

    function show(atRight, atTop) {
        hangRight = atRight
        hangTop = atTop
        open = true
    }
    function close() { open = false }

    visible: card.opacity > 0

    // One row: its name, and on the right a tick (a switch that is on), a chevron (a
    // menu) or its key.
    component Choice: Rectangle {
        id: choice

        property string label
        property string hint
        property bool checkable: false
        property bool checked: false
        property bool submenu: false
        signal chosen()

        Accessible.role: Accessible.MenuItem
        Accessible.name: label
        Accessible.description: hint
        Accessible.checkable: checkable
        Accessible.checked: checked
        Accessible.onPressAction: choice.chosen()

        width: Theme.menuWidth - Theme.menuPadding * 2
        height: 30
        radius: Theme.radiusSmall
        color: choiceMouse.containsMouse ? Theme.cursorRow : Theme.none

        Text {
            anchors { left: parent.left; leftMargin: Theme.spacing; verticalCenter: parent.verticalCenter }
            text: choice.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }
        ChromeIcon {
            visible: choice.checkable && choice.checked
            anchors { right: parent.right; rightMargin: Theme.spaceMedium; verticalCenter: parent.verticalCenter }
            name: "check"
            color: Theme.accent
        }
        ChromeIcon {
            visible: choice.submenu
            anchors { right: parent.right; rightMargin: Theme.spaceMedium - 4; verticalCenter: parent.verticalCenter }
            name: "chevron"
            color: Theme.textMuted
        }
        Text {
            visible: !choice.submenu && !(choice.checkable && choice.checked) && choice.hint.length > 0
            anchors { right: parent.right; rightMargin: Theme.spacing; verticalCenter: parent.verticalCenter }
            text: choice.hint
            color: Theme.textMuted
            font.pixelSize: Theme.fontTiny
        }

        MouseArea {
            id: choiceMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: choice.chosen()
        }
    }

    // A click anywhere else closes it, and goes no further.
    MouseArea {
        anchors.fill: parent
        enabled: popover.open
        acceptedButtons: Qt.AllButtons
        onPressed: popover.close()
        Accessible.ignored: true
    }

    Rectangle {
        id: card
        objectName: "viewMenu"

        x: Math.max(0, Math.min(popover.hangRight - width, popover.width - width))
        y: popover.hangTop
        width: Theme.menuWidth
        height: column.implicitHeight + Theme.menuPadding * 2
        radius: Theme.radius
        color: Theme.card
        border.color: Theme.cardBorder
        border.width: 1
        opacity: popover.open ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.appear; easing.type: Easing.OutCubic } }

        Accessible.role: Accessible.PopupMenu
        Accessible.name: qsTr("View")

        // The card takes the clicks between its rows.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            Accessible.ignored: true
        }

        Column {
            id: column
            x: Theme.menuPadding
            y: Theme.menuPadding
            width: parent.width - Theme.menuPadding * 2
            spacing: 0

            // The three views.
            Row {
                id: segments
                objectName: "viewSwitch"
                width: parent.width
                height: 28 + Theme.menuPadding * 2
                topPadding: Theme.menuPadding

                Accessible.role: Accessible.Grouping
                Accessible.name: qsTr("View")

                Repeater {
                    model: [
                        { name: "viewGrid", icon: "grid", label: qsTr("Grid"), action: "view-grid", view: Browser.Grid },
                        { name: "viewList", icon: "list", label: qsTr("List"), action: "view-list", view: Browser.List },
                        { name: "viewColumns", icon: "columns", label: qsTr("Columns"), action: "view-columns",
                          view: Browser.Columns }
                    ]

                    delegate: Rectangle {
                        id: segment

                        required property var modelData
                        readonly property bool on: popover.browser.view === modelData.view

                        objectName: modelData.name
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData.label
                        Accessible.checkable: true
                        Accessible.checked: on
                        Accessible.onPressAction: popover.browser.actions.trigger(modelData.action)

                        width: segments.width / 3
                        height: 28
                        radius: Theme.radiusSmall
                        color: on ? Theme.accentSoft : (segmentMouse.containsMouse ? Theme.hoverRow : Theme.none)
                        Behavior on color { ColorAnimation { duration: Theme.quick } }

                        Row {
                            anchors.centerIn: parent
                            spacing: Theme.spaceSmall + 2

                            ChromeIcon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: segment.modelData.icon
                                color: segment.on ? Theme.accent : Theme.textMuted
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: segment.modelData.label
                                color: Theme.text
                                font.pixelSize: Theme.fontSmall
                            }
                        }

                        MouseArea {
                            id: segmentMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: popover.browser.actions.trigger(segment.modelData.action)
                        }

                        HoverHandler { id: segmentHover }
                        HoverTip {
                            target: segment
                            shown: segmentHover.hovered
                            text: popover.browser.actions.toolTip(segment.modelData.action, segment.modelData.label)
                        }
                    }
                }
            }

            Rectangle {
                x: Theme.spaceMedium
                width: parent.width - Theme.spaceMedium * 2
                height: 1
                color: Theme.divider
            }
            Item { width: 1; height: Theme.menuPadding }

            Choice {
                id: sortChoice
                objectName: "sortButton"
                label: qsTr("Sort by")
                submenu: true
                onChosen: {
                    const at = sortChoice.mapToItem(null, sortChoice.width - 4, 0)
                    popover.close()
                    popover.browser.openSortMenu(at.x, at.y)
                }
            }
            Choice {
                id: linesChoice
                objectName: "linesButton"
                label: qsTr("Tree lines")
                submenu: true
                onChosen: {
                    const at = linesChoice.mapToItem(null, linesChoice.width - 4, 0)
                    popover.close()
                    popover.browser.openLinesMenu(at.x, at.y)
                }
            }
            Choice {
                objectName: "detailsButton"
                label: qsTr("Details")
                hint: popover.browser.actions.shortcut("details")
                checkable: true
                checked: popover.browser.detailsShown
                onChosen: popover.browser.detailsShown = !popover.browser.detailsShown
            }
            Choice {
                objectName: "hiddenButton"
                label: qsTr("Show hidden files")
                hint: popover.browser.actions.shortcut("hidden")
                checkable: true
                checked: popover.browser.showHidden
                onChosen: popover.browser.showHidden = !popover.browser.showHidden
            }
        }
    }
}
