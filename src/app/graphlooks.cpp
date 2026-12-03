// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphlooks.h"

#include "appearance.h"
#include "palette.h"
#include "themecolors.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace GraphLooks {

namespace {

const QString suffix = QStringLiteral(".toml");

// The built-in Neon Grid: the grid in the Neon Grid desktop theme's graph colours, with light
// trails for pulses and circuit edges.
Keys neonGrid()
{
    return { Palette::neonGridGraph(), QStringLiteral("grid"), QStringLiteral("trails"),
             QStringLiteral("circuit") };
}

// The built-in looks, in the order they are offered.
QList<Look> builtins()
{
    return {
        { ThemeId.toString(), QCoreApplication::translate("GraphLooks", "Desktop theme"), { } },
        { QStringLiteral("galaxy"), QCoreApplication::translate("GraphLooks", "Galaxy"), { } },
        { QStringLiteral("neon-grid"),
          QCoreApplication::translate("GraphLooks", "Neon Grid"),
          { } },
    };
}

} // namespace

QString configHome()
{
    const QString set = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (!set.isEmpty() && QDir::isAbsolutePath(set))
        return QDir::cleanPath(set);
    return QDir::homePath() + QStringLiteral("/.config");
}

QString folder(const QString &configHome)
{
    return configHome + QStringLiteral("/faira/graph-looks");
}

QString settingsFile(const QString &configHome)
{
    return configHome + QStringLiteral("/faira/faira.conf");
}

QString settingsKey()
{
    return QStringLiteral("graph/look");
}

bool isSlug(QStringView slug)
{
    return !slug.isEmpty() && std::all_of(slug.begin(), slug.end(), [](QChar c) {
        return (c >= u'a' && c <= u'z') || (c >= u'0' && c <= u'9') || c == u'-';
    });
}

QString nameOf(QStringView slug)
{
    QStringList words;
    for (QStringView word : slug.split(u'-', Qt::SkipEmptyParts)) {
        QString w = word.toString();
        w[0] = w.at(0).toUpper();
        words.append(w);
    }
    return words.join(u' ');
}

QList<Look> available(const QString &folder)
{
    QList<Look> looks = builtins();

    // Only names that can be slugs are looked at, so a folder of other files costs little.
    QStringList names =
            QDir(folder).entryList({ QStringLiteral("*.toml") },
                                   QDir::Files | QDir::System | QDir::Hidden | QDir::CaseSensitive);
    std::sort(names.begin(), names.end());
    int taken = 0;
    for (const QString &name : std::as_const(names)) {
        if (taken >= MostFiles)
            break;
        if (!name.endsWith(suffix))
            continue;
        const QStringView slug = QStringView(name).chopped(suffix.size());
        if (!isSlug(slug) || slug == ThemeId)
            continue;
        // A link counts as what it leads to; a fifo, a device or a folder is no look.
        const QFileInfo info(folder + u'/' + name);
        if (!info.isFile() || !info.isReadable() || info.size() > MostBytes)
            continue;
        ++taken;
        const QString id = slug.toString();
        const auto builtin = std::find_if(looks.begin(), looks.end(),
                                          [&id](const Look &look) { return look.id == id; });
        if (builtin != looks.end())
            builtin->path = info.filePath();
        else
            looks.append({ id, nameOf(slug), info.filePath() });
    }
    return looks;
}

QStringList idsOf(const QList<Look> &looks)
{
    QStringList ids;
    ids.reserve(looks.size());
    for (const Look &look : looks)
        ids.append(look.id);
    return ids;
}

Look chosen(const QList<Look> &looks, const QString &wanted)
{
    for (const Look &look : looks) {
        if (look.id == wanted)
            return look;
    }
    return looks.constFirst();
}

Keys parse(const QByteArray &bytes)
{
    const ThemeColors::File file = ThemeColors::parse(bytes);
    Keys keys;
    if (!file.parsed)
        return keys;
    for (const QString &key : Appearance::graphKeys()) {
        const QString value = file.colours.value(key);
        if (!value.isEmpty())
            keys.colours.insert(key, value);
    }
    keys.style = file.graphStyle;
    keys.pulses = file.graphPulses;
    keys.edges = file.graphEdges;
    return keys;
}

Keys keysOf(const Look &look)
{
    if (!look.path.isEmpty()) {
        QFile file(look.path);
        if (!file.open(QIODevice::ReadOnly))
            return { };
        return parse(file.read(MostBytes));
    }
    if (look.id == QLatin1String("neon-grid"))
        return neonGrid();
    // Galaxy gives no key: the galaxy style in the theme's colours.
    return { };
}

} // namespace GraphLooks
