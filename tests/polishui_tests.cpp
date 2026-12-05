// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The drawing and the type of the window: chosen items drawn, the panels over the window never
// cut off, secondary text that reads in every theme, the grid's thumbnail sizes, the chrome's
// drawn icons and the one way dates are written; the calm chrome: six header controls, the view
// menu, tooltips, the list's columns, the status line, dialogs that name the action, toasts, one
// surface, one stripe and the hidden menu bar; and the rest: the stem chosen to rename, the
// progress strip after a second, one empty state, quiet menus, the trash as the plain list, tabs,
// Pinned once something is pinned and one thing at a time at the bottom of the files.

#include "browser.h"
#include "dates.h"
#include "filejob.h"
#include "fileops.h"
#include "foldermodel.h"
#include "preferences.h"
#include "tabs.h"
#include "uiharness.h"

#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QTest>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>

using namespace Qt::StringLiterals;

namespace {

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
            && file.write(bytes) == bytes.size();
}

bool writeImage(const QString &path, int width, int height)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(qRgb(40, 120, 200));
    return QDir().mkpath(QFileInfo(path).absolutePath()) && image.save(path, "png");
}

QObject *themeOf(const UiHarness &ui)
{
    QQmlEngine *engine = qmlEngine(ui.window());
    return engine ? engine->singletonInstance<QObject *>("Faira", "Theme") : nullptr;
}

QColor roleOf(const UiHarness &ui, const char *role)
{
    QObject *theme = themeOf(ui);
    return theme ? theme->property(role).value<QColor>() : QColor();
}

double luminance(const QColor &c)
{
    const auto linear = [](double v) {
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

bool near(const QColor &a, const QColor &b, int slack = 3)
{
    return std::abs(a.red() - b.red()) <= slack && std::abs(a.green() - b.green()) <= slack
            && std::abs(a.blue() - b.blue()) <= slack;
}

bool shown(const QQuickItem *item)
{
    for (const QQuickItem *at = item; at; at = at->parentItem()) {
        if (!at->isVisible() || at->opacity() <= 0)
            return false;
    }
    return true;
}

// Every item below `parent` (itself included) with this name that is shown.
QList<QQuickItem *> shownNamed(QQuickItem *parent, const QString &name)
{
    QList<QQuickItem *> found;
    if (!parent)
        return found;
    if (parent->objectName() == name && shown(parent))
        found.append(parent);
    const auto kids = parent->childItems();
    for (QQuickItem *kid : kids)
        found += shownNamed(kid, name);
    return found;
}

QQuickItem *firstShown(QQuickItem *parent, const QString &name)
{
    const QList<QQuickItem *> found = shownNamed(parent, name);
    return found.isEmpty() ? nullptr : found.first();
}

// A property of the first shown item of a name below `parent`, or -1 while there is none.
double firstValue(QQuickItem *parent, const QString &name, const char *property)
{
    QQuickItem *item = firstShown(parent, name);
    return item ? item->property(property).toDouble() : -1;
}

QRectF sceneRect(const QQuickItem *item)
{
    return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
}

QColor pixelAt(const UiHarness &ui, const QPointF &at)
{
    return QColor(ui.window()->grabWindow().pixel(at.toPoint()));
}

QPoint centreOf(const QQuickItem *item)
{
    return sceneRect(item).center().toPoint();
}

void clickOn(const UiHarness &ui, const QQuickItem *item)
{
    QTest::mouseClick(ui.window(), Qt::LeftButton, Qt::NoModifier, centreOf(item));
}

// True when `inner` lies inside `outer` on screen, within a pixel.
bool inside(const QQuickItem *inner, const QQuickItem *outer)
{
    return sceneRect(outer).adjusted(-1, -1, 1, 1).contains(sceneRect(inner));
}

// A folder of eight: two folders and six files.
void makeEight(const UiHarness &ui)
{
    for (const QString &name : { u"Backup"_s, u"photos.2024"_s })
        QDir().mkpath(ui.root() + u'/' + name);
    for (const QString &name : { u"a.txt"_s, u"archive.tar.gz"_s, u"b.txt"_s, u"notes.md"_s,
                                 u"photo.txt"_s, u"todo.txt"_s })
        QVERIFY(ui.makeFile(name, 10));
}

QList<QQuickItem *> rowsOf(QQuickItem *view)
{
    QList<QQuickItem *> rows;
    for (int row = 0;; ++row) {
        QQuickItem *delegate = UiHarness::delegateAt(view, row);
        if (!delegate)
            break;
        rows.append(delegate);
    }
    return rows;
}

QList<int> selectedRows(QQuickItem *view)
{
    QList<int> rows;
    const QList<QQuickItem *> all = rowsOf(view);
    for (qsizetype i = 0; i < all.size(); ++i) {
        if (all.at(i)->property("selected").toBool())
            rows.append(int(i));
    }
    return rows;
}

// A theme of Omarchy's, as the current one.
bool useTheme(const UiHarness &ui, const QByteArray &colours)
{
    return writeFile(ui.scratch() + u"/state/omarchy/current/theme/colors.toml"_s, colours);
}

// A theme like Everforest's: secondary colours that are faint on its surfaces.
const QByteArray faintTheme = R"(accent = "#7fbbb3"
background = "#2d353b"
foreground = "#d3c6aa"
selection = "#475258"
muted = "#5c6a72"
dark_background = "#232a2e"
darker_background = "#1e2326"
lighter_background = "#343f44"
dark_foreground = "#7a8478"
)";

} // namespace

class PolishUiTests : public QObject
{
    Q_OBJECT

private slots:
    void cleanup() { Faira::Dates::setNow({ }); }

    void selectionIsDrawn();
    void shiftSelectsRange();
    void overlaysAboveChrome();
    void overlaysScroll();
    void mutedTextContrast();
    void thumbnailSizes();
    void largeThumbnailsFromPreferences();
    void chromeIconsDrawn();
    void oneDateFormat();
    void deleteQuestionNamesAction();
    void clashShowsBothFiles();
    void toastUndoes();
    void headerButtons();
    void viewMenuHoldsViews();
    void toolTipsShow();
    void columnHeaderSorts();
    void statusLineCounts();
    void oneSurface();
    void stripeOnCursorOnly();
    void menuBarHidden();
    void renameSelectsStem();
    void progressStripVisible();
    void progressAfterOneSecond();
    void emptyStates();
    void menuNoHighlightUntilMoved();
    void trashLikeList();
    void newTabButton();
    void tabNamesDiffer();
    void pinnedHiddenUntilPinned();
    void bottomSlotOneAtATime();
};

void PolishUiTests::selectionIsDrawn()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QVERIFY(list);
    QTRY_COMPARE(rowsOf(list).size(), 8);

    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    QTRY_COMPARE(selectedRows(list), (QList<int>{ 0, 1, 2 }));

    // Each chosen row: the fill, in the selection colour; the cursor's row has the stripe on
    // its left.
    const QColor fill = roleOf(ui, "selectedRow");
    const QColor background = roleOf(ui, "background");
    const QColor accent = roleOf(ui, "accent");
    QVERIFY(near(
            fill,
            QColor::fromRgbF(background.redF() + (accent.redF() - background.redF()) * 0.22,
                             background.greenF() + (accent.greenF() - background.greenF()) * 0.22,
                             background.blueF() + (accent.blueF() - background.blueF()) * 0.22)));
    const QList<QQuickItem *> rows = rowsOf(list);
    for (int i = 0; i < 3; ++i) {
        QQuickItem *rowFill = firstShown(rows.at(i), u"rowFill"_s);
        QVERIFY2(rowFill, qPrintable(QString::number(i)));
        const QRectF r = sceneRect(rowFill);
        QTRY_VERIFY(near(pixelAt(ui, QPointF(r.right() - 6, r.center().y())), fill));
        QCOMPARE(firstShown(rows.at(i), u"rowStripe"_s) != nullptr, i == 2);
    }
    QQuickItem *stripe = firstShown(rows.at(2), u"rowStripe"_s);
    QCOMPARE(stripe->width(), 2.0);
    QVERIFY(contrast(pixelAt(ui, sceneRect(stripe).center()), fill) >= 3.0);
    QVERIFY(!firstShown(rows.at(3), u"rowFill"_s));
    // The cursor, on the last of them, has the ring; the others do not.
    QCOMPARE(shownNamed(list, u"cursorRing"_s).size(), 1);
    QVERIFY(firstShown(rows.at(2), u"cursorRing"_s));
    QQuickItem *count = firstShown(ui.window()->contentItem(), u"selectionCount"_s);
    QVERIFY(count);
    QCOMPARE(count->property("text").toString(), u"3 of 8 selected"_s);
    // The names on the fill read at 7 : 1.
    const QColor text = roleOf(ui, "selectedText");
    QVERIFY(contrast(text, fill) >= 7.0);

    // The grid: every tile chosen, each with the accent border.
    ui.press(Qt::Key_1, Qt::ControlModifier);
    QQuickItem *grid = ui.view(u"grid"_s);
    QTRY_VERIFY(grid);
    ui.press(Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(selectedRows(grid).size(), 8);
    const QList<QQuickItem *> fills = shownNamed(grid, u"tileFill"_s);
    QCOMPARE(fills.size(), 8);
    QCOMPARE(fills.first()->property("border").value<QObject *>()->property("width").toInt(), 1);
    QCOMPARE(
            fills.first()->property("border").value<QObject *>()->property("color").value<QColor>(),
            accent);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::shiftSelectsRange()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(rowsOf(list).size(), 8);

    // From the anchor, down three and back one.
    ui.press(Qt::Key_Down);
    for (int i = 0; i < 3; ++i)
        ui.press(Qt::Key_Down, Qt::ShiftModifier);
    ui.press(Qt::Key_Up, Qt::ShiftModifier);
    QTRY_COMPARE(selectedRows(list), (QList<int>{ 1, 2, 3 }));
    QCOMPARE(ui.browser().cursor(), 3);
    // Above the anchor, the range turns round it.
    for (int i = 0; i < 3; ++i)
        ui.press(Qt::Key_Up, Qt::ShiftModifier);
    QTRY_COMPARE(selectedRows(list), (QList<int>{ 0, 1 }));
    // A plain move chooses nothing again; End with Shift goes to the last row.
    ui.press(Qt::Key_Down);
    QTRY_VERIFY(selectedRows(list).isEmpty());
    ui.press(Qt::Key_End, Qt::ShiftModifier);
    QTRY_COMPARE(selectedRows(list), (QList<int>{ 1, 2, 3, 4, 5, 6, 7 }));

    // After Select All, a range starts again from the cursor (columns view).
    ui.press(Qt::Key_A, Qt::ControlModifier);
    ui.press(Qt::Key_3, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"columns"_s));
    ui.press(Qt::Key_Home);
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    QTRY_COMPARE(ui.browser().model()->selectedCount(), 2);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::overlaysAboveChrome()
{
    UiHarness ui;
    makeEight(ui);
    ui.showMenuBar();
    QVERIFY(ui.start({ ui.root() }));
    QQuickWindow *window = ui.window();
    window->resize(900, 600);
    QTRY_COMPARE(window->height(), 600);

    struct Overlay
    {
        Qt::Key key;
        QString outer;
        QString panel;
        QString title;
    };
    const QList<Overlay> overlays{
        { Qt::Key_Comma, u"preferences"_s, u"preferencesPanel"_s, u"preferencesTitle"_s },
        { Qt::Key_F1, u"shortcuts"_s, u"shortcutsPanel"_s, u"shortcutsTitle"_s },
        { Qt::Key_Space, u"preview"_s, u"previewPanel"_s, u"previewName"_s },
    };
    QQuickItem *header = ui.view(u"header"_s);
    QQuickItem *menuBar = ui.view(u"menuBar"_s);
    QVERIFY(header && menuBar);
    for (const Overlay &o : overlays) {
        ui.press(o.key, o.key == Qt::Key_Comma ? Qt::ControlModifier : Qt::NoModifier);
        QTRY_VERIFY2(ui.view(o.outer), qPrintable(o.outer));
        QQuickItem *outer = ui.view(o.outer);
        // Drawn over the menu bar and the header.
        QVERIFY(outer->z() > header->z() && outer->z() > menuBar->z());
        QQuickItem *panel = ui.view(o.panel);
        QQuickItem *title = ui.view(o.title);
        QVERIFY2(panel && title, qPrintable(o.panel));
        const QRectF p = sceneRect(panel);
        QVERIFY(p.top() >= 0 && p.bottom() <= 600 && p.left() >= 0 && p.right() <= 900);
        QVERIFY2(p.height() <= 600 - 48, qPrintable(QString::number(p.height())));
        QVERIFY(std::abs(p.top() - (600 - p.bottom())) <= 1);
        QVERIFY(sceneRect(title).top() >= 24);
        ui.press(Qt::Key_Escape);
        QTRY_VERIFY(!ui.view(o.outer));
    }
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::overlaysScroll()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    ui.window()->resize(640, 480);
    QTRY_COMPARE(ui.window()->height(), 480);

    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferencesPanel"_s));
    QTRY_VERIFY(ui.view(u"preferencesScrollBar"_s));
    QCOMPARE(ui.view(u"preferencesScrollBar"_s)->width(), 4.0);
    QVERIFY(sceneRect(ui.view(u"preferencesPanel"_s)).height() <= 480 - 48);
    ui.press(Qt::Key_Escape);

    ui.press(Qt::Key_F1);
    QTRY_VERIFY(ui.view(u"shortcutsPanel"_s));
    QTRY_VERIFY(ui.view(u"shortcutsScrollBar"_s));
    QCOMPARE(ui.view(u"shortcutsScrollBar"_s)->width(), 4.0);
    ui.press(Qt::Key_Escape);

    // Tall enough for everything: no scroll bar.
    ui.window()->resize(1200, 1400);
    QTRY_COMPARE(ui.window()->height(), 1400);
    ui.press(Qt::Key_F1);
    QTRY_VERIFY(ui.view(u"shortcutsPanel"_s));
    QVERIFY(!ui.view(u"shortcutsScrollBar"_s));
    ui.press(Qt::Key_Escape);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::mutedTextContrast()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(useTheme(ui, faintTheme));
    QVERIFY(ui.start({ ui.root() }));

    // The theme's own secondary colour reads at under 4.5 : 1 here; the window's does not.
    const QColor muted = roleOf(ui, "textMuted");
    const QColor faint = roleOf(ui, "textFaint");
    QVERIFY(contrast(QColor(u"#7a8478"_s), QColor(u"#343f44"_s)) < 4.5);
    QVERIFY(contrast(muted, roleOf(ui, "darkBackground")) >= 4.5);
    QVERIFY(contrast(muted, roleOf(ui, "background")) >= 4.5);
    QVERIFY(contrast(muted, roleOf(ui, "selection")) >= 4.5);
    QVERIFY(contrast(muted, roleOf(ui, "lighterBackground")) >= 4.5);
    // The least share of the way from the background to the text that does it, and the faint
    // one 0.08 less.
    const QColor background = roleOf(ui, "background");
    const QColor foreground = roleOf(ui, "foreground");
    const auto at = [&](double share) {
        return QColor(
                qRound(background.red() + (foreground.red() - background.red()) * share),
                qRound(background.green() + (foreground.green() - background.green()) * share),
                qRound(background.blue() + (foreground.blue() - background.blue()) * share));
    };
    const char *const surfaces[] = { "darkBackground", "background", "selection",
                                     "lighterBackground" };
    const auto readsOnAll = [&](const QColor &colour) {
        return std::all_of(std::begin(surfaces), std::end(surfaces), [&](const char *surface) {
            return contrast(colour, roleOf(ui, surface)) >= 4.5;
        });
    };
    int step = 60;
    while (step < 100 && !readsOnAll(at(step / 100.0)))
        ++step;
    QVERIFY(near(muted, at(step / 100.0), 1));
    QVERIFY(near(faint, at(step / 100.0 - 0.08), 1));

    // The ages in the list and the sidebar's names are in it.
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_VERIFY(UiHarness::delegateAt(list, 3));
    QQuickItem *age = firstShown(UiHarness::delegateAt(list, 3), u"age"_s);
    QVERIFY(age);
    QCOMPARE(age->property("color").value<QColor>(), muted);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::thumbnailSizes()
{
    struct Case
    {
        QString kept;
        int picture;
        int icon;
        int tile;
    };
    const QList<Case> cases{
        { u"small"_s, 64, 48, 112 }, { u"medium"_s, 96, 64, 136 }, { u"large"_s, 128, 80, 168 },
        { u"44"_s, 64, 48, 112 },    { u"64"_s, 96, 64, 136 },     { u"96"_s, 128, 80, 168 },
    };
    for (const Case &c : cases) {
        UiHarness ui;
        QVERIFY(writeImage(ui.root() + u"/photo.png"_s, 1600, 1000));
        QVERIFY(ui.makeFile(u"notes.md"_s, 10));
        {
            QSettings settings(ui.settingsFile(), QSettings::IniFormat);
            settings.setValue(u"appearance/thumbnailSize"_s, c.kept);
        }
        QVERIFY(ui.start({ ui.root() }));
        ui.press(Qt::Key_1, Qt::ControlModifier);
        QQuickItem *grid = ui.view(u"grid"_s);
        QTRY_VERIFY(grid);
        QTRY_COMPARE(shownNamed(grid, u"thumbnail"_s).size(), 1);
        QQuickItem *picture = shownNamed(grid, u"thumbnail"_s).first();
        QCOMPARE(picture->width(), double(c.picture));
        QCOMPARE(picture->height(), double(c.picture));
        QCOMPARE(picture->property("paintedWidth").toDouble(), double(c.picture));
        QCOMPARE(picture->property("paintedHeight").toDouble(), c.picture * 5.0 / 8.0);
        QCOMPARE(shownNamed(grid, u"thumbnailFrame"_s).size(), 1);
        const QList<QQuickItem *> icons = shownNamed(grid, u"fileIcon"_s);
        QCOMPARE(icons.size(), 1);
        QCOMPARE(icons.first()->width(), double(c.icon));
        for (QQuickItem *tile : shownNamed(grid, u"fileTile"_s)) {
            QCOMPARE(tile->width(), double(c.tile));
            QCOMPARE(tile->height(), double(c.picture + 44));
        }
        QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(c.kept));
    }
}

void PolishUiTests::largeThumbnailsFromPreferences()
{
    UiHarness ui;
    QVERIFY(writeImage(ui.root() + u"/photo.png"_s, 1600, 1000));
    QVERIFY(ui.start({ ui.root() }));
    ui.press(Qt::Key_1, Qt::ControlModifier);
    QQuickItem *grid = ui.view(u"grid"_s);
    QTRY_VERIFY(grid);
    QTRY_COMPARE(shownNamed(grid, u"thumbnail"_s).size(), 1);
    QCOMPARE(firstValue(grid, u"thumbnail"_s, "width"), 64.0);

    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QQuickItem *large = nullptr;
    QTRY_VERIFY((large = ui.view(u"prefChoice_thumbnailSize_large"_s)));
    const QPointF at = large->mapToScene(QPointF(large->width() / 2, large->height() / 2));
    QTest::mouseClick(ui.window(), Qt::LeftButton, { }, at.toPoint());
    ui.press(Qt::Key_Escape);
    QTRY_COMPARE(ui.browser().prefs()->thumbnailSize(), 128);
    QTRY_COMPARE(firstValue(grid, u"thumbnail"_s, "width"), 128.0);
    QTRY_COMPARE(firstValue(grid, u"thumbnail"_s, "paintedHeight"), 80.0);
    QCOMPARE(QSettings(ui.settingsFile(), QSettings::IniFormat)
                     .value(u"appearance/thumbnailSize"_s)
                     .toString(),
             u"large"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::chromeIconsDrawn()
{
    UiHarness ui;
    makeEight(ui);
    ui.showMenuBar();
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *header = ui.view(u"header"_s);
    QQuickItem *sidebar = ui.view(u"sidebar"_s);
    QQuickItem *menuBar = ui.view(u"menuBar"_s);
    QVERIFY(header && sidebar && menuBar);

    const QList<QQuickItem *> headerIcons = shownNamed(header, u"chromeIcon"_s);
    const QList<QQuickItem *> sidebarIcons = shownNamed(sidebar, u"chromeIcon"_s);
    QVERIFY(headerIcons.size() >= 4);
    QVERIFY(sidebarIcons.size() >= 3);
    for (QQuickItem *icon : headerIcons + sidebarIcons) {
        QCOMPARE(icon->width(), 16.0);
        QCOMPARE(icon->height(), 16.0);
    }
    for (const QString &name : { u"backButton"_s, u"forwardButton"_s, u"upButton"_s }) {
        QQuickItem *button = ui.view(name);
        QVERIFY2(button, qPrintable(name));
        QCOMPARE(button->width(), 30.0);
        QCOMPARE(button->height(), 30.0);
        QCOMPARE(shownNamed(button, u"chromeIcon"_s).size(), 1);
    }
    // The sidebar's icons are muted, the place shown's in the text colour.
    const QColor muted = roleOf(ui, "textMuted");
    const QColor text = roleOf(ui, "text");
    for (QQuickItem *icon : sidebarIcons) {
        const QColor colour = icon->property("color").value<QColor>();
        QVERIFY(colour == muted || colour == text);
    }

    // No text of the chrome is a lone symbol.
    const std::function<void(QQuickItem *)> noSymbols = [&](QQuickItem *item) {
        if (!shown(item))
            return;
        if (item->property("truncated").isValid()) {
            const QString t = item->property("text").toString();
            QVERIFY2(t.isEmpty()
                             || std::any_of(t.cbegin(), t.cend(),
                                            [](QChar c) { return c.isLetterOrNumber(); }),
                     qPrintable(t));
        }
        const auto kids = item->childItems();
        for (QQuickItem *kid : kids)
            noSymbols(kid);
    };
    for (QQuickItem *area : { header, sidebar, menuBar })
        noSymbols(area);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::oneDateFormat()
{
    using Faira::Dates::cell;
    using Faira::Dates::exact;
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom));
    const QDateTime now(QDate(2026, 12, 4), QTime(15, 0)); // a Friday
    const auto at = [](int y, int m, int d, int h, int min, int s = 0) {
        return QDateTime(QDate(y, m, d), QTime(h, min, s));
    };
    QCOMPARE(cell(at(2026, 12, 4, 14, 59, 30), now), u"Just now"_s);
    QCOMPARE(cell(at(2026, 12, 4, 14, 48), now), u"12 min ago"_s);
    QCOMPARE(cell(at(2026, 12, 4, 14, 0, 1), now), u"59 min ago"_s);
    QCOMPARE(cell(at(2026, 12, 4, 13, 59), now), u"13:59"_s);
    QCOMPARE(cell(at(2026, 12, 4, 16, 30), now), u"16:30"_s);
    QCOMPARE(cell(at(2026, 12, 3, 0, 0), now), u"Yesterday"_s);
    QCOMPARE(cell(at(2026, 12, 2, 10, 0), now), u"Wed"_s);
    QCOMPARE(cell(at(2026, 11, 28, 10, 0), now), u"Sat"_s);
    QCOMPARE(cell(at(2026, 11, 27, 10, 0), now), u"27 Nov"_s);
    QCOMPARE(cell(at(2025, 12, 31, 23, 0), now), u"31 Dec 2025"_s);
    QCOMPARE(cell(at(2027, 2, 1, 9, 0), now), u"1 Feb 2027"_s);
    QCOMPARE(exact(at(2026, 12, 2, 10, 0)), u"2026-12-02 10:00"_s);
    QCOMPARE(cell(QDateTime(), now), QString());

    // The window writes the list's dates, and the details, the same way.
    UiHarness ui;
    QVERIFY(ui.makeFile(u"old.txt"_s, 10));
    QVERIFY(ui.makeFile(u"new.txt"_s, 10));
    const auto touch = [&](const QString &name, const QDateTime &when) {
        QFile file(ui.root() + u'/' + name);
        return file.open(QIODevice::ReadWrite)
                && file.setFileTime(when, QFileDevice::FileModificationTime);
    };
    QVERIFY(touch(u"old.txt"_s, at(2026, 12, 2, 10, 0)));
    QVERIFY(touch(u"new.txt"_s, at(2026, 12, 4, 14, 48)));
    Faira::Dates::setNow(now);
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list), (QStringList{ u"new.txt"_s, u"old.txt"_s }));
    QCOMPARE(firstShown(UiHarness::delegateAt(list, 0), u"age"_s)->property("text").toString(),
             u"12 min ago"_s);
    QCOMPARE(firstShown(UiHarness::delegateAt(list, 1), u"age"_s)->property("text").toString(),
             u"Wed"_s);
    QCOMPARE(UiHarness::delegateAt(list, 1)->property("modifiedText").toString(),
             u"2026-12-02 10:00"_s);
    ui.press(Qt::Key_Down);
    ui.press(Qt::Key_I, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"detailsModified"_s));
    QTRY_COMPARE(ui.view(u"detailsModified"_s)->property("text").toString(), u"2026-12-02 10:00"_s);
    QLocale::setDefault(QLocale::system());
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::deleteQuestionNamesAction()
{
    UiHarness ui;
    QVERIFY(ui.makeFile(u"todo.txt"_s, 10));
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"list"_s)), QStringList{ u"todo.txt"_s });

    // Deleting for good: Cancel and Delete, the one that cannot be undone in the danger colour,
    // its label readable on it; no key in either label.
    ui.press(Qt::Key_Delete, Qt::ShiftModifier);
    QTRY_VERIFY(ui.view(u"questionCard"_s));
    QQuickItem *cancel = ui.view(u"questionCancel"_s);
    QQuickItem *confirm = ui.view(u"questionConfirm"_s);
    QVERIFY(cancel && confirm);
    QCOMPARE(cancel->property("text").toString(), u"Cancel"_s);
    QCOMPARE(confirm->property("text").toString(), u"Delete"_s);
    const QColor danger = roleOf(ui, "danger");
    QCOMPARE(confirm->property("color").value<QColor>(), danger);
    QVERIFY(contrast(roleOf(ui, "dangerLabel"), danger) >= 4.5);
    QCOMPARE(ui.view(u"questionCard"_s)->width(), 480.0);
    QCOMPARE(cancel->height(), 32.0);
    QCOMPARE(confirm->height(), 32.0);
    QVERIFY(ui.view(u"dialogTitle"_s));
    QCOMPARE(ui.view(u"dialogTitle"_s)->property("font").value<QFont>().pixelSize(), 17);
    // The card stands off the darkened files behind it; the sidebar is not darkened.
    const QRectF card = sceneRect(ui.view(u"questionCard"_s));
    const QColor onCard = pixelAt(ui, QPointF(card.left() + 4, card.center().y()));
    const QColor behind = pixelAt(ui, QPointF(card.left() - 30, card.center().y()));
    QVERIFY2(contrast(onCard, behind) >= 1.3, qPrintable(onCard.name() + behind.name()));
    const QRectF side = sceneRect(ui.view(u"sidebar"_s));
    QVERIFY(near(pixelAt(ui, QPointF(side.center().x(), side.bottom() - 20)),
                 roleOf(ui, "background"), 2));
    // The keys, under the pointer on each button.
    QTest::mouseMove(ui.window(), centreOf(cancel));
    QTRY_VERIFY(firstShown(ui.window()->contentItem(), u"toolTip"_s));
    QVERIFY(firstShown(ui.window()->contentItem(), u"toolTip"_s)
                    ->property("text")
                    .toString()
                    .contains(u"Esc"_s));

    // Escape: nothing deleted.
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"questionCard"_s));
    QVERIFY(QFileInfo::exists(ui.root() + u"/todo.txt"_s));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::clashShowsBothFiles()
{
    QGuiApplication::clipboard()->clear();
    UiHarness ui;
    const QString a = ui.root() + u"/a"_s;
    const QString b = ui.root() + u"/b"_s;
    for (const QString &name : { u"a.txt"_s, u"b.txt"_s, u"c.txt"_s }) {
        QVERIFY(writeFile(a + u'/' + name, "A"));
        QVERIFY(writeFile(b + u'/' + name, "B"));
    }
    QVERIFY(ui.start({ a }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 3);
    ui.press(Qt::Key_A, Qt::ControlModifier);
    ui.press(Qt::Key_C, Qt::ControlModifier);
    ui.browser().open(b);
    QTRY_COMPARE(ui.browser().folder(), b);
    ui.press(Qt::Key_V, Qt::ControlModifier);

    // Both files, each with a 56 px preview, its name, size and date; two more to come.
    QTRY_VERIFY(ui.view(u"clashDialog"_s));
    QVERIFY(ui.view(u"clashOld"_s) && ui.view(u"clashNew"_s) && ui.view(u"clashCard"_s));
    const QList<QQuickItem *> previews = shownNamed(ui.view(u"clashDialog"_s), u"clashPreview"_s);
    QCOMPARE(previews.size(), 2);
    for (QQuickItem *preview : previews)
        QCOMPARE(preview->size(), QSizeF(56, 56));
    QCOMPARE(shownNamed(ui.view(u"clashDialog"_s), u"clashModified"_s).size(), 2);
    QCOMPARE(ui.view(u"forAll"_s)->property("text").toString(), u"Do this for the remaining 2"_s);
    QCOMPARE(ui.browser().ops()->clashRemaining(), 2);

    // Cancel stops the operation; nothing changed.
    QQuickItem *cancel = ui.view(u"clashCancel"_s);
    QVERIFY(cancel);
    QTest::mouseClick(
            ui.window(), Qt::LeftButton, { },
            cancel->mapToScene(QPointF(cancel->width() / 2, cancel->height() / 2)).toPoint());
    QTRY_VERIFY(!ui.view(u"clashDialog"_s));
    QTest::qWait(300);
    QVERIFY(!ui.view(u"clashDialog"_s));
    for (const QString &name : { u"a.txt"_s, u"b.txt"_s, u"c.txt"_s }) {
        QFile file(b + u'/' + name);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("B"));
    }
    QCOMPARE(QDir(b).entryList(QDir::Files).size(), 3);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::toastUndoes()
{
    QGuiApplication::clipboard()->clear();
    UiHarness ui;
    QVERIFY(ui.makeFile(u"todo.txt"_s, 10));
    QVERIFY(ui.makeFile(u"notes.md"_s, 10));
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 2);
    FileOps *ops = ui.browser().ops();

    // To the trash: said, and Undo brings it back.
    ui.press(Qt::Key_End);
    QCOMPARE(UiHarness::currentName(list), u"todo.txt"_s);
    const int before = ops->toastSerial();
    ui.press(Qt::Key_Delete);
    QTRY_COMPARE(ops->toastSerial(), before + 1);
    QCOMPARE(ops->toastText(), u"Moved “todo.txt” to the trash"_s);
    QVERIFY(!QFileInfo::exists(ui.root() + u"/todo.txt"_s));
    ops->undo();
    QTRY_VERIFY(QFileInfo::exists(ui.root() + u"/todo.txt"_s));

    // Copied into a folder: how many, and where.
    const QString backup = ui.scratch() + u"/Backup"_s;
    QVERIFY(QDir().mkpath(backup));
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 2);
    ui.press(Qt::Key_A, Qt::ControlModifier);
    ui.press(Qt::Key_C, Qt::ControlModifier);
    ui.browser().open(backup);
    QTRY_COMPARE(ui.browser().folder(), backup);
    ui.press(Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(ops->toastText(), u"Copied 2 items to Backup"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::headerButtons()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickWindow *window = ui.window();
    window->resize(1200, 800);
    QTRY_COMPARE(window->width(), 1200);
    QQuickItem *header = ui.view(u"header"_s);
    QVERIFY(header);
    QCOMPARE(header->height(), 44.0);

    // Back, forward and up on the left; search, view and the menus on the right; 30 px each,
    // 4 px apart, 7 px from the header's top, the menus last.
    const QStringList left{ u"backButton"_s, u"forwardButton"_s, u"upButton"_s };
    const QStringList right{ u"searchButton"_s, u"viewButton"_s, u"menuButton"_s };
    for (const QStringList &group : { left, right }) {
        QQuickItem *before = nullptr;
        for (const QString &name : group) {
            QQuickItem *button = ui.view(name);
            QVERIFY2(button, qPrintable(name));
            QCOMPARE(button->size(), QSizeF(30, 30));
            QVERIFY(inside(button, header));
            QCOMPARE(sceneRect(button).top() - sceneRect(header).top(), 7.0);
            if (before)
                QCOMPARE(sceneRect(button).left() - sceneRect(before).right(), 4.0);
            before = button;
        }
    }
    QVERIFY(sceneRect(ui.view(u"menuButton"_s)).right()
            > sceneRect(ui.view(u"viewButton"_s)).right());
    // Nothing else: the view's other choices are in the view button's menu.
    for (const QString &name :
         { u"viewSwitch"_s, u"viewGrid"_s, u"sortButton"_s, u"linesButton"_s, u"detailsButton"_s })
        QVERIFY2(!ui.view(name), qPrintable(name));

    // Search opens the find bar, as Ctrl+F does.
    clickOn(ui, ui.view(u"searchButton"_s));
    QTRY_VERIFY(ui.view(u"searchField"_s));
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"searchField"_s));

    // Narrow, all six stay.
    window->resize(640, 600);
    QTRY_COMPARE(window->width(), 640);
    for (const QString &name : left + right)
        QTRY_VERIFY2(ui.view(name), qPrintable(name));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::viewMenuHoldsViews()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);

    // The view button's menu: the three views on top, the one shown lit; then the rest.
    clickOn(ui, ui.view(u"viewButton"_s));
    QTRY_VERIFY(ui.view(u"viewMenu"_s));
    QQuickItem *menu = ui.view(u"viewMenu"_s);
    QQuickItem *grid = ui.view(u"viewGrid"_s);
    QQuickItem *list = ui.view(u"viewList"_s);
    QQuickItem *columns = ui.view(u"viewColumns"_s);
    QVERIFY(grid && list && columns);
    QVERIFY(sceneRect(grid).left() < sceneRect(list).left()
            && sceneRect(list).left() < sceneRect(columns).left());
    for (QQuickItem *segment : { grid, list, columns }) {
        QVERIFY(inside(segment, menu));
        QCOMPARE(segment->height(), 28.0);
    }
    QCOMPARE(list->property("color").value<QColor>(), roleOf(ui, "accentSoft"));
    for (const QString &name :
         { u"sortButton"_s, u"linesButton"_s, u"detailsButton"_s, u"hiddenButton"_s }) {
        QQuickItem *row = ui.view(name);
        QVERIFY2(row && inside(row, menu), qPrintable(name));
    }

    // A segment switches the view; a switch turns its choice; Escape closes the menu.
    clickOn(ui, grid);
    QTRY_VERIFY(ui.view(u"grid"_s));
    QCOMPARE(ui.browser().view(), Browser::Grid);
    clickOn(ui, ui.view(u"hiddenButton"_s));
    QTRY_VERIFY(ui.browser().showHidden());
    QTRY_VERIFY(ui.view(u"hiddenButton"_s)->property("checked").toBool());
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"viewMenu"_s));
    // Sort by opens the menu of the sort keys.
    clickOn(ui, ui.view(u"viewButton"_s));
    QTRY_VERIFY(ui.view(u"sortButton"_s));
    clickOn(ui, ui.view(u"sortButton"_s));
    QTRY_VERIFY(ui.browser().actions()->menuOpen());
    QTRY_VERIFY(!ui.view(u"viewMenu"_s));
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.browser().actions()->menuOpen());
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::toolTipsShow()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickWindow *window = ui.window();
    const QList<std::pair<QString, QString>> tips{
        { u"backButton"_s, u"Back, Alt+Left"_s },
        { u"forwardButton"_s, u"Forward, Alt+Right"_s },
        { u"upButton"_s, u"Up, Alt+Up"_s },
        { u"searchButton"_s, u"Search, Ctrl+F"_s },
    };
    for (const auto &[name, text] : tips) {
        QTest::mouseMove(window, QPoint(5, 5));
        QTest::qWait(200);
        QTest::mouseMove(window, centreOf(ui.view(name)));
        // Not at once: after half a second or a little more.
        QTest::qWait(400);
        QVERIFY2(!firstShown(ui.window()->contentItem(), u"toolTip"_s), qPrintable(name));
        QTest::qWait(350);
        QQuickItem *tip = firstShown(ui.window()->contentItem(), u"toolTip"_s);
        QVERIFY2(tip, qPrintable(name));
        QCOMPARE(tip->property("text").toString(), text);
    }
    // The view button and the menu button have one too.
    for (const QString &name : { u"viewButton"_s, u"menuButton"_s }) {
        QTest::mouseMove(window, QPoint(5, 5));
        QTest::qWait(200);
        QTest::mouseMove(window, centreOf(ui.view(name)));
        QTRY_VERIFY2(firstShown(ui.window()->contentItem(), u"toolTip"_s), qPrintable(name));
        QVERIFY(!firstShown(ui.window()->contentItem(), u"toolTip"_s)
                         ->property("text")
                         .toString()
                         .isEmpty());
    }
    // Its text reads at 7 : 1 on the card.
    QVERIFY(contrast(roleOf(ui, "cardText"), roleOf(ui, "card")) >= 7.0);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::columnHeaderSorts()
{
    UiHarness ui;
    const QList<std::pair<QString, int>> files{
        { u"todo.txt"_s, 300 }, { u"notes.md"_s, 10 }, { u"a.txt"_s, 5000 }, { u"b.txt"_s, 70 }
    };
    for (const auto &[name, size] : files)
        QVERIFY(ui.makeFile(name, size));
    QVERIFY(ui.start({ ui.root() }));
    QQuickWindow *window = ui.window();
    window->resize(1000, 700);
    QTRY_COMPARE(window->width(), 1000);
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 4);

    // Name, Size and Modified, 28 px high, the size right aligned over the rows' sizes.
    QQuickItem *header = ui.view(u"listHeader"_s);
    QVERIFY(header);
    QCOMPARE(header->height(), 28.0);
    QQuickItem *size = ui.view(u"headerSize"_s);
    QVERIFY(ui.view(u"headerName"_s) && size && ui.view(u"headerModified"_s));
    QCOMPARE(size->width(), 96.0);
    QCOMPARE(ui.view(u"headerModified"_s)->width(), 110.0);
    for (QQuickItem *row : rowsOf(list)) {
        QQuickItem *cell = firstShown(row, u"size"_s);
        QVERIFY(cell);
        QVERIFY(std::abs(sceneRect(cell).right() - sceneRect(size).right()) <= 1);
    }
    // Sorted by name, it says so.
    QVERIFY(inside(firstShown(ui.view(u"headerName"_s), u"sortChevron"_s),
                   ui.view(u"headerName"_s)));

    // A click sorts from the smallest, a second from the largest.
    clickOn(ui, size);
    QTRY_COMPARE(UiHarness::shownNames(list),
                 (QStringList{ u"notes.md"_s, u"b.txt"_s, u"todo.txt"_s, u"a.txt"_s }));
    QVERIFY(!ui.browser().sortDescending());
    QQuickItem *chevron = firstShown(ui.window()->contentItem(), u"sortChevron"_s);
    QVERIFY(chevron && inside(chevron, size));
    QCOMPARE(chevron->size(), QSizeF(10, 10));
    clickOn(ui, size);
    QTRY_COMPARE(UiHarness::shownNames(list),
                 (QStringList{ u"a.txt"_s, u"todo.txt"_s, u"b.txt"_s, u"notes.md"_s }));
    QVERIFY(ui.browser().sortDescending());

    // Narrow, the size column gives way.
    window->resize(650, 600);
    QTRY_VERIFY(!ui.view(u"headerSize"_s));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::statusLineCounts()
{
    UiHarness ui;
    QVERIFY(QDir().mkpath(ui.root() + u"/Backup"_s));
    for (const QString &name : { u"a.txt"_s, u"b.txt"_s, u"c.txt"_s, u"d.txt"_s })
        QVERIFY(ui.makeFile(name, 1000));
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(list).size(), 5);

    // With nothing selected: the count in the header, no status line.
    QQuickItem *count = ui.view(u"itemCount"_s);
    QVERIFY(count && inside(count, ui.view(u"header"_s)));
    QTRY_COMPARE(count->property("text").toString(), u"5 items"_s);
    QVERIFY(!ui.view(u"statusLine"_s));
    QVERIFY(!ui.view(u"tableSummary"_s));

    // Three selected: how many, their size and the free space, along the bottom of the files.
    ui.press(Qt::Key_Down);
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    QTRY_VERIFY(ui.view(u"statusLine"_s));
    QQuickItem *line = ui.view(u"statusLine"_s);
    const QString text = line->property("text").toString();
    QVERIFY2(text.startsWith(u"3 of 5 selected, "_s) && text.contains(u"free"_s)
                     && !text.contains(u"items"_s),
             qPrintable(text));
    QVERIFY(text.contains(
            QLocale().formattedDataSize(3000, 1, QLocale::DataSizeTraditionalFormat)));
    QCOMPARE(line->height(), 24.0);
    QQuickItem *area = ui.view(u"contentArea"_s);
    QVERIFY(area);
    QCOMPARE(sceneRect(line).bottom(), sceneRect(area).bottom());
    QQuickItem *selection = firstShown(ui.window()->contentItem(), u"selectionCount"_s);
    QVERIFY(selection);
    QTRY_VERIFY(inside(selection, line));
    QCOMPARE(selection->property("text").toString(), u"3 of 5 selected"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::oneSurface()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);
    QTest::mouseMove(ui.window(), QPoint(600, 3));

    // Sidebar, header and files are the page's colour, set apart by a line.
    const QColor background = roleOf(ui, "background");
    QCOMPARE(roleOf(ui, "sidebar"), background);
    QCOMPARE(roleOf(ui, "header"), background);
    const QRectF side = sceneRect(ui.view(u"sidebar"_s));
    const QRectF head = sceneRect(ui.view(u"header"_s));
    const QRectF area = sceneRect(ui.view(u"contentArea"_s));
    QTRY_VERIFY(near(pixelAt(ui, QPointF(side.center().x(), side.bottom() - 20)), background, 2));
    QVERIFY(near(pixelAt(ui, QPointF(head.right() - 300, head.top() + 3)), background, 2));
    QVERIFY(near(pixelAt(ui, QPointF(area.right() - 20, area.bottom() - 20)), background, 2));
    const QColor divider = roleOf(ui, "divider");
    QVERIFY(near(pixelAt(ui, QPointF(side.right() - 1, side.bottom() - 12)), divider, 4)
            || near(pixelAt(ui, QPointF(side.right(), side.bottom() - 12)), divider, 4));
    QVERIFY(near(pixelAt(ui, QPointF(area.right() - 20, head.bottom() - 1)), divider, 4));
    // No table, band or menu bar at rest.
    for (const QString &name : { u"repoTable"_s, u"tableHeader"_s, u"menuBar"_s, u"statusLine"_s })
        QVERIFY2(!ui.view(name), qPrintable(name));
    // The sidebar's headings: small capitals, demibold, muted.
    QQuickItem *label = ui.view(u"sectionLabel"_s);
    QVERIFY(label);
    const QFont font = label->property("font").value<QFont>();
    QCOMPARE(font.pixelSize(), 11);
    QCOMPARE(int(font.weight()), 600);
    QCOMPARE(label->property("color").value<QColor>(), roleOf(ui, "textMuted"));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::stripeOnCursorOnly()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(rowsOf(list).size(), 8);

    // Three selected rows, one stripe: on the cursor's.
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    QTRY_COMPARE(selectedRows(list), (QList<int>{ 0, 1, 2 }));
    const QList<QQuickItem *> stripes = shownNamed(list, u"rowStripe"_s);
    QCOMPARE(stripes.size(), 1);
    QVERIFY(inside(stripes.first(), rowsOf(list).at(2)));
    QCOMPARE(shownNamed(list, u"rowFill"_s).size(), 3);

    // The sidebar's place shown: a wash of the accent to its left edge, no stripe.
    QQuickItem *trash = ui.view(u"place_trash"_s);
    QVERIFY(trash);
    clickOn(ui, trash);
    QTRY_COMPARE(ui.browser().place(), u"trash"_s);
    QTest::mouseMove(ui.window(), QPoint(600, 3));
    const QColor background = roleOf(ui, "background");
    const QColor accent = roleOf(ui, "accent");
    const QColor wash =
            QColor::fromRgbF(background.redF() + (accent.redF() - background.redF()) * 0.16,
                             background.greenF() + (accent.greenF() - background.greenF()) * 0.16,
                             background.blueF() + (accent.blueF() - background.blueF()) * 0.16);
    QCOMPARE(roleOf(ui, "placeRow"), wash);
    const QRectF r = sceneRect(trash);
    QTRY_VERIFY(near(pixelAt(ui, QPointF(r.right() - 6, r.center().y())), wash));
    QVERIFY(near(pixelAt(ui, QPointF(r.left() + 1, r.center().y())), wash));
    QVERIFY(shownNamed(ui.view(u"sidebar"_s), u"rowStripe"_s).isEmpty());
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::menuBarHidden()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QQuickWindow *window = ui.window();
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);

    // Hidden: the header is at the top.
    QVERIFY(!ui.view(u"menuBar"_s));
    QCOMPARE(sceneRect(ui.view(u"header"_s)).top(), 0.0);

    // Held Alt shows it, letting go hides it again.
    QTest::keyPress(window, Qt::Key_Alt, Qt::AltModifier);
    QTRY_VERIFY(ui.view(u"menuBar"_s));
    QTest::keyRelease(window, Qt::Key_Alt, Qt::NoModifier);
    QTRY_VERIFY(!ui.view(u"menuBar"_s));

    // The menu button opens the same menus, each a submenu.
    clickOn(ui, ui.view(u"menuButton"_s));
    QTRY_VERIFY(ui.view(u"menuLevel0"_s));
    const QVariantList levels = ui.browser().actions()->levels();
    QCOMPARE(levels.size(), 1);
    QStringList titles;
    for (const QVariant &item : levels.first().toMap().value(u"items"_s).toList())
        titles.append(item.toMap().value(u"label"_s).toString());
    QCOMPARE(titles, ui.browser().actions()->menuTitles());
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"menuLevel0"_s));

    // Preferences, Show menu bar: shown at every width, and kept.
    ui.browser().prefs()->setValue(u"menuBar"_s, u"true"_s);
    QTRY_VERIFY(ui.view(u"menuBar"_s));
    QCOMPARE(QSettings(ui.settingsFile(), QSettings::IniFormat)
                     .value(u"appearance/menuBar"_s)
                     .toString(),
             u"shown"_s);
    window->resize(700, 500);
    QTRY_COMPARE(window->width(), 700);
    QVERIFY(ui.view(u"menuBar"_s));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::renameSelectsStem()
{
    UiHarness ui;
    for (const QString &name : { u"todo.txt"_s, u"archive.tar.gz"_s, u".bashrc"_s, u"README"_s })
        QVERIFY(ui.makeFile(name, 10));
    QVERIFY(QDir().mkpath(ui.root() + u"/photos.2024"_s));
    QVERIFY(ui.start({ ui.root() }));
    ui.browser().setShowHidden(true);
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_COMPARE(rowsOf(list).size(), 5);

    // The stem: up to the last dot of a file's name; a dot file, a name without a dot and a
    // folder whole.
    const QList<std::pair<QString, int>> names{
        { u"todo.txt"_s, 4 }, { u"archive.tar.gz"_s, 11 }, { u".bashrc"_s, 7 },
        { u"README"_s, 6 },   { u"photos.2024"_s, 11 },
    };
    for (const auto &[name, end] : names) {
        ui.browser().setCursor(ui.browser().model()->rowOfPath(ui.root() + u'/' + name));
        ui.press(Qt::Key_F2);
        QTRY_VERIFY2(firstShown(ui.window()->contentItem(), u"renameField"_s), qPrintable(name));
        QQuickItem *field = firstShown(ui.window()->contentItem(), u"renameField"_s);
        QTRY_COMPARE(field->property("text").toString(), name);
        QCOMPARE(field->property("selectionStart").toInt(), 0);
        QCOMPARE(field->property("selectionEnd").toInt(), end);
        QCOMPARE(field->height(), 24.0);
        QVERIFY(field->width() >= 160);
        ui.press(Qt::Key_Escape);
        QTRY_VERIFY(!firstShown(ui.window()->contentItem(), u"renameField"_s));
    }
    // After Escape the keys are the files' again: typing finds a name.
    QTest::qWait(1100);
    ui.type(u"arch"_s);
    QTRY_COMPARE(UiHarness::currentName(list), u"archive.tar.gz"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::progressStripVisible()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);

    // A copy at 42 %, 3 s to go: one 40 px line at the bottom of the files.
    ui.browser().ops()->showProgressAt(211218, 502900, 0, 1, 3);
    QTRY_VERIFY(ui.view(u"progress"_s));
    QQuickItem *strip = ui.view(u"progress"_s);
    QQuickItem *area = ui.view(u"contentArea"_s);
    QCOMPARE(strip->height(), 40.0);
    QCOMPARE(sceneRect(strip).bottom(), sceneRect(area).bottom());
    const QString detail = ui.view(u"progressDetail"_s)->property("text").toString();
    QVERIFY2(detail.contains(u"42 %"_s) && detail.contains(u"3 s left"_s), qPrintable(detail));
    QCOMPARE(ui.view(u"progressTrack"_s)->height(), 6.0);
    QQuickItem *stop = ui.view(u"stopButton"_s);
    QCOMPARE(stop->height(), 28.0);
    const QColor background = roleOf(ui, "background");
    QCOMPARE(strip->property("color").value<QColor>(), background);
    QVERIFY(contrast(roleOf(ui, "outline"), background) >= 3.0);
    QVERIFY(contrast(roleOf(ui, "track"), background) >= 1.5);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

namespace {

// A stand-in job that runs `ms` and changes nothing: three items, 3 MB, reported as it goes.
class PacedJob : public Faira::FileJob
{
public:
    explicit PacedJob(int ms) : m_ms(ms) { }
    Kind kind() const override { return Kind::Copy; }

protected:
    void run() override
    {
        setTotals(3, 3 * 1024 * 1024);
        QElapsedTimer clock;
        clock.start();
        qint64 done = 0;
        while (!stopRequested() && clock.elapsed() < m_ms) {
            QThread::msleep(20);
            const qint64 now =
                    std::min<qint64>(3 * 1024 * 1024, 3 * 1024 * 1024 * clock.elapsed() / m_ms);
            addDone(0, now - done);
            done = now;
        }
        addDone(3, 0);
    }

private:
    int m_ms;
};

} // namespace

void PolishUiTests::progressAfterOneSecond()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);
    FileOps *ops = ui.browser().ops();

    // Work that ends within a second never shows the strip.
    ops->startJob(new PacedJob(500));
    for (int i = 0; i < 12; ++i) {
        QVERIFY(!ui.view(u"progress"_s));
        QTest::qWait(100);
    }
    QTRY_COMPARE(ops->queue().activeCount(), 0);

    // Longer work shows it after a second, and not after the work.
    QElapsedTimer clock;
    clock.start();
    ops->startJob(new PacedJob(3000));
    QTest::qWait(700);
    QVERIFY(!ui.view(u"progress"_s));
    QTRY_VERIFY(ui.view(u"progress"_s));
    QVERIFY(clock.elapsed() >= 1000);
    QTRY_VERIFY_WITH_TIMEOUT(!ui.view(u"progress"_s), 4000);

    // The strip's Stop ends a job under way.
    ops->startJob(new PacedJob(10000));
    QTRY_VERIFY_WITH_TIMEOUT(firstShown(ui.window()->contentItem(), u"stopButton"_s), 3000);
    QTest::qWait(150);
    clickOn(ui, firstShown(ui.window()->contentItem(), u"stopButton"_s));
    QTRY_VERIFY_WITH_TIMEOUT(!ui.view(u"progress"_s), 2000);
    QTRY_COMPARE(ops->queue().activeCount(), 0);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::emptyStates()
{
    UiHarness ui;
    QVERIFY(QDir().mkpath(ui.root() + u"/nothing"_s));
    QVERIFY(ui.start({ ui.root() + u"/nothing"_s }));

    const auto check = [&](const QString &title, const QString &hint) {
        QTRY_VERIFY(ui.view(u"emptyState"_s));
        QTRY_COMPARE(ui.view(u"emptyTitle"_s)->property("text").toString(), title);
        QCOMPARE(ui.view(u"emptyHint"_s)->property("text").toString(), hint);
        QCOMPARE(ui.view(u"emptyIcon"_s)->size(), QSizeF(32, 32));
        const QPointF state = sceneRect(ui.view(u"emptyState"_s)).center();
        const QPointF area = sceneRect(ui.view(u"contentArea"_s)).center();
        QVERIFY(std::abs(state.x() - area.x()) <= 2 && std::abs(state.y() - area.y()) <= 2);
        QVERIFY(!ui.view(u"listHeader"_s));
        QVERIFY(!ui.view(u"tableSummary"_s));
    };
    // An empty folder, said once: no header count, no other line.
    check(u"This folder is empty"_s, u"Drop files here or press Ctrl+Shift+N"_s);
    QVERIFY(ui.view(u"itemCount"_s) == nullptr
            || ui.view(u"itemCount"_s)->property("text").toString().isEmpty());
    // No recent files.
    ui.browser().showRecent();
    check(u"No recent files"_s, u"Files you open show here"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::menuNoHighlightUntilMoved()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);
    Actions *actions = ui.browser().actions();

    // Opened with the mouse: nothing highlighted.
    clickOn(ui, ui.view(u"menuButton"_s));
    QTRY_VERIFY(ui.view(u"menuLevel0"_s));
    QCOMPARE(actions->levels().first().toMap().value(u"current"_s).toInt(), -1);
    const QList<QQuickItem *> rows = shownNamed(ui.view(u"menuLevel0"_s), u"menuItem"_s);
    QVERIFY(!rows.isEmpty());
    for (QQuickItem *row : rows) {
        QVERIFY(!row->property("highlighted").toBool());
        QCOMPARE(row->height(), 30.0);
    }
    QVERIFY(ui.view(u"menuLevel0"_s)->width() >= 240);
    // The pointer on a row: that row, and only it. (The rows are made again as the menu
    // changes, so they are found again.)
    const qsizetype last = rows.size() - 1;
    QTest::mouseMove(ui.window(), centreOf(rows.last()));
    const auto highlighted = [&] {
        QList<int> found;
        const QList<QQuickItem *> now = shownNamed(ui.view(u"menuLevel0"_s), u"menuItem"_s);
        for (qsizetype i = 0; i < now.size(); ++i)
            if (now.at(i)->property("highlighted").toBool())
                found.append(int(i));
        return found;
    };
    QTRY_COMPARE(highlighted(), QList<int>{ int(last) });
    ui.press(Qt::Key_Escape);
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!actions->menuOpen());

    // Edit from the menu bar: Undo cannot be used, and is never highlighted, by the keys either.
    actions->openBarMenu(int(actions->menuTitles().indexOf(u"Edit"_s)));
    QTRY_VERIFY(ui.view(u"menuLevel0"_s));
    ui.press(Qt::Key_Down);
    const QVariantList items = actions->levels().first().toMap().value(u"items"_s).toList();
    const int current = actions->levels().first().toMap().value(u"current"_s).toInt();
    QVERIFY(current >= 0);
    QVERIFY(items.at(current).toMap().value(u"enabled"_s).toBool());
    QVERIFY(!items.first().toMap().value(u"enabled"_s).toBool()); // Undo, with nothing done
    ui.press(Qt::Key_Escape);
    QVERIFY(shownNamed(ui.window()->contentItem(), u"menuIcon"_s).isEmpty());
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::trashLikeList()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);

    // An empty trash: no Empty Trash.
    ui.browser().showTrash();
    QTRY_VERIFY(ui.view(u"trashView"_s));
    if (ui.browser().trash()->count() == 0)
        QVERIFY(!ui.view(u"emptyTrashButton"_s));
    ui.browser().leavePlace();
    QTRY_VERIFY(ui.view(u"list"_s));

    // Something in it: Empty Trash in the header; Restore and Delete for Good only with a row
    // chosen, in the bottom slot.
    ui.press(Qt::Key_End);
    ui.press(Qt::Key_Delete);
    QTRY_VERIFY(!QFileInfo::exists(ui.root() + u"/todo.txt"_s));
    ui.browser().showTrash();
    QTRY_VERIFY(ui.view(u"emptyTrashButton"_s));
    QVERIFY(inside(ui.view(u"emptyTrashButton"_s), ui.view(u"header"_s)));
    QCOMPARE(ui.view(u"emptyTrashButton"_s)->height(), 32.0);
    QVERIFY(!ui.view(u"restoreButton"_s));
    QVERIFY(!ui.view(u"deleteForGoodButton"_s));
    ui.press(Qt::Key_Home);
    QTRY_VERIFY(ui.view(u"restoreButton"_s));
    const QRectF area = sceneRect(ui.view(u"contentArea"_s));
    for (const QString &name : { u"restoreButton"_s, u"deleteForGoodButton"_s }) {
        QQuickItem *button = ui.view(name);
        QVERIFY2(button, qPrintable(name));
        QCOMPARE(button->height(), 32.0);
        QVERIFY(sceneRect(button).top() >= area.bottom() - 40
                && sceneRect(button).bottom() <= area.bottom());
    }
    // The rows on the page: no box around them; where each came from reads at 4.5 : 1.
    QQuickItem *card = ui.view(u"trashCard"_s);
    QVERIFY(card);
    QVERIFY(card->property("border").isNull());
    QQuickItem *origin = firstShown(ui.window()->contentItem(), u"trashOrigin"_s);
    QVERIFY(origin);
    QCOMPARE(origin->property("color").value<QColor>(), roleOf(ui, "textMuted"));
    QCOMPARE(firstShown(ui.window()->contentItem(), u"trashDeleted"_s)->property("text").toString(),
             u"Just now"_s);
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::newTabButton()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);

    // One tab: no strip.
    QQuickItem *bar = ui.item(u"tabBar"_s);
    QVERIFY(bar && (!bar->isVisible() || bar->height() == 0));
    ui.press(Qt::Key_T, Qt::ControlModifier);
    QTRY_COMPARE(ui.tabs().count(), 2);
    QTRY_VERIFY(ui.view(u"tabBar"_s));
    for (const QString &name : { u"tab0"_s, u"tab1"_s }) {
        QQuickItem *tab = ui.view(name);
        QVERIFY(tab && tab->height() == 32 && tab->width() >= 140 && tab->width() <= 220);
    }
    // + after the last tab, in the strip, opens another.
    QQuickItem *plus = ui.view(u"newTabButton"_s);
    QVERIFY(plus && plus->size() == QSizeF(28, 28));
    QVERIFY(sceneRect(plus).left() >= sceneRect(ui.view(u"tab1"_s)).right());
    QVERIFY(inside(plus, ui.view(u"tabBar"_s)));
    clickOn(ui, plus);
    QTRY_COMPARE(ui.tabs().count(), 3);
    // The active tab is underlined in the accent; an inactive tab's close shows under the pointer.
    QVERIFY(firstShown(ui.view(u"tab2"_s), u"tabUnderline"_s));
    QTest::mouseMove(ui.window(), QPoint(600, 500));
    QTRY_VERIFY(!ui.view(u"tabClose0"_s));
    QTest::mouseMove(ui.window(), centreOf(ui.view(u"tab0"_s)));
    QTRY_VERIFY(ui.view(u"tabClose0"_s));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::tabNamesDiffer()
{
    UiHarness ui;
    const QString a = ui.root() + u"/a/Documents"_s;
    const QString b = ui.root() + u"/b/Documents"_s;
    QVERIFY(QDir().mkpath(a) && QDir().mkpath(b));
    QVERIFY(ui.start({ a, b }));
    QTRY_COMPARE(ui.tabs().count(), 2);
    QTRY_COMPARE(ui.tabs().titles(), (QStringList{ u"Documents (a)"_s, u"Documents (b)"_s }));
    // Apart again, a plain name.
    ui.browser().open(ui.root() + u"/a"_s);
    QTRY_COMPARE(ui.tabs().titles().size(), 2);
    QTRY_VERIFY(ui.tabs().titles().contains(u"Documents"_s));
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::pinnedHiddenUntilPinned()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() + u"/Backup"_s }));
    QTRY_COMPARE(ui.browser().folder(), ui.root() + u"/Backup"_s);

    // Nothing pinned: no heading, no hint.
    QVERIFY(!ui.view(u"pinnedHeading"_s));
    QVERIFY(!ui.view(u"pinnedHint"_s));
    // Ctrl+D: the heading, and a toast whose Undo unpins.
    ui.press(Qt::Key_D, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"pinnedHeading"_s));
    QTRY_COMPARE(ui.browser().ops()->toastText(), u"Pinned “Backup”"_s);
    QTRY_VERIFY(ui.view(u"toastUndo"_s));
    clickOn(ui, ui.view(u"toastUndo"_s));
    QTRY_VERIFY(!ui.view(u"pinnedHeading"_s));
    QVERIFY(!ui.browser().folderPinned());
    QVERIFY(ui.qmlWarnings().isEmpty());
}

void PolishUiTests::bottomSlotOneAtATime()
{
    UiHarness ui;
    makeEight(ui);
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(rowsOf(ui.view(u"list"_s)).size(), 8);
    FileOps *ops = ui.browser().ops();
    const auto showing = [&] {
        QStringList names;
        for (const QString &name : { u"message"_s, u"progress"_s, u"toast"_s, u"statusLine"_s })
            if (ui.view(name))
                names.append(name);
        return names;
    };

    // A selection: the status line.
    ui.press(Qt::Key_Down, Qt::ShiftModifier);
    QTRY_COMPARE(showing(), QStringList{ u"statusLine"_s });
    // Work under way takes the slot; an error band takes it from that.
    ops->showProgressAt(1, 2, 0, 1, 3);
    QTRY_COMPARE(showing(), QStringList{ u"progress"_s });
    ops->say(u"Could not copy “x”."_s);
    QTRY_COMPARE(showing(), QStringList{ u"message"_s });
    QQuickItem *band = ui.view(u"message"_s);
    QCOMPARE(band->height(), 40.0);
    QCOMPARE(band->property("color").value<QColor>(), roleOf(ui, "dangerWash"));
    // Dismissed: the strip again.
    ops->dismissMessage();
    QTRY_COMPARE(showing(), QStringList{ u"progress"_s });
    QVERIFY(ui.qmlWarnings().isEmpty());
}

QTEST_MAIN(PolishUiTests)
#include "polishui_tests.moc"
