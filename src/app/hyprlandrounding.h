// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QByteArray>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>

#include <optional>

// The corner radius of Hyprland's windows (decoration:rounding), so Faira's own corners match
// the desktop's. Asked of hyprctl at start, and again whenever Hyprland says on its event socket
// that it read its configuration again (a theme switch or an edit reaches the rounding that way).
// If the socket closes, it is opened again and the rounding asked again. Without Hyprland, or
// when hyprctl gives no usable answer, the radius is DefaultRadius.
class HyprlandRounding : public QObject
{
    Q_OBJECT

public:
    // The radius used anywhere but on Hyprland.
    static constexpr int DefaultRadius = 8;

    explicit HyprlandRounding(QObject *parent = nullptr);
    ~HyprlandRounding() override;

    int radius() const { return m_radius; }
    // Whether radius() is Hyprland's own answer.
    bool fromHyprland() const { return m_fromHyprland; }
    // Whether the first answer is in (at once without Hyprland).
    bool settled() const { return m_settled; }

    // The rounding in hyprctl's JSON answer ({"int": N, ...}), or nothing for an answer that
    // is not one.
    static std::optional<int> parseAnswer(const QByteArray &json);

signals:
    void changed();
    void settledChanged();

private:
    void ask();
    void answered(std::optional<int> value);
    void connectEvents();
    void readEvents();

    QString m_socket;
    QProcess m_process;
    // A hyprctl that hangs is stopped, so one bad answer never blocks the next.
    QTimer m_timeout;
    // Runs only while the event socket is closed.
    QTimer m_reconnect;
    QLocalSocket m_events;
    // Asked again while an answer was on its way: that answer may already be old.
    bool m_again = false;
    int m_radius = DefaultRadius;
    bool m_fromHyprland = false;
    bool m_settled = false;
};
