// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>

class Browser;
class QQmlApplicationEngine;
class QQuickWindow;

// Backs "faira --check-ui": proves the main window loads and draws, and that QML is
// quiet while it does. A build check can run it without a display (offscreen platform).
class UiCheck : public QObject
{
    Q_OBJECT

public:
    // Starts counting QML warnings. Create it before the engine and keep it alive until run()
    // returns; only one may exist at a time. With a screenshot file, the window is shown at
    // ScreenshotSize and what it shows is saved there as a PNG image when the check ends.
    explicit UiCheck(const QString &screenshot = QString());
    ~UiCheck() override;

    // Also count the warnings the engine reports itself. Call before loading.
    void watch(QQmlApplicationEngine &engine);

    // Call after loading. Waits for the first frame and returns the exit code:
    // 0 when the window was shown with no QML warning.
    int run(QQmlApplicationEngine &engine);

    // For "--time-start": wait instead for the first frame drawn once the browser's folder is
    // read, then print on standard output how long after the start that was:
    //     first-frame <ms> ms, <n> files
    void timeFolder(Browser *browser) { m_browser = browser; }

    // The size of the window in a screenshot, in logical pixels.
    static constexpr int ScreenshotWidth = 1200;
    static constexpr int ScreenshotHeight = 800;

private:
    void frameDone(QQuickWindow *window);
    void finish(QQuickWindow *window, bool shown);

    QString m_screenshot;
    bool m_done = false;
    Browser *m_browser = nullptr;
    bool m_folderSeen = false;
    QElapsedTimer m_clock;
};
