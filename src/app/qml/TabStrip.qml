// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// The window's tabs, under the header, shown only when there are two or more (no room at all
// with one). Each says its folder's name (with the folder that holds it when two tabs share a
// name); the active one is underlined in the accent, the others' names are quieter and their
// close mark shows under the pointer. After the last tab, + opens a new one (Ctrl+T). A click
// makes a tab the active one, the middle button closes it. The tabs decide all of it.
Rectangle {
    id: strip
    objectName: "tabBar"

    required property Tabs tabs

    visible: strip.tabs.count > 1
    implicitHeight: visible ? 32 + Theme.spaceSmall * 2 : 0
    color: Theme.header

    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Tabs")

    Row {
        id: row
        anchors {
            left: parent.left; leftMargin: Theme.spaceMedium
            top: parent.top; topMargin: Theme.spaceSmall
        }
        height: 32
        spacing: Theme.spaceSmall

        // Each tab between 140 and 220 px, sharing what the strip has room for.
        readonly property real tabWidth: Math.max(140, Math.min(220,
                (strip.width - Theme.spaceMedium * 2 - 28 - spacing * strip.tabs.count)
                / Math.max(1, strip.tabs.count)))

        Repeater {
            model: strip.tabs

            delegate: Rectangle {
                id: tab

                required property int index
                required property string title
                required property bool active

                objectName: "tab" + index
                width: row.tabWidth
                height: row.height
                radius: Theme.radiusSmall
                color: mouse.containsMouse && !tab.active ? Theme.hoverRow : Theme.none
                Behavior on color { ColorAnimation { duration: Theme.quick } }

                Accessible.role: Accessible.PageTab
                Accessible.name: tab.title
                Accessible.selected: tab.active
                Accessible.onPressAction: strip.tabs.activate(tab.index)

                Text {
                    anchors {
                        left: parent.left; leftMargin: Theme.spacing
                        right: closeButton.left; rightMargin: Theme.spaceSmall
                        verticalCenter: parent.verticalCenter
                    }
                    text: tab.title
                    elide: Text.ElideMiddle
                    color: tab.active ? Theme.text : Theme.textMuted
                    font.pixelSize: Theme.fontNormal
                    font.weight: tab.active ? Font.DemiBold : Font.Normal
                }

                // The active tab: a 2 px line of the accent along its foot.
                Rectangle {
                    objectName: "tabUnderline"
                    visible: tab.active
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 2
                    color: Theme.accent
                }

                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                    onClicked: event => {
                        if (event.button === Qt.MiddleButton)
                            strip.tabs.close(tab.index)
                        else
                            strip.tabs.activate(tab.index)
                    }
                }

                // Over the tab's own mouse area, so its click closes rather than activates.
                Rectangle {
                    id: closeButton
                    objectName: "tabClose" + tab.index
                    visible: tab.active || mouse.containsMouse || closeMouse.containsMouse
                    anchors { right: parent.right; rightMargin: Theme.spaceSmall; verticalCenter: parent.verticalCenter }
                    width: 22
                    height: 22
                    radius: Theme.radiusSmall
                    color: closeMouse.containsMouse ? Theme.hoverRow : Theme.none

                    Accessible.role: Accessible.Button
                    Accessible.name: qsTr("Close “%1”").arg(tab.title)
                    Accessible.onPressAction: strip.tabs.close(tab.index)

                    ChromeIcon {
                        anchors.centerIn: parent
                        name: "close"
                        color: Theme.textMuted
                    }

                    MouseArea {
                        id: closeMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: strip.tabs.close(tab.index)
                    }
                }
            }
        }

        // A new tab, as Ctrl+T opens it.
        Rectangle {
            id: newTab
            objectName: "newTabButton"
            anchors.verticalCenter: parent.verticalCenter
            width: 28
            height: 28
            radius: Theme.radiusSmall
            color: newTabMouse.containsMouse ? Theme.hoverRow : Theme.none

            Accessible.role: Accessible.Button
            Accessible.name: qsTr("New Tab")
            Accessible.onPressAction: strip.tabs.browser.actions.trigger("new-tab")

            ChromeIcon {
                anchors.centerIn: parent
                name: "plus"
                color: Theme.textMuted
            }

            MouseArea {
                id: newTabMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: strip.tabs.browser.actions.trigger("new-tab")
            }

            HoverHandler { id: newTabHover }
            HoverTip {
                target: newTab
                shown: newTabHover.hovered
                text: strip.tabs.browser.actions.toolTip("new-tab")
            }
        }
    }

    // The line between the tabs and the files.
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: Theme.divider
    }
}
