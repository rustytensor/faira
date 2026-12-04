// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "themereport.h"

#include "appearance.h"
#include "graphlook.h"
#include "palette.h"

#include <QCoreApplication>
#include <QJsonArray>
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

    // What the 3D graph draws with: its palette as Appearance hands it to the view, and the
    // graph library's own widths, alphas and share of the view.
    using namespace Faira::GraphLook;
    const Faira::GraphPalette palette = appearance.graphPalette();
    QJsonObject graph;
    // The look chosen in Faira (after falling back to "theme") and every look offered.
    graph.insert(QLatin1String("look"), appearance.graphLook());
    graph.insert(QLatin1String("looks"), QJsonArray::fromStringList(appearance.graphLookIds()));
    graph.insert(QLatin1String("style"), Faira::graphStyleName(palette.style));
    graph.insert(QLatin1String("pulses"), Faira::graphPulsesName(palette.pulses));
    graph.insert(QLatin1String("edges"), Faira::graphEdgesName(palette.edges));
    // Pictures of files in the graph: "tooltip", "nodes" (cards too) or "off" (also off while
    // thumbnails are).
    graph.insert(QLatin1String("previews"), appearance.graphPreviews());
    graph.insert(QLatin1String("stars"), palette.stars());
    graph.insert(QLatin1String("grid"), palette.grid());
    graph.insert(QLatin1String("background"), palette.background.name());
    // Pulses and the flash of a node, in graph_glow when the theme gives it.
    graph.insert(QLatin1String("glow"), palette.pulse.name());
    // The grid's floor: how strongly its nearest lines are drawn (0 without a floor) and the
    // colour they show over the background.
    graph.insert(QLatin1String("floor_alpha"), palette.floorAlpha());
    graph.insert(QLatin1String("floor_near"), palette.floorNear().name());
    graph.insert(QLatin1String("ramp"),
                 QJsonArray{ palette.rampStart.name(), palette.rampMiddle.name(),
                             palette.rampEnd.name() });
    graph.insert(QLatin1String("edge"), palette.edge.name());
    graph.insert(QLatin1String("edge_alpha"), palette.edgeAlpha);
    graph.insert(QLatin1String("edge_width"), EdgeWidth);
    graph.insert(QLatin1String("label_bright"), palette.labelBright.name());
    graph.insert(QLatin1String("label_dim"), palette.labelDim.name());
    // The labels' outline is the sky's own colour.
    graph.insert(QLatin1String("label_halo"), palette.background.name());
    graph.insert(QLatin1String("label_halo_alpha"), LabelHaloAlpha);
    graph.insert(QLatin1String("label_halo_width"), LabelHaloWidth);
    graph.insert(QLatin1String("glow_alpha"), palette.glowAlpha);
    graph.insert(QLatin1String("star"), palette.star.name());
    graph.insert(QLatin1String("selection"), palette.selection.name());
    graph.insert(QLatin1String("selection_width"), SelectionWidth);
    graph.insert(QLatin1String("band_alpha"),
                 QJsonArray{ bandAlpha(DepthBand::Far), bandAlpha(DepthBand::Middle),
                             bandAlpha(DepthBand::Near) });
    graph.insert(QLatin1String("view_share"), ViewShare);
    object.insert(QLatin1String("graph"), graph);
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
