// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The graph view in the real window, drawn with real OpenGL: Mesa's software renderer through
// this test's own window system (glplatform.cpp), as a machine with no GPU has it. The keys move
// through the graph and Return opens a folder in the list; the view draws a starry, coloured
// frame with no warning and labels the node under the mouse; and where 3D cannot start, it says
// so while every other view goes on working. Its colours follow the theme, and a theme's
// graph_style = "grid" draws a floor grid instead of stars, live, and a look chosen in Faira
// (Preferences or View > Graph Look) restyles it whatever the theme. Then "Watch it grow"
// from the key and the button, and a frame of 2,600 nodes made in time, with the window
// never stalling.

#include "appearance.h"
#include "browser.h"
#include "graphcanvas.h"
#include "uiharness.h"

#include <QSettings>

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMutex>
#include <QProcess>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QTest>
#include <QTimeZone>
#include <QtMath>
#include <QtPlugin>

#include <algorithm>
#include <optional>
#include <cmath>

Q_IMPORT_PLUGIN(FairaTestGlPlugin)

using namespace Qt::StringLiterals;

namespace {

QMutex messagesLock;
QStringList warningsSeen;
QtMessageHandler defaultHandler = nullptr;

// Every warning while the tests run, from Qt or from the program, whatever its category.
void keepEveryWarning(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
        QMutexLocker locker(&messagesLock);
        warningsSeen.append(message);
    }
    if (defaultHandler)
        defaultHandler(type, context, message);
}

// The fixture: root/a/a1, root/a/a2, root/b/b1 (folders), root/f1.txt, root/f2.txt,
// root/a/a1/x.txt.
bool makeFixture(const UiHarness &ui)
{
    QDir root(ui.root());
    return root.mkpath(u"a/a1"_s) && root.mkpath(u"a/a2"_s) && root.mkpath(u"b/b1"_s)
            && ui.makeFile(u"f1.txt"_s) && ui.makeFile(u"f2.txt"_s) && ui.makeFile(u"a/a1/x.txt"_s);
}

QString selectedPath(const UiHarness &ui)
{
    Faira::GraphBuilder *graph = ui.browser().graph();
    return graph->pathOf(ui.browser().graphNode());
}

QString labelText(const UiHarness &ui)
{
    QQuickItem *label = ui.item(u"graphLabel"_s);
    return label && label->isVisible() ? label->property("text").toString() : QString();
}

int distinctColours(const QImage &image)
{
    QSet<QRgb> colours;
    for (int y = 0; y < image.height(); ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x)
            colours.insert(line[x]);
    }
    return int(colours.size());
}

// Runs git in folder as a fixed person, the commit dated `when` (seconds since 1970, UTC) when given.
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

GraphCanvas *canvasOf(const UiHarness &ui)
{
    return qobject_cast<GraphCanvas *>(ui.view(u"graphCanvas"_s));
}

QObject *themeOf(const UiHarness &ui)
{
    QQmlEngine *engine = qmlEngine(ui.window());
    return engine ? engine->singletonInstance<QObject *>("Faira", "Theme") : nullptr;
}

QString captionText(const UiHarness &ui)
{
    QQuickItem *caption = ui.item(u"graphGrowthCaption"_s);
    return caption && caption->isVisible() ? caption->property("text").toString() : QString();
}

// The graph's part of the window as drawn now.
QImage grabGraph(const UiHarness &ui)
{
    QQuickItem *graph = ui.view(u"graph"_s);
    if (!graph)
        return { };
    const QRectF area = graph->mapRectToScene(QRectF(0, 0, graph->width(), graph->height()));
    const QImage frame = ui.window()->grabWindow();
    const qreal ratio = frame.devicePixelRatio();
    return frame.copy(QRect(qRound(area.x() * ratio), qRound(area.y() * ratio),
                            qRound(area.width() * ratio), qRound(area.height() * ratio)));
}

// Runs the program's environment change for one test and undoes it after.
struct EnvironmentFor
{
    EnvironmentFor(const char *name, const QByteArray &value) : m_name(name)
    {
        qputenv(name, value);
    }
    ~EnvironmentFor() { qunsetenv(m_name); }
    const char *m_name;
};

} // namespace

class GraphUiTests : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void uiGraphNavigates();
    void graphRendersSomething();
    void graphSaysWhenItCannotDraw();
    void graphGrowsOverTime();
    void graphDrawsFast_data();
    void graphDrawsFast();
    void graphStaysInsideItsPane();
    void labelsClearTheirNode();
    void graphGridStyle();
    void graphLookChosen();
    void graphPulseStyles();
};

void GraphUiTests::init()
{
    QMutexLocker locker(&messagesLock);
    warningsSeen.clear();
}

void GraphUiTests::uiGraphNavigates()
{
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    const QString root = ui.root();
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));

    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QCOMPARE(ui.browser().viewName(), u"graph"_s);
    QTRY_COMPARE(ui.browser().graph()->count(), 9);
    QTRY_COMPARE(selectedPath(ui), root);

    ui.press(Qt::Key_Down);
    QCOMPARE(selectedPath(ui), root + u"/a"_s);
    QTRY_COMPARE(labelText(ui), u"a · 1 file"_s);
    ui.press(Qt::Key_Right);
    QCOMPARE(selectedPath(ui), root + u"/b"_s);
    ui.press(Qt::Key_Up);
    QCOMPARE(selectedPath(ui), root);

    // Return on folder a: a in the list view.
    ui.press(Qt::Key_Down);
    QCOMPARE(selectedPath(ui), root + u"/a"_s);
    ui.press(Qt::Key_Return);
    QTRY_VERIFY(ui.view(u"list"_s));
    QVERIFY(!ui.view(u"graph"_s));
    QCOMPARE(ui.browser().folder(), root + u"/a"_s);
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"list"_s)), (QStringList{ u"a1"_s, u"a2"_s }));

    // Ctrl+2 from the graph, and Escape, go back to the list.
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE(ui.browser().graph()->count(), 4); // a, a1, a2, x.txt
    ui.press(Qt::Key_2, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"list"_s));
    QVERIFY(!ui.view(u"graph"_s));
    QCOMPARE(ui.browser().viewName(), u"list"_s);
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(ui.view(u"list"_s));
    QCOMPARE(ui.browser().folder(), root + u"/a"_s);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

void GraphUiTests::graphRendersSomething()
{
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    const QString root = ui.root();
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    // Drawn through OpenGL (llvmpipe here), not in software.
    QCOMPARE(ui.window()->rendererInterface()->graphicsApi(), QSGRendererInterface::OpenGL);

    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE(ui.browser().graph()->count(), 9);
    QTRY_VERIFY(ui.view(u"graphCanvas"_s));
    QVERIFY(!ui.view(u"graphNo3D"_s));

    // The canvas draws in the theme's graph colours, as does the view behind it.
    GraphCanvas *canvas = canvasOf(ui);
    QVERIFY(canvas);
    QObject *theme = themeOf(ui);
    QVERIFY(theme);
    const auto themed = [theme](const char *role) { return theme->property(role).value<QColor>(); };
    QVERIFY(themed("graphBackground").isValid());
    QCOMPARE(ui.view(u"graph"_s)->property("color").value<QColor>(), themed("graphBackground"));
    QCOMPARE(canvas->background(), themed("graphBackground"));
    QCOMPARE(canvas->rampStart(), themed("graphRampStart"));
    QCOMPARE(canvas->rampMiddle(), themed("graphRampMiddle"));
    QCOMPARE(canvas->rampEnd(), themed("graphRampEnd"));
    QCOMPARE(canvas->edge(), themed("graphEdge"));
    QCOMPARE(canvas->pulse(), themed("graphPulse"));
    QCOMPARE(canvas->star(), themed("graphStar"));
    QCOMPARE(canvas->labelColor(), themed("graphLabel"));
    QCOMPARE(canvas->labelDimColor(), themed("graphLabelDim"));
    QCOMPARE(canvas->selection(), themed("graphSelection"));
    QCOMPARE(canvas->edgeAlpha(), theme->property("graphEdgeAlpha").toDouble());
    QCOMPARE(canvas->glowAlpha(), theme->property("graphGlowAlpha").toDouble());
    QCOMPARE(canvas->labelPixelSize(), theme->property("fontSmall").toInt());
    // The theme's graph roles are the graph library's palette for the theme, as Appearance gives
    // it: the window draws what --print-theme reports.
    QQmlEngine *engine = qmlEngine(ui.window());
    QVERIFY(engine);
    auto *appearance = engine->singletonInstance<Appearance *>("Faira", "Appearance");
    QVERIFY(appearance);
    QCOMPARE(canvas->palette(), appearance->graphPalette());
    QCOMPARE(canvas->frame().palette(), canvas->palette());
    QCOMPARE(canvas->palette().rampStart.r, themed("graphRampStart").red());
    // A colour handed in is drawn in at once.
    const int before = canvas->revision();
    const QColor old = canvas->pulse();
    canvas->setPulse(old == QColor(Qt::transparent) ? themed("graphEdge")
                                                    : QColor(Qt::transparent));
    QVERIFY(canvas->revision() > before);
    QCOMPARE(canvas->frame().palette().pulse, canvas->palette().pulse);
    canvas->setPulse(old);
    QTest::qWait(400); // a few frames

    QQuickItem *graph = ui.view(u"graph"_s);
    const QRectF area = graph->mapRectToScene(QRectF(0, 0, graph->width(), graph->height()));
    const QImage frame = ui.window()->grabWindow();
    QVERIFY(!frame.isNull());
    const qreal ratio = frame.devicePixelRatio();
    const QRect inGraph(qRound(area.x() * ratio), qRound(area.y() * ratio),
                        qRound(area.width() * ratio), qRound(area.height() * ratio));
    // A picture of it, for people to look at, when FAIRA_SHOTS names a folder.
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty())
        frame.save(QDir(shots).filePath(u"graph.png"_s));
    const int colours = distinctColours(frame.copy(inGraph));
    QVERIFY2(colours >= 8, qPrintable(QString::number(colours)));

    // Hovering node a shows its label.
    QQuickItem *scene = ui.view(u"graphScene"_s);
    QVERIFY(scene);
    const int a = ui.browser().graph()->indexOf(root + u"/a"_s);
    QVERIFY(a > 0);
    QVariant point;
    QVERIFY(QMetaObject::invokeMethod(scene, "screenPointOf", Q_RETURN_ARG(QVariant, point),
                                      Q_ARG(QVariant, a)));
    const QPointF at = scene->mapToScene(point.toPointF());
    QVERIFY2(area.contains(at), qPrintable(u"%1,%2"_s.arg(at.x()).arg(at.y())));
    QTest::mouseMove(ui.window(), at.toPoint());
    QTRY_COMPARE(ui.browser().graphHover(), a);
    QTRY_COMPARE(labelText(ui), u"a · 1 file"_s);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
    QMutexLocker locker(&messagesLock);
    QVERIFY2(warningsSeen.isEmpty(), qPrintable(warningsSeen.join(u'\n')));
}

void GraphUiTests::graphSaysWhenItCannotDraw()
{
    const EnvironmentFor no3D("FAIRA_NO_3D", "1");
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    QVERIFY(ui.start({ ui.root() }));
    QTRY_VERIFY(ui.view(u"list"_s));

    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QQuickItem *message = ui.view(u"graphNo3D"_s);
    QVERIFY(message);
    QCOMPARE(message->property("text").toString(), u"The graph needs 3D graphics."_s);
    QVERIFY(!ui.item(u"graphCanvas"_s));

    // Every other view still works.
    const QStringList names{ u"a"_s, u"b"_s, u"f1.txt"_s, u"f2.txt"_s };
    ui.press(Qt::Key_1, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"grid"_s));
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"grid"_s)), names);
    ui.press(Qt::Key_3, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"columns"_s));
    ui.press(Qt::Key_2, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"list"_s));
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"list"_s)), names);
    QVERIFY(!ui.view(u"graph"_s));

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

void GraphUiTests::graphGrowsOverTime()
{
    // A repository with one file added every 30 days from 2020-01-01 12:00 UTC: a/1.txt, a/2.txt,
    // b/3.txt, b/4.txt, c/5.txt; nine nodes with the folders and the root.
    UiHarness ui;
    const QString root = ui.root();
    QVERIFY(git(root, { u"init"_s, u"-q"_s }));
    const qint64 base = 1577880000; // 2020-01-01T12:00:00Z
    const qint64 day = 86400;
    const QStringList files{ u"a/1.txt"_s, u"a/2.txt"_s, u"b/3.txt"_s, u"b/4.txt"_s, u"c/5.txt"_s };
    for (int k = 0; k < files.size(); ++k) {
        QVERIFY(ui.makeFile(files[k]));
        QVERIFY(git(root, { u"add"_s, files[k] }));
        QVERIFY(git(root, { u"commit"_s, u"-q"_s, u"-m"_s, u"add %1"_s.arg(files[k]) },
                    base + k * 30 * day));
    }
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE(ui.browser().graph()->count(), 9);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    QTRY_COMPARE(canvas->frame().drawnNodes(), 9);
    QVERIFY(!canvas->growing());
    QCOMPARE(captionText(ui), QString());

    // G starts it: the first month, and only what was there then (the root, a, a/1.txt).
    ui.press(Qt::Key_G);
    QVERIFY(canvas->growing());
    QCOMPARE(captionText(ui), u"2020-01"_s);
    QCOMPARE(canvas->shownCount(), 3);
    QCOMPARE(canvas->frame().drawnNodes(), 3);
    QCOMPARE(canvas->frame().drawnEdges(), 2);

    // Halfway (7 s of 14): exactly the nodes at or before the median time, 2020-03-01 12:00.
    QVERIFY(QMetaObject::invokeMethod(canvas, "seekGrowth", Q_ARG(double, 7000)));
    QCOMPARE(canvas->shownCount(), 6);
    QCOMPARE(canvas->frame().drawnNodes(), 6);
    QCOMPARE(captionText(ui), u"2020-03"_s);
    Faira::GraphBuilder *graph = ui.browser().graph();
    const qint64 median = base + 60 * day;
    const QStringList there{
        root,           root + u"/a"_s,      root + u"/a/1.txt"_s, root + u"/a/2.txt"_s,
        root + u"/b"_s, root + u"/b/3.txt"_s
    };
    for (int i = 0; i < graph->count(); ++i) {
        QCOMPARE(graph->bornTimes().at(i) <= median, there.contains(graph->pathOf(i)));
        QVERIFY2(canvas->frame().drawn(i) == there.contains(graph->pathOf(i)),
                 qPrintable(graph->pathOf(i)));
    }

    // The button starts it over.
    QQuickItem *button = ui.view(u"graphGrow"_s);
    QVERIFY(button);
    const QPointF middle = button->mapToScene(QPointF(button->width() / 2, button->height() / 2));
    QTest::mouseClick(ui.window(), Qt::LeftButton, Qt::NoModifier, middle.toPoint());
    QTRY_COMPARE(canvas->shownCount(), 3);
    QCOMPARE(captionText(ui), u"2020-01"_s);

    // At the end everything is there, in April 2020; a moment later the graph is whole again.
    QVERIFY(QMetaObject::invokeMethod(canvas, "seekGrowth", Q_ARG(double, 14000)));
    QCOMPARE(canvas->shownCount(), 9);
    QCOMPARE(captionText(ui), u"2020-04"_s);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->growing(), 5000);
    QCOMPARE(captionText(ui), QString());
    QCOMPARE(canvas->frame().drawnNodes(), 9);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
    QMutexLocker locker(&messagesLock);
    QVERIFY2(warningsSeen.isEmpty(), qPrintable(warningsSeen.join(u'\n')));
}

void GraphUiTests::graphDrawsFast_data()
{
    QTest::addColumn<QByteArray>("pulses");
    QTest::addColumn<QByteArray>("edges");
    QTest::newRow("dots") << QByteArray("dots") << QByteArray("straight");
    QTest::newRow("trails") << QByteArray("trails") << QByteArray("straight");
    QTest::newRow("circuit-trails") << QByteArray("trails") << QByteArray("circuit");
}

void GraphUiTests::graphDrawsFast()
{
    // 2,600 nodes: the folder, 100 folders below it and 2,499 files in them (2,599 edges), with
    // the pulses as dots and as trails (a look of one line, chosen).
    QFETCH(QByteArray, pulses);
    QFETCH(QByteArray, edges);
    UiHarness ui;
    const QString root = ui.root();
    const QString config = ui.scratch() + u"/config/faira"_s;
    QVERIFY(QDir().mkpath(config + u"/graph-looks"_s));
    {
        QFile look(config + u"/graph-looks/pulses.toml"_s);
        QVERIFY(look.open(QIODevice::WriteOnly));
        look.write("graph_pulses = \"" + pulses + "\"\ngraph_edges = \"" + edges + "\"\n");
        QFile conf(config + u"/faira.conf"_s);
        QVERIFY(conf.open(QIODevice::WriteOnly));
        conf.write("[graph]\nlook=pulses\n");
    }
    int made = 0;
    for (int folder = 0; folder < 100; ++folder) {
        const QString dir = u"d%1"_s.arg(folder, 3, 10, QLatin1Char('0'));
        QVERIFY(QDir(root).mkpath(dir));
        for (int file = 0; file < 25 && made < 2499; ++file, ++made)
            QVERIFY(ui.makeFile(dir + u"/f%1.txt"_s.arg(file)));
    }
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE_WITH_TIMEOUT(ui.browser().graph()->count(), 2600, 60000);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    // Zoomed in, so the labels are made too: five notches of the wheel.
    for (int notch = 0; notch < 5; ++notch) {
        const QPointF middle =
                canvas->mapToScene(QPointF(canvas->width() / 2, canvas->height() / 2));
        QWheelEvent wheel(middle, ui.window()->mapToGlobal(middle), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(ui.window(), &wheel);
    }
    QTRY_VERIFY(canvas->zoom() > 2.3);
    QCOMPARE(canvas->graphPulses(), QString::fromLatin1(pulses));
    QCOMPARE(canvas->graphEdges(), QString::fromLatin1(edges));
    QTRY_COMPARE(canvas->frame().drawnPulses(), 90);

    QElapsedTimer clock;
    clock.start();
    QMutex swapsLock;
    QList<qint64> swaps;
    const auto swapped = connect(
            ui.window(), &QQuickWindow::frameSwapped, ui.window(),
            [&] {
                QMutexLocker locker(&swapsLock);
                swaps.append(clock.nsecsElapsed());
            },
            Qt::DirectConnection);
    canvas->clearPrepareTimes();
    QTRY_VERIFY_WITH_TIMEOUT(canvas->prepareTimes().size() >= 120, 60000);
    disconnect(swapped);

    // Everything was in the frames: all nodes and edges, 90 pulses, the sky and the labels.
    QCOMPARE(canvas->frame().drawnNodes(), 2600);
    QCOMPARE(canvas->frame().drawnEdges(), 2599);
    QCOMPARE(canvas->frame().drawnPulses(), 90);
    QVERIFY(canvas->frame().drawnStars() > 100);
    QVERIFY(!canvas->frame().labels().isEmpty());

    QList<double> times = canvas->prepareTimes().mid(0, 120);
    std::sort(times.begin(), times.end());
    const double median = (times.at(59) + times.at(60)) / 2;
    QVERIFY2(median < 8.0, qPrintable(u"median %1 ms"_s.arg(median)));

    // The window kept drawing: 95 % of the gaps between frames are under 50 ms (the first few left
    // out, while the drawing starts). A slow graph makes every frame slow and so this percentile;
    // the few frames a busy machine's scheduler holds back (a single gap of 100 ms when other
    // programs compete for the processors) do not.
    QMutexLocker locker(&swapsLock);
    QVERIFY2(swaps.size() >= 60, qPrintable(QString::number(swaps.size())));
    QList<double> gaps;
    for (qsizetype k = 5; k < swaps.size(); ++k)
        gaps.append(double(swaps.at(k) - swaps.at(k - 1)) / 1e6);
    std::sort(gaps.begin(), gaps.end());
    const double typical = gaps.at(gaps.size() / 2);
    const double p95 = gaps.at(qsizetype(std::ceil(gaps.size() * 0.95)) - 1);
    const double longest = gaps.last();
    qInfo().noquote() << u"frame made in %1 ms (median of 120); gaps between frames: median %2 ms, "
                         u"95th percentile %3 ms, longest %4 ms"_s.arg(median)
                                 .arg(typical)
                                 .arg(p95)
                                 .arg(longest);
    QVERIFY2(
            p95 < 50.0,
            qPrintable(u"95 % of frames came within %1 ms (longest %2 ms, made in %3 ms)"_s.arg(p95)
                               .arg(longest)
                               .arg(median)));
    locker.unlock();

    // Pictures for people to look at, when FAIRA_SHOTS names a folder: a tree of 1,000 nodes
    // made over two years, whole and halfway through "Watch it grow".
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty()) {
        const QString thousand = ui.scratch() + u"/thousand"_s;
        const qint64 start = 1609502400; // 2021-01-01T12:00:00Z
        int k = 0;
        for (int folder = 0; folder < 40 && k < 959; ++folder) {
            const QString dir = thousand + u"/%1%2"_s.arg(QChar(u'a' + folder % 26)).arg(folder);
            QVERIFY(QDir().mkpath(dir));
            for (int file = 0; (file < 4 + (folder * 7) % 41 || folder == 39) && k < 959;
                 ++file, ++k) {
                QFile f(dir + u"/f%1.txt"_s.arg(file));
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.setFileTime(
                        QDateTime::fromSecsSinceEpoch(start + qint64(k) * 66000, QTimeZone::UTC),
                        QFileDevice::FileModificationTime);
            }
        }
        ui.press(Qt::Key_Escape);
        QTRY_VERIFY(ui.view(u"list"_s));
        ui.browser().open(thousand);
        QTRY_COMPARE(ui.browser().folder(), thousand);
        ui.press(Qt::Key_4, Qt::ControlModifier);
        QTRY_VERIFY(ui.view(u"graph"_s));
        QTRY_COMPARE_WITH_TIMEOUT(ui.browser().graph()->count(), 1000, 60000);
        QTRY_VERIFY(canvasOf(ui));
        canvas = canvasOf(ui);
        QTest::qWait(1500);
        QVERIFY(grabGraph(ui).save(QDir(shots).filePath(u"graph-1000.png"_s)));
        canvas->watchItGrow();
        canvas->seekGrowth(7000);
        QTest::qWait(200);
        QVERIFY(grabGraph(ui).save(QDir(shots).filePath(u"graph-grow.png"_s)));
        canvas->motion().zoomBy(2.2);
        canvas->stopGrowth();
        QTest::qWait(1500);
        QVERIFY(grabGraph(ui).save(QDir(shots).filePath(u"graph-labels.png"_s)));
    }

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

// Marc 2026-11-14: "The 3D graph view in Faira goes outside of its window". Zoomed in, the graph's nodes, glows and
// labels land far past its pane; none of it may be drawn over the sidebar, the header or anything else. The window
// outside the graph's pane is grabbed at zoom 1 and again at the largest zoom: not one pixel there may change.
void GraphUiTests::labelsClearTheirNode()
{
    // A large folder (120 files) and eight small ones (6 files each, so none of them is the one
    // node at the galaxy's rim): zoomed in, the large one and a small one are labelled, and each
    // label starts LabelGap right of its node's drawn edge, so the node never covers it.
    UiHarness ui;
    const QString root = ui.root();
    for (int file = 0; file < 120; ++file)
        QVERIFY(ui.makeFile(u"large/f%1.txt"_s.arg(file)));
    for (int folder = 0; folder < 8; ++folder) {
        for (int file = 0; file < 6; ++file)
            QVERIFY(ui.makeFile(u"small%1/f%2.txt"_s.arg(folder).arg(file)));
    }
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE(ui.browser().graph()->count(), 1 + 1 + 120 + 8 + 48);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    // Six notches of the wheel: zoom about 2.9, where folders of 80 and more are labelled.
    for (int notch = 0; notch < 6; ++notch) {
        const QPointF middle =
                canvas->mapToScene(QPointF(canvas->width() / 2, canvas->height() / 2));
        QWheelEvent wheel(middle, ui.window()->mapToGlobal(middle), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(ui.window(), &wheel);
    }
    QTRY_VERIFY(canvas->zoom() > 2.7);

    // The graph turns slowly, so wait for a frame with both in front and labelled.
    const auto labelled = [canvas](bool large) -> std::optional<Faira::GraphLook::Label> {
        for (const Faira::GraphLook::Label &label : canvas->frame().labels()) {
            if (large ? label.text == u"large" : label.text.startsWith(u"small"))
                return label;
        }
        return std::nullopt;
    };
    QTRY_VERIFY_WITH_TIMEOUT(labelled(true) && labelled(false), 30000);
    const Faira::GraphFrame &frame = canvas->frame();
    const Faira::GraphLook::Label large = *labelled(true);
    const Faira::GraphLook::Label small = *labelled(false);
    // Large and small by the files below them (sizes 1..255); how large each is drawn also
    // depends on how near it is.
    const QList<int> sizes = ui.browser().graph()->sizes();
    QVERIFY2(sizes.at(large.node) > sizes.at(small.node) + 100,
             qPrintable(u"sizes %1 and %2"_s.arg(sizes.at(large.node)).arg(sizes.at(small.node))));
    for (const Faira::GraphLook::Label &label : { large, small }) {
        const QPointF centre = frame.pointOf(label.node);
        const double edge = centre.x() + frame.radiusOf(label.node);
        QVERIFY2(qAbs(label.x - (edge + Faira::GraphLook::LabelGap)) < 1e-9,
                 qPrintable(u"%1 starts at %2, its node's edge is at %3"_s.arg(label.text)
                                    .arg(label.x)
                                    .arg(edge)));
        // No part of the node's disc reaches the label's box.
        const Faira::GraphLook::Box box = Faira::GraphLook::labelBox(label, 1);
        QVERIFY(box.left - edge >= Faira::GraphLook::LabelGap - 1e-9);
    }
    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

void GraphUiTests::graphStaysInsideItsPane()
{
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    const QString root = ui.root();
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_COMPARE(ui.browser().graph()->count(), 9);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    QTest::qWait(400);

    QQuickItem *graph = ui.view(u"graph"_s);
    const QRectF area = graph->mapRectToScene(QRectF(0, 0, graph->width(), graph->height()));
    QQuickItem *sidebar = ui.item(u"sidebar"_s);
    QVERIFY2(sidebar && sidebar->isVisible() && sidebar->width() > 50,
             "the sidebar must show beside the graph");

    const auto outside = [&](const QImage &frame) {
        QImage copy = frame.convertToFormat(QImage::Format_ARGB32);
        const qreal ratio = frame.devicePixelRatio();
        const QRect in(qFloor(area.x() * ratio), qFloor(area.y() * ratio),
                       qCeil(area.width() * ratio), qCeil(area.height() * ratio));
        for (int y = std::max(0, in.top()); y <= in.bottom() && y < copy.height(); ++y)
            for (int x = std::max(0, in.left()); x <= in.right() && x < copy.width(); ++x)
                copy.setPixel(x, y, 0);
        return copy;
    };
    const QImage before = outside(ui.window()->grabWindow());

    for (int notch = 0; notch < 14; ++notch) {
        const QPointF middle =
                canvas->mapToScene(QPointF(canvas->width() / 2, canvas->height() / 2));
        QWheelEvent wheel(middle, ui.window()->mapToGlobal(middle), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(ui.window(), &wheel);
    }
    QTRY_VERIFY(canvas->zoom() > 6.9);
    QTest::qWait(400);
    // Nodes now lie far outside the pane: without that, the check would prove nothing.
    QQuickItem *scene = ui.view(u"graphScene"_s);
    QVERIFY(scene);
    int nodesOutside = 0;
    for (int node = 0; node < ui.browser().graph()->count(); ++node) {
        QVariant point;
        QVERIFY(QMetaObject::invokeMethod(scene, "screenPointOf", Q_RETURN_ARG(QVariant, point),
                                          Q_ARG(QVariant, node)));
        nodesOutside += !area.contains(scene->mapToScene(point.toPointF()));
    }
    QVERIFY2(nodesOutside > 0, "no node lies outside the pane at this zoom");

    const QImage frame = ui.window()->grabWindow();
    const QImage after = outside(frame);
    QCOMPARE(after.size(), before.size());
    int changed = 0;
    for (int y = 0; y < after.height(); ++y)
        for (int x = 0; x < after.width(); ++x)
            changed += after.pixel(x, y) != before.pixel(x, y);
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); changed && !shots.isEmpty())
        frame.save(QDir(shots).filePath(u"graph-spill.png"_s));
    QCOMPARE(changed, 0);
    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

void GraphUiTests::graphGridStyle()
{
    // The person's own colors.toml asks for the grid style, with an edge colour of its own.
    UiHarness ui;
    const QString root = ui.root();
    const char *folders[] = { "src", "docs", "tests", "assets", "tools", "share" };
    for (const char *folder : folders) {
        for (int sub = 0; sub < 3; ++sub) {
            for (int file = 0; file < 5 + 3 * sub; ++file)
                QVERIFY(ui.makeFile(
                        u"%1/part%2/f%3.txt"_s.arg(QLatin1String(folder)).arg(sub).arg(file)));
        }
    }
    const QString themeFile = ui.scratch() + u"/config/faira/colors.toml"_s;
    QVERIFY(QDir().mkpath(QFileInfo(themeFile).absolutePath()));
    const auto writeTheme = [&themeFile](const QByteArray &extra) {
        QFile file(themeFile);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        const QByteArray colours = "background = \"#0b0e14\"\nforeground = \"#bfbdb6\"\n"
                                   "bright_foreground = \"#e6e1cf\"\naccent = \"#e6b450\"\n"
                                   "cyan = \"#39bae6\"\nmagenta = \"#d2a6ff\"\n"
                                   "yellow = \"#ffb454\"\n";
        return file.write(colours + extra) > 0;
    };
    QVERIFY(writeTheme("graph_style = \"grid\"\ngraph_edge = \"#00e5ff\"\n"));
    QVERIFY(ui.start({ root }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"graph"_s));
    QTRY_VERIFY(ui.browser().graph()->count() > 100);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    QObject *theme = themeOf(ui);
    QVERIFY(theme);

    // The theme says grid, the canvas draws grid: a floor and no stars, edges at the grid's alpha
    // in the theme's edge colour.
    QCOMPARE(theme->property("graphStyle").toString(), u"grid"_s);
    QCOMPARE(canvas->graphStyle(), u"grid"_s);
    QCOMPARE(canvas->edge(), QColor(u"#00e5ff"_s));
    // graph_edge given: the edges to the top-level folders are drawn in it.
    QCOMPARE(canvas->trunkInEdge(), true);
    QCOMPARE(canvas->floor(), theme->property("graphFloor").value<QColor>());
    QCOMPARE(theme->property("graphTrunkInEdge").toBool(), true);
    QCOMPARE(canvas->edgeAlpha(), Faira::GraphLook::GridEdgeAlpha);
    QQmlEngine *engine = qmlEngine(ui.window());
    QVERIFY(engine);
    auto *appearance = engine->singletonInstance<Appearance *>("Faira", "Appearance");
    QVERIFY(appearance);
    QCOMPARE(canvas->palette(), appearance->graphPalette());
    QTRY_VERIFY(canvas->frame().drawnGridLines() > 0);
    QCOMPARE(canvas->frame().drawnStars(), 0);
    QTest::qWait(400); // a few frames

    const QImage frame = grabGraph(ui);
    QVERIFY(!frame.isNull());
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty())
        frame.save(QDir(shots).filePath(u"graph-grid.png"_s));
    const int colours = distinctColours(frame);
    QVERIFY2(colours >= 8, qPrintable(QString::number(colours)));

    // Zoomed in, the floor still fills the view under the tree.
    for (int notch = 0; notch < 4; ++notch) {
        const QPointF middle =
                canvas->mapToScene(QPointF(canvas->width() / 2, canvas->height() / 2));
        QWheelEvent wheel(middle, ui.window()->mapToGlobal(middle), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QGuiApplication::sendEvent(ui.window(), &wheel);
    }
    QTRY_VERIFY(canvas->zoom() > 1.8);
    QTest::qWait(600);
    QVERIFY(canvas->frame().drawnGridLines() > 20);
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty())
        grabGraph(ui).save(QDir(shots).filePath(u"graph-grid-zoom.png"_s));

    // Taking the key out brings the stars back, live.
    QVERIFY(writeTheme(QByteArray()));
    QTRY_COMPARE(canvas->graphStyle(), u"galaxy"_s);
    QTRY_VERIFY(canvas->frame().drawnStars() > 0);
    QCOMPARE(canvas->frame().drawnGridLines(), 0);
    QCOMPARE(canvas->trunkInEdge(), false);
    QCOMPARE(canvas->edgeAlpha(), Faira::GraphLook::EdgeAlphaDark);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
    QMutexLocker locker(&messagesLock);
    QVERIFY2(warningsSeen.isEmpty(), qPrintable(warningsSeen.join(u'\n')));
}

void GraphUiTests::graphPulseStyles()
{
    // The theme asks for trails: the canvas draws them; then off and dots, live.
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    const QString themeFile = ui.scratch() + u"/config/faira/colors.toml"_s;
    QVERIFY(QDir().mkpath(QFileInfo(themeFile).absolutePath()));
    const auto writeTheme = [&themeFile](const QByteArray &pulses) {
        QFile file(themeFile);
        return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
                && file.write("background = \"#0b0e14\"\nforeground = \"#bfbdb6\"\n"
                              "graph_pulses = \""
                              + pulses + "\"\n")
                > 0;
    };
    QVERIFY(writeTheme("trails"));
    QVERIFY(ui.start({ ui.root() }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    QTRY_COMPARE(canvas->graphPulses(), u"trails"_s);
    QCOMPARE(canvas->palette().pulses, Faira::GraphPulseStyle::Trails);
    QTRY_VERIFY(canvas->frame().drawnPulses() > 0);
    QTest::qWait(400);
    const QImage trails = grabGraph(ui);
    if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty())
        trails.save(QDir(shots).filePath(u"graph-trails.png"_s));

    // Off: the pulses are dropped and none start again however long the graph runs; the nodes
    // and edges are still drawn.
    QVERIFY(writeTheme("off"));
    QTRY_COMPARE(canvas->graphPulses(), u"off"_s);
    QCOMPARE(canvas->pulseCount(), 0);
    const int revision = canvas->revision();
    QTRY_VERIFY(canvas->revision() > revision + 10);
    QCOMPARE(canvas->pulseCount(), 0);
    QCOMPARE(canvas->frame().drawnPulses(), 0);
    QVERIFY(canvas->frame().drawnNodes() > 0);
    QVERIFY(canvas->frame().drawnEdges() > 0);

    // Circuit edges, then curved ones: still every edge drawn, the pulses with them.
    for (const QByteArray &shape : { QByteArray("circuit"), QByteArray("curved") }) {
        QFile file(themeFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("background = \"#0b0e14\"\nforeground = \"#bfbdb6\"\n"
                   "graph_pulses = \"trails\"\ngraph_edges = \""
                   + shape + "\"\n");
        file.close();
        QTRY_COMPARE(canvas->graphEdges(), QString::fromLatin1(shape));
        QTRY_VERIFY(canvas->frame().drawnPulses() > 0);
        QCOMPARE(canvas->frame().drawnEdges(), ui.browser().graph()->count() - 1);
        QTest::qWait(300);
        if (const QString shots = qEnvironmentVariable("FAIRA_SHOTS"); !shots.isEmpty())
            grabGraph(ui).save(
                    QDir(shots).filePath(u"graph-%1.png"_s.arg(QString::fromLatin1(shape))));
    }

    // Dots again: pulses start once more.
    QVERIFY(writeTheme("dots"));
    QTRY_COMPARE(canvas->graphPulses(), u"dots"_s);
    QTRY_VERIFY(canvas->pulseCount() > 0);
    QTRY_VERIFY(canvas->frame().drawnPulses() > 0);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
    QMutexLocker locker(&messagesLock);
    QVERIFY2(warningsSeen.isEmpty(), qPrintable(warningsSeen.join(u'\n')));
}

// The labels of the open menu's deepest level, and the one shown checked.
std::pair<QStringList, QString> menuLevel(const Actions &actions)
{
    const QVariantMap level = actions.levels().constLast().toMap();
    QStringList labels;
    QString checked;
    for (const QVariant &entry : level.value(u"items"_s).toList()) {
        const QVariantMap item = entry.toMap();
        labels.append(item.value(u"label"_s).toString());
        if (item.value(u"checked"_s).toBool())
            checked = item.value(u"label"_s).toString();
    }
    return { labels, checked };
}

// Opens View > Graph Look.
bool openLookMenu(Actions &actions)
{
    actions.closeMenu();
    const int view = int(actions.menuTitles().indexOf(u"View"_s));
    if (view < 0)
        return false;
    actions.openBarMenu(view);
    const int row = int(menuLevel(actions).first.indexOf(u"Graph Look"_s));
    if (row < 0)
        return false;
    actions.choose(0, row);
    return actions.levels().size() == 2;
}

// The labels Preferences offers for the graph look.
QStringList lookChoices(const Preferences &prefs)
{
    for (int row = 0; row < prefs.rowCount(); ++row) {
        const QModelIndex at = prefs.index(row);
        if (prefs.data(at, Preferences::IdRole).toString() == u"graphLook"_s)
            return prefs.data(at, Preferences::ChoicesRole).toStringList();
    }
    return { };
}

void GraphUiTests::graphLookChosen()
{
    // A desktop theme with no graph keys: the galaxy, until a look is chosen in Faira.
    UiHarness ui;
    QVERIFY(makeFixture(ui));
    QVERIFY(ui.start({ ui.root() }));
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QTRY_VERIFY(canvasOf(ui));
    GraphCanvas *canvas = canvasOf(ui);
    QCOMPARE(canvas->graphStyle(), u"galaxy"_s);
    const QColor themeBackground = canvas->background();
    Browser &browser = ui.browser();
    QCOMPARE(browser.graphLook(), u"theme"_s);
    QCOMPARE(lookChoices(*browser.prefs()),
             (QStringList{ u"Desktop theme"_s, u"Galaxy"_s, u"Neon Grid"_s }));

    // Chosen in Preferences: kept in faira.conf, and the graph is Neon Grid at once.
    browser.prefs()->setValue(u"graphLook"_s, u"neon-grid"_s);
    QCOMPARE(QSettings(ui.settingsFile(), QSettings::IniFormat).value(u"graph/look"_s).toString(),
             u"neon-grid"_s);
    QTRY_COMPARE(canvas->graphStyle(), u"grid"_s);
    QTRY_COMPARE(canvas->background(), QColor(u"#050a11"_s));
    QTRY_COMPARE(canvas->edge(), QColor(u"#13b5d6"_s));
    QTRY_VERIFY(canvas->frame().drawnGridLines() > 0);

    // A tab opened now has the same look, and so does its Preferences.
    ui.press(Qt::Key_T, Qt::ControlModifier);
    QTRY_VERIFY(&ui.browser() != &browser);
    QCOMPARE(ui.browser().graphLook(), u"neon-grid"_s);
    ui.press(Qt::Key_W, Qt::ControlModifier);
    QTRY_COMPARE(&ui.browser(), &browser);
    // The tab's view is made again as it comes back to the front.
    QTRY_VERIFY(canvasOf(ui));
    canvas = canvasOf(ui);
    QTRY_COMPARE(canvas->graphStyle(), u"grid"_s);

    // View > Graph Look offers the same looks, the one in use checked, and choosing works.
    Actions &actions = *browser.actions();
    QVERIFY(openLookMenu(actions));
    QCOMPARE(menuLevel(actions),
             std::make_pair(QStringList{ u"Desktop theme"_s, u"Galaxy"_s, u"Neon Grid"_s },
                            u"Neon Grid"_s));
    actions.choose(1, 1);
    QVERIFY(!actions.menuOpen());
    QTRY_COMPARE(canvas->graphStyle(), u"galaxy"_s);
    QTRY_COMPARE(canvas->background(), themeBackground);
    QTRY_COMPARE(browser.graphLook(), u"galaxy"_s);

    // A look file of one's own, added while running: offered at once, then chosen and edited.
    const QString looks = ui.scratch() + u"/config/faira/graph-looks"_s;
    QVERIFY(QDir().mkpath(looks));
    const auto writeLook = [&looks](const QByteArray &bytes) {
        QFile file(looks + u"/deep-sea.toml"_s);
        return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) > 0;
    };
    QVERIFY(writeLook("graph_style = \"grid\"\ngraph_background = \"#001020\"\n"));
    QTRY_COMPARE(lookChoices(*browser.prefs()),
                 (QStringList{ u"Desktop theme"_s, u"Galaxy"_s, u"Neon Grid"_s, u"Deep Sea"_s }));
    QVERIFY(openLookMenu(actions));
    QCOMPARE(menuLevel(actions).first.last(), u"Deep Sea"_s);
    actions.choose(1, 3);
    QTRY_COMPARE(canvas->background(), QColor(u"#001020"_s));
    QCOMPARE(canvas->graphStyle(), u"grid"_s);
    QVERIFY(writeLook("graph_style = \"grid\"\ngraph_background = \"#002040\"\n"));
    QTRY_COMPARE(canvas->background(), QColor(u"#002040"_s));

    // Removed: the desktop theme's look while it is missing, the choice kept for its return.
    QVERIFY(QFile::remove(looks + u"/deep-sea.toml"_s));
    QTRY_COMPARE(canvas->graphStyle(), u"galaxy"_s);
    QTRY_COMPARE(canvas->background(), themeBackground);
    QTRY_COMPARE(lookChoices(*browser.prefs()).size(), 3);
    QCOMPARE(browser.graphLook(), u"theme"_s);
    QCOMPARE(QSettings(ui.settingsFile(), QSettings::IniFormat).value(u"graph/look"_s).toString(),
             u"deep-sea"_s);
    QVERIFY(writeLook("graph_style = \"grid\"\n"));
    QTRY_COMPARE(canvas->graphStyle(), u"grid"_s);

    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
    QMutexLocker locker(&messagesLock);
    QVERIFY2(warningsSeen.isEmpty(), qPrintable(warningsSeen.join(u'\n')));
}

int main(int argc, char **argv)
{
    // Real OpenGL with no display: this test's own window system (see glplatform.cpp).
    qputenv("QT_QPA_PLATFORM", "fairatestgl");
    UiHarness::drawWithOpenGL();
    defaultHandler = qInstallMessageHandler(keepEveryWarning);
    QGuiApplication app(argc, argv);
    GraphUiTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "graphui_tests.moc"
