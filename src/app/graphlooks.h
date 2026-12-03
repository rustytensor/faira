// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

// The 3D graph's looks, chosen in Faira whatever the desktop theme is. A look is a set of the
// graph keys of colors.toml (graph_style, graph_pulses, graph_edges and the colours of
// Appearance::graphKeys()); a key it leaves out is worked out from the theme's colours, as for a
// theme without graph keys.
//
// The looks offered, in this order:
//   theme       the desktop theme's own graph keys (the default)
//   galaxy      the galaxy style in the theme's colours, the theme's graph keys ignored
//   neon-grid   the Neon Grid look, every colour given
//   <slug>      $XDG_CONFIG_HOME/faira/graph-looks/<slug>.toml, by name
// A file with the slug of a built-in look replaces it in its place; theme.toml is never a look.
// Slugs are lower case letters, digits and hyphens; a file that is not a regular file after
// following links, cannot be read or is larger than MostBytes is not a look, and at most
// MostFiles files are taken, in name order.
//
// The choice is kept in faira.conf as `look` in group `graph`; an id that names no look reads as
// `theme`.
namespace GraphLooks {

inline constexpr qsizetype MostBytes = 64 * 1024;
inline constexpr int MostFiles = 100;

// The id of the default look, the desktop theme's own graph keys.
inline constexpr QStringView ThemeId = u"theme";

struct Look
{
    QString id;
    // As shown in Preferences and the menu.
    QString name;
    // The file it is read from, or empty for a built-in look.
    QString path;

    bool operator==(const Look &other) const = default;
};

// The graph keys a look gives, as Appearance keeps them: colours as "#rrggbb" by key, and
// graph_style, graph_pulses and graph_edges as written (empty when the look gives none).
struct Keys
{
    QHash<QString, QString> colours;
    QString style;
    QString pulses;
    QString edges;
};

// $XDG_CONFIG_HOME, or ~/.config when it is unset or not an absolute path.
QString configHome();
// The folder of the person's own looks under a config folder.
QString folder(const QString &configHome);
// faira.conf under a config folder, and the key the choice is kept under in it.
QString settingsFile(const QString &configHome);
QString settingsKey();

bool isSlug(QStringView slug);
// "deep-sea" is "Deep Sea", as Omarchy names its themes.
QString nameOf(QStringView slug);

// Every look offered with the files of `folder`, in the order the menus show them.
QList<Look> available(const QString &folder);
// The ids of these looks.
QStringList idsOf(const QList<Look> &looks);
// The look `wanted` names among these, or the theme's when it names none.
Look chosen(const QList<Look> &looks, const QString &wanted);

// The keys of a look: a built-in one's own, a file's graph keys (every other key is left out).
// The theme's look gives none here: Appearance takes the theme's own.
Keys keysOf(const Look &look);
// The graph keys of a look file's bytes.
Keys parse(const QByteArray &bytes);

} // namespace GraphLooks
