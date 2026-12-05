// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The drawing and the type of the window: chosen items drawn, the panels over the window never
// cut off, secondary text that reads in every theme, the grid's thumbnail sizes, the chrome's
// drawn icons and the one way dates are written.

#include "browser.h"
#include "dates.h"
#include "foldermodel.h"
#include "preferences.h"
#include "uiharness.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QTest>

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

    // Each chosen row: the fill, in the selection colour, and the stripe on its left.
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
        QQuickItem *stripe = firstShown(rows.at(i), u"rowStripe"_s);
        QVERIFY2(rowFill && stripe, qPrintable(QString::number(i)));
        const QRectF r = sceneRect(rowFill);
        QTRY_VERIFY(near(pixelAt(ui, QPointF(r.right() - 6, r.center().y())), fill));
        QCOMPARE(stripe->width(), 2.0);
        QVERIFY(contrast(pixelAt(ui, sceneRect(stripe).center()), fill) >= 3.0);
    }
    QVERIFY(!firstShown(rows.at(3), u"rowFill"_s));
    // The cursor, on the last of them, has the ring; the others do not.
    QCOMPARE(shownNamed(list, u"cursorRing"_s).size(), 1);
    QVERIFY(firstShown(rows.at(2), u"cursorRing"_s));
    QQuickItem *count = ui.view(u"selectionCount"_s);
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

QTEST_MAIN(PolishUiTests)
#include "polishui_tests.moc"
