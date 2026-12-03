// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "iconprovider.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QMutex>
#include <QUrl>

#include <algorithm>

namespace {

constexpr int defaultWanted = 64;

// The themes an icon is looked for in, best first: the theme in use, the themes it inherits
// (its index.theme's Inherits=, followed in turn), then hicolor.
QStringList chainOf(const QString &wanted, const QStringList &iconDirs)
{
    QStringList chain;
    QStringList queue;
    if (!wanted.isEmpty())
        queue.append(wanted);
    while (!queue.isEmpty()) {
        const QString theme = queue.takeFirst();
        if (theme.isEmpty() || chain.contains(theme) || theme == QLatin1String("hicolor"))
            continue;
        chain.append(theme);
        for (const QString &base : iconDirs) {
            QFile index(base + u'/' + theme + QStringLiteral("/index.theme"));
            if (!index.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            bool inGroup = false;
            while (!index.atEnd()) {
                const QString line = QString::fromUtf8(index.readLine()).trimmed();
                if (line.startsWith(u'[')) {
                    inGroup = line == QLatin1String("[Icon Theme]");
                    continue;
                }
                if (inGroup && line.startsWith(QLatin1String("Inherits="))) {
                    for (const QString &parent : line.mid(9).split(u',', Qt::SkipEmptyParts))
                        queue.append(parent.trimmed());
                }
            }
            break;
        }
    }
    chain.append(QStringLiteral("hicolor"));
    return chain;
}

// Ranks of the themes outside the chain and of the pixmaps folders.
constexpr int otherThemes = 100;
constexpr int pixmapFolders = 101;

// Smaller is better: the theme first (its place in the chain), then the kind of image.
int rankOf(int themeRank, const QString &relative)
{
    // "48x48/places/x.png" or "places/48/x.svg": the largest number in the path is its size.
    int size = 0;
    const bool scalable = relative.contains(QLatin1String("scalable"))
            || relative.endsWith(QLatin1String(".svg"))
            || relative.endsWith(QLatin1String(".svgz"));
    qsizetype i = 0;
    while (i < relative.size()) {
        if (relative.at(i).isDigit()) {
            int n = 0;
            while (i < relative.size() && relative.at(i).isDigit())
                n = n * 10 + relative.at(i++).digitValue();
            size = std::max(size, std::min(n, 1024));
        } else {
            ++i;
        }
    }
    return themeRank * 10000 + (scalable ? 0 : 2000 - size);
}

} // namespace

IconPlaces IconPlaces::now(const QString &theme)
{
    IconPlaces places;
    const QString home = qEnvironmentVariable("HOME");
    places.home = home.isEmpty() ? QDir::homePath() : home;
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    places.dataDirs.append(QDir::isAbsolutePath(dataHome)
                                   ? dataHome
                                   : places.home + QStringLiteral("/.local/share"));
    QStringList system;
    for (const QString &dir :
         qEnvironmentVariable("XDG_DATA_DIRS").split(u':', Qt::SkipEmptyParts)) {
        if (QDir::isAbsolutePath(dir))
            system.append(dir);
    }
    if (system.isEmpty())
        system = { QStringLiteral("/usr/local/share"), QStringLiteral("/usr/share") };
    places.dataDirs.append(system);
    places.theme = theme;
    return places;
}

namespace {

// One index is kept, built again only for other places. Kept at namespace scope, so they
// outlive anything that waits for a build at exit.
QMutex indexLock;
std::shared_ptr<const IconIndex> builtIndex;
IconPlaces builtFor;
IconPlaces placesSet;

} // namespace

void IconIndex::setPlaces(const IconPlaces &places)
{
    QMutexLocker locker(&indexLock);
    placesSet = places;
}

std::shared_ptr<const IconIndex> IconIndex::get()
{
    IconPlaces places;
    {
        QMutexLocker locker(&indexLock);
        places = placesSet;
    }
    return get(places);
}

std::shared_ptr<const IconIndex> IconIndex::get(const IconPlaces &places)
{
    QMutexLocker locker(&indexLock);
    if (!builtIndex || places != builtFor) {
        builtIndex = std::shared_ptr<const IconIndex>(new IconIndex(places));
        builtFor = places;
    }
    return builtIndex;
}

std::shared_ptr<const IconIndex> IconIndex::ifBuilt(const IconPlaces &places)
{
    QMutexLocker locker(&indexLock);
    return builtIndex && places == builtFor ? builtIndex : nullptr;
}

IconIndex::IconIndex(const IconPlaces &places)
{
    const QStringList kinds = { QStringLiteral("*.png"), QStringLiteral("*.svg"),
                                QStringLiteral("*.svgz"), QStringLiteral("*.xpm") };
    QStringList iconDirs{ places.home + QStringLiteral("/.icons") };
    QStringList pixmapDirs;
    for (const QString &dir : places.dataDirs) {
        iconDirs.append(dir + QStringLiteral("/icons"));
        pixmapDirs.append(dir + QStringLiteral("/pixmaps"));
    }

    QHash<QString, int> ranks;
    const auto consider = [&](const QString &file, int rank) {
        const QString fileName = QFileInfo(file).fileName();
        const qsizetype dot = fileName.lastIndexOf(u'.');
        if (dot <= 0)
            return;
        const QString name = fileName.left(dot);
        const auto at = ranks.constFind(name);
        if (at != ranks.cend() && *at <= rank)
            return;
        ranks.insert(name, rank);
        m_files.insert(name, file);
    };

    m_chain = chainOf(places.theme, iconDirs);
    for (const QString &base : std::as_const(iconDirs)) {
        const QDir dir(base);
        const QStringList themes = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &theme : themes) {
            const qsizetype inChain = m_chain.indexOf(theme);
            const int themeRank = inChain >= 0 ? int(inChain) : otherThemes;
            const QString themeDir = dir.filePath(theme);
            QDirIterator it(themeDir, kinds, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                const QString file = it.next();
                consider(file, rankOf(themeRank, file.mid(themeDir.size())));
            }
        }
    }
    for (const QString &base : std::as_const(pixmapDirs)) {
        QDirIterator it(base, kinds, QDir::Files);
        while (it.hasNext())
            consider(it.next(), rankOf(pixmapFolders, QString()));
    }
    for (auto it = ranks.cbegin(); it != ranks.cend(); ++it) {
        if (it.value() < otherThemes * 10000)
            m_inTheme.insert(it.key());
    }
    m_names = m_files.keys();
    std::sort(m_names.begin(), m_names.end(), [](const QString &a, const QString &b) {
        const int c = a.compare(b, Qt::CaseInsensitive);
        return c != 0 ? c < 0 : a < b;
    });
}

IconProvider::IconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image,
                          QQmlImageProviderBase::ForceAsynchronousImageLoading)
{
}

QString IconProvider::sourceFor(const QString &icon)
{
    if (icon.isEmpty())
        return { };
    return QStringLiteral("image://icon/") + QString::fromLatin1(QUrl::toPercentEncoding(icon));
}

QImage IconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QString icon = id;
    if (icon.contains(u'%'))
        icon = QUrl::fromPercentEncoding(icon.toUtf8());
    const QString file = QDir::isAbsolutePath(icon) ? icon : IconIndex::get()->fileFor(icon);
    QImage image;
    if (!file.isEmpty()) {
        QImageReader reader(file);
        reader.setAutoTransform(true);
        const int wanted = std::max(requestedSize.width(), requestedSize.height()) > 0
                ? std::max(requestedSize.width(), requestedSize.height())
                : defaultWanted;
        QSize native = reader.size();
        if (!native.isValid() || native.isEmpty())
            native = QSize(wanted, wanted);
        reader.setScaledSize(native.scaled(wanted, wanted, Qt::KeepAspectRatio));
        image = reader.read();
    }
    if (size)
        *size = image.size();
    return image;
}
