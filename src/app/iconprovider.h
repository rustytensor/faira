// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QHash>
#include <QSet>
#include <QQuickImageProvider>
#include <QString>
#include <QStringList>

#include <memory>

// Where icons are looked for: the home folder, the data folders ($XDG_DATA_HOME, then each
// $XDG_DATA_DIRS) and the theme in use. Read from the environment on the UI thread and handed to
// the threads that walk the themes, which never read the environment themselves: the UI thread
// may change it while they run.
struct IconPlaces
{
    QString home;
    QStringList dataDirs;
    QString theme;

    // The places as the environment names them now, with `theme` as the theme in use. Call it
    // from the UI thread.
    static IconPlaces now(const QString &theme);

    bool operator==(const IconPlaces &other) const = default;
};

// The icons of the installed icon themes (freedesktop Icon Theme specification), found by
// walking the icons folders of some IconPlaces (home/.icons, each data folder's icons, and the
// pixmaps folders) once, from any thread. A name found in several themes is taken from the theme
// in use, the themes it inherits, hicolor, else any; a scalable image before the largest one.
class IconIndex
{
public:
    // The index of `places`, built when it is not yet (the call waits for it). One index is
    // kept: asking for other places builds theirs in its place.
    static std::shared_ptr<const IconIndex> get(const IconPlaces &places);
    // The index of the places set last with setPlaces(), built when it is not yet.
    static std::shared_ptr<const IconIndex> get();
    // The index of `places` when it is built, else null (never waits).
    static std::shared_ptr<const IconIndex> ifBuilt(const IconPlaces &places);

    // Every icon name, sorted.
    QStringList names() const { return m_names; }
    // The image file of an icon name, or empty.
    QString fileFor(const QString &name) const { return m_files.value(name); }
    // The image file of an icon name in the theme in use, the themes it inherits or hicolor
    // (the freedesktop lookup), or empty: never another theme's.
    QString themeFileFor(const QString &name) const
    {
        return m_inTheme.contains(name) ? m_files.value(name) : QString();
    }
    // The theme in use, the themes it inherits, then hicolor.
    QStringList themeChain() const { return m_chain; }

    // The places get() without arguments uses, as the UI thread found them last (set from the
    // UI thread).
    static void setPlaces(const IconPlaces &places);

private:
    explicit IconIndex(const IconPlaces &places);

    QStringList m_names;
    QHash<QString, QString> m_files;
    QSet<QString> m_inTheme;
    QStringList m_chain;
};

// Serves the icons a person chose for files (Change Icon) to QML Image items, as
// image://icon/<icon>: a theme icon's name, or an image file's absolute path. sourceFor() makes
// the address, so QML never builds one itself.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider();

    static QString id() { return QStringLiteral("icon"); }
    static QString sourceFor(const QString &icon);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
