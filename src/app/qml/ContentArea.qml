// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

pragma ComponentBehavior: Bound

import QtQuick

// Where a folder's files are shown, in the view the browser says. The grid and the columns are
// made only while they are shown.
Rectangle {
    id: area

    required property Browser browser

    color: Theme.content

    FileList {
        anchors.fill: parent
        browser: area.browser
        visible: area.browser.view === Browser.List && !area.browser.searchShown && area.browser.place.length === 0
    }

    Loader {
        anchors.fill: parent
        active: area.browser.view === Browser.Grid
        visible: !area.browser.searchShown && area.browser.place.length === 0
        sourceComponent: Component {
            FileGrid { browser: area.browser }
        }
    }

    Loader {
        anchors.fill: parent
        active: area.browser.view === Browser.Columns
        visible: !area.browser.searchShown && area.browser.place.length === 0
        sourceComponent: Component {
            ColumnsView { browser: area.browser }
        }
    }

    // The trash and the recent files, in the folder's place.
    Loader {
        anchors.fill: parent
        active: area.browser.place === "trash" && !area.browser.searchShown
        sourceComponent: Component {
            TrashView { browser: area.browser }
        }
    }

    Loader {
        anchors.fill: parent
        active: area.browser.place === "recent" && !area.browser.searchShown
        sourceComponent: Component {
            RecentView { browser: area.browser }
        }
    }

    // The earlier versions of a file or folder, from the snapshots above it.
    Loader {
        anchors.fill: parent
        active: area.browser.place === "versions" && !area.browser.searchShown
        sourceComponent: Component {
            VersionsView { browser: area.browser }
        }
    }

    // While searching, the results take the folder's place.
    SearchResults {
        anchors.fill: parent
        browser: area.browser
        visible: area.browser.searchShown
    }

    // Nothing to show, said once in the middle: a search that found nothing, no recent files,
    // an empty trash, an empty folder.
    EmptyState {
        readonly property string kind: {
            const b = area.browser
            if (b.searchShown)
                return b.searchText.length > 0 && !b.search.running && b.search.message.length === 0
                        && b.search.count === 0 ? "search" : ""
            if (b.place === "recent")
                return b.recent.count === 0 ? "recent" : ""
            if (b.place === "trash")
                return b.trash.count === 0 ? "trash" : ""
            if (b.place.length > 0)
                return ""
            return b.model.count === 0 && !b.model.loading && b.model.error.length === 0 ? "folder" : ""
        }

        anchors.centerIn: parent
        visible: kind.length > 0
        icon: ({ search: "search", recent: "recent", trash: "trash" })[kind] ?? "folder"
        title: kind === "search" ? qsTr("Nothing matches “%1”").arg(area.browser.searchText)
             : kind === "recent" ? qsTr("No recent files")
             : kind === "trash" ? qsTr("The trash is empty")
             : qsTr("This folder is empty")
        hint: kind === "search" ? qsTr("Try fewer letters, or search in contents")
            : kind === "recent" ? qsTr("Files you open show here")
            : kind === "trash" ? qsTr("Things you delete wait here")
            : qsTr("Drop files here or press Ctrl+Shift+N")
    }
}
