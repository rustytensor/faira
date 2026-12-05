// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// A thin scroll bar for a panel's list: a 4 px track in the divider colour along the list's right
// edge, with a handle for the part shown. Shown only while the list is taller than its room; the
// handle can be dragged.
Rectangle {
    id: bar

    required property Flickable flickable

    readonly property real shownShare: flickable.contentHeight > 0
                                       ? Math.min(1, flickable.height / flickable.contentHeight) : 1

    visible: shownShare < 1
    width: 4
    radius: width / 2
    color: Theme.divider

    Rectangle {
        id: handle
        width: parent.width
        radius: width / 2
        height: Math.max(Theme.spacing * 2, bar.height * bar.shownShare)
        y: bar.flickable.contentHeight > bar.flickable.height
           ? (bar.height - height) * bar.flickable.contentY / (bar.flickable.contentHeight - bar.flickable.height)
           : 0
        color: dragArea.pressed || dragArea.containsMouse ? Theme.textMuted : Theme.textFaint
    }

    MouseArea {
        id: dragArea
        // A little wider than the bar, so it is easy to take.
        anchors { fill: parent; leftMargin: -4; rightMargin: -4 }
        hoverEnabled: true
        Accessible.ignored: true
        function scrollTo(y) {
            const room = bar.flickable.contentHeight - bar.flickable.height
            const share = Math.max(0, Math.min(1, (y - handle.height / 2) / Math.max(1, bar.height - handle.height)))
            bar.flickable.contentY = room * share
        }
        onPressed: mouse => scrollTo(mouse.y)
        onPositionChanged: mouse => { if (pressed) scrollTo(mouse.y) }
    }
}
