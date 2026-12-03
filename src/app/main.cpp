// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "appearance.h"
#include "appwindow.h"
#include "browser.h"
#include "tabs.h"
#include "commandline.h"
#include "graphsample.h"
#include "themereport.h"
#include "translations.h"
#include "uicheck.h"

#include <QEventLoop>
#include <QGuiApplication>

#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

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

    if (line.graphSample) {
        // Bad input says so on one line and prints nothing else.
        const std::optional<double> position = GraphSample::positionFrom(line.samplePosition);
        const std::optional<double> zoom =
                line.sampleZoomGiven ? GraphSample::zoomFrom(line.sampleZoom) : 1.0;
        if (!position || !zoom) {
            std::fputs(!position ? "faira: the position must be a number from 0 to 1\n"
                                 : "faira: the zoom factor must be a number above 0\n",
                       stderr);
            return 2;
        }
        // The look is the one the window would show once the desktop's answers are in.
        Appearance appearance;
        if (!appearance.settled()) {
            QEventLoop wait;
            QObject::connect(&appearance, &Appearance::settledChanged, &wait, &QEventLoop::quit);
            wait.exec();
        }
        const QByteArray sample = GraphSample::json(appearance, *position, *zoom);
        std::fwrite(sample.constData(), 1, size_t(sample.size()), stdout);
        std::fputc('\n', stdout);
        return 0;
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
