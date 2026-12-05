// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "appearance.h"
#include "appwindow.h"
#include "browser.h"
#include "tabs.h"
#include "commandline.h"
#include "dates.h"
#include "themereport.h"
#include "translations.h"
#include "uicheck.h"
#include "uisession.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSGRendererInterface>

#include <cstdio>

#include <functional>
#include <memory>
#include <vector>

namespace {

// --print-dates <now> <time>...: one JSON line for each time, how a cell writes it against now and
// the exact form. Exit status 2, with one line on stderr, for a time that cannot be read.
int printDates(const QStringList &times)
{
    if (times.size() < 2) {
        std::fputs("faira: --print-dates needs the time taken as now and at least one more\n",
                   stderr);
        return 2;
    }
    QList<QDateTime> read;
    for (const QString &text : times) {
        const QDateTime when = QDateTime::fromString(text, Qt::ISODate);
        if (!when.isValid()) {
            std::fprintf(stderr, "faira: cannot read the time \"%s\"\n",
                         text.toLocal8Bit().constData());
            return 2;
        }
        read.append(when);
    }
    for (qsizetype i = 1; i < read.size(); ++i) {
        const QJsonObject line{ { QStringLiteral("cell"),
                                  Faira::Dates::cell(read.at(i), read.first()) },
                                { QStringLiteral("exact"), Faira::Dates::exact(read.at(i)) } };
        std::printf("%s\n", QJsonDocument(line).toJson(QJsonDocument::Compact).constData());
    }
    std::fflush(stdout);
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    // These runs show nothing, so they need no display; one chosen by the caller is kept.
    if (CommandLine::wantsNoDisplay(argc, argv) && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("faira"));
    QGuiApplication::setApplicationVersion(QStringLiteral(FAIRA_VERSION));
    // Matches faira.desktop, so the compositor pairs the window with its icon and name.
    QGuiApplication::setDesktopFileName(QStringLiteral("faira"));

    // The words of --help are already in the person's language.
    Translations::install();
    const CommandLine line = CommandLine::parse(QGuiApplication::arguments());

    if (line.printDates)
        return printDates(line.locations);

    if (!line.uiSession.isEmpty()) {
        // Drawn in software, so it runs the same with no GPU and no display.
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
        UiSession session;
        return session.run(line.uiSession);
    }

    if (line.printTheme || line.watchTheme) {
        Appearance appearance;
        ThemeReport report(appearance,
                           line.watchTheme ? ThemeReport::Mode::Watch : ThemeReport::Mode::Once);
        return app.exec();
    }

    // Must exist before the engine so that no warning during loading is missed.
    std::unique_ptr<UiCheck> check;
    if (line.checkUi)
        check = std::make_unique<UiCheck>(line.screenshot);

    AppWindow window;
    QQmlApplicationEngine &engine = window.engine();
    if (check)
        check->watch(engine);

    QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    // File > New Window: another window on the same folder, with its own tabs. Closing the
    // last one quits.
    std::vector<std::unique_ptr<AppWindow>> more;
    std::function<void(Tabs &)> offerNewWindows = [&](Tabs &tabs) {
        QObject::connect(
                &tabs, &Tabs::newWindowAsked, &app,
                [&](const QString &folder) {
                    auto another = std::make_unique<AppWindow>();
                    offerNewWindows(another->tabs());
                    another->load(folder);
                    more.push_back(std::move(another));
                },
                Qt::QueuedConnection);
    };
    offerNewWindows(window.tabs());
    // A tab for each location given, the first one active.
    window.load(line.locations);

    if (check) {
        if (line.timeStart)
            check->timeFolder(&window.browser());
        return check->run(engine);
    }
    if (!window.window())
        return 1;
    // The search index: on the first run the indexer service is started and makes it; after
    // that it follows the changes, and is started again whenever it is not running.
    Browser::startIndexer();
    return app.exec();
}
