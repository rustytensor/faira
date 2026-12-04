// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "graphlook.h"
#include "graphlooks.h"
#include "hyprlandrounding.h"
#include "palette.h"

#include <QDBusVariant>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

// How Faira looks, as Theme.qml reads it: the colours, the corner radius, the text size and the
// icon theme, followed live.
//
// The colours come from one colors.toml, the first of:
//   $XDG_CONFIG_HOME/faira/colors.toml               the person's own theme   (source "user")
//   $XDG_STATE_HOME/omarchy/current/theme/colors.toml the current Omarchy theme (source "omarchy")
// and otherwise from the built-in palette (source "builtin"), dark or light as the desktop
// prefers (the settings portal's color-scheme). A colour a file does not give comes from the
// built-in palette of the file's mode. The same file may style the 3D graph with its own keys
// (GraphKeys, graph_style, graph_pulses and graph_edges); without them the graph is made from the
// theme's colours.
// The graph look chosen in faira.conf ([graph] look, see GraphLooks) may replace those keys
// with its own, whatever the desktop theme is.
//
// The radius is Hyprland's window rounding (HyprlandRounding). The text size follows Omarchy's
// [font] base-size, from $XDG_CONFIG_HOME/omarchy/shell.toml or else the theme's shell.toml;
// the icon theme is the one the Omarchy theme names in icons.theme.
//
// Every file read is watched, and so is every existing folder above it up to the XDG base
// folder, so an edit, a theme folder replaced or renamed over, and a file or folder made or
// removed later are all seen. The watches are set again after every read; nothing is polled.
class Appearance : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // "user", "omarchy" or "builtin".
    Q_PROPERTY(QString source READ source NOTIFY changed)
    // The colors.toml read, or empty for the built-in palette.
    Q_PROPERTY(QString path READ path NOTIFY changed)
    // "dark" or "light".
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    // Each of Palette::Keys to its "#rrggbb", always all of them.
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    // "hyprland" or "default".
    Q_PROPERTY(QString roundingSource READ roundingSource NOTIFY changed)
    // Text sizes are drawn for base size 12 and scaled by base / 12.
    Q_PROPERTY(double fontScale READ fontScale NOTIFY changed)
    // The window's normal text size: round(14 * base / 12).
    Q_PROPERTY(int fontNormal READ fontNormal NOTIFY changed)
    // The icon theme the Omarchy theme names, or empty.
    Q_PROPERTY(QString iconTheme READ iconTheme NOTIFY changed)
    // The 3D graph's colours (GraphLook::paletteFor() of the colours, the mode and the theme's
    // graph keys) by name: background, rampStart, rampMiddle, rampEnd, edge, pulse, star,
    // labelBright, labelDim, selection and floor as "#rrggbb", edgeAlpha and glowAlpha as numbers, and
    // style as "galaxy" or "grid", and trunkInEdge (whether the edges to the top-level items are
    // drawn in edge) as a bool.
    Q_PROPERTY(QVariantMap graph READ graph NOTIFY changed)
    // The graph look in use (after falling back to "theme"), and the ids of every look offered.
    Q_PROPERTY(QString graphLook READ graphLook NOTIFY changed)
    // The tree's open and close mark for folders, "#rrggbb": seen on the background and on a
    // selected row, quieter than the file names; and under the pointer, the accent.
    Q_PROPERTY(QString treeMark READ treeMark NOTIFY changed)
    Q_PROPERTY(QString treeMarkHover READ treeMarkHover NOTIFY changed)
    Q_PROPERTY(QStringList graphLookIds READ graphLookIds NOTIFY changed)
    // Previews in the 3D graph as faira.conf has them ([graph] previews, after [appearance]
    // thumbnails): "tooltip", "nodes" or "off" (Preferences::graphPreviewsFor).
    Q_PROPERTY(QString graphPreviews READ graphPreviews NOTIFY changed)

public:
    // Omarchy's default text size, the one Faira's sizes are drawn for.
    static constexpr double DesignBaseSize = 12;
    // How far the tree's mark stands out from the background and from a selected row (WCAG).
    static constexpr double TreeMarkContrast = 3.0;
    // The colour keys a colors.toml may give for the 3D graph alone.
    static const QStringList &graphKeys();

    explicit Appearance(QObject *parent = nullptr);

    QString source() const { return m_source; }
    QString path() const { return m_path; }
    QString mode() const
    {
        return m_mode == Palette::Mode::Light ? QStringLiteral("light") : QStringLiteral("dark");
    }
    QVariantMap colors() const;
    // The colour of one of Palette::Keys, "#rrggbb".
    QString colour(const QString &key) const { return m_colours.value(key); }
    int radius() const { return m_rounding.radius(); }
    QString roundingSource() const
    {
        return m_rounding.fromHyprland() ? QStringLiteral("hyprland") : QStringLiteral("default");
    }
    double baseSize() const { return m_baseSize; }
    double fontScale() const { return m_baseSize / DesignBaseSize; }
    int fontNormal() const;
    QString iconTheme() const { return m_iconTheme; }
    // The palette the graph draws with for the current colours and mode.
    Faira::GraphPalette graphPalette() const;
    QVariantMap graph() const;
    QString graphLook() const { return m_look.id; }
    // muted moved toward foreground by the least whole percent that stands out at TreeMarkContrast
    // from both background and selection.
    QString treeMark() const;
    QString treeMarkHover() const { return colour(QStringLiteral("accent")); }
    // Every graph look offered, in the order the menus show them.
    QList<GraphLooks::Look> graphLooks() const { return m_looks; }
    QStringList graphLookIds() const { return GraphLooks::idsOf(m_looks); }
    QString graphPreviews() const { return m_graphPreviews; }

    // Whether the first answers that come later (Hyprland's rounding, the desktop's colour
    // preference) are in, so what is reported is what will be shown.
    bool settled() const;

    // round(14 * base / 12).
    static int fontNormalFor(double baseSize);

    // Reads everything again now (also done by itself after any change on disk).
    Q_INVOKABLE void reload();

signals:
    void changed();
    void settledChanged();

private slots:
    void portalSettingChanged(const QString &space, const QString &key, const QDBusVariant &value);

private:
    void askPortal(bool readOne);
    void portalAnswered(Palette::Mode mode);
    void watchAgain();
    void applyIconTheme();

    // Fixed at start: where the files are.
    QString m_configHome;
    QString m_stateHome;
    QString m_userFile;
    QString m_omarchyFile;
    QString m_userShell;
    QString m_themeShell;
    QString m_iconsFile;
    QString m_settingsFile;
    QString m_looksFolder;

    QString m_source = QStringLiteral("builtin");
    QString m_path;
    Palette::Mode m_mode = Palette::Mode::Dark;
    QHash<QString, QString> m_colours;
    // The graph keys in use, each "#rrggbb", and graph_style as written: the theme file's, or
    // the chosen look's.
    QHash<QString, QString> m_graphColours;
    QString m_graphStyle;
    QString m_graphPulses;
    QString m_graphEdges;
    QString m_graphPreviews = QStringLiteral("tooltip");
    QList<GraphLooks::Look> m_looks;
    GraphLooks::Look m_look;
    double m_baseSize = DesignBaseSize;
    QString m_iconTheme;

    // The desktop's preference, for the built-in palette.
    Palette::Mode m_portalMode = Palette::Mode::Dark;
    bool m_portalSettled = false;
    QTimer m_portalGuard;

    HyprlandRounding m_rounding;
    QFileSystemWatcher m_watcher;
    // Several changes in a row (a folder removed and made again, a file rewritten) give one read.
    QTimer m_settle;
};
