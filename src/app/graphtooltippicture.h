// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QImage>
#include <QQuickItem>
#include <QSet>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

#include <atomic>
#include <memory>

namespace Faira {
class Thumbnailer;
}

// The picture in the 3D graph's tooltip: the thumbnail of the file the tooltip is about, at most
// LongSide pixels on its long side (a smaller picture at its own size), its corners rounded to
// `radius`. It comes from the window's Thumbnailer, so the graph shares the grid's queue, cache
// and rules, and it is made and rounded on the thumbnailer's threads, never on this one.
//
// The item is empty (0 x 0) until the picture is ready: the tooltip shows its text at once and
// grows when the picture comes. Pointing at another file drops the request for the one before if
// no worker has taken it yet; one already being made finishes into the cache. So pointing quickly
// over many files keeps at most one request waiting beside the thumbnailer's workers.
class GraphTooltipPicture : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_DISABLE_COPY_MOVE(GraphTooltipPicture)
    // The file to show; empty for none (a folder, previews off).
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    // The corners' radius in pixels.
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    // "none" (no picture will come for this file), "loading" or "shown".
    Q_PROPERTY(QString phase READ phase NOTIFY phaseChanged)
    // This item's requests waiting or being made now.
    Q_PROPERTY(int requests READ requests NOTIFY phaseChanged)

public:
    // The long side asked for: the freedesktop cache's large size.
    static constexpr int LongSide = 256;

    explicit GraphTooltipPicture(QQuickItem *parent = nullptr);
    ~GraphTooltipPicture() override;

    QString path() const { return m_path; }
    void setPath(const QString &path);
    qreal radius() const { return m_radius; }
    void setRadius(qreal radius);
    QString phase() const { return m_phase; }
    int requests() const { return m_requests->load(); }

    // `image` with its corners cut to `radius` (antialiased), as the tooltip draws it.
    static QImage rounded(const QImage &image, qreal radius);

signals:
    void pathChanged();
    void radiusChanged();
    void phaseChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;

private:
    std::shared_ptr<Faira::Thumbnailer> thumbnailer();
    void ask();
    void dropWaiting();
    void receive(quint64 ticket, const QImage &image);
    void setPhase(const QString &phase);
    void show(const QImage &image);

    QString m_path;
    qreal m_radius = 0;
    QString m_phase = QStringLiteral("none");
    // The request for the file shown now (0 for none), and every request not answered yet.
    quint64 m_ticket = 0;
    QSet<quint64> m_open;
    // Counted down on the thumbnailer's thread as each request ends.
    std::shared_ptr<std::atomic<int>> m_requests = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<Faira::Thumbnailer> m_thumbnailer;
    QImage m_image;
    bool m_imageChanged = false;
};
