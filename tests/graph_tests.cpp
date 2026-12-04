// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The graph view's library on real files: the tree walked into nodes and edges, folders only for
// a large tree, and a layout that is the same every time, keeps nodes apart and is made off the
// UI thread. Then the graph's look as numbers: projection, the palette's ramp and how a frame uses
// it, the galaxy layout, node sizes, motion, pulses, the sky, labels and "Watch it grow". Then the
// twinkle exactly, and labels kept clear of the tooltip. And a theme's own graph keys, and the grid
// style they can switch on.

#include "forcelayout.h"
#include "graphbuilder.h"
#include "graphframe.h"
#include "graphgrowth.h"
#include "graphlook.h"
#include "graphmotion.h"
#include "graphsky.h"
#include "graphtree.h"
#include "galaxylayout.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSet>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QTimeZone>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <tuple>

#include <unistd.h>

using namespace Faira;
using namespace Qt::StringLiterals;

class GraphTests : public QObject
{
    Q_OBJECT

private slots:
    void graphBuildsFromFolders();
    void graphCapsLargeTrees();
    void graphLayoutIsStable();
    void graphWalkSkipsLinkLoops();
    void graphProjectsInPerspective();
    void graphPaletteFollowsTheRamp();
    void groupsSpreadOverTopLevelFolders();
    void graphPaletteFromTheme();
    void graphThemeKeys();
    void graphGridStyle();
    void graphTrunkInEdge();
    void graphGalaxyLayoutIsExact();
    void graphNodesDrawInBands();
    void graphMovesAndZooms();
    void graphPulsesGlow();
    void graphPulseStyles();
    void graphEdgeShapes();
    void graphSkyHasStarsAndMeteors();
    void graphLabelsWhenZoomedIn();
    void graphGrowsOverTime();
    void graphTwinkleIsExact();
    void graphLabelNotUnderTooltip();
    void graphTooltipGrowingOnlyHidesLabels();
};

namespace {

bool makeFile(const QString &path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly);
}

// root/a/a1, root/a/a2, root/b/b1 (folders), root/f1.txt, root/f2.txt, root/a/a1/x.txt.
bool makeSmallTree(const QString &root)
{
    return QDir().mkpath(root + QStringLiteral("/a/a2"))
            && QDir().mkpath(root + QStringLiteral("/b/b1"))
            && makeFile(root + QStringLiteral("/f1.txt"))
            && makeFile(root + QStringLiteral("/f2.txt"))
            && makeFile(root + QStringLiteral("/a/a1/x.txt"));
}

// Builds the graph of root and waits for it; the time it took in ms, or -1.
qint64 build(GraphBuilder &builder, const QString &root, int timeoutMs)
{
    QSignalSpy built(&builder, &GraphBuilder::built);
    QElapsedTimer clock;
    clock.start();
    builder.start(root, false);
    if (!built.wait(timeoutMs))
        return -1;
    return clock.elapsed();
}

QString nameOf(const GraphTree &tree, int index)
{
    return index < 0 ? QStringLiteral("(none)") : tree.node(index).name;
}

GraphRgb rgb(int value)
{
    return { (value >> 16) & 0xff, (value >> 8) & 0xff, value & 0xff };
}

// A palette as a dark theme (Tokyo Night) gives it, every role a different colour.
GraphPalette tokyoNight()
{
    GraphPalette palette;
    palette.background = rgb(0x1a1b26);
    palette.rampStart = rgb(0x449dab);
    palette.rampMiddle = rgb(0xad8ee6);
    palette.rampEnd = rgb(0xe0af68);
    palette.edge = rgb(0x7dcfff);
    palette.pulse = rgb(0xb4f9f8);
    palette.star = rgb(0xa9b1d6);
    palette.labelBright = rgb(0xc0caf5);
    palette.labelDim = rgb(0x7f87a5);
    palette.selection = rgb(0x7aa2f7);
    return palette;
}

// A vertex's colour channel: the colour premultiplied by its alpha, as GraphFrame stores it.
int premultiplied(int channel, double alpha)
{
    return std::clamp(int(std::lround(channel * alpha)), 0, 255);
}

} // namespace

void GraphTests::graphBuildsFromFolders()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(QStringLiteral("root"));
    QVERIFY(makeSmallTree(root));

    GraphBuilder builder;
    QVERIFY(build(builder, root, 5000) >= 0);
    const GraphTree &tree = builder.tree();

    QStringList names;
    for (const GraphNode &node : tree.nodes())
        names.append(node.name);
    names.sort();
    QCOMPARE(names,
             (QStringList{ u"a"_s, u"a1"_s, u"a2"_s, u"b"_s, u"b1"_s, u"f1.txt"_s, u"f2.txt"_s,
                           u"root"_s, u"x.txt"_s }));
    QCOMPARE(tree.node(0).name, u"root"_s);
    QCOMPARE(tree.node(0).parent, -1);

    const auto edges = tree.edges();
    QCOMPARE(edges.size(), 8);
    for (const auto &edge : edges) {
        const GraphNode &child = tree.node(edge.first);
        const GraphNode &parent = tree.node(edge.second);
        QVERIFY2(parent.isDir, qPrintable(child.name));
        QCOMPARE(child.path, parent.path + QLatin1Char('/') + child.name);
    }
    QCOMPARE(nameOf(tree, tree.node(tree.indexOf(root + u"/a/a1"_s)).parent), u"a"_s);
    QCOMPARE(nameOf(tree, tree.node(tree.indexOf(root + u"/a/a1/x.txt"_s)).parent), u"a1"_s);
    QCOMPARE(nameOf(tree, tree.node(tree.indexOf(root + u"/f1.txt"_s)).parent), u"root"_s);
    QCOMPARE(nameOf(tree, tree.node(tree.indexOf(root + u"/b/b1"_s)).parent), u"b"_s);
    QCOMPARE(tree.node(0).filesBelow, qint64(3));
    QVERIFY(!tree.foldersOnly());
    QVERIFY(builder.note().isEmpty());

    // Moving through it the way the view does: root, its first child a, then b, back to root.
    QCOMPARE(nameOf(tree, builder.firstChildOf(0)), u"a"_s);
    QCOMPARE(nameOf(tree, builder.nextSiblingOf(builder.firstChildOf(0))), u"b"_s);
    QCOMPARE(builder.parentOf(builder.firstChildOf(0)), 0);
    QCOMPARE(builder.label(tree.indexOf(root + u"/a"_s)), u"a · 1 file"_s);

    QVERIFY(!builder.threads().isEmpty());
    QVERIFY2(!builder.threads().contains(QThread::currentThreadId()),
             "the tree was walked on the UI thread");
}

void GraphTests::graphCapsLargeTrees()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(QStringLiteral("big"));
    for (int folder = 0; folder < 200; ++folder) {
        const QString dir = root + QStringLiteral("/d%1").arg(folder, 3, 10, QLatin1Char('0'));
        QVERIFY(QDir().mkpath(dir));
        for (int file = 0; file < 100; ++file)
            QVERIFY(makeFile(dir + QStringLiteral("/f%1.txt").arg(file)));
    }

    GraphBuilder builder;
    const qint64 took = build(builder, root, 10000);
    QVERIFY2(took >= 0, "no graph within 10 s");
    QVERIFY2(took < 5000, qPrintable(QStringLiteral("took %1 ms").arg(took)));
    QCOMPARE(builder.count(), 201);
    QVERIFY(builder.foldersOnly());
    QCOMPARE(builder.tree().fileCount(), qint64(20000));
    QCOMPARE(builder.note(), u"Showing folders only (20,000 files)."_s);
    for (const GraphNode &node : builder.tree().nodes())
        QVERIFY2(node.isDir, qPrintable(node.path));
    QCOMPARE(builder.tree().node(0).filesBelow, qint64(20000));
    QCOMPARE(builder.positions().size(), 201);

    QVERIFY(!builder.threads().isEmpty());
    QVERIFY2(!builder.threads().contains(QThread::currentThreadId()),
             "the tree was walked on the UI thread");
}

void GraphTests::graphLayoutIsStable()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());

    // The same small tree, twice: the same places.
    const QString small = scratch.filePath(QStringLiteral("root"));
    QVERIFY(makeSmallTree(small));
    GraphBuilder first;
    GraphBuilder second;
    QVERIFY(build(first, small, 5000) >= 0);
    QVERIFY(build(second, small, 5000) >= 0);
    QCOMPARE(first.positions().size(), 9);
    QVERIFY(first.positions() == second.positions());
    QVERIFY(ForceLayout::closestDistance(first.positions()) >= ForceLayout::MinimumDistance);

    // 2,600 nodes: the folder, 100 folders and 2,499 files.
    const QString large = scratch.filePath(QStringLiteral("large"));
    int files = 0;
    for (int folder = 0; folder < 100; ++folder) {
        const QString dir = large + QStringLiteral("/d%1").arg(folder, 3, 10, QLatin1Char('0'));
        QVERIFY(QDir().mkpath(dir));
        for (int file = 0; file < 25 && files < 2499; ++file, ++files)
            QVERIFY(makeFile(dir + QStringLiteral("/f%1.txt").arg(file)));
    }
    GraphBuilder big;
    const qint64 took = build(big, large, 10000);
    QVERIFY2(took >= 0, "no layout within 10 s");
    QCOMPARE(big.count(), 2600);
    QVERIFY(!big.foldersOnly());
    // Fast enough: measured as the processor time of the build's own thread, so other work on
    // a busy machine does not count against it.
    QVERIFY2(big.cpuMs() > 0 && big.cpuMs() < 3000,
             qPrintable(QStringLiteral("took %1 ms of processor time (%2 ms in all)")
                                .arg(big.cpuMs())
                                .arg(took)));
    QCOMPARE(big.positions().size(), 2600);
    const double closest = ForceLayout::closestDistance(big.positions());
    QVERIFY2(closest >= ForceLayout::MinimumDistance,
             qPrintable(QStringLiteral("closest %1").arg(closest)));
    QVERIFY2(!big.threads().contains(QThread::currentThreadId()),
             "the layout ran on the UI thread");

    GraphBuilder again;
    QVERIFY(build(again, large, 10000) >= 0);
    QVERIFY(big.positions() == again.positions());
    // Not all on one spot or one line: the layout spreads in all three directions.
    double spread[3] = { 0, 0, 0 };
    for (const GraphPoint &p : big.positions()) {
        spread[0] = std::max(spread[0], std::abs(p.x));
        spread[1] = std::max(spread[1], std::abs(p.y));
        spread[2] = std::max(spread[2], std::abs(p.z));
    }
    QVERIFY(spread[0] > ForceLayout::EdgeLength && spread[1] > ForceLayout::EdgeLength
            && spread[2] > ForceLayout::EdgeLength);
}

// The small tree plus root/a/loop -> .. (a link to the folder above a): the walk ends, the link is
// one more node, a file with nothing below it, and no path goes through it.
void GraphTests::graphWalkSkipsLinkLoops()
{
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(QStringLiteral("root"));
    QVERIFY(makeSmallTree(root));
    QVERIFY(::symlink("..", QFile::encodeName(root + u"/a/loop"_s).constData()) == 0);
    QVERIFY(QFileInfo(root + u"/a/loop"_s).isDir());

    GraphBuilder builder;
    QVERIFY2(build(builder, root, 5000) >= 0, "the walk did not end within 5 s");
    const GraphTree &tree = builder.tree();

    QStringList names;
    for (const GraphNode &node : tree.nodes()) {
        names.append(node.name);
        QVERIFY2(!node.path.contains(u"loop/"_s), qPrintable(node.path));
    }
    names.sort();
    QCOMPARE(names,
             (QStringList{ u"a"_s, u"a1"_s, u"a2"_s, u"b"_s, u"b1"_s, u"f1.txt"_s, u"f2.txt"_s,
                           u"loop"_s, u"root"_s, u"x.txt"_s }));
    QCOMPARE(tree.size(), 10);
    QCOMPARE(tree.edges().size(), 9);

    const int loop = tree.indexOf(root + u"/a/loop"_s);
    QVERIFY(loop > 0);
    QVERIFY(!tree.node(loop).isDir);
    QVERIFY(tree.node(loop).children.isEmpty());
    QCOMPARE(tree.node(loop).filesBelow, qint64(0));
    QCOMPARE(nameOf(tree, tree.node(loop).parent), u"a"_s);
}

namespace {

bool near(double a, double b, double within)
{
    return std::abs(a - b) <= within;
}

QString describe(double value)
{
    return QString::number(value, 'f', 6);
}

// Runs git in a folder with fixed dates and no user configuration; true when it exits 0.
bool git(const QString &folder, const QStringList &arguments, qint64 when = 0)
{
    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"GIT_CONFIG_NOSYSTEM"_s, u"1"_s);
    env.insert(u"GIT_CONFIG_GLOBAL"_s, u"/dev/null"_s);
    if (when > 0) {
        const QString date = u"@%1 +0000"_s.arg(when);
        env.insert(u"GIT_AUTHOR_DATE"_s, date);
        env.insert(u"GIT_COMMITTER_DATE"_s, date);
    }
    process.setProcessEnvironment(env);
    process.setWorkingDirectory(folder);
    QStringList all{ u"-c"_s, u"user.name=Faira Test"_s,
                     u"-c"_s, u"user.email=test@example.invalid"_s,
                     u"-c"_s, u"init.defaultBranch=main"_s,
                     u"-c"_s, u"commit.gpgsign=false"_s };
    all += arguments;
    process.start(u"git"_s, all);
    return process.waitForFinished(20000) && process.exitStatus() == QProcess::NormalExit
            && process.exitCode() == 0;
}

// The parents of a tree of 2,600 nodes: the folder, 100 folders below it and 2,499 files in them.
QList<int> bigParents()
{
    QList<int> parents{ -1 };
    for (int folder = 0; folder < 100; ++folder)
        parents.append(0);
    for (int file = 0; file < 2499; ++file)
        parents.append(1 + file % 100);
    return parents;
}

} // namespace

void GraphTests::graphProjectsInPerspective()
{
    using namespace GraphLook;
    const Frame frame = frameFor(1000, 1000, 1);
    QCOMPARE(frame.cx, 500.0);
    QCOMPARE(frame.cy, 500.0);
    QCOMPARE(frame.s, 500.0);
    QCOMPARE(frameFor(1000, 600, 2).s, 600.0);

    Projected at = project({ 0, 0, 0 }, 0, 0, frame);
    QCOMPARE(at.x, 500.0);
    QCOMPARE(at.y, 500.0);
    QCOMPARE(at.p, 1.0);
    at = project({ 1, 0, 0 }, 0, 0, frame);
    QCOMPARE(at.x, 1000.0);
    QCOMPARE(at.y, 500.0);

    at = project({ 0, 0, 1 }, 0, 0, frame);
    QVERIFY2(near(at.p, 0.72222, 0.00001), qPrintable(describe(at.p)));
    QCOMPARE(bandOf(at.p), DepthBand::Far);
    QCOMPARE(bandAlpha(bandOf(at.p)), 0.42);
    at = project({ 0, 0, -0.5 }, 0, 0, frame);
    QVERIFY2(near(at.p, 1.23810, 0.00001), qPrintable(describe(at.p)));
    QCOMPARE(bandOf(at.p), DepthBand::Near);
    QCOMPARE(bandAlpha(bandOf(at.p)), 0.95);
    at = project({ 0, 0, 0.1 }, 0, 0, frame);
    QVERIFY2(near(at.p, 0.96296, 0.00001), qPrintable(describe(at.p)));
    QCOMPARE(bandOf(at.p), DepthBand::Middle);
    QCOMPARE(bandAlpha(bandOf(at.p)), 0.72);

    // Past the camera the factor is held: 2.6 / 0.35.
    QVERIFY(near(perspective(-5), 2.6 / 0.35, 1e-9));
    // A quarter turn around the vertical axis takes x to depth: (1,0,0) turned by pi/2 is (0,0,-1),
    // nearer the camera, drawn at the middle.
    at = project({ 1, 0, 0 }, std::numbers::pi / 2, 0, frame);
    QVERIFY2(near(at.x, 500, 1e-9) && near(at.p, 2.6 / 1.6, 1e-9),
             qPrintable(describe(at.x) + u' ' + describe(at.p)));
}

void GraphTests::graphPaletteFollowsTheRamp()
{
    using namespace GraphLook;
    // colour(i) is the palette's ramp at t = i / 25, rampStart..rampMiddle over t < 0.6, then
    // rampMiddle..rampEnd, each channel rounded.
    const GraphPalette palette = tokyoNight();
    QCOMPARE(GroupCount, 26);
    QCOMPARE(groupColour(palette, 0), palette.rampStart);
    QCOMPARE(groupColour(palette, 15), palette.rampMiddle);
    QCOMPARE(groupColour(palette, 25), palette.rampEnd);
    QCOMPARE(groupColour(palette, -3), palette.rampStart);
    QCOMPARE(groupColour(palette, 99), palette.rampEnd);
    // Group 1: t = 0.04, a fifteenth of the way from rampStart to rampMiddle.
    const double share = (1.0 / 25) / 0.6;
    const auto mixed = [share](int a, int b) { return int(std::lround(a + (b - a) * share)); };
    const GraphRgb one{ mixed(palette.rampStart.r, palette.rampMiddle.r),
                        mixed(palette.rampStart.g, palette.rampMiddle.g),
                        mixed(palette.rampStart.b, palette.rampMiddle.b) };
    QCOMPARE(groupColour(palette, 1), one);
    QCOMPARE(groupColour(palette, 1).name(), u"#4b9caf"_s);
    // Another theme moves the whole ramp.
    GraphPalette light = palette;
    light.rampStart = rgb(0x2e7de9);
    QCOMPARE(groupColour(light, 0), light.rampStart);
    QVERIFY(groupColour(light, 1) != groupColour(palette, 1));
    QCOMPARE(groupColour(light, 25), palette.rampEnd);
    QCOMPARE(EdgeAlphaDark, 0.26);
    QCOMPARE(EdgeAlphaLight, 0.42);
    QCOMPARE(EdgeWidth, 0.8);
    QCOMPARE(SelectionWidth, 2.0);

    // GraphFrame draws in the palette it is given. Three nodes and two edges, no sky: the edges
    // come first, each with its spine (its second vertex) at the palette's edgeAlpha * 0.8 / 0.9
    // (the line's width over its soft half-width), premultiplied: the edge into node 1 (group 1)
    // in the ramp's colour of group 1, the edge into node 2 (group 0) in the edge colour. The
    // selected node's ring is in the selection colour at 0.7.
    GraphFrame drawn;
    GraphPalette lighter = palette;
    lighter.edgeAlpha = EdgeAlphaLight;
    drawn.setPalette(lighter);
    QCOMPARE(drawn.palette(), lighter);
    drawn.setGraph({ { 0, 0, 0 }, { 0.5, 0, 0 }, { 0, 0.5, 0 } }, { 255, 100, 100 }, { 0, 1, 0 },
                   { u"root"_s, u"a"_s, u"b"_s }, { { 1, 0 }, { 2, 0 } });
    GraphFrame::View view;
    view.width = 800;
    view.height = 600;
    view.selected = 0;
    drawn.prepare(view, nullptr, nullptr, nullptr, nullptr);
    QCOMPARE(drawn.drawnEdges(), 2);
    QVERIFY(drawn.vertices().size() > 12);
    const double spine = EdgeAlphaLight * (EdgeWidth / (EdgeWidth / 2 + GraphFrame::Feather));
    const auto spineIs = [&drawn, spine](int at, const GraphRgb &colour) {
        const GraphVertex &v = drawn.vertices().at(at);
        return int(v.r) == premultiplied(colour.r, spine)
                && int(v.g) == premultiplied(colour.g, spine)
                && int(v.b) == premultiplied(colour.b, spine)
                && int(v.a) == premultiplied(255, spine);
    };
    QVERIFY2(spineIs(1, groupColour(palette, 1)), "the edge into group 1 is not in its colour");
    QVERIFY2(spineIs(7, palette.edge), "the edge into group 0 is not in the edge colour");
    const bool ringInSelection = std::any_of(
            drawn.vertices().cbegin(), drawn.vertices().cend(), [&palette](const GraphVertex &v) {
                return v.a == premultiplied(255, 0.7)
                        && v.r == premultiplied(palette.selection.r, 0.7)
                        && v.g == premultiplied(palette.selection.g, 0.7)
                        && v.b == premultiplied(palette.selection.b, 0.7);
            });
    QVERIFY2(ringInSelection, "no vertex of the selection ring in the selection colour");

    // The small tree: root's children are a, b, f1.txt, f2.txt (folders first), spread over the
    // ramp as groups 1, 9, 17, 25; what is below a top-level folder takes its group.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"root"_s);
    QVERIFY(makeSmallTree(root));
    const GraphTree tree = GraphTree::walk(root, false);
    const QList<int> groups = groupsOf(tree);
    const auto groupOf = [&](const QString &relative) {
        return groups.at(tree.indexOf(root + relative));
    };
    QCOMPARE(groups.at(0), 0);
    QCOMPARE(groupOf(u"/a"_s), 1);
    QCOMPARE(groupOf(u"/b"_s), 9);
    QCOMPARE(groupOf(u"/f1.txt"_s), 17);
    QCOMPARE(groupOf(u"/f2.txt"_s), 25);
    QCOMPARE(groupOf(u"/a/a1/x.txt"_s), 1);
    QCOMPARE(groupOf(u"/b/b1"_s), 9);

    // 27 top-level folders: the 26th and 27th wrap round to groups 1 and 2.
    const QString wide = scratch.filePath(u"wide"_s);
    for (int k = 0; k < 27; ++k)
        QVERIFY(QDir().mkpath(wide + u"/t%1"_s.arg(k, 2, 10, QLatin1Char('0'))));
    const GraphTree many = GraphTree::walk(wide, false);
    const QList<int> wrapped = groupsOf(many);
    QCOMPARE(wrapped.at(many.indexOf(wide + u"/t00"_s)), 1);
    QCOMPARE(wrapped.at(many.indexOf(wide + u"/t24"_s)), 25);
    QCOMPARE(wrapped.at(many.indexOf(wide + u"/t25"_s)), 1);
    QCOMPARE(wrapped.at(many.indexOf(wide + u"/t26"_s)), 2);
}

void GraphTests::groupsSpreadOverTopLevelFolders()
{
    using namespace GraphLook;
    // However few top-level items there are, they use the whole ramp: 1 + round(k * 24 / (m - 1)).
    // One alone takes the middle stop, more than 25 go round groups 1..25.
    const auto spread = [](int count) {
        QList<int> groups;
        for (int k = 0; k < count; ++k)
            groups.append(spreadGroup(k, count));
        return groups;
    };
    QCOMPARE(spread(1), QList<int>{ 15 });
    QCOMPARE(spread(2), (QList<int>{ 1, 25 }));
    QCOMPARE(spread(6), (QList<int>{ 1, 6, 11, 15, 20, 25 }));
    QCOMPARE(spread(25).first(), 1);
    QCOMPARE(spread(25).last(), 25);
    const QList<int> thirty = spread(30);
    QCOMPARE(thirty.size(), 30);
    for (int k = 0; k < 30; ++k)
        QCOMPARE(thirty.at(k), 1 + k % 25);

    // The same through a walked tree: six top-level folders, and what is below each takes its
    // group.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"six"_s);
    for (const QString &name : { u"a"_s, u"b"_s, u"c"_s, u"d"_s, u"e"_s, u"f"_s })
        QVERIFY(QDir().mkpath(root + u'/' + name + u"/inner"_s));
    const GraphTree tree = GraphTree::walk(root, false);
    const QList<int> groups = groupsOf(tree);
    QList<int> top, inner;
    for (const QString &name : { u"a"_s, u"b"_s, u"c"_s, u"d"_s, u"e"_s, u"f"_s }) {
        top.append(groups.at(tree.indexOf(root + u'/' + name)));
        inner.append(groups.at(tree.indexOf(root + u'/' + name + u"/inner"_s)));
    }
    QCOMPARE(top, (QList<int>{ 1, 6, 11, 15, 20, 25 }));
    QCOMPARE(inner, top);
    QCOMPARE(groups.at(0), 0);
}

void GraphTests::graphPaletteFromTheme()
{
    using namespace GraphLook;
    QCOMPARE(mix(rgb(0x000000), rgb(0xffffff), 0.5), rgb(0x808080));
    QVERIFY(near(contrast(rgb(0x000000), rgb(0xffffff)), 21, 1e-9));
    QVERIFY(near(contrast(rgb(0x777777), rgb(0x777777)), 1, 1e-9));

    // A colour is pushed toward the text colour by the least whole percent that is readable.
    const GraphRgb paper = rgb(0xeff1f5), ink = rgb(0x4c4f69);
    const GraphRgb pushed = readable(rgb(0xea76cb), paper, ink, 3.0);
    QVERIFY(contrast(pushed, paper) >= 3.0);
    QVERIFY(contrast(rgb(0xea76cb), paper) < 3.0);
    int percent = 0;
    while (mix(rgb(0xea76cb), ink, percent / 100.0) != pushed)
        ++percent;
    QVERIFY(percent > 0);
    QVERIFY(contrast(mix(rgb(0xea76cb), ink, (percent - 1) / 100.0), paper) < 3.0);
    // Already readable: unchanged.
    QCOMPARE(readable(ink, paper, ink, 3.0), ink);

    // A dark theme (Tokyo Night): its ramp colours read as they are.
    GraphTheme dark;
    dark.background = rgb(0x1a1b26);
    dark.foreground = rgb(0xa9b1d6);
    dark.brightForeground = rgb(0xc0caf5);
    dark.accent = rgb(0x7aa2f7);
    dark.cyan = rgb(0x449dab);
    dark.magenta = rgb(0xad8ee6);
    dark.yellow = rgb(0xe0af68);
    GraphPalette p = paletteFor(dark);
    QCOMPARE(p.background, dark.background);
    QCOMPARE(p.rampStart, dark.cyan);
    QCOMPARE(p.rampMiddle, dark.magenta);
    QCOMPARE(p.rampEnd, dark.yellow);
    QCOMPARE(p.edge, mix(dark.background, dark.foreground, 0.4));
    QCOMPARE(p.edgeAlpha, EdgeAlphaDark);
    QCOMPARE(p.glowAlpha, GlowAlphaDark);
    QCOMPARE(p.star, dark.brightForeground);
    QCOMPARE(p.labelBright, dark.brightForeground);
    QVERIFY(contrast(p.labelDim, dark.background) >= LabelDimContrast);
    QVERIFY(p.labelDim != p.labelBright);
    QCOMPARE(p.selection, dark.accent);
    QCOMPARE(p.pulse, mix(dark.cyan, dark.brightForeground, 0.6));

    // A light theme (Catppuccin Latte): its stops must reach 3.5 : 1, a little more than on a
    // dark sky, so all three are pushed; stars are a faint dust, edges stronger.
    GraphTheme light;
    light.background = paper;
    light.foreground = ink;
    light.brightForeground = ink;
    light.accent = rgb(0x1e66f5);
    light.cyan = rgb(0x179299);
    light.magenta = rgb(0xea76cb);
    light.yellow = rgb(0xdf8e1d);
    light.light = true;
    p = paletteFor(light);
    QCOMPARE(p.rampStart, readable(light.cyan, paper, ink, RampContrastLight));
    QCOMPARE(p.rampMiddle, readable(light.magenta, paper, ink, RampContrastLight));
    QCOMPARE(p.rampEnd, readable(light.yellow, paper, ink, RampContrastLight));
    QVERIFY(p.rampStart != light.cyan); // 3.3 : 1 on its own
    for (const GraphRgb &stop : { p.rampStart, p.rampMiddle, p.rampEnd })
        QVERIFY2(contrast(stop, paper) >= RampContrastLight, qPrintable(stop.name()));
    QCOMPARE(p.edgeAlpha, EdgeAlphaLight);
    QCOMPARE(p.glowAlpha, GlowAlphaLight);
    QCOMPARE(p.star, mix(paper, ink, 0.3));
    QVERIFY(contrast(p.labelDim, paper) >= LabelDimContrast);
    QVERIFY(p.labelDim != p.labelBright);
    QCOMPARE(p.selection, light.accent);

    // Three greys within 30 of each other (as in Omarchy's white): the ramp is made from
    // lightness, the text colour mixed 15, 25 and 50 % into the background, each made readable.
    GraphTheme grey = light;
    grey.background = rgb(0xffffff);
    grey.foreground = rgb(0x222222);
    grey.cyan = rgb(0x808080);
    grey.magenta = rgb(0x8a8a8a);
    grey.yellow = rgb(0x6c6c6c); // 30 below magenta
    p = paletteFor(grey);
    QCOMPARE(p.rampStart, mix(grey.foreground, grey.background, MonochromeStart));
    QCOMPARE(p.rampMiddle, mix(grey.foreground, grey.background, 0.25));
    QVERIFY(contrast(mix(grey.foreground, grey.background, 0.5), grey.background)
            < RampContrastLight);
    QCOMPARE(p.rampEnd,
             readable(mix(grey.foreground, grey.background, 0.5), grey.background, grey.foreground,
                      RampContrastLight));
    // A grey too faint to read is pushed toward the text colour, as the coloured stops are.
    grey.foreground = rgb(0x777777);
    p = paletteFor(grey);
    QCOMPARE(p.rampStart,
             readable(mix(grey.foreground, grey.background, MonochromeStart), grey.background,
                      grey.foreground, RampContrastLight));
    QVERIFY(contrast(p.rampEnd, grey.background) >= RampContrastLight);
    // 31 apart in one channel: coloured again (on a dark sky's 3 : 1, which this magenta reaches).
    grey.foreground = rgb(0x222222);
    grey.light = false;
    grey.magenta = rgb(0x8b8a8a);
    p = paletteFor(grey);
    QCOMPARE(p.rampMiddle, grey.magenta);
}

void GraphTests::graphThemeKeys()
{
    using namespace GraphLook;
    GraphTheme dark;
    dark.background = rgb(0x1a1b26);
    dark.foreground = rgb(0xa9b1d6);
    dark.brightForeground = rgb(0xc0caf5);
    dark.accent = rgb(0x7aa2f7);
    dark.cyan = rgb(0x449dab);
    dark.magenta = rgb(0xad8ee6);
    dark.yellow = rgb(0xe0af68);
    const GraphPalette plain = paletteFor(dark);
    QCOMPARE(plain.style, GraphStyle::Galaxy);
    QVERIFY(!plain.trunkInEdge);
    QVERIFY(plain.stars() && !plain.grid());

    // Colours given are used as given where they read.
    GraphTheme keyed = dark;
    keyed.graphBackground = rgb(0x000814);
    keyed.graphEdge = rgb(0x00e5ff);
    keyed.graphGlow = rgb(0xff9f1c);
    keyed.graphLabel = rgb(0xe6ffff);
    keyed.graphRampStart = rgb(0x00e5ff);
    keyed.graphRampMiddle = rgb(0xff9f1c);
    GraphPalette p = paletteFor(keyed);
    QCOMPARE(p.background, rgb(0x000814));
    QCOMPARE(p.edge, rgb(0x00e5ff));
    QVERIFY(p.trunkInEdge);
    QCOMPARE(p.pulse, rgb(0xff9f1c));
    QCOMPARE(p.labelBright, rgb(0xe6ffff));
    QCOMPARE(p.rampStart, rgb(0x00e5ff));
    QCOMPARE(p.rampMiddle, rgb(0xff9f1c));
    QCOMPARE(p.rampEnd, dark.yellow); // not given: the theme's
    // The small labels come from the label colour, mixed into the sky and kept readable.
    QCOMPARE(p.labelDim,
             readable(mix(rgb(0x000814), rgb(0xe6ffff), 0.55), rgb(0x000814), rgb(0xe6ffff),
                      LabelDimContrast));
    QVERIFY(contrast(p.labelDim, p.background) >= LabelDimContrast);
    // The rest is made against the graph's own background.
    QCOMPARE(p.star, dark.brightForeground);
    QCOMPARE(p.edgeAlpha, EdgeAlphaDark);
    QCOMPARE(p.selection, dark.accent);

    // A stop or label too dark for the sky is lifted to its floor, not dropped.
    keyed.graphRampEnd = rgb(0x101010);
    keyed.graphLabel = rgb(0x202020);
    p = paletteFor(keyed);
    QVERIFY(contrast(rgb(0x101010), p.background) < RampContrast);
    QCOMPARE(p.rampEnd, readable(rgb(0x101010), p.background, dark.foreground, RampContrast));
    QVERIFY(contrast(p.rampEnd, p.background) >= RampContrast);
    QVERIFY(contrast(p.labelBright, p.background) >= LabelDimContrast);
    QVERIFY(contrast(p.labelDim, p.background) >= LabelDimContrast);

    // A light background of the graph's own in a dark theme: the light floors, and the theme's
    // light text gives way to black so the stops and labels can be pushed to read.
    GraphTheme paper = dark;
    paper.graphBackground = rgb(0xf4f4f0);
    p = paletteFor(paper);
    QCOMPARE(p.edgeAlpha, EdgeAlphaLight);
    for (const GraphRgb &stop : { p.rampStart, p.rampMiddle, p.rampEnd })
        QVERIFY2(contrast(stop, p.background) >= RampContrastLight, qPrintable(stop.name()));
    QVERIFY(contrast(p.labelBright, p.background) >= LabelDimContrast);
    QVERIFY(contrast(p.labelDim, p.background) >= LabelDimContrast);

    // A light theme with a dark graph: the dark floors.
    GraphTheme latte;
    latte.background = rgb(0xeff1f5);
    latte.foreground = rgb(0x4c4f69);
    latte.brightForeground = rgb(0x4c4f69);
    latte.cyan = rgb(0x179299);
    latte.magenta = rgb(0xea76cb);
    latte.yellow = rgb(0xdf8e1d);
    latte.light = true;
    latte.graphBackground = rgb(0x0b0b10);
    p = paletteFor(latte);
    QCOMPARE(p.edgeAlpha, EdgeAlphaDark);
    QCOMPARE(p.glowAlpha, GlowAlphaDark);
    QVERIFY(contrast(p.labelBright, p.background) >= LabelDimContrast);
    QVERIFY(contrast(p.labelDim, p.background) >= LabelDimContrast);
}

void GraphTests::graphGridStyle()
{
    using namespace GraphLook;
    QCOMPARE(graphStyleNamed(u"grid"_s), GraphStyle::Grid);
    QCOMPARE(graphStyleNamed(u"galaxy"_s), GraphStyle::Galaxy);
    QCOMPARE(graphStyleNamed(u"neon"_s), GraphStyle::Galaxy);
    QCOMPARE(graphStyleNamed(QString()), GraphStyle::Galaxy);
    QCOMPARE(graphStyleName(GraphStyle::Grid), u"grid"_s);
    QCOMPARE(graphStyleName(GraphStyle::Galaxy), u"galaxy"_s);

    // The grid style: no stars, a floor, edges at GridEdgeAlpha on a dark theme and a light one.
    GraphTheme theme;
    theme.background = rgb(0x1a1b26);
    theme.foreground = rgb(0xa9b1d6);
    theme.brightForeground = rgb(0xc0caf5);
    theme.cyan = rgb(0x449dab);
    theme.magenta = rgb(0xad8ee6);
    theme.yellow = rgb(0xe0af68);
    theme.style = GraphStyle::Grid;
    GraphPalette grid = paletteFor(theme);
    QVERIFY(grid.grid() && !grid.stars());
    QCOMPARE(grid.edgeAlpha, GridEdgeAlpha);
    theme.light = true;
    theme.background = rgb(0xeff1f5);
    theme.foreground = rgb(0x4c4f69);
    QCOMPARE(paletteFor(theme).edgeAlpha, GridEdgeAlpha);
    theme.style = GraphStyle::Galaxy;
    QCOMPARE(paletteFor(theme).edgeAlpha, EdgeAlphaLight);

    // The floor: its near lines at GridFloorAlpha in the grid, none in the galaxy, and what they
    // show stands out at GridFloorContrast on a light theme (lifted toward the text colour) as on
    // a dark one.
    QCOMPARE(paletteFor(theme).floorAlpha(), 0.0);
    theme.style = GraphStyle::Grid;
    GraphPalette lightGrid = paletteFor(theme);
    QCOMPARE(lightGrid.floorAlpha(), GridFloorAlpha);
    QCOMPARE(lightGrid.floorNear(), mix(lightGrid.background, lightGrid.floor, GridFloorAlpha));
    QVERIFY(contrast(mix(lightGrid.background, lightGrid.edge, GridFloorAlpha),
                     lightGrid.background)
            < GridFloorContrast);
    QVERIFY(contrast(lightGrid.floorNear(), lightGrid.background) >= GridFloorContrast);
    QVERIFY(lightGrid.floor != lightGrid.edge);
    // A bright edge that already shows is the floor's colour as it is.
    GraphTheme neon = theme;
    neon.light = false;
    neon.background = rgb(0x000814);
    neon.graphEdge = rgb(0x00e5ff);
    QCOMPARE(paletteFor(neon).floor, rgb(0x00e5ff));
    // Even a text colour too close to the sky gives a floor that shows (pushed on to black).
    GraphTheme faint = theme;
    faint.foreground = rgb(0xc8cad0);
    const GraphPalette faintGrid = paletteFor(faint);
    QVERIFY(contrast(faintGrid.floorNear(), faintGrid.background) >= GridFloorContrast);

    // A frame of two nodes and their edge, with a sky to draw.
    GraphSky sky;
    sky.build(800, 600);
    GraphFrame frame;
    frame.setGraph({ { 0, 0, 0 }, { 0.5, 0.2, 0 } }, { 255, 1 }, { 0, 3 }, { u"root"_s, u"a"_s },
                   { { 1, 0 } });
    GraphFrame::View view;
    view.width = 800;
    view.height = 600;
    GraphPalette galaxy = tokyoNight();
    frame.setPalette(galaxy);
    frame.prepare(view, nullptr, nullptr, &sky, nullptr);
    QVERIFY(frame.drawnStars() > 0);
    QCOMPARE(frame.drawnGridLines(), 0);
    QCOMPARE(frame.drawnEdges(), 1);

    grid = tokyoNight();
    grid.style = GraphStyle::Grid;
    grid.edgeAlpha = GridEdgeAlpha;
    frame.setPalette(grid);
    frame.prepare(view, nullptr, nullptr, &sky, nullptr);
    QCOMPARE(frame.drawnStars(), 0);
    QVERIFY(frame.drawnGridLines() > 0);
    QCOMPARE(frame.drawnEdges(), 1);
    QCOMPARE(frame.drawnNodes(), 2);

    // The floor's nearest lines are drawn at GridFloorAlpha and never stronger, in the floor
    // colour; zoomed in far, the floor still fills the view.
    const auto floorAlphas = [&frame, &grid](const GraphFrame::View &v) {
        double strongest = 0;
        int inView = 0;
        for (const GraphVertex &vertex : frame.vertices()) {
            if (vertex.a == 0)
                continue;
            const double a = vertex.a / 255.0;
            if (vertex.r != premultiplied(grid.floor.r, a)
                || vertex.g != premultiplied(grid.floor.g, a)
                || vertex.b != premultiplied(grid.floor.b, a))
                continue;
            strongest = std::max(strongest, a);
            if (a > 0.1 && vertex.x >= 0 && vertex.x <= v.width && vertex.y >= 0
                && vertex.y <= v.height)
                ++inView;
        }
        return std::pair{ strongest, inView };
    };
    grid.floor = rgb(0x123abc);
    frame.setPalette(grid);
    frame.prepare(view, nullptr, nullptr, nullptr, nullptr);
    auto [strongest, inView] = floorAlphas(view);
    QVERIFY2(strongest <= GridFloorAlpha + 0.01 && strongest >= GridFloorAlpha - 0.01,
             qPrintable(describe(strongest)));
    QVERIFY(inView > 50);
    GraphFrame::View zoomed = view;
    zoomed.zoom = 6;
    frame.prepare(zoomed, nullptr, nullptr, nullptr, nullptr);
    std::tie(strongest, inView) = floorAlphas(zoomed);
    QVERIFY2(frame.drawnGridLines() > 8, qPrintable(QString::number(frame.drawnGridLines())));
    QVERIFY2(strongest > 0.2, qPrintable(describe(strongest)));

    // The edge is two strips: a glow GridEdgeGlowWidth wide in the branch's colour, then the
    // line itself at GridEdgeAlpha; each strip's spine is its strongest point.
    const GraphRgb branch = groupColour(grid, 3);
    int glowSpines = 0, lineSpines = 0;
    for (const GraphVertex &v : frame.vertices()) {
        const double spineGlow = GridEdgeGlowAlpha * GridEdgeGlowWidth
                / (GridEdgeGlowWidth / 2 + GraphFrame::Feather);
        const double spineLine = GridEdgeAlpha * EdgeWidth / (EdgeWidth / 2 + GraphFrame::Feather);
        if (v.a == premultiplied(255, spineGlow) && v.r == premultiplied(branch.r, spineGlow))
            ++glowSpines;
        if (v.a == premultiplied(255, spineLine) && v.r == premultiplied(branch.r, spineLine))
            ++lineSpines;
    }
    QCOMPARE(glowSpines, 2);
    QCOMPARE(lineSpines, 2);

    // A lit disc: a faint halo, a darker core and a rim in the node's own colour.
    const GraphRgb colour = rgb(0x449dab);
    frame.clear();
    frame.litDisc(100, 100, 10, colour, 1.0);
    const GraphRgb core = mix(colour, grid.background, GridCoreDim);
    bool sawCore = false, sawRim = false, sawHalo = false;
    for (const GraphVertex &v : frame.vertices()) {
        if (v.a == 255 && v.r == core.r && v.g == core.g && v.b == core.b)
            sawCore = true;
        if (v.a == 255 && v.r == colour.r && v.g == colour.g && v.b == colour.b)
            sawRim = true;
        if (v.a == premultiplied(255, GridGlowAlpha) && v.x == 100.0f && v.y == 100.0f)
            sawHalo = true;
    }
    QVERIFY(sawCore && sawRim && sawHalo);
    QVERIFY(contrast(core, grid.background) < contrast(colour, grid.background));
    // Too small for a rim: one plain disc.
    frame.clear();
    frame.litDisc(100, 100, 1.5, colour, 0.9);
    const auto small = frame.vertices();
    frame.clear();
    frame.disc(100, 100, 1.5, colour, 0.9);
    QCOMPARE(small.size(), frame.vertices().size());
}

void GraphTests::graphTrunkInEdge()
{
    using namespace GraphLook;
    // The folder walked (0), a top-level folder (1) and a file in it (2), all of one branch.
    GraphFrame frame;
    frame.setGraph({ { 0, 0, 0 }, { 0.5, 0.2, 0 }, { 0.8, -0.3, 0 } }, { 255, 40, 1 }, { 0, 3, 3 },
                   { u"root"_s, u"a"_s, u"f"_s }, { { 1, 0 }, { 2, 1 } });
    GraphFrame::View view;
    view.width = 800;
    view.height = 600;
    GraphPalette palette = tokyoNight();
    const GraphRgb branch = groupColour(palette, 3);
    QVERIFY(branch != palette.edge);
    const double spine = palette.edgeAlpha * EdgeWidth / (EdgeWidth / 2 + GraphFrame::Feather);
    // How many edge spines (two per edge) are drawn in a colour.
    const auto spinesIn = [&frame, spine](const GraphRgb &colour) {
        int count = 0;
        for (const GraphVertex &v : frame.vertices()) {
            if (v.a == premultiplied(255, spine) && v.r == premultiplied(colour.r, spine)
                && v.g == premultiplied(colour.g, spine) && v.b == premultiplied(colour.b, spine))
                ++count;
        }
        return count;
    };

    // Without graph_edge: both edges in the branch's colour, as before.
    frame.setPalette(palette);
    frame.prepare(view, nullptr, nullptr, nullptr, nullptr);
    QCOMPARE(frame.drawnEdges(), 2);
    QCOMPARE(spinesIn(branch), 4);
    QCOMPARE(spinesIn(palette.edge), 0);

    // With it: the edge from the folder walked to its top-level item in the edge colour, the one
    // below in the branch's.
    palette.trunkInEdge = true;
    frame.setPalette(palette);
    frame.prepare(view, nullptr, nullptr, nullptr, nullptr);
    QCOMPARE(spinesIn(palette.edge), 2);
    QCOMPARE(spinesIn(branch), 2);
}

void GraphTests::graphGalaxyLayoutIsExact()
{
    QCOMPARE(GalaxyLayout::sizes(QList<qint64>{ 0, 1, 3, 7 }), (QList<int>{ 1, 85, 170, 255 }));
    QVERIFY(near(GalaxyLayout::repulsionFor(2411), 0.004, 1e-15));
    QVERIFY(near(GalaxyLayout::repulsionFor(2600), 0.004 * std::sqrt(2411.0 / 2600), 1e-15));
    QVERIFY(near(GalaxyLayout::stepAt(0), 0.084, 1e-15));
    QVERIFY(near(GalaxyLayout::stepAt(130), 0.044, 1e-15));
    QVERIFY(near(GalaxyLayout::stepAt(259), 0.08 / 260 + 0.004, 1e-15));
    QCOMPARE(GalaxyLayout::Iterations, 260);
    QCOMPARE(GalaxyLayout::Seed, quint64(7));

    // The start is a standard normal distribution: 30,000 values, mean 0 and variance 1.
    const QList<GraphPoint> start = GalaxyLayout::start(10000);
    double sum = 0, squares = 0;
    for (const GraphPoint &p : start) {
        sum += p.x + p.y + p.z;
        squares += p.x * p.x + p.y * p.y + p.z * p.z;
    }
    const double mean = sum / 30000, variance = squares / 30000 - mean * mean;
    QVERIFY2(std::abs(mean) < 0.03 && std::abs(variance - 1) < 0.04,
             qPrintable(describe(mean) + u' ' + describe(variance)));
    QVERIFY(GalaxyLayout::start(10000) == start);

    // The octree's push is close to the exact sum over every pair (RMS error under 3%).
    const QList<GraphPoint> points = GalaxyLayout::start(2600);
    const QList<GraphPoint> exact = GalaxyLayout::repulsion(points, 1, true);
    const QList<GraphPoint> fast = GalaxyLayout::repulsion(points, 1, false);
    double error = 0, size = 0;
    for (int i = 0; i < 2600; ++i) {
        const double dx = fast[i].x - exact[i].x, dy = fast[i].y - exact[i].y,
                     dz = fast[i].z - exact[i].z;
        error += dx * dx + dy * dy + dz * dz;
        size += exact[i].x * exact[i].x + exact[i].y * exact[i].y + exact[i].z * exact[i].z;
    }
    QVERIFY2(std::sqrt(error / size) < 0.03, qPrintable(describe(std::sqrt(error / size))));

    // 2,600 nodes: the same every time, centred, the largest coordinate exactly 1.
    const QList<int> parents = bigParents();
    QElapsedTimer clock;
    clock.start();
    const QList<GraphPoint> laid = GalaxyLayout::layOut(parents);
    const qint64 took = clock.elapsed();
    QCOMPARE(laid.size(), 2600);
    QVERIFY2(took < 5000, qPrintable(u"took %1 ms"_s.arg(took)));
    QVERIFY(GalaxyLayout::layOut(parents) == laid);
    double largest = 0, mx = 0, my = 0, mz = 0;
    for (const GraphPoint &p : laid) {
        largest = std::max({ largest, std::abs(p.x), std::abs(p.y), std::abs(p.z) });
        mx += p.x, my += p.y, mz += p.z;
    }
    QCOMPARE(largest, 1.0);
    QVERIFY2(std::abs(mx / 2600) < 1e-9 && std::abs(my / 2600) < 1e-9 && std::abs(mz / 2600) < 1e-9,
             qPrintable(describe(mx / 2600)));
    // The springs hold: a file sits nearer its folder than nodes sit to one another on average.
    double edge = 0, apart = 0;
    for (int i = 1; i < 2600; ++i) {
        const GraphPoint &a = laid[i], &b = laid[parents[i]], &c = laid[(i * 7919) % 2600];
        edge += std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
        apart += std::hypot(a.x - c.x, a.y - c.y, a.z - c.z);
    }
    QVERIFY2(edge < apart * 0.5,
             qPrintable(describe(edge / 2599) + u" vs "_s + describe(apart / 2599)));

    // On real files: sizes from the files below each folder.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"root"_s);
    QVERIFY(makeSmallTree(root));
    const GraphTree tree = GraphTree::walk(root, false);
    const QList<int> sizes = GalaxyLayout::sizes(tree);
    // root holds 3 files (the largest), a holds 1, b none: log2(2)/log2(4)*255 = 127.
    QCOMPARE(sizes.at(0), 255);
    QCOMPARE(sizes.at(tree.indexOf(root + u"/a"_s)), 127);
    QCOMPARE(sizes.at(tree.indexOf(root + u"/b"_s)), 1);
    QCOMPARE(sizes.at(tree.indexOf(root + u"/f1.txt"_s)), 1);
    const QList<GraphPoint> small = GalaxyLayout::layOut(tree);
    QCOMPARE(small.size(), tree.size());
    QVERIFY(GalaxyLayout::layOut(tree) == small);
}

void GraphTests::graphNodesDrawInBands()
{
    using namespace GraphLook;
    // 400 / 340 + 255 / 100.
    const double r = nodeRadius(400, 255, 1, 0);
    QVERIFY2(near(r, 3.72647, 0.00001), qPrintable(describe(r)));
    QVERIFY(near(nodeRadius(400, 255, 1, 1), r * 2.6, 1e-12));
    QVERIFY(near(nodeRadius(400, 255, 0.5, 0), r * 0.5, 1e-12));
    // A small view: the base radius is held at 1.
    QVERIFY(near(nodeRadius(100, 0, 1, 0), 1.0, 1e-12));

    // Five nodes: far, near, middle, far, near; groups 2, 1, 1, 1, 1. Drawn far first (group 1
    // then 2), then middle, then near.
    const QList<Projected> points{
        { 0, 0, 0.8 }, { 0, 0, 1.2 }, { 0, 0, 1.0 }, { 0, 0, 0.92 }, { 0, 0, 1.07 }
    };
    const QList<int> groups{ 2, 1, 1, 1, 1 };
    const QList<NodeBatch> batches = batchNodes(points, groups);
    QCOMPARE(batches.size(), 4);
    QCOMPARE(batches[0].band, DepthBand::Far);
    QCOMPARE(batches[0].group, 1);
    QCOMPARE(batches[0].nodes, QList<int>{ 3 });
    QCOMPARE(batches[1].band, DepthBand::Far);
    QCOMPARE(batches[1].group, 2);
    QCOMPARE(batches[1].nodes, QList<int>{ 0 });
    QCOMPARE(batches[2].band, DepthBand::Middle);
    QCOMPARE(batches[2].nodes, QList<int>{ 2 });
    QCOMPARE(batches[3].band, DepthBand::Near);
    QCOMPARE(batches[3].nodes, (QList<int>{ 1, 4 }));
    // Nodes not shown are left out.
    const QList<NodeBatch> some = batchNodes(points, groups, [](int i) { return i != 3; });
    QCOMPARE(some.size(), 3);
    QCOMPARE(some[0].nodes, QList<int>{ 0 });
}

void GraphTests::graphMovesAndZooms()
{
    GraphMotion motion;
    QCOMPARE(motion.rotY(), 0.6);
    QCOMPARE(motion.rotX(), -0.25);
    QCOMPARE(motion.zoom(), 1.0);

    // 10 s with no input in 16 ms frames: still for 4 s, then 0.00012 rad per ms for 6 s.
    for (int frame = 0; frame < 625; ++frame)
        motion.step(16);
    QVERIFY2(near(motion.rotY() - 0.6, 0.72, 0.02), qPrintable(describe(motion.rotY() - 0.6)));
    QCOMPARE(motion.rotX(), -0.25);

    // A drag of 100 px to the right turns by 0.5 at once; after it the turn runs on and dies out.
    GraphMotion drag;
    drag.press();
    drag.dragBy(100, 0);
    QVERIFY(near(drag.rotY(), 1.1, 1e-12));
    drag.dragBy(4, 0);
    const double released = drag.rotY();
    drag.release();
    drag.step(16);
    QVERIFY2(drag.rotY() > released, "no inertia after the drag");
    for (int frame = 0; frame < 120; ++frame)
        drag.step(16);
    const double settled = drag.rotY();
    drag.step(16);
    QVERIFY2(near(drag.rotY(), settled, 1e-4), qPrintable(describe(drag.rotY() - settled)));
    // The tilt is held within +-1.4.
    drag.press();
    drag.dragBy(0, 1000);
    QCOMPARE(drag.rotX(), 1.4);
    drag.dragBy(0, -5000);
    QCOMPARE(drag.rotX(), -1.4);
    drag.release();
    for (int frame = 0; frame < 30; ++frame)
        drag.step(16);
    QVERIFY(drag.rotX() >= -1.4);

    // The wheel: one notch in multiplies the target by exp(0.18); the zoom eases there.
    GraphMotion wheel;
    wheel.wheel(-120);
    QVERIFY(near(wheel.zoomTarget(), std::exp(0.18), 1e-12));
    QCOMPARE(wheel.zoom(), 1.0);
    wheel.step(16);
    const double eased = 1 + (std::exp(0.18) - 1) * (1 - std::exp(-16.0 / 140));
    QVERIFY2(near(wheel.zoom(), eased, 1e-12), qPrintable(describe(wheel.zoom())));
    for (int k = 0; k < 40; ++k)
        wheel.wheel(-120);
    QCOMPARE(wheel.zoomTarget(), 7.0);
    for (int k = 0; k < 80; ++k)
        wheel.wheel(120);
    QCOMPARE(wheel.zoomTarget(), 0.5);
    // Input keeps it from spinning: a wheel step resets the 4 s.
    GraphMotion idle;
    for (int frame = 0; frame < 300; ++frame) {
        idle.step(16);
        if (frame % 100 == 0)
            idle.wheel(0);
    }
    QCOMPARE(idle.rotY(), 0.6);
}

void GraphTests::graphPulseStyles()
{
    // The key's values: trails and off as written, dots for anything else.
    QCOMPARE(graphPulsesNamed(u"trails"_s), GraphPulseStyle::Trails);
    QCOMPARE(graphPulsesNamed(u"off"_s), GraphPulseStyle::Off);
    QCOMPARE(graphPulsesNamed(u"dots"_s), GraphPulseStyle::Dots);
    for (const QString &other : { u"Trails"_s, u"OFF"_s, u"none"_s, QString() })
        QCOMPARE(graphPulsesNamed(other), GraphPulseStyle::Dots);
    QCOMPARE(graphPulsesName(GraphPulseStyle::Trails), u"trails"_s);
    QCOMPARE(graphPulsesName(GraphPulseStyle::Off), u"off"_s);
    QCOMPARE(graphPulsesName(GraphPulseStyle::Dots), u"dots"_s);
    GraphTheme theme;
    theme.pulses = GraphPulseStyle::Trails;
    QCOMPARE(GraphLook::paletteFor(theme).pulses, GraphPulseStyle::Trails);
    QCOMPARE(GraphLook::paletteFor(GraphTheme()).pulses, GraphPulseStyle::Dots);

    // A trail is a fifth of its edge, held to 12..120 px.
    QCOMPARE(GraphFrame::trailLength(300), 60.0);
    QCOMPARE(GraphFrame::trailLength(20), 12.0);
    QCOMPARE(GraphFrame::trailLength(2000), 120.0);

    // A dot has a head and no tail; with pulses off there is nothing.
    const QList<QPointF> path{ { 0, 0 }, { 300, 0 } };
    const GraphFrame::PulseShape dot = GraphFrame::pulseShape(GraphPulseStyle::Dots, path, 150, 2);
    QCOMPARE(dot.head, QPointF(150, 0));
    QCOMPARE(dot.alpha, GraphPulses::DotAlpha);
    QVERIFY(dot.tail.isEmpty());
    const GraphFrame::PulseShape none = GraphFrame::pulseShape(GraphPulseStyle::Off, path, 150, 2);
    QCOMPARE(none.alpha, 0.0);
    QVERIFY(none.tail.isEmpty());

    // trails: the head at least as bright as a dot, the tail behind it on the edge, 60 px long,
    // its points at most 2 px apart, its alpha falling to 0 at the end.
    const GraphFrame::PulseShape trail =
            GraphFrame::pulseShape(GraphPulseStyle::Trails, path, 150, 2);
    QCOMPARE(trail.head, QPointF(150, 0));
    QVERIFY(trail.alpha >= GraphPulses::DotAlpha);
    QCOMPARE(trail.tail.first().distance, 0.0);
    QCOMPARE(trail.tail.first().alpha, trail.alpha);
    QCOMPARE(trail.tail.last().distance, 60.0);
    QVERIFY(qFuzzyIsNull(trail.tail.last().alpha));
    for (qsizetype i = 1; i < trail.tail.size(); ++i) {
        const auto &a = trail.tail.at(i - 1);
        const auto &b = trail.tail.at(i);
        QVERIFY(b.distance > a.distance && b.distance - a.distance <= 2 + 1e-9);
        QVERIFY(b.alpha <= a.alpha);
        QVERIFY(qFuzzyCompare(b.at.x() + 1, 150 - b.distance + 1));
        QCOMPARE(b.at.y(), 0.0);
    }

    // Near the edge's start the tail is cut there, never drawn past it; it follows a bent path.
    const GraphFrame::PulseShape early =
            GraphFrame::pulseShape(GraphPulseStyle::Trails, path, 20, 2);
    QCOMPARE(early.tail.last().distance, 20.0);
    QCOMPARE(early.tail.last().at, QPointF(0, 0));
    QCOMPARE(GraphFrame::pulseShape(GraphPulseStyle::Trails, path, 0, 2).tail.size(), 1);
    const QList<QPointF> bent{ { 0, 0 }, { 0, 100 }, { 200, 100 } };
    const GraphFrame::PulseShape corner =
            GraphFrame::pulseShape(GraphPulseStyle::Trails, bent, 110, 2);
    QCOMPARE(corner.head, QPointF(10, 100));
    QCOMPARE(corner.tail.last().distance, 60.0);
    QCOMPARE(corner.tail.last().at, QPointF(0, 50));

    // In a frame: trails draw more than dots, pulses off draw none of them.
    GraphPalette palette = tokyoNight();
    GraphPulses running;
    running.setEdges({ { 1, 0 } });
    for (int k = 0; k < 20; ++k)
        running.step(16);
    QCOMPARE(running.pulses().size(), 1);
    GraphFrame::View view;
    view.width = 800;
    view.height = 600;
    const auto drawnWith = [&](GraphPulseStyle style, int *pulsesDrawn) {
        palette.pulses = style;
        GraphFrame frame;
        frame.setPalette(palette);
        frame.setGraph({ { 0, 0, 0 }, { 0.8, 0, 0 } }, { 255, 100 }, { 0, 1 },
                       { u"root"_s, u"a"_s }, { { 1, 0 } });
        frame.prepare(view, nullptr, &running, nullptr, nullptr);
        *pulsesDrawn = frame.drawnPulses();
        return frame.vertices().size();
    };
    int dots = 0;
    int trails = 0;
    int off = 0;
    const size_t withDots = drawnWith(GraphPulseStyle::Dots, &dots);
    const size_t withTrails = drawnWith(GraphPulseStyle::Trails, &trails);
    const size_t withOff = drawnWith(GraphPulseStyle::Off, &off);
    QCOMPARE(dots, 1);
    QCOMPARE(trails, 1);
    QCOMPARE(off, 0);
    QVERIFY(withTrails > withDots);
    QVERIFY(withOff < withDots);
}

void GraphTests::graphEdgeShapes()
{
    // The key's values: curved and circuit as written, straight for anything else.
    QCOMPARE(graphEdgesNamed(u"curved"_s), GraphEdgeShape::Curved);
    QCOMPARE(graphEdgesNamed(u"circuit"_s), GraphEdgeShape::Circuit);
    for (const QString &other : { u"straight"_s, u"Circuit"_s, u"bent"_s, QString() })
        QCOMPARE(graphEdgesNamed(other), GraphEdgeShape::Straight);
    QCOMPARE(graphEdgesName(GraphEdgeShape::Circuit), u"circuit"_s);
    QCOMPARE(graphEdgesName(GraphEdgeShape::Curved), u"curved"_s);
    QCOMPARE(graphEdgesName(GraphEdgeShape::Straight), u"straight"_s);
    GraphTheme theme;
    theme.edges = GraphEdgeShape::Circuit;
    QCOMPARE(GraphLook::paletteFor(theme).edges, GraphEdgeShape::Circuit);

    const GraphPoint centre{ 0, 0, 0 };
    const GraphPoint p{ 0.1, 0.2, 0.3 };
    const GraphPoint c{ 0.6, -0.3, 0.8 };
    // Straight: its two ends.
    QCOMPARE(GraphLook::edgePath(GraphEdgeShape::Straight, p, c, centre),
             (QList<GraphPoint>{ p, c }));

    // Circuit: along y, then x, then z, each piece along one axis, square to the one before.
    const QList<GraphPoint> board = GraphLook::edgePath(GraphEdgeShape::Circuit, p, c, centre);
    QCOMPARE(board, (QList<GraphPoint>{ p, { 0.1, -0.3, 0.3 }, { 0.6, -0.3, 0.3 }, c }));
    const auto axisOf = [](const GraphPoint &a, const GraphPoint &b) {
        const int moved = int(a.x != b.x) + int(a.y != b.y) + int(a.z != b.z);
        if (moved != 1)
            return -1;
        return a.x != b.x ? 0 : (a.y != b.y ? 1 : 2);
    };
    QList<int> axes;
    for (qsizetype i = 1; i < board.size(); ++i)
        axes.append(axisOf(board.at(i - 1), board.at(i)));
    QCOMPARE(axes, (QList<int>{ 1, 0, 2 }));
    // Pieces of no length are left out: a child straight below its parent is one piece; one
    // level with it, two.
    QCOMPARE(GraphLook::edgePath(GraphEdgeShape::Circuit, p, { 0.1, -0.5, 0.3 }, centre).size(), 2);
    QCOMPARE(GraphLook::edgePath(GraphEdgeShape::Circuit, p, { 0.4, 0.2, -0.3 }, centre),
             (QList<GraphPoint>{ p, { 0.4, 0.2, 0.3 }, { 0.4, 0.2, -0.3 } }));

    // A pulse goes along the path at constant speed, around the corners.
    const QList<GraphPoint> l{ { 0, 0, 0 }, { 0, 2, 0 }, { 1, 2, 0 }, { 1, 2, 3 } };
    QCOMPARE(GraphLook::pathLength(l), 6.0);
    QCOMPARE(GraphLook::pointOnPath(l, 1.0 / 6).at, (GraphPoint{ 0, 1, 0 }));
    QCOMPARE(GraphLook::pointOnPath(l, 0.5).at, (GraphPoint{ 1, 2, 0 }));
    QCOMPARE(GraphLook::pointOnPath(l, 0.75).at, (GraphPoint{ 1, 2, 1.5 }));
    QCOMPARE(GraphLook::pointOnPath(l, 0.75).piece, 2);
    QCOMPARE(GraphLook::pointOnPath(l, 0).at, l.first());
    QCOMPARE(GraphLook::pointOnPath(l, 1).at, l.last());

    // Curved: CurveSegments segments, from the parent to the child, in one plane, bowed away
    // from the centre; from the centre itself, toward +y.
    const QList<GraphPoint> arc = GraphLook::edgePath(GraphEdgeShape::Curved, p, c, centre);
    QCOMPARE(arc.size(), GraphLook::CurveSegments + 1);
    QVERIFY(GraphLook::CurveSegments >= 12);
    QCOMPARE(arc.first(), p);
    QCOMPARE(arc.last(), c);
    const GraphPoint middle = arc.at(GraphLook::CurveSegments / 2);
    const GraphPoint chordMiddle{ (p.x + c.x) / 2, (p.y + c.y) / 2, (p.z + c.z) / 2 };
    const GraphPoint bow{ middle.x - chordMiddle.x, middle.y - chordMiddle.y,
                          middle.z - chordMiddle.z };
    QVERIFY(bow.x * chordMiddle.x + bow.y * chordMiddle.y + bow.z * chordMiddle.z > 0);
    const QList<GraphPoint> fromCentre =
            GraphLook::edgePath(GraphEdgeShape::Curved, centre, { 1, 0, 0 }, centre);
    QVERIFY(fromCentre.at(GraphLook::CurveSegments / 2).y > 0.05);
    for (const GraphPoint &q : fromCentre)
        QCOMPARE(q.z, 0.0);

    // In a frame: circuit edges are drawn in more pieces than straight ones, as many edges, and
    // a pulse on one lies on the edge's path on screen.
    GraphPalette palette = tokyoNight();
    GraphPulses running;
    running.setEdges({ { 1, 0 } });
    for (int k = 0; k < 20; ++k)
        running.step(16);
    GraphFrame::View view;
    view.width = 800;
    view.height = 600;
    const auto drawn = [&](GraphEdgeShape shape) {
        palette.edges = shape;
        GraphFrame frame;
        frame.setPalette(palette);
        frame.setGraph({ { 0, 0, 0 }, { 0.6, 0.5, 0.4 } }, { 255, 100 }, { 0, 1 },
                       { u"root"_s, u"a"_s }, { { 1, 0 } });
        frame.prepare(view, nullptr, &running, nullptr, nullptr);
        return std::make_pair(frame.vertices().size(), frame.drawnEdges());
    };
    const auto straight = drawn(GraphEdgeShape::Straight);
    const auto circuit = drawn(GraphEdgeShape::Circuit);
    const auto curved = drawn(GraphEdgeShape::Curved);
    QCOMPARE(circuit.second, 1);
    QCOMPARE(curved.second, 1);
    QVERIFY(circuit.first > straight.first);
    QVERIFY(curved.first > circuit.first);
}

void GraphTests::graphPulsesGlow()
{
    QCOMPARE(GraphPulses::GlowRadius, 4.5);
    QCOMPARE(GraphLook::GlowAlphaDark, 0.18);
    QCOMPARE(GraphLook::GlowAlphaLight, 0.10);
    QCOMPARE(GraphPulses::DotRadius, 1.6);
    QCOMPARE(GraphPulses::DotAlpha, 0.95);
    // Pulses are drawn in the palette's pulse colour, premultiplied: the bright dot at DotAlpha,
    // the glow under it at the palette's glowAlpha (here a light theme's).
    {
        GraphPalette palette = tokyoNight();
        palette.glowAlpha = GraphLook::GlowAlphaLight;
        GraphPulses running;
        running.setEdges({ { 1, 0 } });
        GraphFlash lit;
        lit.resize(2);
        running.step(16, &lit);
        QCOMPARE(running.pulses().size(), 1);
        GraphFrame drawn;
        drawn.setPalette(palette);
        drawn.setGraph({ { 0, 0, 0 }, { 0.5, 0, 0 } }, { 255, 100 }, { 0, 1 },
                       { u"root"_s, u"a"_s }, { { 1, 0 } });
        GraphFrame::View view;
        view.width = 800;
        view.height = 600;
        drawn.prepare(view, nullptr, &running, nullptr, nullptr);
        QCOMPARE(drawn.drawnPulses(), 1);
        const auto inPulse = [&palette](const GraphVertex &v, double alpha) {
            return v.a == premultiplied(255, alpha) && v.r == premultiplied(palette.pulse.r, alpha)
                    && v.g == premultiplied(palette.pulse.g, alpha)
                    && v.b == premultiplied(palette.pulse.b, alpha);
        };
        QVERIFY(std::any_of(
                drawn.vertices().cbegin(), drawn.vertices().cend(),
                [&inPulse](const GraphVertex &v) { return inPulse(v, GraphPulses::DotAlpha); }));
        QVERIFY(std::any_of(drawn.vertices().cbegin(), drawn.vertices().cend(),
                            [&inPulse](const GraphVertex &v) {
                                return inPulse(v, GraphLook::GlowAlphaLight);
                            }));
    }

    // One edge: one pulse; it arrives after ceil(1 / (v * 16 * 0.06)) frames and flashes its end.
    GraphPulses one;
    one.setEdges({ { 0, 1 } });
    GraphFlash flash;
    flash.resize(2);
    QCOMPARE(one.step(16, &flash), QList<int>{ });
    QCOMPARE(one.pulses().size(), 1);
    const GraphPulses::Pulse first = one.pulses().first();
    QVERIFY(first.v >= 0.004 && first.v <= 0.010);
    QCOMPARE(first.t, 0.0);
    const int end = one.to(first);
    const int frames = int(std::ceil(1.0 / (first.v * 16 * 0.06) - 1e-9));
    for (int k = 1; k < frames; ++k) {
        QCOMPARE(one.step(16, &flash), QList<int>{ });
        QCOMPARE(flash.at(end), 0.0);
    }
    const double before = one.pulses().first().t;
    QVERIFY(near(before, (frames - 1) * first.v * 16 * 0.06, 1e-9));
    QCOMPARE(one.step(16, &flash), QList<int>{ end });
    QCOMPARE(flash.at(end), 0.7);
    QCOMPARE(one.pulses().size(), 1); // a new one started
    flash.fade(100);
    QVERIFY(near(flash.at(end), 0.7 - 0.22, 1e-12));
    flash.fade(1000);
    QCOMPARE(flash.at(end), 0.0);

    // 2,599 edges: 90 at once, every speed in range.
    QList<QPair<int, int>> edges;
    const QList<int> parents = bigParents();
    for (int i = 1; i < parents.size(); ++i)
        edges.append({ i, parents[i] });
    GraphPulses many;
    many.setEdges(edges);
    many.step(16);
    QCOMPARE(many.pulses().size(), 90);
    for (int k = 0; k < 600; ++k) {
        many.step(16);
        QCOMPARE(many.pulses().size(), 90);
    }
    for (const GraphPulses::Pulse &p : many.pulses())
        QVERIFY(p.v >= 0.004 && p.v <= 0.010 && p.t >= 0 && p.t < 1);

    // 50 edges: 50 pulses, one on each edge.
    GraphPulses few;
    few.setEdges(edges.mid(0, 50));
    few.step(16);
    QCOMPARE(few.pulses().size(), 50);
    QSet<int> on;
    for (const GraphPulses::Pulse &p : few.pulses())
        on.insert(p.edge);
    QCOMPARE(on.size(), 50);
}

void GraphTests::graphSkyHasStarsAndMeteors()
{
    GraphSky sky;
    sky.build(1000, 1000);
    QCOMPARE(sky.stars(0).size(), 220);
    QCOMPARE(sky.stars(1).size(), 100);
    QCOMPARE(sky.stars(2).size(), 35);
    const double radii[3][2] = { { 0.35, 0.8 }, { 0.6, 1.15 }, { 0.9, 1.7 } };
    int plain = 0, total = 0;
    for (int layer = 0; layer < 3; ++layer) {
        QSet<int> groups;
        for (const GraphSky::Star &s : sky.stars(layer)) {
            QVERIFY2(s.r >= radii[layer][0] && s.r <= radii[layer][1], qPrintable(describe(s.r)));
            QVERIFY(s.x >= 0 && s.x <= 1 && s.y >= 0 && s.y <= 1);
            QVERIFY(s.tint >= 0 && s.tint < 4);
            groups.insert(s.group);
            plain += s.tint == GraphSky::TintPlain ? 1 : 0;
            ++total;
        }
        QCOMPARE(groups, (QSet<int>{ 0, 1, 2, 3 }));
    }
    QVERIFY2(near(double(plain) / total, 0.78, 0.07),
             qPrintable(u"%1 of %2 plain"_s.arg(plain).arg(total)));
    // The tints are roles in the palette: plain stars in its star colour, the rest the ramp's stops.
    const GraphPalette palette = tokyoNight();
    QCOMPARE(GraphSky::tintColour(palette, GraphSky::TintPlain), palette.star);
    QCOMPARE(GraphSky::tintColour(palette, GraphSky::TintStart), palette.rampStart);
    QCOMPARE(GraphSky::tintColour(palette, GraphSky::TintMiddle), palette.rampMiddle);
    QCOMPARE(GraphSky::tintColour(palette, GraphSky::TintEnd), palette.rampEnd);
    // The same sky every time.
    GraphSky again;
    again.build(1000, 1000);
    QCOMPARE(again.stars(2).first().x, sky.stars(2).first().x);

    // Twinkle (see graphTwinkleIsExact):
    // 0.7 + 0.3 sin(t * 0.0011 * (1 + group * 0.37) + group * 1.9 + layer).
    QCOMPARE(GraphSky::twinkle(0, 0, 0), 0.7);
    QVERIFY(near(GraphSky::twinkle(1000, 1, 0), 0.7 + 0.3 * std::sin(1.1 * 1.37 + 1.9), 1e-12));
    QVERIFY(near(GraphSky::twinkle(5000, 0, 2), 0.7 + 0.3 * std::sin(5.5 + 2), 1e-12));

    // Parallax: each layer moves with the turn by its depth (0.12, 0.4, 0.9).
    QPointF by = sky.shift(0, 1, 0);
    QVERIFY(near(by.x(), -14.4, 1e-9) && near(by.y(), 0, 1e-12));
    by = sky.shift(2, 1, 0);
    QVERIFY(near(by.x(), -108, 1e-9));
    by = sky.shift(1, 0, 1);
    QVERIFY(near(by.x(), 0, 1e-12) && near(by.y(), 60, 1e-9));
    const QPointF still = sky.position(2, 0, 0, 0);
    const QPointF turned = sky.position(2, 0, 0.1, 0);
    const double moved = std::fmod(still.x() - turned.x() + 1000, 1000);
    QVERIFY2(near(moved, 10.8, 1e-6), qPrintable(describe(moved)));
    for (int i = 0; i < sky.stars(0).size(); ++i) {
        const QPointF at = sky.position(0, i, 37.5, -2);
        QVERIFY(at.x() >= 0 && at.x() < 1000 && at.y() >= 0 && at.y() < 1000);
    }

    // Shooting stars: the first within 2.5..5.5 s, then every 7..19 s.
    QList<double> starts;
    double t = 0;
    for (int frame = 0; frame < 600000 / 16; ++frame) {
        t += 16;
        if (sky.step(16))
            starts.append(t);
    }
    QVERIFY(!starts.isEmpty());
    QVERIFY2(starts.first() >= 2500 && starts.first() <= 5500 + 16,
             qPrintable(describe(starts.first())));
    for (qsizetype k = 1; k < starts.size(); ++k) {
        const double gap = starts[k] - starts[k - 1];
        QVERIFY2(gap >= 7000 && gap <= 19000 + 16, qPrintable(describe(gap)));
    }
    QVERIFY2(starts.size() >= 31 && starts.size() <= 86,
             qPrintable(QString::number(starts.size())));
    QVERIFY(sky.meteors().size() <= 1);
}

void GraphTests::graphLabelsWhenZoomedIn()
{
    using namespace GraphLook;
    const GraphPalette palette = tokyoNight();
    QCOMPARE(labelMinSize(1.6), 200.0);
    QVERIFY(near(labelMinSize(2.6), 110, 1e-9));
    QCOMPARE(labelMinSize(5), 40.0);
    QCOMPARE(labelAlpha(1.5), 0.0);
    QVERIFY(near(labelAlpha(2.0), 0.6 * 0.85, 1e-9));
    QCOMPARE(labelAlpha(3), 0.85);

    // 40 big nodes in a column 20 px apart, each drawn 4 px in radius: at most 36, biggest first,
    // each label LabelGap right of its node's edge.
    QList<LabelCandidate> nodes;
    for (int k = 0; k < 40; ++k)
        nodes.append({ 100, 20.0 + k * 20, 1.0, 200 + k, 4, u"n%1"_s.arg(k) });
    QCOMPARE(placeLabels(nodes, 1.59, 1000, 1000, palette).size(), 0);
    QList<Label> labels = placeLabels(nodes, 3, 1000, 1000, palette);
    QCOMPARE(labels.size(), 36);
    QCOMPARE(labels.first().text, u"n39"_s);
    QCOMPARE(labels.first().x, 110.0);
    QCOMPARE(labels.first().y, nodes[39].y);
    QCOMPARE(labels.last().text, u"n4"_s);
    QCOMPARE(labels.first().colour, palette.labelBright);
    QCOMPARE(labels.first().alpha, 0.85);

    // Overlaps, colours and the rules for what is labelled.
    const QList<LabelCandidate> mixed{
        { 100, 100, 1.0, 255, 0, u"big"_s }, // labelled, bright
        { 104, 105, 1.0, 250, 0, u"under"_s }, // its box overlaps big's: left out
        { 100, 200, 1.0, 171, 0, u"bright"_s }, // size > 170: bright
        { 100, 300, 1.0, 170, 0, u"dim"_s }, // 170: dim
        { 100, 400, 0.9, 255, 0, u"behind"_s }, // too far back
        { -5, 500, 1.0, 255, 0, u"off"_s }, // off the view
        { 100, 600, 1.0, 39, 0, u"small"_s }, // below 40 even zoomed in all the way
        { 100, 700, 1.0, 255, 0, u"hidden"_s, false },
    };
    labels = placeLabels(mixed, 7, 1000, 1000, palette);
    QStringList texts;
    for (const Label &l : labels)
        texts.append(l.text);
    QCOMPARE(texts, (QStringList{ u"big"_s, u"bright"_s, u"dim"_s }));
    QCOMPARE(labels[1].colour, palette.labelBright);
    QCOMPARE(labels[2].colour, palette.labelDim);
    QVERIFY(labels[1].bright);
    QVERIFY(!labels[2].bright);
    // At zoom 2 only sizes of at least 164 are labelled.
    labels = placeLabels(mixed, 2, 1000, 1000, palette);
    texts.clear();
    for (const Label &l : labels)
        texts.append(l.text);
    QCOMPARE(texts, (QStringList{ u"big"_s, u"bright"_s, u"dim"_s }));
    labels = placeLabels(mixed, 2.2, 1000, 1000, palette);
    QCOMPARE(labels.size(), 3);
    labels = placeLabels(mixed, 1.9, 1000, 1000, palette);
    QCOMPARE(labels.size(), 1); // 173 at least: bright (171) and dim (170) are left out

    // The hover tooltip: "name · N files".
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"root"_s);
    for (int k = 0; k < 3; ++k)
        QVERIFY(makeFile(root + u"/docs/d%1.txt"_s.arg(k)));
    GraphBuilder builder;
    QVERIFY(build(builder, root, 5000) >= 0);
    QCOMPARE(builder.label(builder.tree().indexOf(root + u"/docs"_s)), u"docs · 3 files"_s);
}

void GraphTests::graphGrowsOverTime()
{
    QCOMPARE(GrowthReplay::DurationMs, 14000.0);
    QCOMPARE(GrowthReplay::ease(0), 0.0);
    QCOMPARE(GrowthReplay::ease(0.25), 0.125);
    QCOMPARE(GrowthReplay::ease(0.5), 0.5);
    QCOMPARE(GrowthReplay::ease(0.75), 0.875);
    QCOMPARE(GrowthReplay::ease(1), 1.0);

    // A repository with one file added every 30 days from 2020-01-01 12:00 UTC: a/1.txt, a/2.txt,
    // b/3.txt, b/4.txt, c/5.txt.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"repo"_s);
    QVERIFY(QDir().mkpath(root));
    QVERIFY(git(root, { u"init"_s, u"-q"_s }));
    const qint64 base = 1577880000; // 2020-01-01T12:00:00Z
    const qint64 day = 86400;
    const QStringList files{ u"a/1.txt"_s, u"a/2.txt"_s, u"b/3.txt"_s, u"b/4.txt"_s, u"c/5.txt"_s };
    for (int k = 0; k < files.size(); ++k) {
        QVERIFY(makeFile(root + u'/' + files[k]));
        QVERIFY(git(root, { u"add"_s, files[k] }));
        QVERIFY(git(root, { u"commit"_s, u"-q"_s, u"-m"_s, u"add %1"_s.arg(files[k]) },
                    base + k * 30 * day));
    }
    // Their modified times are now; git's dates must win.
    const GraphTree tree = GraphTree::walk(root, false);
    QCOMPARE(tree.size(), 9);
    const QList<qint64> born = GraphHistory::bornTimes(tree);
    QVERIFY(GraphHistory::lastUsedGit());
    const auto bornOf = [&](const QString &relative) {
        return born.at(tree.indexOf(root + relative));
    };
    QCOMPARE(born.at(0), base);
    QCOMPARE(bornOf(u"/a"_s), base);
    QCOMPARE(bornOf(u"/a/1.txt"_s), base);
    QCOMPARE(bornOf(u"/a/2.txt"_s), base + 30 * day);
    QCOMPARE(bornOf(u"/b"_s), base + 60 * day);
    QCOMPARE(bornOf(u"/b/3.txt"_s), base + 60 * day);
    QCOMPARE(bornOf(u"/b/4.txt"_s), base + 90 * day);
    QCOMPARE(bornOf(u"/c"_s), base + 120 * day);
    QCOMPARE(bornOf(u"/c/5.txt"_s), base + 120 * day);

    GrowthReplay replay;
    GraphFlash flash;
    flash.resize(tree.size());
    QVERIFY(replay.shown(5));
    replay.start(born);
    QCOMPARE(replay.first(), base);
    QCOMPARE(replay.last(), base + 120 * day);
    QCOMPARE(replay.seek(0, &flash).size(), 3); // root, a, a/1.txt
    QCOMPARE(replay.shownCount(), 3);
    QCOMPARE(replay.caption(), u"2020-01"_s);
    QCOMPARE(flash.at(0), 1.0);
    flash.fade(1000);
    QCOMPARE(replay.seek(3500, &flash).size(), 0); // 15 days in
    QCOMPARE(replay.caption(), u"2020-01"_s);

    // Halfway through (7 s): exactly the nodes at or before the median time (2020-03-01 12:00).
    QList<qint64> sorted = born;
    std::sort(sorted.begin(), sorted.end());
    const qint64 median = sorted.at(sorted.size() / 2);
    QCOMPARE(median, base + 60 * day);
    const QList<int> appeared = replay.seek(7000, &flash);
    QCOMPARE(replay.now(), double(median));
    int atOrBefore = 0;
    for (int i = 0; i < tree.size(); ++i) {
        QCOMPARE(replay.shown(i), born.at(i) <= median);
        atOrBefore += born.at(i) <= median ? 1 : 0;
    }
    QCOMPARE(atOrBefore, 6);
    QCOMPARE(replay.shownCount(), 6);
    QCOMPARE(appeared.size(), 3); // a/2.txt, b, b/3.txt
    for (int i : appeared)
        QCOMPARE(flash.at(i), 1.0);
    QCOMPARE(flash.at(0), 0.0);
    QCOMPARE(replay.caption(), u"2020-03"_s);

    // Stepping on in frames to the end: everything shown, in April 2020 (base + 120 days).
    int frames = 0;
    while (!replay.finished() && frames < 2000) {
        replay.step(16, &flash);
        ++frames;
    }
    QVERIFY(replay.finished());
    QVERIFY2(frames >= 437 && frames <= 438, qPrintable(QString::number(frames)));
    QCOMPARE(replay.shownCount(), 9);
    QCOMPARE(replay.caption(), u"2020-04"_s);
    replay.stop();
    QVERIFY(replay.caption().isEmpty());
    QVERIFY(replay.shown(8));

    // Outside a repository: each file's older of birth and modified time, a folder its oldest.
    const QString plain = scratch.filePath(u"plain"_s);
    QVERIFY(makeFile(plain + u"/x/old.txt"_s));
    QVERIFY(makeFile(plain + u"/x/older.txt"_s));
    const auto setModified = [](const QString &path, qint64 when) {
        QFile file(path);
        return file.open(QIODevice::ReadWrite)
                && file.setFileTime(QDateTime::fromSecsSinceEpoch(when, QTimeZone::UTC),
                                    QFileDevice::FileModificationTime);
    };
    const qint64 june = 1559390400; // 2019-06-01T12:00:00Z
    const qint64 may = 1556712000; // 2019-05-01T12:00:00Z
    QVERIFY(setModified(plain + u"/x/old.txt"_s, june));
    QVERIFY(setModified(plain + u"/x/older.txt"_s, may));
    const GraphTree loose = GraphTree::walk(plain, false);
    const QList<qint64> times = GraphHistory::bornTimes(loose);
    QVERIFY(!GraphHistory::lastUsedGit());
    QCOMPARE(times.at(loose.indexOf(plain + u"/x/old.txt"_s)), june);
    QCOMPARE(times.at(loose.indexOf(plain + u"/x/older.txt"_s)), may);
    QCOMPARE(times.at(loose.indexOf(plain + u"/x"_s)), may);
    QCOMPARE(times.at(0), may);
}

void GraphTests::graphTwinkleIsExact()
{
    // 0.7 + 0.3 sin(1000 * 0.0011 * 1.74 + 3.8 + 1) = 0.7 + 0.3 sin(6.714).
    const double t = GraphSky::twinkle(1000, 2, 1);
    QVERIFY2(near(t, 0.82528, 0.00001), qPrintable(describe(t)));
}

void GraphTests::graphLabelNotUnderTooltip()
{
    using namespace GraphLook;
    // A tree of 1,000 nodes: the folder, 100 folders and 899 files in them (9 in each, 8 in the
    // last), so that every folder is big enough to be labelled at zoom 3.
    QTemporaryDir scratch;
    QVERIFY(scratch.isValid());
    const QString root = scratch.filePath(u"thousand"_s);
    for (int folder = 0; folder < 100; ++folder) {
        const QString dir = root + u"/d%1"_s.arg(folder, 2, 10, QLatin1Char('0'));
        QVERIFY(QDir().mkpath(dir));
        for (int file = 0; file < (folder == 99 ? 8 : 9); ++file)
            QVERIFY(makeFile(dir + u"/f%1.txt"_s.arg(file)));
    }
    GraphBuilder builder;
    QVERIFY(build(builder, root, 30000) >= 0);
    QCOMPARE(builder.count(), 1000);

    const GraphTree &tree = builder.tree();
    QStringList names;
    for (int i = 0; i < builder.count(); ++i)
        names.append(tree.node(i).name);
    GraphFrame frame;
    frame.setGraph(builder.layoutPositions(), builder.sizes(), builder.groups(), names,
                   tree.edges());

    // A wide, low window, 1920 x 640, as the graph opens: turned 0.6 and tipped -0.25, zoomed to
    // 3, so the labels lie close enough that tooltips land on some of them.
    GraphFrame::View view;
    view.width = 1920;
    view.height = 640;
    view.rotY = 0.6;
    view.rotX = -0.25;
    view.zoom = 3;
    frame.prepare(view, nullptr, nullptr, nullptr, nullptr);
    // 28 of them: the others would overlap a label placed before.
    const QList<Label> all = frame.labels();
    QCOMPARE(all.size(), 28);
    QVERIFY(frame.tooltip().isEmpty());

    // Hovering each labelled node in turn: its tooltip is shown (the size the view gives it: the
    // text, 8 px either side, 4 px above and below), its own label is not, and no label's box
    // overlaps the tooltip's.
    int wouldHaveOverlapped = 0;
    for (const Label &hovered : all) {
        const QString text = builder.label(hovered.node);
        view.tooltipNode = hovered.node;
        view.tooltipWidth = monospaceWidth(text) + 16;
        view.tooltipHeight = 13 + 8;
        frame.prepare(view, nullptr, nullptr, nullptr, nullptr);
        const Box tip = frame.tooltip();
        QVERIFY2(!tip.isEmpty(), qPrintable(text));
        QCOMPARE(tip.left,
                 std::max(0.0,
                          std::min(view.width - view.tooltipWidth,
                                   frame.pointOf(hovered.node).x() + TooltipGap)));
        for (const Label &l : all) {
            if (l.node != hovered.node && labelBox(l, monospaceWidth(l.text)).overlaps(tip))
                ++wouldHaveOverlapped;
        }
        for (const Label &l : frame.labels()) {
            QVERIFY2(l.node != hovered.node,
                     qPrintable(u"%1 still labelled under its tooltip"_s.arg(text)));
            QVERIFY2(!labelBox(l, monospaceWidth(l.text)).overlaps(tip),
                     qPrintable(u"label %1 under the tooltip of %2"_s.arg(l.text, text)));
        }
    }
    // The check bites: placed without keeping clear, labels would have been under tooltips.
    QVERIFY2(wouldHaveOverlapped > 0, "no tooltip ever covered a label");
}

void GraphTests::graphTooltipGrowingOnlyHidesLabels()
{
    using namespace GraphLook;
    // At zoom 3 in a 1000 x 1000 view: node 0 (size 250) at (100, 100) and node 1 (size 200)
    // 20 px right of it, so its label would land on node 0's; then nodes 2.. down the view at
    // x 500, from y 30, each 20 px below the one before.
    QList<LabelCandidate> nodes{ { 100, 100, 1, 250, 4, u"first"_s, true },
                                 { 120, 100, 1, 200, 4, u"second"_s, true } };
    for (int k = 0; k < 40; ++k)
        nodes.append({ 500, 30.0 + 20 * k, 1, 180, 4, u"n%1"_s.arg(k), true });
    const GraphPalette palette;
    const auto drawn = [](const QList<Label> &labels) {
        QList<int> list;
        for (const Label &l : labels)
            list.append(l.node);
        return list;
    };

    // Without a tooltip: node 0's label, not node 1's, and 36 in all.
    const QList<int> plain = drawn(placeLabels(nodes, 3, 1000, 1000, palette));
    QVERIFY(plain.contains(0));
    QVERIFY(!plain.contains(1));
    QCOMPARE(plain.size(), LabelMost);

    // A tooltip (of a node far down the column) over node 0's label and over the column's label
    // at y 90 (node 5): both give way, and nothing comes in where they were (node 1 stays off,
    // and no 37th node is labelled).
    LabelsAvoid avoid;
    avoid.node = 41;
    avoid.box = { 90, 85, 520, 100 };
    const QList<Label> under = placeLabels(nodes, 3, 1000, 1000, palette, { }, avoid);
    QList<int> want = plain;
    want.removeAll(0);
    want.removeAll(5);
    QCOMPARE(drawn(under), want);
    for (const Label &l : under)
        QVERIFY(!labelBox(l, monospaceWidth(l.text)).overlaps(avoid.box));
}

QTEST_GUILESS_MAIN(GraphTests)
#include "graph_tests.moc"
