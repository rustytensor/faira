// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "iconprovider.h"

#include <QHash>
#include <QObject>
#include <QString>

#include <memory>

class QThread;

// The icon theme's icons for files and for the sidebar's places, found in the installed themes
// (IconIndex) in the freedesktop way: the theme in use, the themes it inherits, hicolor. A
// file's icon is its MIME type's (cached by type, so a folder of thousands of files asks once
// for each kind), a folder's is its XDG user folder's, the home folder's or "folder", and a
// .desktop file shows its own Icon=. The themes are walked off the UI thread: until that is
// done the answers are empty and ready() follows. The walk is handed the environment as it was
// when the icon was asked for. One for the program, used from the UI thread.
class ThemeIcons : public QObject
{
    Q_OBJECT

public:
    static ThemeIcons &instance();
    ~ThemeIcons() override;

    // The theme in use: what Qt names (QIcon::themeName(), which qt6ct or the platform sets),
    // or, when it names none, Papirus-Dark if installed, else hicolor. Never GNOME's setting.
    static QString themeInUse();

    // The image file of the theme's icon for the file or folder at `path`, or empty (the theme
    // has none, or the themes are still being walked). With `wait`, waits for the walk.
    QString fileFor(const QString &path, bool isDir, bool wait = false);
    // The image file of the theme's icon for a sidebar place (PlacesModel's icon role: home,
    // desktop, documents, downloads, music, pictures, videos, trash, recent, drive, network,
    // folder), or empty.
    QString placeFileFor(const QString &place, bool wait = false);

    // The icon theme in use changed: what was found is dropped and the rows ask again.
    void refresh();

signals:
    // The themes were walked: answers given empty before may have an icon now.
    void ready();

private:
    ThemeIcons();
    // The index for the environment as it is now; null (and a walk started) when it is not
    // built yet, unless `wait`.
    std::shared_ptr<const IconIndex> index(bool wait);
    // Drops what was found when the environment or the theme changed.
    void checkEnvironment();
    QString firstIn(const IconIndex &index, const QStringList &names) const;
    void waitForWalk();

    QString m_environment;
    IconPlaces m_places;
    QString m_home;
    QHash<QString, QString> m_special;
    QHash<QString, QString> m_byType;
    QHash<QString, QString> m_byFolder;
    QHash<QString, QString> m_byDesktopFile;
    QHash<QString, QString> m_byPlace;
    QThread *m_walk = nullptr;
};
