// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "graphlook.h"

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QList>
#include <QObject>
#include <QRectF>
#include <QSet>
#include <QStringList>

#include <memory>

namespace Faira {
class GraphFrame;
class Thumbnailer;
} // namespace Faira

// The preview cards of the 3D graph (Previews in the 3D graph: "Tooltip and cards"). Zoomed in
// (from FromZoom), the files nearest the camera that are on screen and have a thumbnail show it as
// a small card at their node: facing the viewer, scaled with the node's depth (SidePerRadius
// times its radius, at most LongestSide pixels on its long side), above the node so its label
// stays clear, with a thin border in the node's colour.
//
// Which nodes get a card (the set) follows their distance to the camera. A file joins when it is
// among the MostInSet nearest, taking an empty place or that of the farthest card when it is
// nearer by more than Margin; no card stays farther than a file on screen without one by more
// than that. The set is chosen for the view on screen and, while the zoom eases, for the view it
// eases to, so a file has its card as it comes on screen; files on screen come first, and
// KeptForScreen places are kept for them. A card whose node leaves the screen stays in the set
// but fades away there and comes back with it; after OffScreenLongestMs away it leaves.
//
// Cards fade in and out over FadeMs. A card fades in fully once it joins and is shown in full for
// FullAtLeastMs before it may leave; one that faded out from full is gone for GoneAtLeastMs before
// it may come back; and no node joins or leaves twice within SteadyMs. At most MostShown cards are
// seen at once, fading ones included: a fade out has to run ShortestFadeMs before it may be cut
// short to make room.
//
// The pictures come from the window's Thumbnailer (the grid's queue, cache and rules), made on
// its threads; at most Asking requests at once, for the Pool files nearest the camera on screen
// or just beyond it (as far as a view zoomed out to WiderView times this zoom shows). They are
// kept as textures, at most MostTextures and MostTextureBytes, the least recently used dropped
// first. A file removed is noticed within ExistsCheckMs and its card fades out.
//
// update() is called once the frame is made; everything here runs on the thread that owns it.
class GraphCards : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(GraphCards)

public:
    static constexpr int MostShown = 40;
    static constexpr int MostInSet = 20;
    static constexpr int MostTextures = 120;
    static constexpr qint64 MostTextureBytes = qint64(64) * 1024 * 1024;
    static constexpr double LongestSide = 96;
    static constexpr double SidePerRadius = 22;
    static constexpr double BorderWidth = 1.5;
    // Between the card's bottom and its node (or the middle of its label, whichever is higher).
    static constexpr double Gap = 3;
    static constexpr double FadeMs = 150;
    // A fade out cut short to make room is never shorter than this.
    static constexpr double ShortestFadeMs = 100;
    // A card shown in full stays at least this long before it may leave.
    static constexpr double FullAtLeastMs = 50;
    // A card that faded out from full stays gone at least this long before it may come back.
    static constexpr double GoneAtLeastMs = 50;
    // Places kept for files on screen when files about to come on screen join.
    static constexpr int KeptForScreen = 12;
    // Cards show from this zoom on (the opening view is 1, labels start at 1.6).
    static constexpr double FromZoom = 2.2;
    static constexpr double Margin = 1.1;
    // A card off screen this long leaves even when its place is not needed.
    static constexpr double OffScreenLongestMs = 2000;
    // A node joins or leaves the set at most once in this long from its change before the last.
    static constexpr double SteadyMs = 520;
    static constexpr int Asking = 8;
    // Pictures are made ready for the files on screen at this times the zoom too (see above).
    static constexpr double WiderView = 0.4;
    // Pictures are asked for the files nearest the camera, this many of them.
    static constexpr int Pool = 64;
    // The size class asked of the thumbnailer (the cache's normal size).
    static constexpr int Wanted = 128;
    static constexpr int ExistsCheckMs = 500;

    struct Card
    {
        int node = -1;
        QString path;
        QRectF box; // the picture as drawn, without the border
        double opacity = 0;
        bool inSet = false; // false while it fades out
        Faira::GraphRgb border;
        double distance = 0;
    };
    struct Eligible
    {
        int node = -1;
        double distance = 0;
    };

    explicit GraphCards(QObject *parent = nullptr);
    ~GraphCards() override;

    // The thumbnailer to ask; none means no cards.
    void setThumbnailer(std::shared_ptr<Faira::Thumbnailer> thumbnailer);
    bool hasThumbnailer() const { return bool(m_thumbnailer); }
    // Whether cards are shown at all ("nodes"); off, every card fades out and nothing is asked.
    void setEnabled(bool enabled);
    bool enabled() const { return m_enabled; }
    // A new graph: each node's path, and which are files. Forgets every card and picture.
    void setGraph(const QStringList &paths, const QList<bool> &files);

    // Moves the cards on to the frame just made, in a view of width x height at zoom, easing to
    // zoomTarget.
    void update(const Faira::GraphFrame &frame, double width, double height, double zoom,
                double zoomTarget);

    // The cards of the set (one faded away off screen at opacity 0) and those fading out, the
    // farthest first (so nearer ones lie on top).
    const QList<Card> &cards() const { return m_cards; }
    // Every file on screen in the last update whose picture is ready, nearest first.
    const QList<Eligible> &eligible() const { return m_eligible; }
    // The node whose card is under (x, y), the nearest card first; -1 for none.
    int cardAt(double x, double y) const;

    // The pictures kept: how many, their bytes, their nodes from least to most recently used.
    int textureCount() const { return int(m_lru.size()); }
    qint64 textureBytes() const { return m_bytes; }
    const QList<int> &textureNodes() const { return m_lru; }
    QImage image(int node) const { return m_images.value(node); }

signals:
    // A picture came; the next frame may show it.
    void pictureReady();

private:
    void ask(const QList<Eligible> &pool);
    void receive(quint64 generation, int node, const QImage &image, bool made);
    void keep(int node, const QImage &image);
    void forget(int node);
    void touch(int node);
    void checkFilesExist();
    void dropAll();

    std::shared_ptr<Faira::Thumbnailer> m_thumbnailer;
    bool m_enabled = false;
    QStringList m_paths;
    QList<bool> m_files;
    quint64 m_generation = 0;

    // The set: each member's node, and since when it has been off screen (-1 when on screen).
    QHash<int, double> m_set;
    // Fading out: node to the time its fade began.
    QHash<int, double> m_leaving;
    // Leaving cards that were shown in full when they left.
    QSet<int> m_leftFull;
    // Members fading in since they joined.
    QSet<int> m_rising;
    // When each member last came to full opacity.
    QHash<int, double> m_fullSince;
    // When each card that faded out from full was gone.
    QHash<int, double> m_goneAt;
    QHash<int, double> m_opacity;
    // Each node's change (join or leave) before the last, and its last; -1 for none.
    QHash<int, std::pair<double, double>> m_changes;
    QList<Card> m_cards;
    QList<Eligible> m_eligible;

    QHash<int, QImage> m_images;
    QList<int> m_lru;
    qint64 m_bytes = 0;
    QHash<int, quint64> m_asked; // node to ticket
    QSet<int> m_none; // nodes with no picture (or whose file is gone)

    QElapsedTimer m_clock;
    double m_last = -1;
    double m_lastExistsCheck = 0;
};
