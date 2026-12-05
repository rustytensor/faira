// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The Preferences panel and the pane widths in the main window, driven with the mouse and the
// keys through the real window on real files.

#include "actions.h"
#include "browser.h"
#include "preferences.h"
#include "uiharness.h"

#include <QFile>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleHints>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

void collect(QQuickItem *at, const QString &name, QList<QQuickItem *> &into)
{
    if (!at)
        return;
    if (at->objectName() == name && at->isVisible())
        into.append(at);
    const auto children = at->childItems();
    for (QQuickItem *child : children)
        collect(child, name, into);
}

// The texts of the items with this objectName, top to bottom.
QStringList textsOf(UiHarness &ui, const QString &name)
{
    QList<QQuickItem *> items;
    collect(ui.window()->contentItem(), name, items);
    std::sort(items.begin(), items.end(), [](QQuickItem *a, QQuickItem *b) {
        return a->mapToScene(QPointF()).y() < b->mapToScene(QPointF()).y();
    });
    QStringList texts;
    for (QQuickItem *item : items)
        texts.append(item->property("text").toString());
    return texts;
}

QPoint centreOf(QQuickItem *item)
{
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

void click(UiHarness &ui, QQuickItem *item)
{
    QTest::mouseClick(ui.window(), Qt::LeftButton, Qt::NoModifier, centreOf(item));
}

// Waits out the double-click time, so the next click is a click of its own.
void pauseClicks()
{
    QTest::qWait(QGuiApplication::styleHints()->mouseDoubleClickInterval() + 150);
}

// Drags an item sideways by `dx`, in steps, as a hand does.
void drag(UiHarness &ui, QQuickItem *item, int dx)
{
    const QPoint from = centreOf(item);
    QTest::mousePress(ui.window(), Qt::LeftButton, Qt::NoModifier, from);
    const int steps = 10;
    for (int i = 1; i <= steps; ++i)
        QTest::mouseMove(ui.window(), from + QPoint(dx * i / steps, 0));
    QTest::mouseRelease(ui.window(), Qt::LeftButton, Qt::NoModifier, from + QPoint(dx, 0));
}

int widthOf(UiHarness &ui, const QString &name)
{
    QQuickItem *item = ui.view(name);
    return item ? int(item->width()) : -1;
}

// The first column of the columns view, its divider included.
int columnWidth(UiHarness &ui)
{
    QQuickItem *list = ui.view(u"column1"_s);
    return list && list->parentItem() ? int(list->parentItem()->width()) : -1;
}

void choosePaneWidths(UiHarness &ui, const QString &value)
{
    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferences"_s));
    QQuickItem *choice = ui.view(u"prefChoice_paneWidths_"_s + value);
    QVERIFY(choice);
    click(ui, choice);
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"preferences"_s));
}

// The labels of the open menu's level, and which of them is checked.
QStringList menuLabels(Actions *actions, int level, QString *checked)
{
    QStringList labels;
    const QVariantList items = actions->levels().value(level).toMap().value(u"items"_s).toList();
    for (const QVariant &v : items) {
        const QVariantMap item = v.toMap();
        labels.append(item.value(u"label"_s).toString());
        if (item.value(u"checked"_s).toBool())
            *checked = labels.last();
    }
    return labels;
}

// The style the Preferences show for the tree lines: the label of the choice chosen.
QString prefsLineStyle(Preferences *prefs)
{
    for (int row = 0; row < prefs->rowCount(); ++row) {
        const QModelIndex at = prefs->index(row);
        if (prefs->data(at, Preferences::IdRole).toString() == u"lineStyle"_s)
            return prefs->data(at, Preferences::ChoicesRole)
                    .toStringList()
                    .value(prefs->data(at, Preferences::ChoiceRole).toInt());
    }
    return { };
}

} // namespace

class PrefsUiTests : public QObject
{
    Q_OBJECT

private slots:
    void optionsPanelSavesAndApplies();
    void paneWidthsFixedAndProportional();
    void paneWidthsDragAndReset();
    void lineStyleAgreesInEveryPlace();
    void oldGraphSettingsIgnored();
};

void PrefsUiTests::optionsPanelSavesAndApplies()
{
    UiHarness ui;
    QVERIFY(ui.makeTreeFixture());
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"list"_s)),
                 (QStringList{ u"Alpha"_s, u"Zeta"_s, u"e.txt"_s }));

    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferences"_s));
    // The sections from the top of the list to its end: it scrolls when the window is shorter
    // than every option.
    QQuickItem *rows = ui.view(u"preferenceRows"_s);
    QVERIFY(rows);
    QStringList sections = textsOf(ui, u"prefSection"_s);
    QVERIFY(QMetaObject::invokeMethod(rows, "positionViewAtEnd"));
    QTest::qWait(50);
    for (const QString &section : textsOf(ui, u"prefSection"_s)) {
        if (!sections.contains(section))
            sections.append(section);
    }
    QVERIFY(QMetaObject::invokeMethod(rows, "positionViewAtBeginning"));
    QTest::qWait(50);
    QCOMPARE(sections, (QStringList{ u"General"_s, u"Appearance"_s, u"Behaviour"_s }));

    // Default view: Columns, kept in the program's settings file at once.
    QQuickItem *columns = ui.view(u"prefChoice_defaultView_columns"_s);
    QVERIFY(columns);
    click(ui, columns);
    const QString conf = ui.scratch() + u"/config/faira/faira.conf"_s;
    QTRY_COMPARE(QSettings(conf, QSettings::IniFormat).value(u"View/default"_s).toString(),
                 u"columns"_s);
    QFile file(conf);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray text = file.readAll();
    QVERIFY2(text.contains("[View]") && text.contains("default=columns"), text.constData());
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"preferences"_s));

    // The view used last is the list; a new window still starts in the default, columns.
    ui.press(Qt::Key_2, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"list"_s));
    ui.stop();
    QVERIFY(ui.start({ ui.root() }));
    QTRY_VERIFY(ui.view(u"columns"_s));

    // One click on a folder only puts the cursor on it, until "open with a single click" is on.
    ui.press(Qt::Key_2, Qt::ControlModifier);
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_VERIFY(list);
    QTRY_COMPARE(UiHarness::shownNames(list), (QStringList{ u"Alpha"_s, u"Zeta"_s, u"e.txt"_s }));
    QQuickItem *alpha = UiHarness::delegateAt(list, 0);
    QVERIFY(alpha);
    click(ui, alpha);
    pauseClicks();
    QCOMPARE(ui.browser().folder(), ui.root());
    QCOMPARE(UiHarness::currentName(list), u"Alpha"_s);

    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferences"_s));
    QQuickItem *single = ui.view(u"prefSwitch_singleClick"_s);
    QVERIFY(single);
    click(ui, single);
    QTRY_COMPARE(QSettings(conf, QSettings::IniFormat).value(u"general/singleClick"_s).toString(),
                 u"true"_s);
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"preferences"_s));
    pauseClicks();

    QQuickItem *zeta = UiHarness::delegateAt(list, 1);
    QVERIFY(zeta);
    click(ui, zeta);
    QTRY_COMPARE(ui.browser().folder(), ui.root() + u"/Zeta"_s);

    QCOMPARE(ui.qmlWarnings(), QStringList());
}

void PrefsUiTests::paneWidthsFixedAndProportional()
{
    UiHarness ui;
    QVERIFY(ui.makeTreeFixture());
    QVERIFY(ui.start({ ui.root() }));
    ui.press(Qt::Key_I, Qt::ControlModifier); // the details pane
    ui.press(Qt::Key_3, Qt::ControlModifier); // the columns view
    QTRY_VERIFY(ui.view(u"details"_s));
    QTRY_VERIFY(ui.view(u"column1"_s));

    // Fixed, the default.
    QCOMPARE(widthOf(ui, u"sidebar"_s), 200);
    QCOMPARE(widthOf(ui, u"details"_s), 300);
    QCOMPARE(columnWidth(ui), 260);

    // Proportional: the fixed width x window width / 1280, rounded, then limited.
    choosePaneWidths(ui, u"proportional"_s);
    ui.window()->setWidth(2560);
    QTRY_COMPARE(int(ui.window()->width()), 2560);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 400);
    QCOMPARE(widthOf(ui, u"details"_s), 600);
    QCOMPARE(columnWidth(ui), 480); // 520, limited to 480

    ui.window()->setWidth(960);
    QTRY_COMPARE(int(ui.window()->width()), 960);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 150);
    QCOMPARE(widthOf(ui, u"details"_s), 225);
    QCOMPARE(columnWidth(ui), 195);

    // The lower limits: at 480, 75 -> 140, 112.5 -> 220, 97.5 -> 180.
    ui.window()->setWidth(480);
    QTRY_COMPARE(int(ui.window()->width()), 480);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 140);
    QCOMPARE(widthOf(ui, u"details"_s), 220);
    QCOMPARE(columnWidth(ui), 180);

    // Back to fixed, whatever the window's width.
    choosePaneWidths(ui, u"fixed"_s);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 200);
    QCOMPARE(widthOf(ui, u"details"_s), 300);
    QCOMPARE(columnWidth(ui), 260);

    QCOMPARE(ui.qmlWarnings(), QStringList());
}

void PrefsUiTests::paneWidthsDragAndReset()
{
    UiHarness ui;
    QVERIFY(ui.makeTreeFixture());
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 200);

    QQuickItem *divider = ui.view(u"sidebarDivider"_s);
    QVERIFY(divider);
    drag(ui, divider, 50);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 250);

    // Remembered by a new window.
    ui.stop();
    QVERIFY(ui.start({ ui.root() }));
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 250);

    // A double-click on the divider: the fixed width again.
    divider = ui.view(u"sidebarDivider"_s);
    QVERIFY(divider);
    QTest::mouseDClick(ui.window(), Qt::LeftButton, Qt::NoModifier, centreOf(divider));
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 200);
    pauseClicks();

    // Dragged past the limit, it stops at 400.
    drag(ui, divider, 300);
    QTRY_COMPARE(widthOf(ui, u"sidebar"_s), 400);

    QCOMPARE(ui.qmlWarnings(), QStringList());
}

void PrefsUiTests::lineStyleAgreesInEveryPlace()
{
    UiHarness ui;
    QVERIFY(ui.makeTreeFixture());
    QVERIFY(ui.start({ ui.root() }));
    QQuickItem *list = ui.view(u"list"_s);
    QTRY_VERIFY(list);
    QTRY_COMPARE(UiHarness::shownNames(list), (QStringList{ u"Alpha"_s, u"Zeta"_s, u"e.txt"_s }));
    ui.press(Qt::Key_T, Qt::AltModifier); // the tree
    QTRY_VERIFY(ui.browser().tree());
    Browser &browser = ui.browser();
    Actions *actions = browser.actions();
    QQuickItem *lines = ui.item(u"treeLines"_s);
    QVERIFY(lines);
    const QString conf = ui.settingsFile();

    // Off at first, in all three places.
    QCOMPARE(browser.lineStyle(), u"off"_s);
    QVERIFY(actions->isChecked(u"lines-off"_s));
    QCOMPARE(prefsLineStyle(browser.prefs()), u"No lines"_s);

    // Chosen from the view button's menu: the View menu and the Preferences say the same.
    QQuickItem *viewButton = ui.view(u"viewButton"_s);
    QVERIFY(viewButton);
    click(ui, viewButton);
    QTRY_VERIFY(ui.view(u"linesButton"_s));
    QQuickItem *button = ui.view(u"linesButton"_s);
    QVERIFY(button);
    click(ui, button);
    QTRY_VERIFY(actions->menuOpen());
    QString checked;
    const QStringList header = menuLabels(actions, 0, &checked);
    QCOMPARE(header, (QStringList{ u"No Lines"_s, u"Quiet"_s, u"Git Graph"_s, u"Trace"_s }));
    QCOMPARE(checked, u"No Lines"_s);
    actions->choose(0, int(header.indexOf(u"Git Graph"_s)));
    QTRY_COMPARE(browser.lineStyle(), u"graph"_s);
    QVERIFY(!actions->menuOpen());
    QCOMPARE(lines->property("style").toString(), u"graph"_s);
    QCOMPARE(prefsLineStyle(browser.prefs()), u"Git graph"_s);
    QCOMPARE(QSettings(conf, QSettings::IniFormat).value(u"appearance/lineStyle"_s).toString(),
             u"graph"_s);
    actions->openBarMenu(int(actions->menuTitles().indexOf(u"View"_s)));
    QString none;
    const int submenu = int(menuLabels(actions, 0, &none).indexOf(u"Tree Lines"_s));
    QVERIFY(submenu >= 0);
    actions->choose(0, submenu);
    checked.clear();
    const QStringList view = menuLabels(actions, 1, &checked);
    QCOMPARE(view,
             (QStringList{ u"No Lines"_s, u"Quiet"_s, u"Git Graph"_s, u"Trace"_s, QString(),
                           u"Next Line Style"_s, u"Previous Line Style"_s }));
    QCOMPARE(checked, u"Git Graph"_s);

    // Chosen from View > Tree Lines.
    actions->choose(1, int(view.indexOf(u"Trace"_s)));
    QTRY_COMPARE(browser.lineStyle(), u"trace"_s);
    QVERIFY(actions->isChecked(u"lines-trace"_s));
    QCOMPARE(prefsLineStyle(browser.prefs()), u"Trace"_s);

    // Chosen in the Preferences: both menus check it.
    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferences"_s));
    QQuickItem *quiet = ui.view(u"prefChoice_lineStyle_quiet"_s);
    QVERIFY(quiet);
    click(ui, quiet);
    QTRY_COMPARE(browser.lineStyle(), u"quiet"_s);
    ui.press(Qt::Key_Escape);
    QTRY_VERIFY(!ui.view(u"preferences"_s));
    QVERIFY(actions->isChecked(u"lines-quiet"_s));
    QVERIFY(!actions->isChecked(u"lines-trace"_s));
    pauseClicks();
    click(ui, viewButton);
    QTRY_VERIFY(ui.view(u"linesButton"_s));
    click(ui, button);
    QTRY_VERIFY(actions->menuOpen());
    checked.clear();
    menuLabels(actions, 0, &checked);
    QCOMPARE(checked, u"Quiet"_s);
    actions->closeMenu();

    // L steps on to the next style, Shift+L back; the keyboard shortcut list has both.
    ui.press(Qt::Key_L);
    QTRY_COMPARE(browser.lineStyle(), u"graph"_s);
    QCOMPARE(prefsLineStyle(browser.prefs()), u"Git graph"_s);
    QTest::qWait(1100); // a pause, so the next key is not typing a name
    ui.press(Qt::Key_L, Qt::ShiftModifier);
    QTRY_COMPARE(browser.lineStyle(), u"quiet"_s);
    QStringList keys;
    for (const QVariant &v : actions->shortcutList())
        keys.append(v.toMap().value(u"shortcut"_s).toString());
    QVERIFY(keys.contains(u"L"_s));
    QVERIFY(keys.contains(u"Shift+L"_s));

    // A new window starts with it.
    ui.stop();
    QVERIFY(ui.start({ ui.root() }));
    QCOMPARE(ui.browser().lineStyle(), u"quiet"_s);

    QCOMPARE(ui.qmlWarnings(), QStringList());
}

void PrefsUiTests::oldGraphSettingsIgnored()
{
    // A settings file from a version with the graph view: its look and previews chosen, and the
    // graph the view last used. The window opens on the list, says nothing about them, and
    // leaves the old keys as they are.
    QTest::failOnWarning(
            QRegularExpression(u"\\bgraph"_s, QRegularExpression::CaseInsensitiveOption));
    UiHarness ui;
    QVERIFY(ui.makeTreeFixture());
    const QString conf = ui.settingsFile();
    {
        QSettings old(conf, QSettings::IniFormat);
        old.setValue(u"browse/view"_s, u"graph"_s);
        old.beginGroup(u"graph"_s);
        old.setValue(u"look"_s, u"neon-grid"_s);
        old.setValue(u"previews"_s, u"nodes"_s);
    }
    QVERIFY(ui.start({ ui.root() }));
    QCOMPARE(ui.browser().view(), Browser::List);
    QCOMPARE(ui.browser().viewName(), u"list"_s);
    QTRY_COMPARE(UiHarness::shownNames(ui.view(u"list"_s)),
                 (QStringList{ u"Alpha"_s, u"Zeta"_s, u"e.txt"_s }));

    // Ctrl+4 shows no other view, and the Preferences offer nothing for the old keys.
    ui.press(Qt::Key_4, Qt::ControlModifier);
    QCOMPARE(ui.browser().view(), Browser::List);
    ui.press(Qt::Key_Comma, Qt::ControlModifier);
    QTRY_VERIFY(ui.view(u"preferences"_s));
    QVERIFY(!ui.view(u"prefChoice_graphLook_neon-grid"_s));
    QVERIFY(!ui.view(u"prefChoice_graphPreviews_off"_s));
    ui.press(Qt::Key_Escape);
    ui.stop();

    QSettings kept(conf, QSettings::IniFormat);
    kept.beginGroup(u"graph"_s);
    QCOMPARE(kept.value(u"look"_s).toString(), u"neon-grid"_s);
    QCOMPARE(kept.value(u"previews"_s).toString(), u"nodes"_s);
    QVERIFY2(ui.qmlWarnings().isEmpty(), qPrintable(ui.qmlWarnings().join(u'\n')));
}

QTEST_MAIN(PrefsUiTests)
#include "prefsui_tests.moc"
