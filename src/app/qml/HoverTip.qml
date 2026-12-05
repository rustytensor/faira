// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// A short line of text shown under the pointer after it rests on `target` a moment: a card with
// a thin border, drawn over the whole window (so no list it is in cuts it off), below the target
// or above it when there is no room below.
Item {
    id: tip
    objectName: "toolTip"

    required property Item target
    property bool shown: false
    property string text
    // How long the pointer rests before the tip shows.
    property int delay: 600

    property bool ready: false

    parent: target ? target.Window.contentItem : null
    z: 1000
    visible: ready && shown && text.length > 0
    width: label.implicitWidth + Theme.spacing
    height: label.implicitHeight + Theme.spaceMedium

    onShownChanged: {
        ready = false
        if (shown)
            wait.restart()
        else
            wait.stop()
    }
    Timer {
        id: wait
        interval: tip.delay
        onTriggered: {
            if (!tip.target || !tip.parent)
                return
            const below = tip.target.mapToItem(tip.parent, 0, tip.target.height + 4)
            const above = tip.target.mapToItem(tip.parent, 0, -tip.height - 4)
            tip.x = Math.max(0, Math.min(below.x + tip.target.width - tip.width, tip.parent.width - tip.width))
            tip.y = below.y + tip.height <= tip.parent.height ? below.y : above.y
            tip.ready = true
        }
    }

    Accessible.role: Accessible.ToolTip
    Accessible.name: text

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusSmall
        color: Theme.card
        border.width: 1
        border.color: Theme.cardBorder
    }
    Text {
        id: label
        anchors.centerIn: parent
        text: tip.text
        color: Theme.cardText
        font.pixelSize: Theme.fontSmall
    }
}
