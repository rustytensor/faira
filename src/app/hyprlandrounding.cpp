// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "hyprlandrounding.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

#include <utility>

namespace {

// hyprctl answers in milliseconds; a second means it is stuck.
constexpr int askTimeoutMs = 1000;
// How long after the event socket closed it is opened again.
constexpr int reconnectMs = 1000;

} // namespace

HyprlandRounding::HyprlandRounding(QObject *parent) : QObject(parent)
{
    const QString signature = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (signature.isEmpty()) {
        m_settled = true;
        return;
    }
    m_socket = qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/hypr/") + signature
            + QStringLiteral("/.socket2.sock");

    m_timeout.setSingleShot(true);
    m_timeout.setInterval(askTimeoutMs);
    connect(&m_timeout, &QTimer::timeout, &m_process, &QProcess::kill);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // A start that failed is followed by no finished().
        if (error == QProcess::FailedToStart) {
            m_timeout.stop();
            m_again = false;
            answered(std::nullopt);
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_timeout.stop();
        const QByteArray out = m_process.readAllStandardOutput();
        if (std::exchange(m_again, false)) {
            ask();
            return;
        }
        answered(code == 0 && status == QProcess::NormalExit ? parseAnswer(out) : std::nullopt);
    });

    m_reconnect.setSingleShot(true);
    m_reconnect.setInterval(reconnectMs);
    connect(&m_reconnect, &QTimer::timeout, this, &HyprlandRounding::connectEvents);
    connect(&m_events, &QLocalSocket::readyRead, this, &HyprlandRounding::readEvents);
    connect(&m_events, &QLocalSocket::connected, this, [this] {
        // Anything may have changed while the socket was closed.
        if (m_settled)
            ask();
    });
    connect(&m_events, &QLocalSocket::disconnected, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_events, &QLocalSocket::errorOccurred, this, [this] {
        if (m_events.state() == QLocalSocket::UnconnectedState)
            m_reconnect.start();
    });

    ask();
    connectEvents();
}

HyprlandRounding::~HyprlandRounding()
{
    // Ending a read here must not start another, nor reach members already gone.
    disconnect(&m_process, nullptr, this, nullptr);
    disconnect(&m_events, nullptr, this, nullptr);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(askTimeoutMs);
    }
}

std::optional<int> HyprlandRounding::parseAnswer(const QByteArray &json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isObject())
        return std::nullopt;
    const QJsonValue value = document.object().value(QLatin1String("int"));
    if (!value.isDouble())
        return std::nullopt;
    const double number = value.toDouble();
    // A radius is a whole, sane number of pixels.
    if (number < 0 || number > 1000 || number != double(int(number)))
        return std::nullopt;
    return int(number);
}

void HyprlandRounding::ask()
{
    if (m_process.state() != QProcess::NotRunning) {
        m_again = true;
        return;
    }
    const QString hyprctl = QStandardPaths::findExecutable(QStringLiteral("hyprctl"));
    if (hyprctl.isEmpty()) {
        answered(std::nullopt);
        return;
    }
    m_process.start(hyprctl,
                    { QStringLiteral("-j"), QStringLiteral("getoption"),
                      QStringLiteral("decoration:rounding") });
    m_timeout.start();
}

void HyprlandRounding::answered(std::optional<int> value)
{
    const int radius = value.value_or(DefaultRadius);
    const bool fromHyprland = value.has_value();
    const bool wasSettled = std::exchange(m_settled, true);
    if (radius != m_radius || fromHyprland != m_fromHyprland) {
        m_radius = radius;
        m_fromHyprland = fromHyprland;
        emit changed();
    }
    if (!wasSettled)
        emit settledChanged();
}

void HyprlandRounding::connectEvents()
{
    if (m_events.state() != QLocalSocket::UnconnectedState)
        return;
    m_events.connectToServer(m_socket, QIODevice::ReadOnly);
}

void HyprlandRounding::readEvents()
{
    bool reloaded = false;
    while (m_events.canReadLine())
        reloaded |= m_events.readLine().startsWith("configreloaded>>");
    if (reloaded)
        ask();
}
