// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphtooltippicture.h"

#include "thumbnailer.h"
#include "thumbnailprovider.h"

#include <QBrush>
#include <QMetaObject>
#include <QPainter>
#include <QPainterPath>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>

#include <algorithm>

GraphTooltipPicture::GraphTooltipPicture(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

GraphTooltipPicture::~GraphTooltipPicture()
{
    // After cancel() no answer runs; one already posted to this item goes with it.
    if (m_thumbnailer) {
        for (const quint64 ticket : std::as_const(m_open))
            m_thumbnailer->cancel(ticket);
    }
}

void GraphTooltipPicture::setPath(const QString &path)
{
    if (path == m_path)
        return;
    m_path = path;
    emit pathChanged();
    ask();
}

void GraphTooltipPicture::setRadius(qreal radius)
{
    radius = std::max<qreal>(0, radius);
    if (qFuzzyCompare(radius + 1, m_radius + 1))
        return;
    m_radius = radius;
    emit radiusChanged();
    // The corners are cut as the picture is made: ask again (from the cache by now).
    if (m_phase != QLatin1String("none"))
        ask();
}

std::shared_ptr<Faira::Thumbnailer> GraphTooltipPicture::thumbnailer()
{
    if (!m_thumbnailer) {
        if (QQmlEngine *engine = qmlEngine(this)) {
            const auto *provider = dynamic_cast<ThumbnailProvider *>(
                    engine->imageProvider(ThumbnailProvider::id()));
            if (provider)
                m_thumbnailer = provider->thumbnailer();
        }
    }
    return m_thumbnailer;
}

void GraphTooltipPicture::dropWaiting()
{
    if (m_ticket == 0)
        return;
    // Not started: dropped. Started: it ends into the cache and its answer is let go.
    if (m_thumbnailer && m_thumbnailer->cancelWaiting(m_ticket)) {
        m_open.remove(m_ticket);
        --*m_requests;
    }
    m_ticket = 0;
}

void GraphTooltipPicture::ask()
{
    dropWaiting();
    show(QImage());
    const std::shared_ptr<Faira::Thumbnailer> worker = m_path.isEmpty() ? nullptr : thumbnailer();
    if (!worker) {
        setPhase(QStringLiteral("none"));
        return;
    }
    setPhase(QStringLiteral("loading"));
    ++*m_requests;
    const qreal radius = m_radius;
    const std::shared_ptr<std::atomic<int>> requests = m_requests;
    // The ticket is known only once request() returns; the answer carries it from there.
    auto ticket = std::make_shared<std::atomic<quint64>>(0);
    const quint64 made = worker->request(
            m_path, LongSide, [this, radius, requests, ticket](const Faira::Thumbnail &thumbnail) {
                QImage image;
                if (thumbnail.status == Faira::Thumbnail::Status::Made)
                    image = rounded(thumbnail.image, radius);
                --*requests;
                // Delivered while cancel() would wait for it, so `this` is still there; the
                // event goes with the item if it is deleted before it runs.
                QMetaObject::invokeMethod(
                        this, [this, image, ticket] { receive(ticket->load(), image); },
                        Qt::QueuedConnection);
            });
    ticket->store(made);
    m_ticket = made;
    m_open.insert(made);
}

void GraphTooltipPicture::receive(quint64 ticket, const QImage &image)
{
    m_open.remove(ticket);
    if (ticket == 0 || ticket != m_ticket)
        return;
    m_ticket = 0;
    show(image);
    setPhase(image.isNull() ? QStringLiteral("none") : QStringLiteral("shown"));
}

void GraphTooltipPicture::show(const QImage &image)
{
    if (image.isNull() && m_image.isNull())
        return;
    m_image = image;
    m_imageChanged = true;
    setImplicitSize(image.width(), image.height());
    update();
}

void GraphTooltipPicture::setPhase(const QString &phase)
{
    if (phase == m_phase)
        return;
    m_phase = phase;
    emit phaseChanged();
}

QImage GraphTooltipPicture::rounded(const QImage &image, qreal radius)
{
    if (image.isNull())
        return image;
    const qreal r = std::min({ radius, image.width() / 2.0, image.height() / 2.0 });
    if (r <= 0)
        return image;
    QImage out(image.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter painter(&out);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(QPointF(0, 0), QSizeF(image.size())), r, r);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QBrush(image));
    painter.drawPath(shape);
    painter.end();
    return out;
}

QSGNode *GraphTooltipPicture::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(old);
    if (m_image.isNull()) {
        delete node;
        m_imageChanged = false;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
        m_imageChanged = true;
    }
    if (m_imageChanged) {
        node->setTexture(window()->createTextureFromImage(m_image));
        m_imageChanged = false;
    }
    node->setRect(QRectF(0, 0, width(), height()));
    return node;
}
