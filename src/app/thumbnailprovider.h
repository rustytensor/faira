// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include <QDateTime>
#include <QQuickAsyncImageProvider>
#include <QString>

#include <memory>

namespace Faira {
class Thumbnailer;
}

// Serves thumbnails to QML Image items as image://thumbnail/... The work is done by a
// Faira::Thumbnailer on its worker threads; an Image whose tile leaves the screen drops its
// request before it starts. sourceFor() makes the address, so QML never builds one itself.
class ThumbnailProvider : public QQuickAsyncImageProvider
{
public:
    explicit ThumbnailProvider(std::shared_ptr<Faira::Thumbnailer> thumbnailer);

    // The name the engine knows the provider by.
    static QString id() { return QStringLiteral("thumbnail"); }

    // The Image source for the thumbnail of `path`. The modified time is part of it, so a file
    // that changes is asked for again rather than taken from the engine's own image cache.
    static QString sourceFor(const QString &path, const QDateTime &modified);

    QQuickImageResponse *requestImageResponse(const QString &id,
                                              const QSize &requestedSize) override;

    // The thumbnailer behind it, for items that ask for thumbnails themselves (the graph's
    // tooltip), so every view shares one queue and one cache.
    std::shared_ptr<Faira::Thumbnailer> thumbnailer() const { return m_thumbnailer; }

private:
    std::shared_ptr<Faira::Thumbnailer> m_thumbnailer;
};
