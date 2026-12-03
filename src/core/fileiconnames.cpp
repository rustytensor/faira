// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "fileiconnames.h"

#include "desktopentry.h"

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QStandardPaths>

namespace Faira {

namespace {

QString homeFolder()
{
    const QString home = qEnvironmentVariable("HOME");
    return QDir::cleanPath(home.isEmpty() ? QDir::homePath() : home);
}

void addOnce(QStringList &names, const QString &name)
{
    if (!name.isEmpty() && !names.contains(name))
        names.append(name);
}

} // namespace

QStringList FileIconNames::forType(const QMimeType &mime)
{
    QStringList names;
    if (!mime.isValid())
        return names;
    addOnce(names, mime.iconName());
    // The types it is a kind of, nearest first.
    const QMimeDatabase db;
    const QString everything = QStringLiteral("application/octet-stream");
    QStringList queue = mime.parentMimeTypes();
    QStringList seen{ mime.name() };
    while (!queue.isEmpty()) {
        const QString parent = queue.takeFirst();
        if (parent == everything || seen.contains(parent))
            continue;
        seen.append(parent);
        const QMimeType type = db.mimeTypeForName(parent);
        if (!type.isValid())
            continue;
        addOnce(names, type.iconName());
        queue.append(type.parentMimeTypes());
    }
    addOnce(names, mime.genericIconName());
    return names;
}

QHash<QString, QString> FileIconNames::specialFolders()
{
    const QString home = homeFolder();
    const std::pair<QStandardPaths::StandardLocation, const char *> folders[] = {
        { QStandardPaths::MusicLocation, "folder-music" },
        { QStandardPaths::DownloadLocation, "folder-download" },
        { QStandardPaths::DocumentsLocation, "folder-documents" },
        { QStandardPaths::PicturesLocation, "folder-pictures" },
        { QStandardPaths::MoviesLocation, "folder-videos" },
        { QStandardPaths::DesktopLocation, "user-desktop" },
        { QStandardPaths::PublicShareLocation, "folder-publicshare" },
        { QStandardPaths::TemplatesLocation, "folder-templates" },
    };
    QHash<QString, QString> special;
    for (const auto &[location, icon] : folders) {
        const QString path = QStandardPaths::writableLocation(location);
        if (path.isEmpty())
            continue;
        const QString clean = QDir::cleanPath(path);
        if (clean != home && !special.contains(clean))
            special.insert(clean, QString::fromLatin1(icon));
    }
    return special;
}

QStringList FileIconNames::forFolder(const QString &path, const QHash<QString, QString> &special,
                                     const QString &home)
{
    const QString clean = QDir::cleanPath(path);
    QStringList names;
    addOnce(names, special.value(clean));
    if (!home.isEmpty() && clean == QDir::cleanPath(home))
        addOnce(names, QStringLiteral("user-home"));
    addOnce(names, QStringLiteral("folder"));
    return names;
}

QString FileIconNames::desktopIcon(const QString &file)
{
    return DesktopEntry::read(file, QFileInfo(file).fileName()).icon;
}

QStringList FileIconNames::iconFolders()
{
    const QString home = homeFolder();
    QStringList folders{ home + QStringLiteral("/.icons") };
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    folders.append(
            (QDir::isAbsolutePath(dataHome) ? dataHome : home + QStringLiteral("/.local/share"))
            + QStringLiteral("/icons"));
    QStringList system;
    for (const QString &dir :
         qEnvironmentVariable("XDG_DATA_DIRS").split(u':', Qt::SkipEmptyParts)) {
        if (QDir::isAbsolutePath(dir))
            system.append(dir + QStringLiteral("/icons"));
    }
    if (system.isEmpty())
        system = { QStringLiteral("/usr/local/share/icons"), QStringLiteral("/usr/share/icons") };
    folders.append(system);
    return folders;
}

QString FileIconNames::chooseTheme(const QString &qtTheme, const QStringList &iconFolders)
{
    if (!qtTheme.isEmpty())
        return qtTheme;
    const QString papirus = QStringLiteral("Papirus-Dark");
    for (const QString &folder : iconFolders) {
        if (QFileInfo(folder + u'/' + papirus).isDir())
            return papirus;
    }
    return QStringLiteral("hicolor");
}

} // namespace Faira
