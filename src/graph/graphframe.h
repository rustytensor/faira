// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "fairagraph_export.h"

#include "forcelayout.h"
#include "graphlook.h"

#include <QList>
#include <QPair>
#include <QPointF>
#include <QString>
#include <QtGlobal>

#include <functional>
#include <optional>
#include <vector>

namespace Faira {

class GraphFlash;
class GraphPulses;
class GraphSky;
class GrowthReplay;

// One corner of a triangle the view draws: a point in pixels and a colour premultiplied by its
// alpha. Laid out as the scene graph's coloured 2D point (two floats, four bytes), so a frame is
// copied to the screen as it is.
struct GraphVertex
{
    float x;
    float y;
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};

// One frame of the graph as flat triangles, in the colours of its palette: the sky (three layers
// of stars and the shooting stars; in the grid style a floor grid instead), the tree's edges, the nodes (far band first, one batch per
// colour and band), a ring round the selected node, and the pulses (a soft glow
// under a bright dot). Every shape is a fan or a strip with a one-pixel soft edge, so it is
// smooth without multisampling. Also the labels to write and where each node landed, for the
// mouse. Qt Core only, so it can be checked without a window.
class FAIRAGRAPH_EXPORT GraphFrame
{
public:
    // Half the width of the soft edge round every shape, in pixels.
    static constexpr double Feather = 0.5;
    // Pixels round a node that still count as on it.
    static constexpr double PickSlack = 4;

    // The graph drawn: its layout in [-1,1], each node's size (1..255), group and name, and the
    // tree's edges as (node, parent).
    void setGraph(const QList<GraphPoint> &points, const QList<int> &sizes,
                  const QList<int> &groups, const QStringList &names,
                  const QList<QPair<int, int>> &edges);
    int nodeCount() const { return int(m_points.size()); }

    // The colours the next frames are drawn in: nodes and the edges into them along the ramp (edges
    // of group 0 in edge), all edges at edgeAlpha, flashes and pulses in pulse, the selection ring
    // in selection, stars and meteors in star (some stars in the ramp's stops), labels in
    // labelBright or labelDim.
    void setPalette(const GraphPalette &palette) { m_palette = palette; }
    const GraphPalette &palette() const { return m_palette; }

    struct View
    {
        double width = 0;
        double height = 0;
        double rotY = 0;
        double rotX = 0;
        double zoom = 1;
        double timeMs = 0; // for the twinkling
        int selected = -1; // ringed; -1 for none
        // The node the tooltip is about (-1 for none) and the tooltip's size in pixels: the
        // tooltip is placed beside the node, and labels keep clear of it.
        int tooltipNode = -1;
        double tooltipWidth = 0;
        double tooltipHeight = 0;
        // Whether the labels keep clear of the tooltip: its node's label is not drawn, nor any
        // under it. True while the mouse is on the node; the tooltip of the node the keys are on
        // leaves the labels as they are.
        bool tooltipClearsLabels = true;
    };

    // Makes the frame. Any of flash, pulses, sky and growth may be null (no flashes, no pulses,
    // no sky, everything shown). measure gives a label's width in pixels (an estimate when empty).
    void prepare(const View &view, const GraphFlash *flash, const GraphPulses *pulses,
                 const GraphSky *sky, const GrowthReplay *growth,
                 const std::function<double(const QString &)> &measure = { });

    const std::vector<GraphVertex> &vertices() const { return m_vertices; }
    const std::vector<quint32> &indices() const { return m_indices; }
    const QList<GraphLook::Label> &labels() const { return m_labels; }
    // Where the tooltip goes in the last frame; empty when there is none.
    GraphLook::Box tooltip() const { return m_tooltip; }
    // Nodes drawn in the last frame (those "Watch it grow" has reached).
    int drawnNodes() const { return m_drawn; }
    int drawnEdges() const { return m_drawnEdges; }
    int drawnPulses() const { return m_drawnPulses; }
    int drawnStars() const { return m_drawnStars; }
    // Pieces of the floor grid drawn in the last frame (grid style only).
    int drawnGridLines() const { return m_drawnGrid; }

    // Whether a node was drawn in the last frame.
    bool drawn(int node) const
    {
        return node >= 0 && size_t(node) < m_shown.size() && m_shown[size_t(node)];
    }
    // Where a node was drawn in the last frame, and how large; (-1, -1) and 0 for no node.
    QPointF pointOf(int node) const;
    double radiusOf(int node) const;
    // A node's radius at its depth without the flash of a pulse arriving, its distance to the
    // camera in the layout's units, and its colour along the ramp (its group's), in the last frame.
    double baseRadiusOf(int node) const;
    double distanceOf(int node) const;
    GraphRgb colourOf(int node) const;
    // The node drawn under (x, y) in the last frame, or -1: of those whose disc (with a few
    // pixels to spare) covers the point, the one whose centre is nearest.
    int nodeAt(double x, double y) const;

    // The shapes, for the frame and for tests: a disc of radius r and a ring from inner to outer,
    // both with soft edges; a line of a given width whose alpha runs from alphaA at a to alphaB
    // at b.
    void disc(double x, double y, double r, const GraphRgb &colour, double alpha);
    void ring(double x, double y, double inner, double outer, const GraphRgb &colour, double alpha);
    void line(double ax, double ay, double bx, double by, double width, const GraphRgb &colour,
              double alphaA, double alphaB);
    // A node in the grid style: a rim in colour round a darker core, and a faint halo when it is
    // large enough; a plain disc when it is too small for a rim.
    void litDisc(double x, double y, double r, const GraphRgb &colour, double alpha);
    void clear();

    // A pulse as drawn: its head on screen and how bright it is, and for a trail its tail, from
    // the head (distance 0) back along the edge's path to the tail's end, each point with its
    // distance from the head along the path in px and its alpha.
    struct PulseShape
    {
        struct TailPoint
        {
            double distance = 0;
            QPointF at;
            double alpha = 0;
        };
        QPointF head;
        double alpha = 0;
        QList<TailPoint> tail;
    };
    // The shape of a pulse whose head is headArc px along path (the edge's path on screen, from
    // where the pulse starts to where it goes), its tail sampled at most step px apart. A trail's
    // alpha falls from the head's to 0 at trailLength() behind it; near the start of the edge the
    // tail is cut there. Off gives no head (alpha 0).
    static PulseShape pulseShape(GraphPulseStyle style, const QList<QPointF> &path, double headArc,
                                 double step);
    // How long a trail is on an edge whose path on screen is screenLength px long.
    static double trailLength(double screenLength);
    // The point arc px along a path on screen (its ends beyond it), and the path's length.
    static QPointF pointAlong(const QList<QPointF> &path, double arc);
    static double lengthOf(const QList<QPointF> &path);
    // How far along a path on screen a point on its piece `piece` lies, in px.
    static double arcTo(const QList<QPointF> &path, int piece, QPointF at);
    // The path in the layout's space of edge (child, parent) in the palette's edge shape, from the
    // parent to the child; the graph's centre is the folder walked.
    QList<GraphPoint> pathOf(int child, int parent) const;

private:
    // The grid style's floor: lines on a plane under the tree, turned and seen in perspective
    // like it, in the palette's floor colour, fading out with distance.
    void floor(const View &view, const GraphLook::Frame &frame);
    // A pulse in the palette's pulse colour: dots as a glow under a dot, trails as a fading line
    // on a glow with the dot at its head.
    void pulse(const PulseShape &shape);
    // A path on screen drawn as lines of the given width; with square ends where pieces meet at
    // a corner, so a right-angle turn shows no notch.
    void polyline(const QList<QPointF> &path, double width, const GraphRgb &colour, double alpha,
                  bool squareCorners);
    // Every edge's path in the layout's space, made again when the graph or the shape changes.
    void makePaths();
    quint32 vertex(double x, double y, const GraphRgb &colour, double alpha);
    void triangle(quint32 a, quint32 b, quint32 c);

    QList<GraphPoint> m_points;
    QList<int> m_sizes;
    QList<int> m_groups;
    QStringList m_names;
    QList<QPair<int, int>> m_edges;
    GraphPalette m_palette;
    // Each edge's path (parent to child) for m_pathShape, and on screen in the last frame.
    QList<QList<GraphPoint>> m_paths;
    std::optional<GraphEdgeShape> m_pathShape;
    QList<QList<QPointF>> m_screenPaths;

    QList<GraphLook::Projected> m_projected;
    std::vector<double> m_radii;
    std::vector<double> m_baseRadii;
    std::vector<double> m_distances;
    std::vector<char> m_shown;
    std::vector<GraphVertex> m_vertices;
    std::vector<quint32> m_indices;
    QList<GraphLook::Label> m_labels;
    GraphLook::Box m_tooltip;
    int m_drawn = 0;
    int m_drawnEdges = 0;
    int m_drawnPulses = 0;
    int m_drawnStars = 0;
    int m_drawnGrid = 0;
};

} // namespace Faira
