// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

// The browser's options: what the Preferences panel offers, where each is kept and what it
// changes at once. Also the clicks on rows, the question before moving to the trash, and the
// names the automatic pane widths measure.

#include "browser.h"

#include <QFileInfo>
#include <QSettings>

#include <algorithm>
#include <utility>

using Faira::FolderModel;
using Option = Preferences::Option;
using namespace Qt::StringLiterals;

namespace {

const QStringList onOff{ u"false"_s, u"true"_s };
// The tree lines' styles, in the order L steps through them.
const QStringList &lineStyles()
{
    static const QStringList styles{ u"off"_s, u"quiet"_s, u"graph"_s, u"trace"_s };
    return styles;
}

// Every browser of the program, so a line style chosen in one window reaches the others.
QList<Browser *> &everyBrowser()
{
    static QList<Browser *> browsers;
    return browsers;
}

QStringList namesOf(const QAbstractItemModel &model, int role)
{
    QStringList names;
    const int rows = model.rowCount();
    names.reserve(rows);
    for (int row = 0; row < rows; ++row)
        names.append(model.data(model.index(row, 0), role).toString());
    return names;
}

} // namespace

void Browser::addPreferences()
{
    Preferences &p = *m_prefs;
    const QString general = tr("General");
    const QString appearance = tr("Appearance");
    const QString behaviour = tr("Behaviour");

    Option start{ general,
                  u"startFolder"_s,
                  tr("Start folder"),
                  tr("Where a new window opens; empty for the home folder"),
                  Preferences::Text,
                  { },
                  { },
                  u"general/startFolder"_s,
                  { },
                  { },
                  { } };
    start.placeholder = tr("Home");
    p.add(start);
    p.add({ general,
            u"defaultView"_s,
            tr("Default view"),
            tr("The view a new window starts in"),
            Preferences::Choice,
            { tr("Last used"), tr("List"), tr("Grid"), tr("Columns") },
            { QString(), u"list"_s, u"grid"_s, u"columns"_s },
            u"View/default"_s,
            QString(),
            { },
            { } });
    p.add({ general,
            u"hidden"_s,
            tr("Show hidden files"),
            tr("Ctrl+H"),
            Preferences::Toggle,
            { },
            onOff,
            { },
            { },
            [this] { return showHidden() ? u"true"_s : u"false"_s; },
            [this](const QString &v) { setShowHidden(v == QLatin1String("true")); } });
    p.add({ general,
            u"singleClick"_s,
            tr("Open with a single click"),
            tr("Otherwise a double-click opens"),
            Preferences::Toggle,
            { },
            onOff,
            u"general/singleClick"_s,
            u"false"_s,
            { },
            { } });

    p.add({ appearance,
            u"paneWidths"_s,
            tr("Pane widths"),
            tr("Fixed, fitted to the names, or scaled with the window; a dragged divider keeps its "
               "width"),
            Preferences::Choice,
            { tr("Fixed"), tr("Automatic"), tr("Proportional") },
            { u"fixed"_s, u"automatic"_s, u"proportional"_s },
            { },
            { },
            [this] { return m_paneWidths; },
            [this](const QString &v) { setPaneWidths(v); } });
    p.add({ appearance,
            u"thumbnailSize"_s,
            tr("Thumbnail size"),
            tr("Icons and pictures in the grid"),
            Preferences::Choice,
            { tr("Small"), tr("Medium"), tr("Large") },
            { u"44"_s, u"64"_s, u"96"_s },
            u"appearance/thumbnailSize"_s,
            u"44"_s,
            { },
            { } });
    p.add({ appearance,
            u"thumbnails"_s,
            tr("Show thumbnails"),
            tr("Pictures of files in the list, the grid and the 3D graph"),
            Preferences::Toggle,
            { },
            onOff,
            u"appearance/thumbnails"_s,
            u"true"_s,
            { },
            { } });
    p.add({ appearance,
            u"lineStyle"_s,
            tr("Tree lines"),
            tr("Lines that join folders opened in place (L, Shift+L)"),
            Preferences::Choice,
            { tr("No lines"), tr("Quiet"), tr("Git graph"), tr("Trace") },
            lineStyles(),
            u"appearance/lineStyle"_s,
            u"off"_s,
            { },
            { } });
    m_graphLooks = GraphLooks::available(GraphLooks::folder(GraphLooks::configHome()));
    QStringList lookNames;
    for (const GraphLooks::Look &look : std::as_const(m_graphLooks))
        lookNames.append(look.name);
    p.add({ appearance,
            u"graphLook"_s,
            tr("3D graph look"),
            tr("The graph's colours and style, whatever the desktop theme"),
            Preferences::Choice,
            lookNames,
            GraphLooks::idsOf(m_graphLooks),
            GraphLooks::settingsKey(),
            GraphLooks::ThemeId.toString(),
            { },
            { } });
    p.add({ appearance,
            u"graphPreviews"_s,
            tr("Previews in the 3D graph"),
            tr("A file's picture in its tooltip, and cards on the nearest files when zoomed in; "
               "off while thumbnails are off"),
            Preferences::Choice,
            { tr("In the tooltip"), tr("Tooltip and cards"), tr("Off") },
            { u"tooltip"_s, u"nodes"_s, u"off"_s },
            u"graph/previews"_s,
            u"tooltip"_s,
            { },
            { } });
    p.add({ appearance,
            u"themeIcons"_s,
            tr("Icons from the icon theme"),
            tr("Off: the program's own drawings for every file"),
            Preferences::Toggle,
            { },
            onOff,
            u"appearance/themeIcons"_s,
            u"true"_s,
            { },
            { } });

    p.add({ behaviour,
            u"askTrash"_s,
            tr("Ask before moving to the trash"),
            tr("Moving to the trash can be undone"),
            Preferences::Toggle,
            { },
            onOff,
            u"behaviour/askBeforeTrash"_s,
            u"false"_s,
            { },
            { } });
    p.add({ behaviour,
            u"foldersFirst"_s,
            tr("Folders first in every sort"),
            { },
            Preferences::Toggle,
            { },
            onOff,
            u"behaviour/foldersFirst"_s,
            u"true"_s,
            { },
            { } });
}

void Browser::applyPreference(const QString &id, const QString &value)
{
    if (id == QLatin1String("defaultView")) {
        // Shown at once too, so the choice is seen working.
        if (value == QLatin1String("list"))
            setView(List);
        else if (value == QLatin1String("grid"))
            setView(Grid);
        else if (value == QLatin1String("columns"))
            setView(Columns);
    } else if (id == QLatin1String("foldersFirst")) {
        const bool on = value == QLatin1String("true");
        m_model->setFoldersFirst(on);
        for (qsizetype i = 1; i < m_columns.size(); ++i)
            m_columns.at(i)->model()->setFoldersFirst(on);
    } else if (id == QLatin1String("lineStyle")) {
        followLineStyle(true);
    }
    // The other options are read where they are used: the clicks, the grid, the tree, the trash.
}

void Browser::registerBrowser()
{
    everyBrowser().append(this);
    m_lineStyle = m_prefs->value(u"lineStyle"_s);
}

void Browser::unregisterBrowser()
{
    everyBrowser().removeAll(this);
}

void Browser::followLineStyle(bool tellOthers)
{
    // Another browser's settings object may have written the file.
    m_settings->sync();
    const QString style = m_prefs->value(u"lineStyle"_s);
    if (style == m_lineStyle)
        return;
    m_lineStyle = style;
    m_prefs->refresh(u"lineStyle"_s);
    emit lineStyleChanged();
    if (!tellOthers)
        return;
    // Each window has its own browsers and settings object; they all keep the one style. A
    // browser told here already has it when its tabs pass the change on.
    const QString file = m_settings->fileName();
    for (Browser *other : std::as_const(everyBrowser())) {
        if (other != this && other->m_settings->fileName() == file)
            other->followLineStyle(false);
    }
}

void Browser::stepLineStyle(int by)
{
    const QStringList &styles = lineStyles();
    const qsizetype count = styles.size();
    const qsizetype at = styles.indexOf(m_lineStyle);
    m_prefs->setValue(u"lineStyle"_s, styles.at(((at < 0 ? 0 : at) + by + count) % count));
}

QString Browser::graphLook() const
{
    return m_prefs->value(u"graphLook"_s);
}

void Browser::chooseGraphLook(const QString &id)
{
    m_prefs->setValue(u"graphLook"_s, id);
}

void Browser::followGraphLooks(const QList<GraphLooks::Look> &looks)
{
    for (Browser *browser : std::as_const(everyBrowser()))
        browser->setGraphLooks(looks);
}

void Browser::setGraphLooks(const QList<GraphLooks::Look> &looks)
{
    // Another browser's settings object may have written the choice.
    m_settings->sync();
    m_graphLooks = looks;
    QStringList names;
    for (const GraphLooks::Look &look : looks)
        names.append(look.name);
    m_prefs->setChoices(u"graphLook"_s, names, GraphLooks::idsOf(looks));
    m_prefs->refresh(u"graphLook"_s);
}

QList<Actions::Entry> Browser::graphLookEntries()
{
    // Made as the menu opens, so a look file added a moment ago is there.
    setGraphLooks(GraphLooks::available(GraphLooks::folder(GraphLooks::configHome())));
    const QString current = graphLook();
    QList<Actions::Entry> entries;
    for (const GraphLooks::Look &look : std::as_const(m_graphLooks)) {
        entries.append(Actions::Entry::choice(
                look.name, [this, id = look.id] { chooseGraphLook(id); }, look.id == current));
    }
    return entries;
}

bool Browser::listShown() const
{
    return m_view == List && !m_searchShown && m_place.isEmpty();
}

void Browser::openLinesMenu(qreal x, qreal y)
{
    m_actions->openMenu(
            { Actions::Entry::action(u"lines-off"_s), Actions::Entry::action(u"lines-quiet"_s),
              Actions::Entry::action(u"lines-graph"_s), Actions::Entry::action(u"lines-trace"_s) },
            QPointF(x, y));
}

void Browser::clickRow(int row)
{
    if (row < 0 || row >= m_model->count())
        return;
    setCursor(row);
    if (m_prefs->singleClick())
        activate(row);
}

void Browser::doubleClickRow(int row)
{
    // With one click opening, the first click of a double-click already did.
    if (m_prefs->singleClick() || row < 0 || row >= m_model->count())
        return;
    activate(row);
}

void Browser::trashTargets()
{
    const QStringList paths = targetPaths();
    if (paths.isEmpty())
        return;
    if (!m_prefs->isOn(QStringLiteral("askTrash"))) {
        m_ops->trash(paths);
        return;
    }
    const QString text = paths.size() == 1
            ? tr("Move “%1” to the trash?").arg(QFileInfo(paths.first()).fileName())
            : tr("Move %n items to the trash?", nullptr, int(paths.size()));
    ask(text, [this, paths] { m_ops->trash(paths); });
}

void Browser::ask(const QString &text, std::function<void()> yes)
{
    m_onYes = std::move(yes);
    m_question = text;
    emit questionChanged();
}

void Browser::answer(bool yes)
{
    if (m_question.isEmpty())
        return;
    const std::function<void()> run = std::exchange(m_onYes, { });
    m_question.clear();
    emit questionChanged();
    if (yes && run)
        run();
}

bool Browser::questionKey(int key, Qt::KeyboardModifiers mods)
{
    if (mods == Qt::NoModifier
        && (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Y))
        answer(true);
    else if (mods == Qt::NoModifier && (key == Qt::Key_Escape || key == Qt::Key_N))
        answer(false);
    // The question is in front; the other keys wait for its answer.
    return true;
}

void Browser::measureSidebar()
{
    QStringList names = namesOf(*m_places, Faira::PlacesModel::NameRole);
    names += namesOf(*m_pinned, Faira::PinnedModel::NameRole);
    names += namesOf(*m_drives, Faira::DrivesModel::NameRole);
    names += namesOf(*m_network, Faira::NetworkModel::NameRole);
    names.append(tr("Recent"));
    m_panes->measure(PaneWidths::Sidebar, names);
}

void Browser::measureColumns()
{
    // Only the automatic way needs them, and only the columns view shows them.
    if (m_paneWidths != QLatin1String("automatic") || m_view != Columns)
        return;
    QStringList names;
    for (FolderColumn *column : std::as_const(m_columns)) {
        const FolderModel *model = column->model();
        const int rows = std::min(model->count(), 5000);
        for (int row = 0; row < rows; ++row)
            names.append(model->nameAt(row));
    }
    m_panes->measure(PaneWidths::Column, names);
}
