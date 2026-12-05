// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QJsonObject>
#include <QString>

#include <memory>

class AppWindow;
class QQuickItem;
class QQuickWindow;

// `faira --ui-session <script>`: the real main window, drawn in software with no display, driven
// one step at a time from a file of JSON lines (or stdin, "-", each step run as its line is read),
// so a script can press keys, point and click, and read back what the window shows: items by
// name with their places and properties, colours drawn at points, the theme's colour roles, and
// every text shown with its contrast, size, weight and family. Settings, theme and folders come
// from the environment.
//
// The steps (positions are window coordinates):
//   {"open": F, "size": [W, H]}    a fresh window on folder F at W x H
//   {"size": [W, H]}               the window resized
//   {"key": K}                     one chord, as QKeySequence reads it ("Ctrl+A", "Shift+Down")
//   {"type": "text"}               one key for each character
//   {"move"|"click"|"rclick"|"dclick": [x, y]}
//   {"hover"|"clickname"|"rclickname": N}   the same at the middle of the first item named N
//   {"wait": ms}                   the window runs for ms, 0 to 60000
//   {"now": "2026-12-04T15:00:00"} the clock dates are written against, from then on
//   {"progress": {"done", "total", "items": [i, n], "seconds_left"}}   the progress strip, shown
//   {"job": {"seconds": S}}        a stand-in copy of S seconds (0.1 to 60), run through the
//                                  window's file operations: strip, bottom slot, toast
//   {"items": [N, ...], "props": [P, ...]}  prints the items of these names that are shown
//   {"pixels": [[x, y], ...]}      prints the colours drawn there
//   {"roles": true}                prints every colour of the theme, as drawn
//   {"texts": N or null}           prints every text shown in item N (or the window)
//   {"shot": "file.png"}           saves what the window shows
// A step that prints writes one JSON line. A script that cannot be read (bad JSON, an unknown
// step, a step before the first open, a folder that is not one, a size outside 320x240 to
// 7680x4320, a wait out of range, a key that does not parse, a bad time, a job of under 0.1 or
// over 60 seconds) ends the run with exit
// status 2 and one line on stderr; a file is checked whole before anything runs.
class UiSession
{
public:
    UiSession();
    ~UiSession();

    UiSession(const UiSession &) = delete;
    UiSession &operator=(const UiSession &) = delete;

    // Runs the script at `path` ("-" for stdin); the program's exit status.
    int run(const QString &path);

    // The step a line holds, or a reason it cannot be run (`error` set).
    static QJsonObject parse(const QString &line, QString *error);

private:
    bool step(const QJsonObject &step);
    void print(const QJsonObject &line);
    QQuickWindow *window() const;

    std::unique_ptr<AppWindow> m_app;
};
