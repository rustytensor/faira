// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// A yes-or-no question before something is done (moving to the trash when the Preferences ask
// for it, deleting for good, emptying the trash, restoring a version). Its buttons are Cancel and
// the verb of what yes does, their keys under the pointer; Return says yes, Escape no; the
// browser decides what follows. Only the files (`area`) are dimmed behind it: the sidebar and the
// header stay as they are.
Item {
    id: dialog
    objectName: "question"

    required property Browser browser
    // The part of the window dimmed behind the card, in this item's coordinates.
    required property Item area

    visible: browser.question.length > 0

    Accessible.role: Accessible.Dialog
    Accessible.name: browser.question

    // Clicks and the wheel stay here while the question is open; it is not a control.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
        Accessible.ignored: true
    }

    Rectangle {
        objectName: "scrim"
        x: dialog.area.x
        y: dialog.area.y
        width: dialog.area.width
        height: dialog.area.height
        color: Theme.scrim
    }

    DialogCard {
        objectName: "questionCard"
        x: Math.round(dialog.area.x + (dialog.area.width - width) / 2)
        y: Math.round(dialog.area.y + (dialog.area.height - height) / 2)
        width: Math.min(Theme.dialogWidth, dialog.area.width - Theme.spacing * 2)
        height: content.implicitHeight + Theme.spaceHuge * 2

        Column {
            id: content
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.spaceHuge }
            spacing: Theme.spaceHuge

            Text {
                objectName: "dialogTitle"
                width: parent.width
                text: dialog.browser.question
                wrapMode: Text.Wrap
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
            }

            // The buttons name what they do; the one that cannot be undone is in the danger
            // colour, any other confirm in the accent.
            Row {
                anchors.right: parent.right
                spacing: Theme.spaceMedium

                Repeater {
                    model: [
                        { name: "questionCancel", label: qsTr("Cancel"), yes: false,
                          tip: qsTr("Cancel, Esc") },
                        { name: "questionConfirm", label: dialog.browser.questionVerb, yes: true,
                          tip: qsTr("%1, Return").arg(dialog.browser.questionVerb) }
                    ]

                    delegate: Rectangle {
                        id: button

                        required property var modelData
                        readonly property bool confirm: modelData.yes
                        readonly property bool danger: confirm && dialog.browser.questionDanger
                        readonly property string text: modelData.label

                        objectName: modelData.name
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.label
                        Accessible.description: modelData.tip
                        Accessible.onPressAction: dialog.browser.answer(modelData.yes)
                        width: label.implicitWidth + Theme.spacing * 3
                        height: Theme.buttonHeight
                        radius: Theme.radius
                        color: danger ? Theme.danger
                                      : confirm ? Theme.accent
                                                : (mouse.containsMouse ? Theme.buttonHover : Theme.button)
                        Behavior on color { ColorAnimation { duration: Theme.quick } }
                        border.color: confirm ? Theme.none : Theme.cardBorder
                        border.width: 1

                        Text {
                            id: label
                            anchors.centerIn: parent
                            text: button.modelData.label
                            color: button.danger ? Theme.dangerLabel : button.confirm ? Theme.accentLabel : Theme.text
                            font.pixelSize: Theme.fontNormal
                        }

                        MouseArea {
                            id: mouse
                            anchors.fill: parent
                            hoverEnabled: true
                            onClicked: dialog.browser.answer(button.modelData.yes)
                        }

                        HoverHandler { id: buttonHover }
                        HoverTip { target: button; shown: buttonHover.hovered; text: button.modelData.tip }
                    }
                }
            }
        }
    }
}
