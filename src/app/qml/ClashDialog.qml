// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// Asked when a name is already taken where something is copied or moved: both files side by side,
// each with its picture or icon, name, size and date. Nothing is ever overwritten without this
// answer, and Replace sends the old one to the trash. The keys answer it: Left and Right choose,
// Return answers, or S, K, R (and M for Merge, offered when a folder meets a folder) straight
// away; A ticks "Do this for the remaining N"; Escape skips. Cancel stops the operation. The keys
// are named under the pointer on each button. Only the files (`area`) are dimmed behind it.
Item {
    id: dialog
    objectName: "clashDialog"

    required property FileOps ops
    required property Browser browser
    // The part of the window dimmed behind the card, in this item's coordinates.
    required property Item area

    visible: ops.asking

    Accessible.role: Accessible.Dialog
    Accessible.name: ops.clashTitle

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

    // One of the two: a 56 px picture or icon, the name, the size and the date.
    component FileSide: Column {
        id: side

        required property var file
        required property string heading

        spacing: 4

        Text {
            text: side.heading
            color: Theme.textMuted
            font.pixelSize: Theme.fontSmall
        }

        Row {
            spacing: Theme.spacing

            Item {
                objectName: "clashPreview"
                width: 56
                height: 56

                FileIcon {
                    id: icon
                    anchors.centerIn: parent
                    size: 40
                    category: side.file.category ?? "file"
                    visible: !picture.shown
                }
                Image {
                    id: picture
                    readonly property bool shown: status === Image.Ready && implicitWidth > 0
                    anchors.fill: parent
                    source: side.file.path && dialog.browser.prefs.thumbnails
                            ? dialog.browser.thumbnailSource(side.file.path, side.file.isDir, side.file.modified) : ""
                    sourceSize { width: 112; height: 112 }
                    asynchronous: true
                    fillMode: Image.PreserveAspectFit
                    visible: shown
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: side.width - 56 - Theme.spacing
                spacing: 2

                Text {
                    width: parent.width
                    text: side.file.name ?? ""
                    elide: Text.ElideMiddle
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                }
                Text {
                    visible: text.length > 0
                    text: side.file.sizeText ?? ""
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSmall
                }
                Text {
                    objectName: "clashModified"
                    text: side.file.modifiedText ?? ""
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSmall
                }
            }
        }
    }

    // A button of the answers.
    component AnswerButton: Rectangle {
        id: choice

        property string label
        // Under the pointer: the name, its key and, where it helps, what it does.
        property string tip
        property bool chosen: false
        readonly property string text: label
        signal pressed()

        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.description: tip
        Accessible.focusable: true
        Accessible.focused: chosen
        Accessible.onPressAction: choice.pressed()
        width: answerLabel.implicitWidth + Theme.spacing * 2
        height: Theme.buttonHeight
        radius: Theme.radius
        color: chosen ? Theme.accentSoft : (answerMouse.containsMouse ? Theme.buttonHover : Theme.button)
        Behavior on color { ColorAnimation { duration: Theme.quick } }
        border.color: chosen ? Theme.accent : Theme.cardBorder
        border.width: 1

        Text {
            id: answerLabel
            anchors.centerIn: parent
            text: choice.label
            color: Theme.text
            font.pixelSize: Theme.fontNormal
        }

        MouseArea {
            id: answerMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: choice.pressed()
        }

        HoverHandler { id: answerHover }
        HoverTip { target: choice; shown: answerHover.hovered; text: choice.tip }
    }

    DialogCard {
        id: card
        objectName: "clashCard"
        x: Math.round(dialog.area.x + (dialog.area.width - width) / 2)
        y: Math.round(dialog.area.y + (dialog.area.height - height) / 2)
        width: Math.min(Theme.dialogWidth, dialog.area.width - Theme.spacing * 2)
        height: content.implicitHeight + Theme.spaceHuge * 2

        Column {
            id: content
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Theme.spaceHuge }
            spacing: Theme.spacing

            Text {
                objectName: "clashTitle"
                width: parent.width
                text: dialog.ops.clashTitle
                wrapMode: Text.Wrap
                color: Theme.text
                font.pixelSize: Theme.fontLarge
                font.weight: Font.DemiBold
            }

            Row {
                width: parent.width
                spacing: Theme.spacing

                FileSide {
                    objectName: "clashOld"
                    width: (parent.width - Theme.spacing) / 2
                    file: dialog.ops.clashOldFile
                    heading: qsTr("Already there")
                }
                FileSide {
                    objectName: "clashNew"
                    width: (parent.width - Theme.spacing) / 2
                    file: dialog.ops.clashNewFile
                    heading: qsTr("Coming in")
                }
            }

            // The same answer for the items still to come of this operation.
            Row {
                id: forAll
                objectName: "forAll"
                visible: dialog.ops.clashRemaining > 0
                spacing: 8

                readonly property string text: forAllLabel.text

                Accessible.role: Accessible.CheckBox
                Accessible.name: forAllLabel.text
                Accessible.checkable: true
                Accessible.checked: dialog.ops.clashForAll
                Accessible.onPressAction: dialog.ops.clashForAll = !dialog.ops.clashForAll

                Rectangle {
                    width: 16
                    height: 16
                    radius: Theme.radiusSmall
                    anchors.verticalCenter: parent.verticalCenter
                    color: dialog.ops.clashForAll ? Theme.accent : Theme.none
                    border.color: dialog.ops.clashForAll ? Theme.accent : Theme.textMuted
                    border.width: 1

                    ChromeIcon {
                        objectName: "forAllMark"
                        anchors.centerIn: parent
                        visible: dialog.ops.clashForAll
                        name: "check"
                        color: Theme.accentLabel
                    }
                }
                Text {
                    id: forAllLabel
                    text: qsTr("Do this for the remaining %n", "", dialog.ops.clashRemaining)
                    color: Theme.text
                    font.pixelSize: Theme.fontNormal
                    anchors.verticalCenter: parent.verticalCenter
                }

                TapHandler { onTapped: dialog.ops.clashForAll = !dialog.ops.clashForAll }
            }

            Item {
                width: parent.width
                height: Theme.buttonHeight

                AnswerButton {
                    objectName: "clashCancel"
                    anchors.left: parent.left
                    label: qsTr("Cancel")
                    tip: qsTr("Cancel, stopping here")
                    onPressed: dialog.ops.cancelClash()
                }

                Row {
                    anchors.right: parent.right
                    spacing: Theme.spaceMedium

                    Repeater {
                        // Merge only when a folder meets a folder.
                        model: [
                            { name: "skipButton", label: qsTr("Skip"), tip: qsTr("Skip, S or Esc"),
                              button: FileOps.SkipButton },
                            { name: "keepBothButton", label: qsTr("Keep both"), tip: qsTr("Keep both, K"),
                              button: FileOps.KeepBothButton },
                            { name: "replaceButton", label: qsTr("Replace"),
                              tip: qsTr("Replace, R: the old one goes to the trash"),
                              button: FileOps.ReplaceButton }
                        ].concat(dialog.ops.clashCanMerge
                                 ? [{ name: "mergeButton", label: qsTr("Merge"),
                                      tip: qsTr("Merge, M: its items go into the folder already there"),
                                      button: FileOps.MergeButton }]
                                 : [])

                        delegate: AnswerButton {
                            required property var modelData
                            objectName: modelData.name
                            label: modelData.label
                            tip: modelData.tip
                            chosen: dialog.ops.clashButton === modelData.button
                            onPressed: dialog.ops.answerClash(modelData.button)
                        }
                    }
                }
            }
        }
    }
}
