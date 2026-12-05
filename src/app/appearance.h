// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "hyprlandrounding.h"
#include "palette.h"

#include <QDBusVariant>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QString>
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
// built-in palette of the file's mode. Keys Faira does not use are ignored.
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
    // The tree's open and close mark for folders, "#rrggbb": seen on the background and on a
    // selected row, quieter than the file names; and under the pointer, the accent.
    Q_PROPERTY(QString treeMark READ treeMark NOTIFY changed)
    Q_PROPERTY(QString treeMarkHover READ treeMarkHover NOTIFY changed)
    // Secondary text, "#rrggbb": the background moved toward the foreground by the least share
    // (see mutedShare()) that reads at MutedContrast on every surface the window has; and a
    // fainter one, 0.08 less, only for large text and headings in capitals.
    Q_PROPERTY(QString textMuted READ textMuted NOTIFY changed)
    Q_PROPERTY(QString textFaint READ textFaint NOTIFY changed)
    // A selected row, tile or column row, "#rrggbb": the background with a wash of the accent
    // (0.22 in a dark theme, 0.20 in a light one), and the stripe along its left edge, the accent
    // or, where the accent does not stand out from the fill, the accent moved toward the text.
    Q_PROPERTY(QString selectedRow READ selectedRow NOTIFY changed)
    Q_PROPERTY(QString selectedStripe READ selectedStripe NOTIFY changed)
    // Text on a selected row: the foreground, moved toward white in a dark theme (black in a
    // light one) by the least step of 0.05 that reads at SelectedTextContrast on selectedRow.
    Q_PROPERTY(QString selectedText READ selectedText NOTIFY changed)
    // Text on a card (a tooltip), moved the same way to read at SelectedTextContrast on
    // lighter_background.
    Q_PROPERTY(QString cardText READ cardText NOTIFY changed)
    // The label of a button filled with the danger colour (red): the text on the accent
    // (darker_background, or lighter_background in a light theme) where it reads at 4.5 : 1 on
    // red, else black or white, whichever reads better.
    Q_PROPERTY(QString dangerLabel READ dangerLabel NOTIFY changed)

public:
    // Omarchy's default text size, the one Faira's sizes are drawn for.
    static constexpr double DesignBaseSize = 12;
    // How far the tree's mark stands out from the background and from a selected row (WCAG).
    static constexpr double TreeMarkContrast = 3.0;
    // How far secondary text stands out from each surface, and the stripe of a selected row
    // from its fill (WCAG).
    static constexpr double MutedContrast = 4.5;
    static constexpr double StripeContrast = 3.0;
    static constexpr double SelectedTextContrast = 7.0;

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
    // muted moved toward foreground by the least whole percent that stands out at TreeMarkContrast
    // from both background and selection.
    QString treeMark() const;
    QString treeMarkHover() const { return colour(QStringLiteral("accent")); }
    // The share of the way from background to foreground secondary text takes: the least whole
    // hundredth from 0.60 that reads at MutedContrast on dark_background, background, selection
    // and lighter_background; 1 when none does.
    double mutedShare() const;
    QString textMuted() const;
    QString textFaint() const;
    QString selectedRow() const;
    QString selectedStripe() const;
    QString selectedText() const;
    QString cardText() const;
    QString dangerLabel() const;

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
    // The foreground moved toward white (black in a light theme) by the least step of 0.05 that
    // reads at SelectedTextContrast on `surface`.
    QString strongText(const QString &surface) const;

    // Fixed at start: where the files are.
    QString m_configHome;
    QString m_stateHome;
    QString m_userFile;
    QString m_omarchyFile;
    QString m_userShell;
    QString m_themeShell;
    QString m_iconsFile;

    QString m_source = QStringLiteral("builtin");
    QString m_path;
    Palette::Mode m_mode = Palette::Mode::Dark;
    QHash<QString, QString> m_colours;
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
