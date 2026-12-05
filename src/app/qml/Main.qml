// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

import QtQuick

// The main window: a header across the top (the menu bar above it only when Preferences ask for
// it, or while Alt is held), the tabs under it when there are two or more, the sidebar on the
// left, the folder in the middle, the details pane on the right when it is shown, and along the
// bottom the messages and the progress of file operations. Over the bottom of the folder, the
// status line while something is selected and a toast after an action. The preview, the
// Preferences and the shortcuts, when open, lie over all of it; the dialogs dim the folder only;
// an open menu lies over them. Every key goes to the browser, which decides what it does; only a
// name being edited takes the typing. Everything shows the active tab's browser, and follows it
// when another tab becomes active.
Window {
    id: root

    required property Tabs tabs
    readonly property Browser browser: tabs.browser

    width: 1100
    height: 700
    minimumWidth: 480
    minimumHeight: 320
    visible: true
    title: root.browser.folderName.length > 0 ? qsTr("%1 – Faira").arg(root.browser.folderName) : qsTr("Faira")
    color: Theme.window

    Item {
        id: keys
        objectName: "keys"
        anchors.fill: parent
        focus: true

        // Alt held alone shows the menu bar while it is held.
        property bool altHeld: false

        Keys.onPressed: event => {
            if (event.key === Qt.Key_Alt) {
                altHeld = true
                event.accepted = true
                return
            }
            if (event.key === Qt.Key_Escape && viewMenu.open) {
                viewMenu.close()
                event.accepted = true
                return
            }
            event.accepted = root.browser.handleKey(event.key, event.modifiers, event.text)
        }
        Keys.onReleased: event => {
            if (event.key === Qt.Key_Alt)
                altHeld = false
        }

        AppMenuBar {
            id: menuBar
            actions: root.browser.actions
            z: 2
            visible: root.browser.menuBarShown || keys.altHeld
            height: visible ? implicitHeight : 0
            anchors { top: parent.top; left: parent.left; right: parent.right }
        }

        HeaderBar {
            id: header
            browser: root.browser
            // Over the panes below it, for the suggestions and errors under the location field.
            z: 1
            anchors { top: menuBar.bottom; left: parent.left; right: parent.right }
            onViewMenuAsked: (right, y) => viewMenu.show(right, y)
        }

        TabStrip {
            id: tabStrip
            tabs: root.tabs
            height: implicitHeight
            anchors { top: header.bottom; left: parent.left; right: parent.right }
        }

        Sidebar {
            id: sidebar
            browser: root.browser
            visible: root.browser.sidebarShown
            width: visible ? implicitWidth : 0
            anchors { top: tabStrip.bottom; bottom: parent.bottom; left: parent.left }
        }

        DetailsPane {
            id: details
            browser: root.browser
            visible: root.browser.detailsShown
            width: visible ? implicitWidth : 0
            anchors { top: tabStrip.bottom; bottom: parent.bottom; right: parent.right }
        }

        // Made again for each tab that becomes active, so its views start from that tab's own
        // cursor, page size and columns.
        Item {
            id: content
            objectName: "contentArea"
            anchors { top: tabStrip.bottom; bottom: bottomBars.top; left: sidebar.right; right: details.left }

            Repeater {
                model: [root.browser]
                delegate: ContentArea {
                    required property Browser modelData
                    browser: modelData
                    anchors.fill: parent
                }
            }

            // The bottom slot of the files shows one thing at a time, the first that has
            // something to say: the error band, the progress strip, a toast, the selection. The
            // others wait.
            StatusLine {
                browser: root.browser
                visible: text.length > 0 && !toast.visible && !progress.visible && !messages.visible
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            }

            Toast {
                id: toast
                browser: root.browser
                held: messages.wanted || progress.wanted
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 2 }
            }

            ProgressStrip {
                id: progress
                ops: root.browser.ops
                held: messages.wanted
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            }

            MessageBar {
                id: messages
                ops: root.browser.ops
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            }
        }

        // Each pane's edge drags its width; a double-click gives it back the chosen way's.
        PaneDivider {
            objectName: "sidebarDivider"
            visible: sidebar.visible
            panes: root.browser.panes
            pane: "sidebar"
            anchors { top: tabStrip.bottom; bottom: parent.bottom; horizontalCenter: sidebar.right }
        }

        PaneDivider {
            objectName: "detailsDivider"
            visible: details.visible
            panes: root.browser.panes
            pane: "details"
            anchors { top: tabStrip.bottom; bottom: parent.bottom; horizontalCenter: details.left }
        }

        // The list edits a name in its row; the other views edit it here, along the bottom. It
        // takes no room while hidden.
        Rectangle {
            id: bottomBars
            anchors { bottom: parent.bottom; left: sidebar.right; right: details.left }
            // From what the field needs, not from the field's own visibility: that is false while
            // this bar is hidden, so the bar would never show again.
            visible: renameHere.active && root.browser.ops.editing
            height: visible ? Theme.rowHeight + 16 : 0
            color: Theme.background

            Text {
                id: renameLabel
                anchors { left: parent.left; leftMargin: Theme.spacing * 1.5; verticalCenter: parent.verticalCenter }
                text: qsTr("Rename to")
                color: Theme.textMuted
                font.pixelSize: Theme.fontNormal
            }
            RenameField {
                id: renameHere
                ops: root.browser.ops
                active: root.browser.view !== Browser.List
                anchors {
                    left: renameLabel.right; leftMargin: Theme.spacing
                    right: parent.right; rightMargin: Theme.spacing * 1.5
                    verticalCenter: parent.verticalCenter
                }
                height: Theme.rowHeight
            }
        }

        PreviewOverlay {
            anchors.fill: parent
            z: 4
            browser: root.browser
        }

        ClashDialog {
            anchors.fill: parent
            z: 4
            ops: root.browser.ops
            browser: root.browser
            area: content
        }

        ShortcutsOverlay {
            anchors.fill: parent
            z: 4
            browser: root.browser
        }

        PreferencesPanel {
            id: preferences
            anchors.fill: parent
            z: 4
            browser: root.browser
        }

        QuestionDialog {
            anchors.fill: parent
            z: 4
            browser: root.browser
            area: content
        }

        ChooserDialog {
            anchors.fill: parent
            z: 4
            browser: root.browser
        }

        ConnectDialog {
            anchors.fill: parent
            z: 4
            browser: root.browser
        }

        // A click anywhere outside an open menu closes it. The menu bar stays above it, so its
        // titles still switch between menus.
        MouseArea {
            anchors.fill: parent
            z: 1
            visible: root.browser.actions.menuOpen
            acceptedButtons: Qt.AllButtons
            // A right click also goes on to what is under it, so it opens that one's menu at once.
            onPressed: mouse => {
                root.browser.actions.closeMenu()
                if (mouse.button === Qt.RightButton)
                    mouse.accepted = false
            }
            // Not a control: Escape closes the menu too.
            Accessible.ignored: true
        }

        ViewMenu {
            id: viewMenu
            anchors.fill: parent
            z: 5
            browser: root.browser
        }

        MenuPopups {
            anchors.fill: parent
            z: 5
            actions: root.browser.actions
            menuBar: menuBar
            keyboardPoint: Qt.point(content.x + content.width / 3, content.y + Theme.rowHeight * 2)
        }
    }

    // The proportional pane widths follow the window's width.
    Binding {
        target: root.browser.panes
        property: "windowWidth"
        value: root.width
    }

    // The automatic pane widths measure names in the rows' font, with what else a row holds:
    // a sidebar row its margins and icon, a column row its margins, icon and folder mark.
    // Each tab's browser is told when it is first shown.
    function tellRowFont() {
        root.browser.panes.setRowFont(
            Qt.font({ pixelSize: Theme.fontNormal }),
            Math.ceil(Theme.spacing * 3.75 + 16 + 1),
            Math.ceil(Theme.spacing * 3.25 + Theme.iconSize + 10))
    }
    Component.onCompleted: tellRowFont()
    // The text size follows Omarchy's live, so the widths are measured again when it changes.
    Connections {
        target: Theme
        function onFontNormalChanged() { root.tellRowFont() }
    }
    onBrowserChanged: {
        tellRowFont()
        giveKeysBack()
        viewMenu.close()
    }
    // Alt let go of while the window was elsewhere still lets the menu bar go.
    onActiveChanged: if (!active) keys.altHeld = false

    // The keys go back to the browser: to the Preferences row they are on while the Preferences are
    // open, to the search field while it is shown, or else to the window.
    function giveKeysBack() {
        if (root.browser.prefs.shown && root.browser.prefs.editing < 0)
            preferences.focusCursor()
        else if (root.browser.searchShown)
            header.focusSearch()
        else
            keys.forceActiveFocus()
    }

    // Once a name is no longer edited, the keys go back to the browser.
    Connections {
        target: root.browser.ops
        function onEditingChanged() {
            if (!root.browser.ops.editing)
                root.giveKeysBack()
        }
    }
    Connections {
        target: root.browser
        function onLocationEditingChanged() {
            if (!root.browser.locationEditing)
                root.giveKeysBack()
        }
        function onSearchShownChanged() {
            if (!root.browser.searchShown)
                keys.forceActiveFocus()
        }
        function onConnectShownChanged() {
            if (!root.browser.connectShown)
                root.giveKeysBack()
        }
        function onCloseWindowAsked() { root.close() }
    }
    Connections {
        target: root.browser.prefs
        function onEditingChanged() {
            if (root.browser.prefs.editing < 0)
                root.giveKeysBack()
        }
        function onShownChanged() { root.giveKeysBack() }
    }
}
