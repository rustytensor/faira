// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// What the files show when there is nothing to show (an empty folder, no recent files, a search
// that found nothing), said once, in the middle: a quiet 32 px symbol, a line in the text colour
// and a hint below it.
Item {
    id: empty
    objectName: "emptyState"

    // The symbol (a ChromeIcon drawing), the line and the hint.
    property string icon: "folder"
    property string title
    property string hint

    width: Math.max(title_.implicitWidth, hint_.implicitWidth, 32)
    height: column.implicitHeight

    Accessible.role: Accessible.StaticText
    Accessible.name: title + ". " + hint

    Column {
        id: column
        width: parent.width
        spacing: Theme.spaceMedium

        Item {
            objectName: "emptyIcon"
            anchors.horizontalCenter: parent.horizontalCenter
            width: 32
            height: 32

            ChromeIcon {
                anchors.centerIn: parent
                name: empty.icon
                color: Theme.textMuted
                scale: 2
            }
        }

        Text {
            id: title_
            objectName: "emptyTitle"
            anchors.horizontalCenter: parent.horizontalCenter
            text: empty.title
            textFormat: Text.PlainText
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        Text {
            id: hint_
            objectName: "emptyHint"
            anchors.horizontalCenter: parent.horizontalCenter
            text: empty.hint
            textFormat: Text.PlainText
            color: Theme.textMuted
            font.pixelSize: Theme.fontSmall
        }
    }
}
