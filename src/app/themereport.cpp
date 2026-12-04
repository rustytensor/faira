// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "themereport.h"

#include "appearance.h"
#include "palette.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include <cstdio>

ThemeReport::ThemeReport(Appearance &appearance, Mode mode, QObject *parent)
    : QObject(parent), m_appearance(appearance), m_mode(mode)
{
    connect(&m_appearance, &Appearance::settledChanged, this, &ThemeReport::write);
    if (m_mode == Mode::Watch)
        connect(&m_appearance, &Appearance::changed, this, &ThemeReport::write);
    // From the event loop, so the program is running when it exits.
    QTimer::singleShot(0, this, &ThemeReport::write);
}

QByteArray ThemeReport::json(const Appearance &appearance)
{
    QJsonObject colours;
    for (const QString &key : Palette::keys())
        colours.insert(key, appearance.colour(key));
    QJsonObject object;
    object.insert(QLatin1String("source"), appearance.source());
    object.insert(QLatin1String("path"),
                  appearance.path().isEmpty() ? QJsonValue(QJsonValue::Null)
                                              : QJsonValue(appearance.path()));
    object.insert(QLatin1String("mode"), appearance.mode());
    object.insert(QLatin1String("colors"), colours);
    object.insert(QLatin1String("radius"), appearance.radius());
    object.insert(QLatin1String("rounding_source"), appearance.roundingSource());
    object.insert(QLatin1String("font_normal"), appearance.fontNormal());
    object.insert(QLatin1String("icon_theme"), appearance.iconTheme());
    // The tree's folder mark, and its colour under the pointer.
    object.insert(QLatin1String("tree_mark"), appearance.treeMark());
    object.insert(QLatin1String("tree_mark_hover"), appearance.treeMarkHover());
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

void ThemeReport::write()
{
    // Printing once means once, even if something changes before the program has left.
    if (!m_appearance.settled() || (m_mode == Mode::Once && !m_last.isEmpty()))
        return;
    const QByteArray line = json(m_appearance);
    if (line == m_last)
        return;
    m_last = line;
    std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
    if (m_mode == Mode::Once)
        QCoreApplication::exit(0);
}
