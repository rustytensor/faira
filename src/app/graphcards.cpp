// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphcards.h"

#include "graphframe.h"
#include "thumbnailer.h"

#include <QFileInfo>
#include <QMetaObject>

#include <algorithm>
#include <cmath>

GraphCards::GraphCards(QObject *parent) : QObject(parent)
{
    m_clock.start();
}

GraphCards::~GraphCards()
{
    // After cancel() no answer runs; one already posted here goes with this object.
    if (m_thumbnailer) {
        for (const quint64 ticket : std::as_const(m_asked))
            m_thumbnailer->cancel(ticket);
    }
}

void GraphCards::setThumbnailer(std::shared_ptr<Faira::Thumbnailer> thumbnailer)
{
    if (thumbnailer == m_thumbnailer)
        return;
    dropAll();
    m_thumbnailer = std::move(thumbnailer);
}

void GraphCards::setEnabled(bool enabled)
{
    m_enabled = enabled;
}

void GraphCards::setGraph(const QStringList &paths, const QList<bool> &files)
{
    dropAll();
    m_paths = paths;
    m_files = files;
}

void GraphCards::dropAll()
{
    ++m_generation;
    if (m_thumbnailer) {
        for (const quint64 ticket : std::as_const(m_asked))
            m_thumbnailer->cancel(ticket);
    }
    m_asked.clear();
    m_set.clear();
    m_leaving.clear();
    m_opacity.clear();
    m_leftFull.clear();
    m_rising.clear();
    m_fullSince.clear();
    m_goneAt.clear();
    m_changes.clear();
    m_cards.clear();
    m_eligible.clear();
    m_images.clear();
    m_lru.clear();
    m_bytes = 0;
    m_none.clear();
}

void GraphCards::update(const Faira::GraphFrame &frame, double width, double height, double zoom,
                        double zoomTarget)
{
    const double now = double(m_clock.nsecsElapsed()) / 1e6;
    const double dt = m_last < 0 ? 0.0 : std::max(0.0, now - m_last);
    m_last = now;
    const int n = std::min<int>(frame.nodeCount(), int(m_paths.size()));
    // On screen now, at a zoom `scale` times this one: zooming moves every point away from the
    // middle of the view by that factor, and the camera does not move.
    const auto onScreenAt = [&](int node, double scale) {
        const QPointF at = frame.pointOf(node);
        const double x = width / 2 + (at.x() - width / 2) * scale;
        const double y = height / 2 + (at.y() - height / 2) * scale;
        return frame.drawn(node) && x >= 0 && y >= 0 && x <= width && y <= height;
    };
    const auto onScreen = [&](int node) { return onScreenAt(node, 1); };
    // While the zoom eases to its target, the cards are chosen for both views: a file coming on
    // screen has its card as it comes, and a card going off fades as it goes.
    const double ahead = zoom > 0 ? zoomTarget / zoom : 1;
    const auto seen = [&](int node) { return onScreen(node) || onScreenAt(node, ahead); };
    // Pictures are made ready for a wider view than this one, so a zoom out finds them there.
    const auto near = [&](int node) { return seen(node) || onScreenAt(node, WiderView); };
    const auto isFile = [&](int node) { return node >= 0 && node < n && m_files.at(node); };

    if (now - m_lastExistsCheck >= ExistsCheckMs) {
        m_lastExistsCheck = now;
        checkFilesExist();
    }

    // The files on screen nearest the camera: those whose picture is ready are eligible, the
    // others are asked for.
    QList<Eligible> pool;
    // The files seen (now or at the zoom ahead) whose picture is ready, nearest first: the set is
    // chosen among them.
    QList<Eligible> planned;
    // The MostInSet files nearest the camera whose picture is ready, on screen now and in the
    // view ahead: only they join.
    QSet<int> nearest;
    m_eligible.clear();
    // Pictures are asked for from the labels' zoom on, so they are ready when cards start.
    const bool on = m_enabled && m_thumbnailer && zoom >= FromZoom;
    if (m_enabled && m_thumbnailer && zoom >= Faira::GraphLook::LabelZoom) {
        for (int node = 0; node < n; ++node) {
            if (!isFile(node) || m_none.contains(node) || !near(node))
                continue;
            pool.append({ node, frame.distanceOf(node) });
        }
        std::sort(pool.begin(), pool.end(),
                  [](const Eligible &a, const Eligible &b) { return a.distance < b.distance; });
        for (const Eligible &e : std::as_const(pool)) {
            if (!m_images.contains(e.node) || !seen(e.node))
                continue;
            planned.append(e);
            if (onScreen(e.node))
                m_eligible.append(e);
        }
        // Among the nearest on screen now, or in the view the zoom eases to.
        for (qsizetype rank = 0; rank < planned.size() && rank < MostInSet; ++rank)
            nearest.insert(planned.at(rank).node);
        for (qsizetype rank = 0; rank < m_eligible.size() && rank < MostInSet; ++rank)
            nearest.insert(m_eligible.at(rank).node);
        if (pool.size() > Pool)
            pool.resize(Pool);
        ask(pool);
    }

    // The set. Off: everything leaves. On: each file outside, among the nearest, takes a place
    // (an empty one, or that of the farthest card when it is nearer by more than the margin).
    // A card whose node leaves the screen stays in the set but fades away there, holding no
    // place, and fades back when its node returns among the nearest (else it leaves, unseen);
    // after OffScreenLongestMs away it leaves.
    // A node changes (joins or leaves) at most once in SteadyMs counted from its change before
    // the last, so none goes in and out and in again quickly. A card shown in full leaves only
    // once its fade in has ended and fades out fully before it may come back; one that leaves
    // while faded (off screen) may come back at once.
    const auto changed = [&](int node) {
        auto found = m_changes.find(node);
        if (found == m_changes.end())
            found = m_changes.insert(node, { -1.0, -1.0 });
        found->first = found->second;
        found->second = now;
    };
    const auto steady = [&](int node) {
        const auto found = m_changes.constFind(node);
        return found == m_changes.cend() || found->first < 0 || now - found->first >= SteadyMs;
    };
    const auto opacityOf = [&](int node) { return m_opacity.value(node); };
    // A card shown in full stays so for a moment (several updates may run in one frame).
    const auto mayLeave = [&](int node) {
        const double opacity = opacityOf(node);
        const bool shownLongEnough =
                opacity >= 1 && now - m_fullSince.value(node, now) >= FullAtLeastMs;
        return (shownLongEnough || opacity <= 0) && steady(node);
    };
    const auto mayJoin = [&](int node) {
        return (!m_leaving.contains(node) || !m_leftFull.contains(node))
                && now - m_goneAt.value(node, -GoneAtLeastMs) >= GoneAtLeastMs && steady(node);
    };
    const auto leave = [&](int node) {
        m_set.remove(node);
        m_rising.remove(node);
        m_leaving.insert(node, now);
        if (opacityOf(node) >= 1)
            m_leftFull.insert(node);
        else
            m_leftFull.remove(node);
        changed(node);
    };
    QSet<int> ready;
    for (const Eligible &e : std::as_const(planned))
        ready.insert(e.node);
    // Cards seen now or about to be: members on screen (they fade in) or still fading away off
    // it, and cards leaving.
    const auto holding = [&](int node) {
        return (ready.contains(node) && onScreen(node)) || opacityOf(node) > 0
                || m_rising.contains(node);
    };
    const auto shown = [&] {
        int count = int(m_leaving.size());
        for (auto it = m_set.cbegin(); it != m_set.cend(); ++it)
            count += holding(it.key());
        return count;
    };
    // Makes room for one more card seen: fades out that have run long enough end now.
    const auto room = [&] {
        if (shown() < MostShown)
            return true;
        int oldest = -1;
        for (auto it = m_leaving.cbegin(); it != m_leaving.cend(); ++it) {
            if (now - it.value() >= ShortestFadeMs
                && (oldest < 0 || it.value() < m_leaving.value(oldest)))
                oldest = it.key();
        }
        if (oldest < 0)
            return false;
        m_leaving.remove(oldest);
        m_leftFull.remove(oldest);
        m_opacity.remove(oldest);
        return true;
    };
    if (!on) {
        for (const int node : m_set.keys())
            leave(node);
    } else {
        for (const int node : m_set.keys()) {
            if (!m_images.contains(node)) {
                leave(node);
                continue;
            }
            double &offSince = m_set[node];
            if (ready.contains(node)) {
                offSince = -1;
                // Faded away and coming back: only among the nearest, else it goes (unseen, so
                // at no cost).
                if (opacityOf(node) <= 0 && !m_rising.contains(node) && !nearest.contains(node)
                    && mayLeave(node))
                    leave(node);
            } else if (offSince < 0)
                offSince = now;
            else if (now - offSince >= OffScreenLongestMs && mayLeave(node))
                leave(node);
        }
        // Too many back on screen at once: the farthest of those still unseen go.
        for (qsizetype k = planned.size() - 1; k >= 0 && shown() > MostShown; --k) {
            const int node = planned.at(k).node;
            if (m_set.contains(node) && opacityOf(node) <= 0 && mayLeave(node))
                leave(node);
        }
        // Files on screen now first, nearest first; then those the zoom brings on screen.
        QList<Eligible> order = m_eligible;
        for (const Eligible &e : std::as_const(planned)) {
            if (!onScreen(e.node))
                order.append(e);
        }
        for (const Eligible &e : std::as_const(order)) {
            if (m_set.contains(e.node) || !mayJoin(e.node))
                continue;
            int places = 0;
            double most = 0;
            for (auto it = m_set.cbegin(); it != m_set.cend(); ++it) {
                if (!ready.contains(it.key()))
                    continue;
                ++places;
                most = std::max(most, frame.distanceOf(it.key()));
            }
            // Only the nearest join, and none much farther than a file seen that has just
            // left and must fade out before it may come back.
            if (!nearest.contains(e.node))
                continue;
            bool behind = false;
            for (const int node : std::as_const(m_leftFull))
                behind = behind
                        || (ready.contains(node) && e.distance > frame.distanceOf(node) * Margin);
            if (behind)
                continue;
            int victim = -1;
            if (places >= MostInSet) {
                // Full: the farthest card on screen that is nearer than the farthest by less than
                // the margin, beyond this file by more than it, and free to leave, gives its place.
                // When none may leave yet and a card is that much farther, the file joins anyway
                // while there is room, so no card stays much farther than a file without one.
                double farthest = e.distance * Margin;
                for (auto it = m_set.cbegin(); it != m_set.cend(); ++it) {
                    if (!ready.contains(it.key()))
                        continue;
                    const double d = frame.distanceOf(it.key());
                    if (d > farthest && d * Margin >= most && mayLeave(it.key())) {
                        farthest = d;
                        victim = it.key();
                    }
                }
                if (victim < 0 && most <= e.distance * Margin)
                    continue;
            }
            // A file not on screen yet joins only while places stay free for those on screen.
            if (!onScreen(e.node) && shown() >= MostShown - KeptForScreen)
                continue;
            if (!room())
                break;
            if (victim >= 0)
                leave(victim);
            m_leaving.remove(e.node);
            m_leftFull.remove(e.node);
            m_set.insert(e.node, -1);
            m_rising.insert(e.node);
            changed(e.node);
        }
        // No card stays much farther than a file on screen without one: when that file may not
        // join yet, the cards beyond it leave instead, once they may.
        double nearestOutside = -1;
        for (const Eligible &e : std::as_const(m_eligible)) {
            if (!m_set.contains(e.node)) {
                nearestOutside = e.distance;
                break;
            }
        }
        if (nearestOutside >= 0) {
            for (const int node : m_set.keys()) {
                if (ready.contains(node) && onScreen(node)
                    && frame.distanceOf(node) > nearestOutside * Margin && mayLeave(node))
                    leave(node);
            }
        }
        // Over the limit (files that joined while the card to go could not leave yet): the
        // farthest card on screen leaves once it may, one a frame. Every card left is nearer.
        int places = 0;
        int farthest = -1;
        for (auto it = m_set.cbegin(); it != m_set.cend(); ++it) {
            places += ready.contains(it.key());
            if (ready.contains(it.key())
                && (farthest < 0 || frame.distanceOf(it.key()) > frame.distanceOf(farthest)))
                farthest = it.key();
        }
        if (places > MostInSet && farthest >= 0 && opacityOf(farthest) >= 1 && mayLeave(farthest))
            leave(farthest);
    }

    // The fades: leaving cards and members off screen fade out, members on screen in. Then the cards drawn; leaving cards use their picture
    // before members, so the members are the most recently used.
    const double step = dt / FadeMs;
    for (auto it = m_leaving.begin(); it != m_leaving.end();) {
        double &opacity = m_opacity[it.key()];
        opacity = std::max(0.0, opacity - step);
        if (opacity <= 0) {
            m_opacity.remove(it.key());
            if (m_leftFull.remove(it.key()))
                m_goneAt.insert(it.key(), now);
            it = m_leaving.erase(it);
        } else {
            ++it;
        }
    }
    // A card fading in after it joined goes on to full before anything else.
    for (const int node : m_set.keys()) {
        const double opacity = opacityOf(node);
        // One coming on screen fades back in only while places stay free for those on it.
        const bool back = ready.contains(node)
                && (onScreen(node) || opacity > 0 || shown() < MostShown - KeptForScreen);
        if (m_rising.contains(node) || back) {
            m_opacity[node] = std::min(1.0, opacity + step);
            if (m_opacity[node] >= 1) {
                m_rising.remove(node);
                if (opacity < 1)
                    m_fullSince.insert(node, now);
            }
        } else if (opacity < 1 || now - m_fullSince.value(node, now) >= FullAtLeastMs) {
            // A card just come to full stays so a moment first (see mayLeave).
            m_opacity[node] = std::max(0.0, opacity - step);
        }
    }
    m_cards.clear();
    const auto add = [&](int node, bool inSet) {
        const QImage image = m_images.value(node);
        const double opacity = opacityOf(node);
        if (image.isNull() || (!inSet && opacity <= 0))
            return;
        Card card;
        card.node = node;
        card.path = m_paths.at(node);
        card.inSet = inSet;
        card.opacity = opacity;
        card.border = frame.colourOf(node);
        card.distance = frame.distanceOf(node);
        const double radius = frame.baseRadiusOf(node);
        const double side = std::min(LongestSide, SidePerRadius * radius);
        const double scale = side / std::max(image.width(), image.height());
        const double w = image.width() * scale;
        const double h = image.height() * scale;
        const QPointF at = frame.pointOf(node);
        const double bottom =
                at.y() - std::max(radius, Faira::GraphLook::LabelHalfHeight) - Gap - BorderWidth;
        card.box = QRectF(at.x() - w / 2, bottom - h, w, h);
        m_cards.append(card);
    };
    for (const int node : m_leaving.keys()) {
        touch(node);
        add(node, false);
    }
    for (const int node : m_set.keys()) {
        touch(node);
        add(node, true);
    }
    std::sort(m_cards.begin(), m_cards.end(),
              [](const Card &a, const Card &b) { return a.distance > b.distance; });
}

void GraphCards::ask(const QList<Eligible> &pool)
{
    // Requests for files that fell out of the pool are dropped if they have not started.
    QSet<int> wanted;
    for (const Eligible &e : pool)
        wanted.insert(e.node);
    for (auto it = m_asked.begin(); it != m_asked.end();) {
        if (!wanted.contains(it.key()) && m_thumbnailer->cancelWaiting(it.value()))
            it = m_asked.erase(it);
        else
            ++it;
    }
    for (const Eligible &e : pool) {
        if (m_asked.size() >= Asking)
            break;
        if (m_images.contains(e.node) || m_asked.contains(e.node))
            continue;
        const quint64 generation = m_generation;
        const int node = e.node;
        const quint64 ticket = m_thumbnailer->request(
                m_paths.at(node), Wanted, [this, generation, node](const Faira::Thumbnail &t) {
                    const bool made = t.status == Faira::Thumbnail::Status::Made;
                    const QImage image = made ? t.image : QImage();
                    QMetaObject::invokeMethod(
                            this,
                            [this, generation, node, image, made] {
                                receive(generation, node, image, made);
                            },
                            Qt::QueuedConnection);
                });
        m_asked.insert(node, ticket);
    }
}

void GraphCards::receive(quint64 generation, int node, const QImage &image, bool made)
{
    if (generation != m_generation)
        return;
    m_asked.remove(node);
    if (!made || image.isNull()) {
        m_none.insert(node);
        return;
    }
    keep(node, image.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    emit pictureReady();
}

void GraphCards::keep(int node, const QImage &image)
{
    forget(node);
    m_images.insert(node, image);
    m_lru.append(node);
    m_bytes += image.sizeInBytes();
    // The least recently used go first; a card drawn is never among them (each frame uses its
    // picture, and there are far fewer cards than places).
    while (!m_lru.isEmpty() && (m_lru.size() > MostTextures || m_bytes > MostTextureBytes)) {
        const int oldest = m_lru.first();
        if (m_set.contains(oldest) || m_leaving.contains(oldest))
            break;
        forget(oldest);
    }
}

void GraphCards::forget(int node)
{
    const auto found = m_images.constFind(node);
    if (found == m_images.cend())
        return;
    m_bytes -= found->sizeInBytes();
    m_images.erase(found);
    m_lru.removeOne(node);
}

void GraphCards::touch(int node)
{
    if (m_lru.removeOne(node))
        m_lru.append(node);
}

int GraphCards::cardAt(double x, double y) const
{
    // Drawn farthest first, so the nearest card under the point is the last one.
    for (qsizetype k = m_cards.size() - 1; k >= 0; --k) {
        const Card &card = m_cards.at(k);
        if (card.inSet
            && card.box.adjusted(-BorderWidth, -BorderWidth, BorderWidth, BorderWidth)
                       .contains(QPointF(x, y)))
            return card.node;
    }
    return -1;
}

void GraphCards::checkFilesExist()
{
    // The cards only, a few dozen files at most. A file gone fades out and gets no card again.
    const double now = double(m_clock.nsecsElapsed()) / 1e6;
    for (const int node : m_set.keys()) {
        if (node < m_paths.size() && !QFileInfo::exists(m_paths.at(node))) {
            m_set.remove(node);
            m_leaving.insert(node, now);
            m_none.insert(node);
        }
    }
}
