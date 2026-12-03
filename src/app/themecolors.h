// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "palette.h"

#include <QByteArray>
#include <QHash>
#include <QString>

// Reading the small TOML files Omarchy writes: colors.toml (a theme's colours and mode) and
// shell.toml (where [font] base-size sets the text size). Plain functions on bytes, so they are
// checked without a window or a file system.
namespace ThemeColors {

// A theme file is a few hundred bytes; anything far larger is not one and is read only this far.
inline constexpr qsizetype MostBytes = 256 * 1024;

// What a colors.toml says.
struct File
{
    // False for bytes that are not a text file (binary data, broken UTF-8): such a file is
    // treated as no theme at all, in dark mode.
    bool parsed = false;
    Palette::Mode mode = Palette::Mode::Dark;
    // The colour keys the file gives as "#rrggbb" (lower case), from its top level only. Any key
    // may be here; only Palette::Keys are used.
    QHash<QString, QString> colours;
    // The top-level graph_style, graph_pulses and graph_edges values as written (quotes taken off),
    // or empty.
    QString graphStyle;
    QString graphPulses;
    QString graphEdges;
};

// Reads a colors.toml. A value is "#rrggbb", '#rrggbb' or a bare #rrggbb, each with an optional
// trailing comment; a value of any other kind (rgba(...), a name, three or eight digits) is left
// out. mode is light only when the file says "light".
File parse(const QByteArray &bytes);

// The colour of every one of Palette::Keys: the file's own, else the built-in palette's for the
// file's mode. A file that could not be parsed gives the dark built-in palette.
QHash<QString, QString> resolve(const File &file);

// Whether text is a colour as Faira takes it: '#' and six hex digits.
bool isHexColour(QStringView text);

// The value of key in [section] of a small TOML file, with its quotes taken off and any trailing
// comment left out; empty when the file does not set it. An empty section means the top level.
QString value(const QByteArray &bytes, const QString &section, const QString &key);

} // namespace ThemeColors
