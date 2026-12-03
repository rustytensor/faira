// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QByteArray>
#include <QObject>

class Appearance;

// Backs "faira --print-theme" and "faira --watch-theme": what Appearance has found, as one JSON
// object on one line of standard output:
//
//     {"colors": {"accent": "#7aa2f7", ...}, "font_normal": 14, "icon_theme": "",
//      "mode": "dark", "path": null, "radius": 8, "rounding_source": "default",
//      "source": "builtin"}
//
// The first line is written once the answers that come later (Hyprland's rounding, the desktop's
// colour preference) are in. Printing once exits; watching writes a new line each time anything
// in it changes, never the same line twice in a row.
class ThemeReport : public QObject
{
    Q_OBJECT

public:
    enum class Mode { Once, Watch };

    ThemeReport(Appearance &appearance, Mode mode, QObject *parent = nullptr);

    // The object for what appearance holds now, compact, without a line end.
    static QByteArray json(const Appearance &appearance);

private:
    void write();

    Appearance &m_appearance;
    Mode m_mode;
    QByteArray m_last;
};
