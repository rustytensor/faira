// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "themeicons.h"

#include "fileiconnames.h"
#include "iconprovider.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QMimeDatabase>
#include <QThread>

using Faira::FileIconNames;

namespace {

// The key a file's type is cached by, as the folder model keys it: everything after the first
// dot ("x.tar.gz" -> "tar.gz"), or the whole name when it has none ("Makefile").
QString typeKey(const QString &name)
{
    const qsizetype dot = name.indexOf(u'.', 1);
    return dot > 0 ? name.mid(dot + 1).toLower() : u'/' + name;
}

QString environmentNow()
{
    QString key;
    for (const char *name : { "HOME", "XDG_DATA_HOME", "XDG_DATA_DIRS", "XDG_CONFIG_HOME" })
        key += qEnvironmentVariable(name) + u'\n';
    return key + QIcon::themeName();
}

} // namespace

ThemeIcons &ThemeIcons::instance()
{
    static ThemeIcons icons;
    return icons;
}

ThemeIcons::ThemeIcons()
{
    if (QCoreApplication *app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, &ThemeIcons::waitForWalk);
}

ThemeIcons::~ThemeIcons()
{
    waitForWalk();
}

void ThemeIcons::waitForWalk()
{
    if (m_walk) {
        m_walk->wait();
        delete m_walk;
        m_walk = nullptr;
    }
}

QString ThemeIcons::themeInUse()
{
    return FileIconNames::chooseTheme(QIcon::themeName(), FileIconNames::iconFolders());
}

void ThemeIcons::checkEnvironment()
{
    const QString now = environmentNow();
    if (now == m_environment)
        return;
    m_environment = now;
    m_places = IconPlaces::now(themeInUse());
    IconIndex::setPlaces(m_places);
    const QString home = qEnvironmentVariable("HOME");
    m_home = QDir::cleanPath(home.isEmpty() ? QDir::homePath() : home);
    m_special = FileIconNames::specialFolders();
    m_byType.clear();
    m_byFolder.clear();
    m_byDesktopFile.clear();
    m_byPlace.clear();
}

std::shared_ptr<const IconIndex> ThemeIcons::index(bool wait)
{
    if (wait) {
        waitForWalk();
        return IconIndex::get(m_places);
    }
    if (auto built = IconIndex::ifBuilt(m_places))
        return built;
    if (!m_walk) {
        m_walk = QThread::create([places = m_places] { IconIndex::get(places); });
        connect(m_walk, &QThread::finished, this, [this] {
            if (!m_walk)
                return;
            QThread *done = m_walk;
            m_walk = nullptr;
            done->wait();
            done->deleteLater();
            // Empty answers were not kept, so the rows only need to ask again.
            emit ready();
        });
        m_walk->start(QThread::LowPriority);
    }
    return nullptr;
}

void ThemeIcons::refresh()
{
    checkEnvironment();
    emit ready();
}

QString ThemeIcons::firstIn(const IconIndex &index, const QStringList &names) const
{
    for (const QString &name : names) {
        if (QDir::isAbsolutePath(name)) {
            if (QFileInfo(name).isFile())
                return name;
            continue;
        }
        const QString file = index.themeFileFor(name);
        if (!file.isEmpty())
            return file;
    }
    return { };
}

QString ThemeIcons::fileFor(const QString &path, bool isDir, bool wait)
{
    if (path.isEmpty())
        return { };
    checkEnvironment();
    const auto found = index(wait);
    if (!found)
        return { };

    if (isDir) {
        const QString clean = QDir::cleanPath(path);
        auto at = m_byFolder.constFind(clean);
        if (at == m_byFolder.cend())
            at = m_byFolder.insert(
                    clean, firstIn(*found, FileIconNames::forFolder(clean, m_special, m_home)));
        return at.value();
    }

    const QString name = QFileInfo(path).fileName();
    const QString key = typeKey(name);
    // A .desktop file shows its own icon: a name looked up in every theme (as launchers do),
    // or an image file.
    if (key.endsWith(QLatin1String("desktop"))) {
        const QMimeType mime = QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension);
        if (mime.name() == QLatin1String("application/x-desktop")) {
            auto at = m_byDesktopFile.constFind(path);
            if (at == m_byDesktopFile.cend()) {
                const QString icon = FileIconNames::desktopIcon(path);
                QString file;
                if (QDir::isAbsolutePath(icon))
                    file = QFileInfo(icon).isFile() ? icon : QString();
                else if (!icon.isEmpty())
                    file = found->fileFor(icon);
                at = m_byDesktopFile.insert(path, file);
            }
            if (!at.value().isEmpty())
                return at.value();
        }
    }

    auto at = m_byType.constFind(key);
    if (at == m_byType.cend()) {
        const QMimeType mime = QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension);
        at = m_byType.insert(key, firstIn(*found, FileIconNames::forType(mime)));
    }
    return at.value();
}

QString ThemeIcons::placeFileFor(const QString &place, bool wait)
{
    checkEnvironment();
    const auto found = index(wait);
    if (!found)
        return { };
    auto at = m_byPlace.constFind(place);
    if (at != m_byPlace.cend())
        return at.value();
    static const QHash<QString, QStringList> names = {
        { QStringLiteral("home"), { QStringLiteral("user-home"), QStringLiteral("folder") } },
        { QStringLiteral("desktop"), { QStringLiteral("user-desktop"), QStringLiteral("folder") } },
        { QStringLiteral("documents"),
          { QStringLiteral("folder-documents"), QStringLiteral("folder") } },
        { QStringLiteral("downloads"),
          { QStringLiteral("folder-download"), QStringLiteral("folder") } },
        { QStringLiteral("music"), { QStringLiteral("folder-music"), QStringLiteral("folder") } },
        { QStringLiteral("pictures"),
          { QStringLiteral("folder-pictures"), QStringLiteral("folder") } },
        { QStringLiteral("videos"), { QStringLiteral("folder-videos"), QStringLiteral("folder") } },
        { QStringLiteral("trash"), { QStringLiteral("user-trash") } },
        { QStringLiteral("recent"), { QStringLiteral("document-open-recent") } },
        { QStringLiteral("drive"), { QStringLiteral("drive-harddisk") } },
        { QStringLiteral("network"),
          { QStringLiteral("network-server"), QStringLiteral("folder-remote") } },
        { QStringLiteral("folder"), { QStringLiteral("folder") } },
    };
    const QStringList wanted = names.value(place, { QStringLiteral("folder") });
    return m_byPlace.insert(place, firstIn(*found, wanted)).value();
}
