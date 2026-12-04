// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphlook.h"

#include "graphtree.h"

#include <algorithm>
#include <cmath>

namespace Faira {

QString GraphRgb::name() const
{
    return QStringLiteral("#%1%2%3")
            .arg(r, 2, 16, QLatin1Char('0'))
            .arg(g, 2, 16, QLatin1Char('0'))
            .arg(b, 2, 16, QLatin1Char('0'));
}

GraphStyle graphStyleNamed(const QString &name)
{
    return name == QLatin1String("grid") ? GraphStyle::Grid : GraphStyle::Galaxy;
}

QString graphStyleName(GraphStyle style)
{
    return style == GraphStyle::Grid ? QStringLiteral("grid") : QStringLiteral("galaxy");
}

GraphPulseStyle graphPulsesNamed(const QString &name)
{
    if (name == QLatin1String("trails"))
        return GraphPulseStyle::Trails;
    if (name == QLatin1String("off"))
        return GraphPulseStyle::Off;
    return GraphPulseStyle::Dots;
}

QString graphPulsesName(GraphPulseStyle style)
{
    switch (style) {
    case GraphPulseStyle::Trails:
        return QStringLiteral("trails");
    case GraphPulseStyle::Off:
        return QStringLiteral("off");
    case GraphPulseStyle::Dots:
        break;
    }
    return QStringLiteral("dots");
}

GraphEdgeShape graphEdgesNamed(const QString &name)
{
    if (name == QLatin1String("curved"))
        return GraphEdgeShape::Curved;
    if (name == QLatin1String("circuit"))
        return GraphEdgeShape::Circuit;
    return GraphEdgeShape::Straight;
}

QString graphEdgesName(GraphEdgeShape shape)
{
    switch (shape) {
    case GraphEdgeShape::Curved:
        return QStringLiteral("curved");
    case GraphEdgeShape::Circuit:
        return QStringLiteral("circuit");
    case GraphEdgeShape::Straight:
        break;
    }
    return QStringLiteral("straight");
}

double GraphPalette::floorAlpha() const
{
    return grid() ? GraphLook::GridFloorAlpha : 0.0;
}

GraphRgb GraphPalette::floorNear() const
{
    return GraphLook::mix(background, floor, floorAlpha());
}

namespace GraphLook {

Frame frameFor(double width, double height, double zoom)
{
    return { width / 2, height / 2, std::min(width, height) * ViewShare * zoom };
}

double perspective(double z)
{
    return CameraDistance / std::max(NearestDepth, CameraDistance + z);
}

Projected project(const GraphPoint &point, double rotY, double rotX, const Frame &frame)
{
    const double cy = std::cos(rotY), sy = std::sin(rotY);
    const double cx = std::cos(rotX), sx = std::sin(rotX);
    const double x1 = point.x * cy + point.z * sy;
    const double z1 = -point.x * sy + point.z * cy;
    const double y1 = point.y * cx - z1 * sx;
    const double z2 = point.y * sx + z1 * cx;
    const double p = perspective(z2);
    return { frame.cx + x1 * frame.s * p, frame.cy + y1 * frame.s * p, p };
}

namespace {

GraphPoint plus(const GraphPoint &a, const GraphPoint &b)
{
    return { a.x + b.x, a.y + b.y, a.z + b.z };
}

GraphPoint minus(const GraphPoint &a, const GraphPoint &b)
{
    return { a.x - b.x, a.y - b.y, a.z - b.z };
}

GraphPoint times(const GraphPoint &a, double k)
{
    return { a.x * k, a.y * k, a.z * k };
}

double dot(const GraphPoint &a, const GraphPoint &b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

double norm(const GraphPoint &a)
{
    return std::sqrt(dot(a, a));
}

// The part of v square to the unit direction u.
GraphPoint across(const GraphPoint &v, const GraphPoint &u)
{
    return minus(v, times(u, dot(v, u)));
}

} // namespace

QList<GraphPoint> edgePath(GraphEdgeShape shape, const GraphPoint &parent, const GraphPoint &child,
                           const GraphPoint &centre)
{
    if (shape == GraphEdgeShape::Circuit) {
        // Along y, then x, then z; a piece that would have no length is left out.
        QList<GraphPoint> path{ parent };
        const GraphPoint corners[] = { { parent.x, child.y, parent.z },
                                       { child.x, child.y, parent.z },
                                       child };
        for (const GraphPoint &corner : corners) {
            if (!(corner == path.constLast()))
                path.append(corner);
        }
        if (path.size() == 1)
            path.append(child);
        return path;
    }
    const GraphPoint chord = minus(child, parent);
    const double length = norm(chord);
    if (shape == GraphEdgeShape::Straight || length <= 0)
        return { parent, child };

    // The curve bows away from the centre, square to the chord; from the centre itself, or where
    // the way out runs along the chord, toward +y (or +x when the chord is upright).
    const GraphPoint unit = times(chord, 1 / length);
    const GraphPoint middle = times(plus(parent, child), 0.5);
    const double near = 1e-9 * std::max(1.0, length);
    GraphPoint out = norm(minus(parent, centre)) > near ? across(minus(middle, centre), unit)
                                                        : GraphPoint{ };
    if (norm(out) <= near)
        out = across({ 0, 1, 0 }, unit);
    if (norm(out) <= near)
        out = across({ 1, 0, 0 }, unit);
    const GraphPoint control = plus(middle, times(out, 2 * CurveBow * length / norm(out)));
    QList<GraphPoint> path;
    path.reserve(CurveSegments + 1);
    for (int k = 0; k <= CurveSegments; ++k) {
        const double t = double(k) / CurveSegments;
        const double u = 1 - t;
        path.append(
                plus(plus(times(parent, u * u), times(control, 2 * u * t)), times(child, t * t)));
    }
    path.first() = parent;
    path.last() = child;
    return path;
}

double pathLength(const QList<GraphPoint> &path)
{
    double length = 0;
    for (qsizetype i = 1; i < path.size(); ++i)
        length += norm(minus(path.at(i), path.at(i - 1)));
    return length;
}

PathPoint pointOnPath(const QList<GraphPoint> &path, double t)
{
    if (path.isEmpty())
        return { };
    const double want = std::clamp(t, 0.0, 1.0) * pathLength(path);
    double walked = 0;
    for (qsizetype i = 1; i < path.size(); ++i) {
        const GraphPoint step = minus(path.at(i), path.at(i - 1));
        const double piece = norm(step);
        if (piece > 0 && (walked + piece >= want || i == path.size() - 1)) {
            const double f = std::clamp((want - walked) / piece, 0.0, 1.0);
            return { plus(path.at(i - 1), times(step, f)), int(i - 1) };
        }
        walked += piece;
    }
    return { path.constLast(), int(std::max<qsizetype>(0, path.size() - 2)) };
}

DepthBand bandOf(double p)
{
    if (p < 0.93)
        return DepthBand::Far;
    if (p < 1.07)
        return DepthBand::Middle;
    return DepthBand::Near;
}

double bandAlpha(DepthBand band)
{
    switch (band) {
    case DepthBand::Far:
        return 0.42;
    case DepthBand::Middle:
        return 0.72;
    case DepthBand::Near:
        break;
    }
    return 0.95;
}

double cameraDistance(const GraphPoint &point, double rotY, double rotX)
{
    // The same turn as project().
    const double cy = std::cos(rotY), sy = std::sin(rotY);
    const double cx = std::cos(rotX), sx = std::sin(rotX);
    const double x1 = point.x * cy + point.z * sy;
    const double z1 = -point.x * sy + point.z * cy;
    const double y1 = point.y * cx - z1 * sx;
    const double z2 = point.y * sx + z1 * cx;
    return std::hypot(x1, y1, z2 + CameraDistance);
}

double nodeRadius(double s, int size, double p, double flash)
{
    return (std::max(1.0, s / 340.0) + size / 100.0) * p * (1 + flash * 1.6);
}

GraphRgb mix(const GraphRgb &from, const GraphRgb &to, double share)
{
    const auto channel = [share](int a, int b) { return int(std::lround(a + (b - a) * share)); };
    return { channel(from.r, to.r), channel(from.g, to.g), channel(from.b, to.b) };
}

namespace {

// WCAG relative luminance.
double luminance(const GraphRgb &colour)
{
    const auto linear = [](int channel) {
        const double c = channel / 255.0;
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(colour.r) + 0.7152 * linear(colour.g) + 0.0722 * linear(colour.b);
}

// Whether every channel of the three colours lies within `spread` of the others.
bool oneColour(const GraphRgb &a, const GraphRgb &b, const GraphRgb &c, int spread)
{
    const auto close = [spread](int x, int y, int z) {
        return std::max({ x, y, z }) - std::min({ x, y, z }) <= spread;
    };
    return close(a.r, b.r, c.r) && close(a.g, b.g, c.g) && close(a.b, b.b, c.b);
}

} // namespace

double contrast(const GraphRgb &a, const GraphRgb &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

GraphRgb readable(const GraphRgb &colour, const GraphRgb &background, const GraphRgb &toward,
                  double least)
{
    for (int percent = 0; percent <= 100; ++percent) {
        const GraphRgb out = mix(colour, toward, percent / 100.0);
        if (contrast(out, background) >= least)
            return out;
    }
    return toward;
}

GraphPalette paletteFor(const GraphTheme &theme)
{
    constexpr GraphRgb black{ 0, 0, 0 };
    constexpr GraphRgb white{ 255, 255, 255 };
    const GraphRgb bg = theme.graphBackground.value_or(theme.background);
    GraphRgb fg = theme.foreground;
    GraphRgb bright = theme.brightForeground;
    bool light = theme.light;
    if (theme.graphBackground) {
        // A background of the graph's own may be light in a dark theme or the other way round:
        // the sky's own lightness decides, and the theme's text colours give way to plain white
        // or black where they would not read on it.
        light = contrast(bg, black) > contrast(bg, white);
        const GraphRgb ink = light ? black : white;
        if (contrast(fg, bg) < LabelDimContrast)
            fg = readable(fg, bg, ink, LabelDimContrast);
        if (contrast(bright, bg) < LabelDimContrast)
            bright = readable(bright, bg, ink, LabelDimContrast);
    }

    GraphPalette palette;
    palette.background = bg;
    palette.style = theme.style;
    palette.pulses = theme.pulses;
    palette.edges = theme.edges;
    const double least = light ? RampContrastLight : RampContrast;
    if (oneColour(theme.cyan, theme.magenta, theme.yellow, MonochromeSpread)) {
        palette.rampStart = readable(mix(fg, bg, MonochromeStart), bg, fg, least);
        palette.rampMiddle = readable(mix(fg, bg, 0.25), bg, fg, least);
        palette.rampEnd = readable(mix(fg, bg, 0.5), bg, fg, least);
    } else {
        palette.rampStart = readable(theme.cyan, bg, fg, least);
        palette.rampMiddle = readable(theme.magenta, bg, fg, least);
        palette.rampEnd = readable(theme.yellow, bg, fg, least);
    }
    // Stops the theme gives are its own choice, held only to the same floor.
    if (theme.graphRampStart)
        palette.rampStart = readable(*theme.graphRampStart, bg, fg, least);
    if (theme.graphRampMiddle)
        palette.rampMiddle = readable(*theme.graphRampMiddle, bg, fg, least);
    if (theme.graphRampEnd)
        palette.rampEnd = readable(*theme.graphRampEnd, bg, fg, least);

    palette.edge = theme.graphEdge.value_or(mix(bg, fg, 0.4));
    palette.trunkInEdge = theme.graphEdge.has_value();
    // The floor shows at GridFloorAlpha; what it shows must stand out from the sky.
    const auto shows = [&bg](const GraphRgb &colour) {
        return contrast(mix(bg, colour, GridFloorAlpha), bg) >= GridFloorContrast;
    };
    palette.floor = palette.edge;
    const GraphRgb ink = contrast(bg, GraphRgb{ 0, 0, 0 }) > contrast(bg, GraphRgb{ 255, 255, 255 })
            ? GraphRgb{ 0, 0, 0 }
            : GraphRgb{ 255, 255, 255 };
    for (const GraphRgb &toward : { fg, ink }) {
        if (shows(palette.floor))
            break;
        const GraphRgb from = palette.floor;
        for (int percent = 1; percent <= 100; ++percent) {
            palette.floor = mix(from, toward, percent / 100.0);
            if (shows(palette.floor))
                break;
        }
    }
    if (theme.style == GraphStyle::Grid)
        palette.edgeAlpha = GridEdgeAlpha;
    else
        palette.edgeAlpha = light ? EdgeAlphaLight : EdgeAlphaDark;
    palette.glowAlpha = light ? GlowAlphaLight : GlowAlphaDark;
    palette.pulse = theme.graphGlow.value_or(light ? mix(theme.cyan, fg, 0.35)
                                                   : mix(theme.cyan, bright, 0.6));
    palette.star = light ? mix(bg, fg, 0.3) : bright;
    if (theme.graphLabel) {
        // Pushed toward the text colour when it does not read; the small labels are made from it
        // the way they are made from the text colour, then pushed further when that is not enough.
        const GraphRgb label = *theme.graphLabel;
        palette.labelBright = readable(label, bg, fg, LabelDimContrast);
        GraphRgb dim = readable(mix(bg, label, 0.55), bg, label, LabelDimContrast);
        if (contrast(dim, bg) < LabelDimContrast)
            dim = readable(dim, bg, fg, LabelDimContrast);
        palette.labelDim = dim;
    } else {
        palette.labelBright = bright;
        palette.labelDim = readable(mix(bg, fg, 0.55), bg, fg, LabelDimContrast);
    }
    palette.selection = theme.accent;
    return palette;
}

GraphRgb groupColour(const GraphPalette &palette, int group)
{
    const int last = GroupCount - 1;
    const double t = double(std::clamp(group, 0, last)) / last;
    if (t < RampMiddleAt)
        return mix(palette.rampStart, palette.rampMiddle, t / RampMiddleAt);
    return mix(palette.rampMiddle, palette.rampEnd, (t - RampMiddleAt) / (1 - RampMiddleAt));
}

int spreadGroup(int place, int count)
{
    const int last = GroupCount - 1;
    if (count > last)
        return 1 + place % last;
    if (count <= 1)
        return int(std::lround(RampMiddleAt * last)); // the middle stop, group 15
    return 1 + int(std::lround(double(place) * (last - 1) / (count - 1)));
}

QList<int> groupsOf(const GraphTree &tree)
{
    QList<int> groups(tree.size(), 0);
    if (tree.isEmpty())
        return groups;
    // The place of each top-level item among the folder walked's children.
    QList<int> top(tree.size(), -1);
    const QList<int> &firsts = tree.node(0).children;
    for (qsizetype k = 0; k < firsts.size(); ++k)
        top[firsts.at(k)] = int(k);
    for (int i = 1; i < tree.size(); ++i) {
        const int parent = tree.node(i).parent;
        if (parent > 0 && top.at(i) < 0)
            top[i] = top.at(parent);
        groups[i] = top.at(i) < 0 ? 0 : spreadGroup(top.at(i), int(firsts.size()));
    }
    return groups;
}

QList<NodeBatch> batchNodes(const QList<Projected> &points, const QList<int> &groups,
                            const std::function<bool(int)> &shown)
{
    // [band][group] -> nodes, filled in one pass.
    QList<QList<int>> buckets(3 * GroupCount);
    for (qsizetype i = 0; i < points.size(); ++i) {
        if (shown && !shown(int(i)))
            continue;
        const int group = std::clamp(i < groups.size() ? groups.at(i) : 0, 0, GroupCount - 1);
        const int band = int(bandOf(points.at(i).p));
        buckets[band * GroupCount + group].append(int(i));
    }
    QList<NodeBatch> batches;
    for (int band = 0; band < 3; ++band) {
        for (int group = 0; group < GroupCount; ++group) {
            QList<int> &nodes = buckets[band * GroupCount + group];
            if (!nodes.isEmpty())
                batches.append({ DepthBand(band), group, std::move(nodes) });
        }
    }
    return batches;
}

double labelMinSize(double zoom)
{
    return std::max(40.0, 200.0 - (zoom - LabelZoom) * 90.0);
}

double labelAlpha(double zoom)
{
    if (zoom < LabelZoom)
        return 0;
    return std::min(1.0, (zoom - LabelZoom) * 1.5) * 0.85;
}

double monospaceWidth(const QString &text, int pixelSize)
{
    // A monospace face's advance is about 0.6 of its size.
    return text.size() * pixelSize * 0.6;
}

Box tooltipBox(double x, double y, double w, double h, double viewWidth, double viewHeight)
{
    const double left = std::max(0.0, std::min(viewWidth - w, x + TooltipGap));
    const double top = std::max(0.0, std::min(viewHeight - h, y - h / 2));
    return { left, top, left + w, top + h };
}

Box labelBox(const Label &label, double textWidth)
{
    return { label.x, label.y - LabelHalfHeight, label.x + textWidth, label.y + LabelHalfHeight };
}

QList<Label> placeLabels(const QList<LabelCandidate> &nodes, double zoom, double width,
                         double height, const GraphPalette &palette,
                         const std::function<double(const QString &)> &measure,
                         const LabelsAvoid &avoid)
{
    QList<Label> labels;
    if (zoom < LabelZoom)
        return labels;
    const double least = labelMinSize(zoom);
    QList<int> candidates;
    for (qsizetype i = 0; i < nodes.size(); ++i) {
        const LabelCandidate &n = nodes.at(i);
        if (int(i) == avoid.node)
            continue;
        if (n.shown && n.size >= least && n.x > 0 && n.x < width && n.y > 0 && n.y < height
            && n.p > 0.9)
            candidates.append(int(i));
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [&nodes](int a, int b) { return nodes.at(a).size > nodes.at(b).size; });

    QList<Box> taken;
    const bool clearOfTooltip = !avoid.box.isEmpty();
    const double alpha = labelAlpha(zoom);
    for (int i : candidates) {
        // Labels under the tooltip count too (see below).
        if (taken.size() >= LabelMost)
            break;
        const LabelCandidate &n = nodes.at(i);
        const double x = n.x + n.radius + LabelGap;
        const double y = n.y;
        const double w = measure ? measure(n.name) : monospaceWidth(n.name);
        const Box box{ x, y - LabelHalfHeight, x + w, y + LabelHalfHeight };
        const bool overlaps = std::any_of(taken.cbegin(), taken.cend(),
                                          [&box](const Box &o) { return box.overlaps(o); });
        if (overlaps)
            continue;
        // A label under the tooltip is not drawn but keeps its place, so the labels it held
        // off stay off: a tooltip that grows (a picture coming in) hides labels and never
        // brings others in where it was.
        taken.append(box);
        if (clearOfTooltip && box.overlaps(avoid.box))
            continue;
        const bool bright = n.size > LabelBrightSize;
        labels.append({ i, x, y, n.name, bright, bright ? palette.labelBright : palette.labelDim,
                        alpha });
    }
    return labels;
}

} // namespace GraphLook

} // namespace Faira
