// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "commandline.h"

#include <QCommandLineParser>
#include <QCoreApplication>

#include <cstring>

CommandLine CommandLine::parse(const QStringList &arguments)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate(
            "CommandLine", "Faira, a file manager for Omarchy and any Linux desktop"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption checkUiOption(
            QStringLiteral("check-ui"),
            QCoreApplication::translate(
                    "CommandLine",
                    "Load the main window, wait until it is shown, then exit. "
                    "Exits non-zero if the window does not load or QML warns."));
    parser.addOption(checkUiOption);
    const QCommandLineOption timeStartOption(
            QStringLiteral("time-start"),
            QCoreApplication::translate(
                    "CommandLine",
                    "Load the main window, wait for the first frame that shows "
                    "the folder's files, print how long that took, then exit."));
    parser.addOption(timeStartOption);
    const QCommandLineOption screenshotOption(
            QStringLiteral("screenshot"),
            QCoreApplication::translate(
                    "CommandLine",
                    "With --check-ui: show the window at 1200x800 and save what it shows as a "
                    "PNG image in <file>."),
            QCoreApplication::translate("CommandLine", "file"));
    parser.addOption(screenshotOption);
    const QCommandLineOption printThemeOption(
            QStringLiteral("print-theme"),
            QCoreApplication::translate(
                    "CommandLine",
                    "Print the theme, rounding, text size and icon theme Faira follows, as one "
                    "JSON object, then exit."));
    parser.addOption(printThemeOption);
    const QCommandLineOption watchThemeOption(
            QStringLiteral("watch-theme"),
            QCoreApplication::translate(
                    "CommandLine",
                    "Like --print-theme, then print one more line each time any of it "
                    "changes, until stopped."));
    parser.addOption(watchThemeOption);
    const QCommandLineOption sampleOption(
            QStringLiteral("print-graph-sample"),
            QCoreApplication::translate(
                    "CommandLine",
                    "Print the 3D graph of a fixed sample tree in the current look, with a pulse "
                    "at <position> (0 to 1) of every edge, as one JSON object, then exit."),
            QCoreApplication::translate("CommandLine", "position"));
    parser.addOption(sampleOption);
    const QCommandLineOption sampleZoomOption(
            QStringLiteral("graph-sample-zoom"),
            QCoreApplication::translate(
                    "CommandLine", "With --print-graph-sample: multiply the zoom by <factor>."),
            QCoreApplication::translate("CommandLine", "factor"));
    parser.addOption(sampleZoomOption);
    // The desktop file passes folders or URLs to open. One window shows them, a tab for each.
    parser.addPositionalArgument(QStringLiteral("locations"),
                                 QCoreApplication::translate("CommandLine", "Folders to open."),
                                 QCoreApplication::translate("CommandLine", "[locations...]"));
    parser.process(arguments);

    CommandLine line;
    line.timeStart = parser.isSet(timeStartOption);
    line.screenshot = parser.value(screenshotOption);
    line.checkUi = parser.isSet(checkUiOption) || line.timeStart || !line.screenshot.isEmpty();
    line.printTheme = parser.isSet(printThemeOption);
    line.watchTheme = parser.isSet(watchThemeOption);
    line.graphSample = parser.isSet(sampleOption);
    line.samplePosition = parser.value(sampleOption);
    line.sampleZoom = parser.value(sampleZoomOption);
    line.sampleZoomGiven = parser.isSet(sampleZoomOption);
    line.locations = parser.positionalArguments();
    return line;
}

bool CommandLine::wantsNoDisplay(int argc, const char *const *argv)
{
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        if (std::strcmp(arg, "--print-theme") == 0 || std::strcmp(arg, "--watch-theme") == 0
            || std::strcmp(arg, "--print-graph-sample") == 0
            || std::strncmp(arg, "--print-graph-sample=", 21) == 0
            || std::strcmp(arg, "--screenshot") == 0 || std::strncmp(arg, "--screenshot=", 13) == 0)
            return true;
    }
    return false;
}
