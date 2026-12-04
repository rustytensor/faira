// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphframe.h"

#include "graphgrowth.h"
#include "graphmotion.h"
#include "graphsky.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace Faira {

namespace {

// Discs are cut into this many slices at most and at least, more for larger ones.
constexpr int FewestSlices = 6;
constexpr int MostSlices = 32;

struct Circle
{
    std::array<float, MostSlices> c{ };
    std::array<float, MostSlices> s{ };
};

// The unit circle cut into n slices, worked out once for each n.
const Circle &circle(int n)
{
    static const auto table = [] {
        std::array<Circle, MostSlices + 1> all{ };
        for (int k = FewestSlices; k <= MostSlices; ++k) {
            for (int i = 0; i < k; ++i) {
                const double a = 2 * std::numbers::pi * i / k;
                all[k].c[i] = float(std::cos(a));
                all[k].s[i] = float(std::sin(a));
            }
        }
        return all;
    }();
    return table[std::clamp(n, FewestSlices, MostSlices)];
}

// How far apart the points of a trail's tail are when drawn, in px: close enough for its fade to
// look smooth.
constexpr double TrailDrawStep = 6;

int slicesFor(double radius)
{
    return std::clamp(int(radius * 1.6) + FewestSlices, FewestSlices, MostSlices);
}

unsigned char channel(double value)
{
    return static_cast<unsigned char>(std::clamp(int(std::lround(value)), 0, 255));
}

} // namespace

void GraphFrame::setGraph(const QList<GraphPoint> &points, const QList<int> &sizes,
                          const QList<int> &groups, const QStringList &names,
                          const QList<QPair<int, int>> &edges)
{
    m_points = points;
    m_sizes = sizes;
    m_groups = groups;
    m_names = names;
    m_edges = edges;
    m_pathShape.reset();
    m_projected.clear();
    m_radii.clear();
    m_baseRadii.clear();
    m_distances.clear();
    m_shown.clear();
    m_labels.clear();
    clear();
}

void GraphFrame::clear()
{
    m_vertices.clear();
    m_indices.clear();
}

quint32 GraphFrame::vertex(double x, double y, const GraphRgb &colour, double alpha)
{
    const double a = std::clamp(alpha, 0.0, 1.0);
    m_vertices.push_back({ float(x), float(y), channel(colour.r * a), channel(colour.g * a),
                           channel(colour.b * a), channel(a * 255) });
    return quint32(m_vertices.size() - 1);
}

void GraphFrame::triangle(quint32 a, quint32 b, quint32 c)
{
    m_indices.push_back(a);
    m_indices.push_back(b);
    m_indices.push_back(c);
}

void GraphFrame::disc(double x, double y, double r, const GraphRgb &colour, double alpha)
{
    if (r <= 0 || alpha <= 0)
        return;
    // A disc smaller than its soft edge covers less of its pixels: its alpha shrinks to match
    // (a cone of radius r + 0.5 holding as much as a disc of radius r).
    const double inner = std::max(0.0, r - Feather);
    const double outer = r + Feather;
    if (inner <= 0)
        alpha *= std::min(1.0, 3 * r * r / (outer * outer));
    const int n = slicesFor(r);
    const Circle &unit = circle(n);
    const quint32 centre = vertex(x, y, colour, alpha);
    const quint32 first = quint32(m_vertices.size());
    for (int i = 0; i < n; ++i) {
        if (inner > 0)
            vertex(x + unit.c[i] * inner, y + unit.s[i] * inner, colour, alpha);
        vertex(x + unit.c[i] * outer, y + unit.s[i] * outer, colour, 0);
    }
    const quint32 step = inner > 0 ? 2 : 1;
    for (int i = 0; i < n; ++i) {
        const quint32 here = first + quint32(i) * step;
        const quint32 next = first + quint32((i + 1) % n) * step;
        if (inner > 0) {
            triangle(centre, here, next);
            triangle(here, here + 1, next + 1);
            triangle(here, next + 1, next);
        } else {
            triangle(centre, here, next);
        }
    }
}

void GraphFrame::ring(double x, double y, double inner, double outer, const GraphRgb &colour,
                      double alpha)
{
    if (outer <= inner || alpha <= 0)
        return;
    const double radii[4] = { std::max(0.0, inner - Feather), inner + Feather,
                              std::max(inner + Feather, outer - Feather), outer + Feather };
    const double alphas[4] = { 0, alpha, alpha, 0 };
    const int n = slicesFor(outer);
    const Circle &unit = circle(n);
    const quint32 first = quint32(m_vertices.size());
    for (int i = 0; i < n; ++i) {
        for (int k = 0; k < 4; ++k)
            vertex(x + unit.c[i] * radii[k], y + unit.s[i] * radii[k], colour, alphas[k]);
    }
    for (int i = 0; i < n; ++i) {
        const quint32 here = first + quint32(i) * 4;
        const quint32 next = first + quint32((i + 1) % n) * 4;
        for (quint32 k = 0; k < 3; ++k) {
            triangle(here + k, here + k + 1, next + k + 1);
            triangle(here + k, next + k + 1, next + k);
        }
    }
}

void GraphFrame::line(double ax, double ay, double bx, double by, double width,
                      const GraphRgb &colour, double alphaA, double alphaB)
{
    const double dx = bx - ax;
    const double dy = by - ay;
    const double length = std::hypot(dx, dy);
    if (length <= 0 || (alphaA <= 0 && alphaB <= 0))
        return;
    // A strip as wide as the line and its soft edge, brightest on its spine; the spine's alpha is
    // raised or lowered so the strip holds as much as a line of the width asked for.
    const double half = width / 2 + Feather;
    const double spine = width / half;
    const double nx = -dy / length * half;
    const double ny = dx / length * half;
    const quint32 first = quint32(m_vertices.size());
    vertex(ax - nx, ay - ny, colour, 0);
    vertex(ax, ay, colour, alphaA * spine);
    vertex(ax + nx, ay + ny, colour, 0);
    vertex(bx - nx, by - ny, colour, 0);
    vertex(bx, by, colour, alphaB * spine);
    vertex(bx + nx, by + ny, colour, 0);
    triangle(first, first + 1, first + 4);
    triangle(first, first + 4, first + 3);
    triangle(first + 1, first + 2, first + 5);
    triangle(first + 1, first + 5, first + 4);
}

void GraphFrame::litDisc(double x, double y, double r, const GraphRgb &colour, double alpha)
{
    using namespace GraphLook;
    // Too small for a rim to show: one disc of the bright colour.
    if (r < GridRimFrom) {
        disc(x, y, r, colour, alpha);
        return;
    }
    if (r >= GridGlowFrom)
        disc(x, y, r * GridGlowScale, colour, GridGlowAlpha * alpha);
    const double core = r * GridCoreShare;
    disc(x, y, core + Feather, mix(colour, m_palette.background, GridCoreDim), alpha);
    ring(x, y, core, r, colour, alpha);
}

double GraphFrame::trailLength(double screenLength)
{
    return std::clamp(GraphPulses::TrailShare * screenLength, GraphPulses::TrailShortest,
                      GraphPulses::TrailLongest);
}

double GraphFrame::lengthOf(const QList<QPointF> &path)
{
    double length = 0;
    for (qsizetype i = 1; i < path.size(); ++i)
        length += std::hypot(path.at(i).x() - path.at(i - 1).x(),
                             path.at(i).y() - path.at(i - 1).y());
    return length;
}

QPointF GraphFrame::pointAlong(const QList<QPointF> &path, double arc)
{
    if (path.isEmpty())
        return { };
    if (arc <= 0)
        return path.constFirst();
    double walked = 0;
    for (qsizetype i = 1; i < path.size(); ++i) {
        const QPointF &a = path.at(i - 1);
        const QPointF &b = path.at(i);
        const double piece = std::hypot(b.x() - a.x(), b.y() - a.y());
        if (piece > 0 && walked + piece >= arc) {
            const double f = (arc - walked) / piece;
            return a + (b - a) * f;
        }
        walked += piece;
    }
    return path.constLast();
}

GraphFrame::PulseShape GraphFrame::pulseShape(GraphPulseStyle style, const QList<QPointF> &path,
                                              double headArc, double step)
{
    PulseShape shape;
    if (style == GraphPulseStyle::Off || path.isEmpty())
        return shape;
    const double length = lengthOf(path);
    const double arc = std::clamp(headArc, 0.0, length);
    shape.head = pointAlong(path, arc);
    if (style == GraphPulseStyle::Dots) {
        shape.alpha = GraphPulses::DotAlpha;
        return shape;
    }
    shape.alpha = GraphPulses::TrailHeadAlpha;
    // The tail fades as the square of the way to its end, so the light gathers near the head;
    // on the first stretch of an edge it is cut at the edge's start.
    const double full = trailLength(length);
    const double drawn = std::min(full, arc);
    const auto alphaAt = [&shape, full](double d) {
        const double left = std::max(0.0, 1.0 - d / full);
        return shape.alpha * left * left;
    };
    const int pieces = std::max(1, int(std::ceil(drawn / std::max(step, 0.01))));
    shape.tail.reserve(pieces + 1);
    shape.tail.append({ 0.0, shape.head, shape.alpha });
    if (drawn <= 0)
        return shape;
    for (int k = 1; k <= pieces; ++k) {
        const double d = drawn * k / pieces;
        shape.tail.append({ d, pointAlong(path, arc - d), alphaAt(d) });
    }
    return shape;
}

double GraphFrame::arcTo(const QList<QPointF> &path, int piece, QPointF at)
{
    if (path.isEmpty())
        return 0;
    const int last = int(std::clamp<qsizetype>(piece, 0, path.size() - 1));
    double arc = 0;
    for (int i = 1; i <= last; ++i)
        arc += std::hypot(path.at(i).x() - path.at(i - 1).x(), path.at(i).y() - path.at(i - 1).y());
    return arc + std::hypot(at.x() - path.at(last).x(), at.y() - path.at(last).y());
}

QList<GraphPoint> GraphFrame::pathOf(int child, int parent) const
{
    const GraphPoint centre = m_points.isEmpty() ? GraphPoint{ } : m_points.constFirst();
    return GraphLook::edgePath(m_palette.edges, m_points.at(parent), m_points.at(child), centre);
}

void GraphFrame::makePaths()
{
    if (m_pathShape == m_palette.edges && m_paths.size() == m_edges.size())
        return;
    m_pathShape = m_palette.edges;
    m_paths.clear();
    m_paths.reserve(m_edges.size());
    const int n = int(m_points.size());
    for (const auto &[child, parent] : std::as_const(m_edges)) {
        if (child < 0 || parent < 0 || child >= n || parent >= n)
            m_paths.append(QList<GraphPoint>());
        else
            m_paths.append(pathOf(child, parent));
    }
}

void GraphFrame::polyline(const QList<QPointF> &path, double width, const GraphRgb &colour,
                          double alpha, bool squareCorners)
{
    for (qsizetype i = 1; i < path.size(); ++i) {
        QPointF a = path.at(i - 1);
        QPointF b = path.at(i);
        if (squareCorners) {
            // Each piece reaches half its width past a corner, so the outside of the turn is
            // filled square.
            const double length = std::hypot(b.x() - a.x(), b.y() - a.y());
            if (length > 0) {
                const QPointF along = (b - a) * (width / 2 / length);
                if (i > 1)
                    a -= along;
                if (i < path.size() - 1)
                    b += along;
            }
        }
        line(a.x(), a.y(), b.x(), b.y(), width, colour, alpha, alpha);
    }
}

void GraphFrame::pulse(const PulseShape &shape)
{
    if (shape.alpha <= 0)
        return;
    const GraphRgb &colour = m_palette.pulse;
    for (qsizetype i = 1; i < shape.tail.size(); ++i) {
        const PulseShape::TailPoint &a = shape.tail.at(i - 1);
        const PulseShape::TailPoint &b = shape.tail.at(i);
        line(a.at.x(), a.at.y(), b.at.x(), b.at.y(), GraphPulses::TrailGlowWidth, colour,
             m_palette.glowAlpha * a.alpha, m_palette.glowAlpha * b.alpha);
    }
    for (qsizetype i = 1; i < shape.tail.size(); ++i) {
        const PulseShape::TailPoint &a = shape.tail.at(i - 1);
        const PulseShape::TailPoint &b = shape.tail.at(i);
        line(a.at.x(), a.at.y(), b.at.x(), b.at.y(), GraphPulses::TrailWidth, colour, a.alpha,
             b.alpha);
    }
    disc(shape.head.x(), shape.head.y(), GraphPulses::GlowRadius, colour, m_palette.glowAlpha);
    disc(shape.head.x(), shape.head.y(), GraphPulses::DotRadius, colour, shape.alpha);
}

void GraphFrame::floor(const View &view, const GraphLook::Frame &frame)
{
    using namespace GraphLook;
    // Lines along x and along z, each in pieces, at GridFloorAlpha where they are nearest and
    // fading with depth (by their perspective factor) and toward the plane's round rim, so the
    // square's corners never show. A piece reaching too close to the camera, where the
    // perspective is held and no longer true, is left out; so is one wholly off the view.
    const int half = int(std::lround(GridExtent / GridStep));
    const double tilt = view.rotX + GridTilt;
    const double nearestP = CameraDistance / (2 * NearestDepth);
    const auto fadeAt = [](double u, double w, const Projected &at) {
        const double rim = std::clamp((GridExtent - std::hypot(u, w)) / GridFloorRim, 0.0, 1.0);
        const double depth = std::clamp(
                (at.p - GridFloorGoneAt) / (GridFloorFullAt - GridFloorGoneAt), 0.0, 1.0);
        return GridFloorAlpha * rim * depth;
    };
    const auto off = [&view](const Projected &a, const Projected &b) {
        return (a.x < 0 && b.x < 0) || (a.y < 0 && b.y < 0)
                || (a.x > view.width && b.x > view.width)
                || (a.y > view.height && b.y > view.height);
    };
    const auto at = [](int axis, double along, double across) {
        return axis == 0 ? GraphPoint{ along, GridFloorY, across }
                         : GraphPoint{ across, GridFloorY, along };
    };
    for (int axis = 0; axis < 2; ++axis) {
        for (int k = -half; k <= half; ++k) {
            const double across = k * GridStep;
            // Only the part of the line inside the plane's round rim.
            const double reach =
                    std::sqrt(std::max(0.0, GridExtent * GridExtent - across * across));
            if (reach <= 0)
                continue;
            const double u0 = -reach;
            Projected from = project(at(axis, u0, across), view.rotY, tilt, frame);
            double fadeFrom = fadeAt(u0, across, from);
            for (int piece = 1; piece <= GridPieces; ++piece) {
                const double u1 = -reach + 2 * reach * piece / GridPieces;
                const Projected to = project(at(axis, u1, across), view.rotY, tilt, frame);
                const double fadeTo = fadeAt(u1, across, to);
                if ((fadeFrom > 0 || fadeTo > 0) && from.p < nearestP && to.p < nearestP
                    && !off(from, to)) {
                    line(from.x, from.y, to.x, to.y, GridLineWidth, m_palette.floor, fadeFrom,
                         fadeTo);
                    ++m_drawnGrid;
                }
                from = to;
                fadeFrom = fadeTo;
            }
        }
    }
}

void GraphFrame::prepare(const View &view, const GraphFlash *flash, const GraphPulses *pulses,
                         const GraphSky *sky, const GrowthReplay *growth,
                         const std::function<double(const QString &)> &measure)
{
    using namespace GraphLook;
    clear();
    m_labels.clear();
    m_drawn = m_drawnEdges = m_drawnPulses = m_drawnStars = m_drawnGrid = 0;
    const int n = int(m_points.size());
    const Frame frame = frameFor(view.width, view.height, view.zoom);

    // The sky: three layers, far first, each shifted by the turn and twinkling in its groups.
    // The grid style has none: its floor is drawn instead.
    if (m_palette.stars() && sky && sky->tile() > 1) {
        for (int layer = 0; layer < GraphSky::LayerCount; ++layer) {
            const QList<GraphSky::Star> &stars = sky->stars(layer);
            const double base = GraphSky::layerAlpha(layer);
            double twinkles[GraphSky::TwinkleGroups];
            for (int g = 0; g < GraphSky::TwinkleGroups; ++g)
                twinkles[g] = GraphSky::twinkle(view.timeMs, g, layer);
            for (int i = 0; i < stars.size(); ++i) {
                const QPointF at = sky->position(layer, i, view.rotY, view.rotX);
                if (at.x() > view.width + 2 || at.y() > view.height + 2)
                    continue;
                const GraphSky::Star &s = stars.at(i);
                disc(at.x(), at.y(), s.r, GraphSky::tintColour(m_palette, s.tint),
                     base * twinkles[std::clamp(s.group, 0, GraphSky::TwinkleGroups - 1)]);
                ++m_drawnStars;
            }
        }
        for (const GraphSky::Meteor &m : sky->meteors()) {
            const double fade = m.fade();
            const double speed = std::hypot(m.vx, m.vy);
            if (fade <= 0 || speed <= 0)
                continue;
            const double tail = m.tailLength();
            line(m.x, m.y, m.x - m.vx / speed * tail, m.y - m.vy / speed * tail, 1.2,
                 m_palette.star, fade * 0.9, 0);
            disc(m.x, m.y, 1.1, m_palette.star, fade);
        }
    }

    if (m_palette.grid())
        floor(view, frame);

    // Where every node lands, how large, and whether "Watch it grow" has reached it.
    m_projected.resize(n);
    m_radii.assign(size_t(n), 0.0);
    m_baseRadii.assign(size_t(n), 0.0);
    m_distances.assign(size_t(n), 0.0);
    m_shown.assign(size_t(n), 1);
    for (int i = 0; i < n; ++i) {
        m_projected[i] = project(m_points.at(i), view.rotY, view.rotX, frame);
        m_distances[size_t(i)] = cameraDistance(m_points.at(i), view.rotY, view.rotX);
        if (growth && !growth->shown(i))
            m_shown[size_t(i)] = 0;
        const int size = i < m_sizes.size() ? m_sizes.at(i) : 1;
        m_baseRadii[size_t(i)] = nodeRadius(frame.s, size, m_projected.at(i).p, 0.0);
        m_radii[size_t(i)] =
                nodeRadius(frame.s, size, m_projected.at(i).p, flash ? flash->at(i) : 0.0);
    }

    // The tree's edges, thin and half see-through, under the nodes: each in the colour of the
    // branch it leads into (its node's group), so every top-level folder shows as an arm of its own
    // colour; an edge of group 0 in the palette's edge colour, and so are the edges from the
    // folder walked (node 0) to its top-level items when the theme asks. In the grid style each edge is
    // stronger and lies on a soft glow of its own colour; the glows go first, so no glow covers a
    // line.
    // Each edge follows its path (straight, curved or a circuit's right-angle pieces) on screen,
    // from the parent to the child.
    const bool grid = m_palette.grid();
    makePaths();
    const bool square = m_palette.edges == GraphEdgeShape::Circuit;
    m_screenPaths.resize(m_edges.size());
    for (qsizetype e = 0; e < m_edges.size(); ++e) {
        const auto &[a, b] = m_edges.at(e);
        QList<QPointF> &screen = m_screenPaths[e];
        screen.clear();
        if (a < 0 || b < 0 || a >= n || b >= n)
            continue;
        const QList<GraphPoint> &path = m_paths.at(e);
        screen.reserve(path.size());
        for (qsizetype k = 0; k < path.size(); ++k) {
            // The ends are the nodes, projected already.
            const Projected at = k == 0    ? m_projected.at(b)
                    : k == path.size() - 1 ? m_projected.at(a)
                                           : project(path.at(k), view.rotY, view.rotX, frame);
            screen.append({ at.x, at.y });
        }
    }
    for (int pass = grid ? 0 : 1; pass < 2; ++pass) {
        for (qsizetype e = 0; e < m_edges.size(); ++e) {
            const auto &[a, b] = m_edges.at(e);
            if (a < 0 || b < 0 || a >= n || b >= n || !m_shown[size_t(a)] || !m_shown[size_t(b)])
                continue;
            const int group = a < m_groups.size() ? m_groups.at(a) : 0; // a is the child
            const bool trunk = m_palette.trunkInEdge && b == 0;
            const GraphRgb colour =
                    group > 0 && !trunk ? groupColour(m_palette, group) : m_palette.edge;
            if (pass == 0) {
                polyline(m_screenPaths.at(e), GridEdgeGlowWidth, colour, GridEdgeGlowAlpha, square);
                continue;
            }
            polyline(m_screenPaths.at(e), EdgeWidth, colour, m_palette.edgeAlpha, square);
            ++m_drawnEdges;
        }
    }

    // The nodes: far band first, one batch per colour in each band. A flash makes a node larger
    // (in its radius) and brighter.
    const QList<NodeBatch> batches =
            batchNodes(m_projected, m_groups, [this](int i) { return m_shown[size_t(i)] != 0; });
    for (const NodeBatch &batch : batches) {
        const GraphRgb colour = groupColour(m_palette, batch.group);
        const double alpha = bandAlpha(batch.band);
        for (int i : batch.nodes) {
            const double lit = flash ? flash->at(i) : 0.0;
            const Projected &p = m_projected.at(i);
            const GraphRgb shade =
                    lit > 0 ? mix(colour, m_palette.pulse, std::min(1.0, lit) * 0.5) : colour;
            const double strength = lit > 0 ? std::min(1.0, alpha + lit * 0.6) : alpha;
            if (grid)
                litDisc(p.x, p.y, m_radii[size_t(i)], shade, strength);
            else
                disc(p.x, p.y, m_radii[size_t(i)], shade, strength);
            ++m_drawn;
        }
    }

    // A ring round the node the keys are on.
    if (view.selected >= 0 && view.selected < n && m_shown[size_t(view.selected)]) {
        const Projected &p = m_projected.at(view.selected);
        const double r = m_radii[size_t(view.selected)];
        ring(p.x, p.y, r + SelectionGap, r + SelectionGap + SelectionWidth, m_palette.selection,
             0.7);
    }

    // The pulses, part of the way along their edge: dots, or trails with their tail behind
    // them; none when the palette turns them off. The head is where the share of the edge's
    // length in 3D it has travelled lands on screen.
    if (pulses && m_palette.pulses != GraphPulseStyle::Off) {
        for (const GraphPulses::Pulse &p : pulses->pulses()) {
            const int a = pulses->from(p);
            const int b = pulses->to(p);
            if (a < 0 || b < 0 || a >= n || b >= n || !m_shown[size_t(a)] || !m_shown[size_t(b)])
                continue;
            // The edge's path runs from its parent; a pulse going the other way runs it backwards.
            const bool fromParent = a == m_edges.at(p.edge).second;
            QList<GraphPoint> path = m_paths.at(p.edge);
            QList<QPointF> screen = m_screenPaths.at(p.edge);
            if (path.size() < 2 || screen.size() != path.size())
                continue;
            if (!fromParent) {
                std::reverse(path.begin(), path.end());
                std::reverse(screen.begin(), screen.end());
            }
            const PathPoint along = pointOnPath(path, std::clamp(p.t, 0.0, 1.0));
            const Projected head = project(along.at, view.rotY, view.rotX, frame);
            const double arc = arcTo(screen, along.piece, { head.x, head.y });
            pulse(pulseShape(m_palette.pulses, screen, arc, TrailDrawStep));
            ++m_drawnPulses;
        }
    }

    // The tooltip of the node under the mouse (or the keys), beside it.
    m_tooltip = { };
    if (view.tooltipNode >= 0 && view.tooltipNode < n && view.tooltipWidth > 0
        && view.tooltipHeight > 0) {
        const Projected &p = m_projected.at(view.tooltipNode);
        m_tooltip = tooltipBox(p.x, p.y, view.tooltipWidth, view.tooltipHeight, view.width,
                               view.height);
    }

    // The labels, when zoomed in far enough; while hovered, clear of the tooltip and not for its node.
    if (view.zoom >= LabelZoom) {
        QList<LabelCandidate> candidates;
        candidates.reserve(n);
        for (int i = 0; i < n; ++i) {
            const Projected &p = m_projected.at(i);
            candidates.append({ p.x, p.y, p.p, i < m_sizes.size() ? m_sizes.at(i) : 1,
                                m_radii[size_t(i)], i < m_names.size() ? m_names.at(i) : QString(),
                                m_shown[size_t(i)] != 0 });
        }
        LabelsAvoid avoid;
        if (view.tooltipClearsLabels) {
            avoid.node = view.tooltipNode;
            avoid.box = m_tooltip;
        }
        m_labels = placeLabels(candidates, view.zoom, view.width, view.height, m_palette, measure,
                               avoid);
    }
}

QPointF GraphFrame::pointOf(int node) const
{
    if (node < 0 || node >= m_projected.size())
        return { -1, -1 };
    return { m_projected.at(node).x, m_projected.at(node).y };
}

double GraphFrame::radiusOf(int node) const
{
    return node >= 0 && size_t(node) < m_radii.size() ? m_radii[size_t(node)] : 0.0;
}

double GraphFrame::baseRadiusOf(int node) const
{
    return node >= 0 && size_t(node) < m_baseRadii.size() ? m_baseRadii[size_t(node)] : 0.0;
}

double GraphFrame::distanceOf(int node) const
{
    return node >= 0 && size_t(node) < m_distances.size() ? m_distances[size_t(node)] : 0.0;
}

GraphRgb GraphFrame::colourOf(int node) const
{
    return GraphLook::groupColour(m_palette,
                                  node >= 0 && node < m_groups.size() ? m_groups.at(node) : 0);
}

int GraphFrame::nodeAt(double x, double y) const
{
    int found = -1;
    double nearest = std::numeric_limits<double>::max();
    for (int i = 0; i < m_projected.size(); ++i) {
        if (size_t(i) >= m_shown.size() || !m_shown[size_t(i)])
            continue;
        const GraphLook::Projected &p = m_projected.at(i);
        const double distance = std::hypot(x - p.x, y - p.y);
        if (distance <= m_radii[size_t(i)] + PickSlack && distance < nearest) {
            nearest = distance;
            found = i;
        }
    }
    return found;
}

} // namespace Faira
