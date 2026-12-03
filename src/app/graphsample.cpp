// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphsample.h"

#include "appearance.h"
#include "galaxylayout.h"
#include "graphframe.h"
#include "graphmotion.h"
#include "graphtree.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

namespace GraphSample {

namespace {

using Faira::GraphPoint;

// The sample tree, each parent before what is in it; paths are relative to the root ("").
Faira::GraphTree sampleTree()
{
    struct Item
    {
        const char *path;
        int parent;
        bool dir;
    };
    static constexpr Item items[] = {
        { "", -1, true },
        { "docs", 0, true },
        { "music", 0, true },
        { "photos", 0, true },
        { "readme.txt", 0, false },
        { "docs/old", 1, true },
        { "docs/notes.txt", 1, false },
        { "docs/plan.md", 1, false },
        { "music/a.flac", 2, false },
        { "music/b.flac", 2, false },
        { "docs/old/2019.txt", 5, false },
    };
    QList<Faira::GraphNode> nodes;
    for (const Item &item : items) {
        Faira::GraphNode node;
        node.path = QString::fromLatin1(item.path);
        node.name = node.path.section(u'/', -1);
        node.parent = item.parent;
        node.isDir = item.dir;
        nodes.append(node);
    }
    return Faira::GraphTree::fromNodes(nodes);
}

QJsonArray xyz(const GraphPoint &p)
{
    return { p.x, p.y, p.z };
}

QJsonArray xy(double x, double y)
{
    return { x, y };
}

std::optional<double> numberFrom(const QString &text)
{
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    if (!ok || text.trimmed() != text || !std::isfinite(value))
        return std::nullopt;
    return value;
}

} // namespace

std::optional<double> positionFrom(const QString &text)
{
    const std::optional<double> value = numberFrom(text);
    if (!value || *value < 0 || *value > 1)
        return std::nullopt;
    return value;
}

std::optional<double> zoomFrom(const QString &text)
{
    const std::optional<double> value = numberFrom(text);
    if (!value || *value <= 0)
        return std::nullopt;
    return value;
}

QByteArray json(const Faira::GraphPalette &palette, const QString &look, double position,
                double zoomFactor)
{
    using namespace Faira;
    const GraphTree tree = sampleTree();
    const QList<GraphPoint> points = GalaxyLayout::layOut(tree);
    const double zoom = zoomFactor;
    const GraphLook::Frame frame = GraphLook::frameFor(ViewWidth, ViewHeight, zoom);
    const auto onScreen = [&frame](const GraphPoint &p) {
        return GraphLook::project(p, GraphMotion::StartRotY, GraphMotion::StartRotX, frame);
    };

    QJsonArray nodes;
    for (int i = 0; i < tree.size(); ++i) {
        const GraphLook::Projected s = onScreen(points.at(i));
        nodes.append(QJsonObject{ { QStringLiteral("path"), tree.node(i).path },
                                  { QStringLiteral("position"), xyz(points.at(i)) },
                                  { QStringLiteral("screen"), xy(s.x, s.y) } });
    }

    QJsonArray paths;
    for (const auto &[child, parent] : tree.edges()) {
        // The edge's path in the look's shape, from the parent to the child.
        const QList<GraphPoint> path3d = GraphLook::edgePath(palette.edges, points.at(parent),
                                                             points.at(child), points.constFirst());
        QList<QPointF> screen;
        QJsonArray points3dJson;
        QJsonArray screenJson;
        for (const GraphPoint &p : path3d) {
            const GraphLook::Projected s = onScreen(p);
            screen.append({ s.x, s.y });
            points3dJson.append(xyz(p));
            screenJson.append(xy(s.x, s.y));
        }
        const double length = GraphLook::pathLength(path3d);
        QJsonObject edge{ { QStringLiteral("parent"), tree.node(parent).path },
                          { QStringLiteral("child"), tree.node(child).path },
                          { QStringLiteral("points"), points3dJson },
                          { QStringLiteral("screen"), screenJson },
                          { QStringLiteral("length"), length },
                          { QStringLiteral("screen_length"), GraphFrame::lengthOf(screen) } };
        if (palette.pulses == GraphPulseStyle::Off) {
            edge.insert(QStringLiteral("pulse"), QJsonValue::Null);
        } else {
            // The head goes along the path at constant speed in 3D, around corners and curves.
            const GraphLook::PathPoint along = GraphLook::pointOnPath(path3d, position);
            const GraphPoint &head = along.at;
            const GraphLook::Projected s = onScreen(head);
            const double arc = GraphFrame::arcTo(screen, along.piece, { s.x, s.y });
            const GraphFrame::PulseShape shape =
                    GraphFrame::pulseShape(palette.pulses, screen, arc, TailStep);
            QJsonArray tail;
            for (const GraphFrame::PulseShape::TailPoint &t : shape.tail) {
                tail.append(QJsonObject{ { QStringLiteral("distance"), t.distance },
                                         { QStringLiteral("screen"), xy(t.at.x(), t.at.y()) },
                                         { QStringLiteral("alpha"), t.alpha } });
            }
            edge.insert(QStringLiteral("pulse"),
                        QJsonObject{ { QStringLiteral("position"), position },
                                     { QStringLiteral("head"), xyz(head) },
                                     { QStringLiteral("head_screen"),
                                       xy(shape.head.x(), shape.head.y()) },
                                     { QStringLiteral("alpha"), shape.alpha },
                                     { QStringLiteral("tail"), tail } });
        }
        paths.append(edge);
    }

    const QJsonObject object{
        { QStringLiteral("look"), look },
        { QStringLiteral("pulses"), graphPulsesName(palette.pulses) },
        { QStringLiteral("edges"), graphEdgesName(palette.edges) },
        { QStringLiteral("view"), QJsonArray{ int(ViewWidth), int(ViewHeight) } },
        { QStringLiteral("zoom"), zoom },
        // The root sits at the layout's middle; curved edges bow away from it.
        { QStringLiteral("centre"), xyz(points.constFirst()) },
        { QStringLiteral("nodes"), nodes },
        { QStringLiteral("paths"), paths },
    };
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray json(const Appearance &appearance, double position, double zoomFactor)
{
    return json(appearance.graphPalette(), appearance.graphLook(), position, zoomFactor);
}

} // namespace GraphSample
