// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// The field a name is edited in, in place of the name it edits: the name with its stem selected
// (all of it but the last extension; the whole name for a folder, a dot file or a name without
// a dot), a thin focus ring, as wide as the name and some room to type. Return gives the new
// name, Escape leaves it as it was; the file operations decide what happens.
Rectangle {
    id: field

    required property FileOps ops
    // Where this field is meant to show (the list puts one over the cursor's row).
    property bool active: true
    // The width the name asks for: the typed text and 32 px more, 160 px at least.
    readonly property real naturalWidth: Math.max(160, input.contentWidth + 32)

    visible: active && ops.editing
    color: Theme.field
    border.color: Theme.focusRing
    border.width: 1
    radius: Theme.radiusSmall

    function begin() {
        input.text = field.ops.editingName
        input.select(0, Math.min(field.ops.editingStem, input.text.length))
        input.forceActiveFocus()
    }

    onVisibleChanged: if (visible) begin()

    Connections {
        target: field.ops
        // From the state itself, not `visible`: that binding may not have followed yet, and a
        // field that just closed would take the keys back.
        function onEditingChanged() {
            if (field.active && field.ops.editing)
                field.begin()
        }
    }

    TextInput {
        id: input
        objectName: "renameField"
        Accessible.role: Accessible.EditableText
        Accessible.name: qsTr("New name")

        anchors.fill: parent
        leftPadding: 6
        rightPadding: 6
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Theme.text
        selectionColor: Theme.selection
        selectedTextColor: Theme.text
        font.pixelSize: Theme.fontNormal
        selectByMouse: true

        // Return is taken here, so it never goes on to open what is under the cursor.
        Keys.onReturnPressed: event => {
            field.ops.commitRename(text)
            event.accepted = true
        }
        Keys.onEnterPressed: event => {
            field.ops.commitRename(text)
            event.accepted = true
        }
        Keys.onEscapePressed: event => {
            field.ops.cancelRename()
            event.accepted = true
        }
        // Clicking away keeps what was typed, as Return would.
        onActiveFocusChanged: if (!activeFocus && field.visible) field.ops.commitRename(text)
    }
}
