// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QString>
#include <QStringList>

// What the program was asked to do when started.
struct CommandLine
{
    bool checkUi = false; // load the window, wait for its first frame, exit
    bool timeStart =
            false; // like checkUi, but waits for the first frame showing the folder's files
    QString screenshot; // with checkUi: where to save a picture of the window (PNG)
    bool printTheme = false; // print the look Faira found (JSON) and exit
    bool watchTheme = false; // print it, then a new line each time it changes
    QString uiSession; // drive the window from this script of JSON lines ("-": stdin)
    bool printDates = false; // print how the window writes each time (locations: now, then times)
    QStringList locations; // folders, files or file:// URLs to open, in order

    // The first location, or empty for the home folder (the window opens a tab for each).
    QString startLocation() const { return locations.isEmpty() ? QString() : locations.first(); }

    // Reads `arguments` (the program name first). --help and --version print and exit here, as
    // does an option the program does not know.
    static CommandLine parse(const QStringList &arguments);

    // Whether argv asks for a run without a window to show (--print-theme, --watch-theme,
    // --screenshot, --ui-session, --print-dates), read before the application exists so the
    // platform can still be chosen.
    static bool wantsNoDisplay(int argc, const char *const *argv);
};
