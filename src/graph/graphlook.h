// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "fairagraph_export.h"

#include "forcelayout.h"

#include <QList>
#include <QString>

#include <functional>

namespace Faira {

class GraphTree;

// A colour as three 0..255 channels. Qt Core only, so the graph's library stays free of the GUI.
struct FAIRAGRAPH_EXPORT GraphRgb
{
    int r = 0;
    int g = 0;
    int b = 0;

    // "#rrggbb"
    QString name() const;

    friend bool operator==(const GraphRgb &, const GraphRgb &) = default;
};

// The graph's colours, all taken from the window's theme so the graph follows a theme switch: the
// sky behind it, the three stops of the ramp the top-level folders and their branches are coloured
// along, the edges of the folder walked and how strongly edges are drawn, the pulses (also
// flashes), the stars and meteors, the labels of large and small nodes, and the selection ring.
// Zero (black) until the view hands in its theme's colours; GraphLook::paletteFor() makes one
// from a theme.
struct FAIRAGRAPH_EXPORT GraphPalette
{
    GraphRgb background;
    GraphRgb rampStart;
    GraphRgb rampMiddle;
    GraphRgb rampEnd;
    GraphRgb edge;
    GraphRgb pulse;
    GraphRgb star;
    GraphRgb labelBright;
    GraphRgb labelDim;
    GraphRgb selection;
    double edgeAlpha = 0.26;
    double glowAlpha = 0.18;

    friend bool operator==(const GraphPalette &, const GraphPalette &) = default;
};

// The theme colours the graph's palette is made from, as a colors.toml names them.
struct FAIRAGRAPH_EXPORT GraphTheme
{
    GraphRgb background;
    GraphRgb foreground;
    GraphRgb brightForeground;
    GraphRgb accent;
    GraphRgb cyan;
    GraphRgb magenta;
    GraphRgb yellow;
    bool light = false;
};

// How the graph looks, as plain functions, so the view only draws what they say: a starry sky, the
// tree in 3D with faint edges, nodes coloured by top-level folder along a ramp of the theme's
// colours, sized by the files below them and dimmed with depth, pulses running along the edges, and
// labels when zoomed in.
namespace GraphLook {

// The camera stands this far behind the [-1,1] layout.
inline constexpr double CameraDistance = 2.6;
// A point closer than this to the camera is held there, so it stays finite.
inline constexpr double NearestDepth = 0.35;
// The layout fills this share of the view's shorter side at zoom 1: the galaxy spans most of the
// pane's height, its near side still inside the pane.
inline constexpr double ViewShare = 0.5;

// Tree edges, each in the colour of the branch it leads into, thin and half see-through: strong
// enough that the tree shows at the opening view, faint enough to stay under the nodes. Light
// themes need more ink for the same effect.
inline constexpr double EdgeAlphaDark = 0.26;
inline constexpr double EdgeAlphaLight = 0.42;
inline constexpr double EdgeWidth = 0.8;

// The soft glow under each pulse: faint on a dark sky, fainter on a light one, where the pulse's
// dark colour would otherwise leave a grey stain round the dot.
inline constexpr double GlowAlphaDark = 0.18;
inline constexpr double GlowAlphaLight = 0.10;

// The ring round the selected node: this many pixels wide, starting this far outside the node.
inline constexpr double SelectionWidth = 2;
inline constexpr double SelectionGap = 2.5;

// Ramp stops are at least this contrast against the background (WCAG), more on a light sky
// where pale themes would otherwise wash out; small labels at least LabelDimContrast. So all of
// them can be told from the sky.
inline constexpr double RampContrast = 3.0;
inline constexpr double RampContrastLight = 3.5;
inline constexpr double LabelDimContrast = 4.5;
// Theme colours whose channels all lie within this of each other are taken as one colour: the
// ramp is then made from lightness instead, its darkest stop the foreground mixed this far into
// the background, so the largest nodes are not solid ink.
inline constexpr int MonochromeSpread = 30;
inline constexpr double MonochromeStart = 0.15;

// Group 0 is the folder walked; groups 1..25 colour the top-level folders, in turn.
inline constexpr int GroupCount = 26;
// Where the ramp's middle stop sits: t = 0.6, group 15.
inline constexpr double RampMiddleAt = 0.6;

// Where the layout lands on the view: its middle and its scale in pixels.
struct Frame
{
    double cx = 0;
    double cy = 0;
    double s = 0;
};

// One point of the layout on the view: where it is drawn and its perspective factor (1 at the
// layout's middle depth, larger nearer the camera).
struct Projected
{
    double x = 0;
    double y = 0;
    double p = 1;
};

enum class DepthBand { Far = 0, Middle = 1, Near = 2 };

// The frame of a w x h view at a zoom: the middle of the view, s = min(w, h) * ViewShare * zoom.
Frame FAIRAGRAPH_EXPORT frameFor(double width, double height, double zoom);
// p = 2.6 / max(0.35, 2.6 + z), z after the turn.
double FAIRAGRAPH_EXPORT perspective(double z);
// The point turned by rotY (around the vertical axis) then rotX (around the horizontal one) and
// projected: x = cx + x*s*p, y = cy + y*s*p.
Projected FAIRAGRAPH_EXPORT project(const GraphPoint &point, double rotY, double rotX,
                                    const Frame &frame);

// Far below p 0.93, middle below 1.07, near from there; drawn in that order.
DepthBand FAIRAGRAPH_EXPORT bandOf(double p);
// 0.42, 0.72, 0.95: far nodes stay readable on light themes too.
double FAIRAGRAPH_EXPORT bandAlpha(DepthBand band);

// r = (max(1.0, s/340) + size/100) * p * (1 + flash*1.6): a file is about a pixel in radius at the
// opening view.
double FAIRAGRAPH_EXPORT nodeRadius(double s, int size, double p, double flash);

// `from` mixed `share` of the way to `to`, each channel rounded.
GraphRgb FAIRAGRAPH_EXPORT mix(const GraphRgb &from, const GraphRgb &to, double share);
// The WCAG contrast ratio of two colours, 1 to 21.
double FAIRAGRAPH_EXPORT contrast(const GraphRgb &a, const GraphRgb &b);
// `colour` mixed toward `toward` by the least whole percent that gives `least` : 1 against
// `background`; `colour` itself when it already does, `toward` when nothing less does.
GraphRgb FAIRAGRAPH_EXPORT readable(const GraphRgb &colour, const GraphRgb &background,
                                    const GraphRgb &toward, double least);
// The graph's palette for a theme. The ramp is cyan, magenta and yellow, each pushed toward the
// foreground until it reaches RampContrast; when the three are one colour (within
// MonochromeSpread in every channel, as in a black and white theme), it is greys instead: the
// foreground mixed 15, 25 and 50 % into the background, each pushed to the contrast the same way,
// so the folders still differ in lightness. The contrast is RampContrast on a dark sky,
// RampContrastLight on a light one. Edges of the folder walked are
// mix(background, foreground, 0.4) at EdgeAlphaDark or EdgeAlphaLight; pulse glows at
// GlowAlphaDark or GlowAlphaLight. Stars are the bright
// foreground on a dark sky, mix(background, foreground, 0.3) on a light one, so they stay behind
// the nodes. Large labels are the bright foreground, small ones mix(background, foreground, 0.55)
// pushed to LabelDimContrast. The selection ring is the accent, the pulses a mix of cyan with the
// text colour.
GraphPalette FAIRAGRAPH_EXPORT paletteFor(const GraphTheme &theme);

// The colour of a group: the palette's ramp at t = group / 25, rampStart to rampMiddle over
// t < 0.6, then rampMiddle to rampEnd, in straight RGB lines, each channel rounded. Group 0, the
// folder walked, is rampStart, group 15 rampMiddle, group 25 rampEnd. Out of range is held to the
// ends.
GraphRgb FAIRAGRAPH_EXPORT groupColour(const GraphPalette &palette, int group);
// The group of the top-level item at `place` of `count`, so the ramp is used whole however few
// top-level items there are: with 2 to 25 they are spread evenly over groups 1..25
// (1 + round(place * 24 / (count - 1))), a single one is group 15 (the middle stop), more than 25
// take groups 1..25 in turn.
int FAIRAGRAPH_EXPORT spreadGroup(int place, int count);
// Each node's group: 0 for the folder walked, else spreadGroup() of its top-level item among the
// folder walked's children.
QList<int> FAIRAGRAPH_EXPORT groupsOf(const GraphTree &tree);

// The nodes of one colour in one depth band, drawn as one batch.
struct NodeBatch
{
    DepthBand band = DepthBand::Far;
    int group = 0;
    QList<int> nodes;
};

// The nodes in drawing order: the far band first, then the middle, then the near one, and in each
// band one batch per group, group 0 first; empty batches are left out. `shown` (when given) leaves
// out the nodes it says no to.
QList<NodeBatch> FAIRAGRAPH_EXPORT batchNodes(const QList<Projected> &points,
                                              const QList<int> &groups,
                                              const std::function<bool(int)> &shown = { });

// Labels, shown only when zoomed in.
inline constexpr double LabelZoom = 1.6;
inline constexpr int LabelMost = 36;
inline constexpr double LabelGap = 6; // px between a node's edge and its label
// Behind each label, an outline this many pixels wide in the background colour at this opacity,
// so edges running under the name do not cross its letters.
inline constexpr double LabelHaloWidth = 2;
inline constexpr double LabelHaloAlpha = 0.6;
// The labels' monospace size at the window's base font size; the view hands in its own size.
inline constexpr int LabelFontPx = 12;
inline constexpr double LabelHalfHeight = 7;
inline constexpr int LabelBrightSize = 170;

// One node as the labels see it.
struct LabelCandidate
{
    double x = 0; // on the view
    double y = 0;
    double p = 1; // perspective factor
    int size = 0; // 1..255
    double radius = 0; // as drawn, in pixels
    QString name;
    bool shown = true; // false while "Watch it grow" has not reached it
};

struct Label
{
    int node = -1;
    double x = 0; // the text's left edge
    double y = 0; // the text's middle
    QString text;
    // A large node's label is bright (the palette's labelBright), a small one's dim (labelDim).
    bool bright = false;
    GraphRgb colour;
    double alpha = 0;
};

// A box on the view, in pixels.
struct Box
{
    double left = 0;
    double top = 0;
    double right = 0;
    double bottom = 0;

    bool isEmpty() const { return right <= left || bottom <= top; }
    // Whether two boxes share any area (touching edges do not count).
    bool overlaps(const Box &other) const
    {
        return left < other.right && right > other.left && top < other.bottom && bottom > other.top;
    }
};

// The hover tooltip ("name · N files") sits this far right of its node, its middle level with it,
// held inside the view.
inline constexpr double TooltipGap = 18;
// The tooltip's box for a node at (x, y), the tooltip being w x h, on a viewWidth x viewHeight view.
Box FAIRAGRAPH_EXPORT tooltipBox(double x, double y, double w, double h, double viewWidth,
                                 double viewHeight);

// What the labels keep clear of: the node the tooltip is about (its own label is not drawn, the
// tooltip says it) and the tooltip's box (a label under it is not drawn either).
struct LabelsAvoid
{
    int node = -1;
    Box box;
};

// The smallest size labelled at a zoom: max(40, 200 - (zoom - 1.6) * 90).
double FAIRAGRAPH_EXPORT labelMinSize(double zoom);
// min(1, (zoom - 1.6) * 1.5) * 0.85, 0 below zoom 1.6.
double FAIRAGRAPH_EXPORT labelAlpha(double zoom);
// The width of a name in pixelSize px monospace, as an estimate when no font is at hand.
double FAIRAGRAPH_EXPORT monospaceWidth(const QString &text, int pixelSize = LabelFontPx);
// The labels of a w x h view: none below zoom 1.6; else the nodes on the view, in front (p > 0.9),
// shown and at least labelMinSize, biggest first, at most 36, a box never overlapping one placed
// before, and none for avoid.node or under avoid.box. A label starts LabelGap right of its node's
// drawn edge (its centre plus its radius), so no node covers its own label at any zoom. Nodes
// larger than LabelBrightSize get the
// palette's labelBright, the others its labelDim. `measure` gives a text's width (monospaceWidth
// when not given).
QList<Label>
        FAIRAGRAPH_EXPORT placeLabels(const QList<LabelCandidate> &nodes, double zoom, double width,
                                      double height, const GraphPalette &palette,
                                      const std::function<double(const QString &)> &measure = { },
                                      const LabelsAvoid &avoid = { });
// The box a label's text takes: from its left edge, LabelHalfHeight above and below its middle.
Box FAIRAGRAPH_EXPORT labelBox(const Label &label, double textWidth);

} // namespace GraphLook

} // namespace Faira
