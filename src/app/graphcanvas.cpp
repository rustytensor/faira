// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#include "graphcanvas.h"

#include "thumbnailprovider.h"

#include <QFontMetricsF>
#include <QGlyphRun>
#include <QHoverEvent>
#include <QImage>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QQuickWindow>
#include <QRawFont>
#include <QSet>
#include <QSGGeometryNode>
#include <QSGImageNode>
#include <QSGOpacityNode>
#include <QSGTextNode>
#include <QSGTexture>
#include <QSGVertexColorMaterial>
#include <QTextLayout>
#include <QWheelEvent>
#include <QQmlEngine>
#include <QSGRectangleNode>

#include <algorithm>
#include <cstring>

namespace {

// A press that moves less than this is a click, not a drag.
constexpr double ClickSlack = 4;

QColor colourOf(const Faira::GraphRgb &rgb, double alpha = 1)
{
    QColor c = QColor::fromRgb(rgb.r, rgb.g, rgb.b);
    c.setAlphaF(float(std::clamp(alpha, 0.0, 1.0)));
    return c;
}

Faira::GraphRgb rgbOf(const QColor &colour)
{
    return { colour.red(), colour.green(), colour.blue() };
}

// The scene graph's nodes of the canvas: the triangles, the labels' halos, then the bright and
// the dim labels. The halos' textures are kept per name for as long as the font, the sky's colour
// and the screen's pixel ratio stay the same (haloKey).
class CanvasNode : public QSGNode
{
public:
    // A name's halo: its texture and where its top left lies from the text layout's position.
    struct Halo
    {
        QSGTexture *texture = nullptr;
        QPointF offset;
    };

    // A card's picture on the graphics card, and the image it was made from.
    struct CardTexture
    {
        QSGTexture *texture = nullptr;
        qint64 key = 0;
    };

    ~CanvasNode() override
    {
        clearHalos();
        clearCards();
    }
    void clearCards()
    {
        for (const CardTexture &card : std::as_const(cardTextures))
            delete card.texture;
        cardTextures.clear();
    }
    void clearHalos()
    {
        for (const Halo &halo : std::as_const(haloTextures))
            delete halo.texture;
        haloTextures.clear();
    }

    QSGGeometryNode *shapes = nullptr;
    QSGNode *cards = nullptr;
    QSGOpacityNode *halos = nullptr;
    QSGTextNode *bright = nullptr;
    QSGTextNode *dim = nullptr;
    QString haloKey;
    QHash<QString, Halo> haloTextures;
    QHash<int, CardTexture> cardTextures;
};

// A label's halo: the outline of its glyphs, LabelHaloWidth wide all round, filled in `colour`
// (opaque; the halos' node gives the opacity), drawn at `ratio` pixels per point. `at` is set to
// where the image's top left goes relative to the text layout's position. Null for no glyphs.
QImage haloImage(const QTextLayout &layout, const QColor &colour, qreal ratio, QPointF *at)
{
    QPainterPath glyphs;
    for (const QGlyphRun &run : layout.glyphRuns()) {
        const QRawFont font = run.rawFont();
        const QList<quint32> indexes = run.glyphIndexes();
        const QList<QPointF> positions = run.positions();
        for (qsizetype i = 0; i < indexes.size() && i < positions.size(); ++i)
            glyphs.addPath(font.pathForGlyph(indexes.at(i)).translated(positions.at(i)));
    }
    if (glyphs.isEmpty())
        return { };
    QPainterPathStroker stroker;
    stroker.setWidth(2 * Faira::GraphLook::LabelHaloWidth);
    stroker.setJoinStyle(Qt::RoundJoin);
    stroker.setCapStyle(Qt::RoundCap);
    const QPainterPath outline = stroker.createStroke(glyphs);
    const QRectF bounds =
            outline.boundingRect().united(glyphs.boundingRect()).adjusted(-1, -1, 1, 1);
    QImage image((bounds.size() * ratio).toSize() + QSize(1, 1),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(ratio);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(-bounds.topLeft());
    painter.fillPath(outline, colour);
    painter.fillPath(glyphs, colour);
    painter.end();
    *at = bounds.topLeft();
    return image;
}

} // namespace

GraphCanvas::GraphCanvas(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    // Any fixed-pitch face until the QML around it hands in the theme's.
    m_labelFont.setStyleHint(QFont::TypeWriter);
    m_labelFont.setFixedPitch(true);
    m_labelFont.setPixelSize(Faira::GraphLook::LabelFontPx);
}

GraphCanvas::~GraphCanvas() = default;

void GraphCanvas::setColour(QColor &field, const QColor &colour)
{
    if (colour == field)
        return;
    field = colour;
    paletteSet();
}

void GraphCanvas::setEdgeAlpha(double alpha)
{
    alpha = std::clamp(alpha, 0.0, 1.0);
    if (alpha == m_edgeAlpha)
        return;
    m_edgeAlpha = alpha;
    paletteSet();
}

void GraphCanvas::setGlowAlpha(double alpha)
{
    alpha = std::clamp(alpha, 0.0, 1.0);
    if (alpha == m_glowAlpha)
        return;
    m_glowAlpha = alpha;
    paletteSet();
}

void GraphCanvas::setGraphStyle(const QString &name)
{
    const Faira::GraphStyle style = Faira::graphStyleNamed(name);
    if (style == m_style)
        return;
    m_style = style;
    paletteSet();
}

void GraphCanvas::setGraphPulses(const QString &name)
{
    const Faira::GraphPulseStyle style = Faira::graphPulsesNamed(name);
    if (style == m_pulseStyle)
        return;
    m_pulseStyle = style;
    // Turned off, the pulses travelling are dropped; turned on again, new ones start.
    if (style == Faira::GraphPulseStyle::Off)
        m_pulses.clear();
    paletteSet();
}

void GraphCanvas::setGraphEdges(const QString &name)
{
    const Faira::GraphEdgeShape shape = Faira::graphEdgesNamed(name);
    if (shape == m_edgeShape)
        return;
    m_edgeShape = shape;
    paletteSet();
}

void GraphCanvas::setTrunkInEdge(bool inEdge)
{
    if (inEdge == m_trunkInEdge)
        return;
    m_trunkInEdge = inEdge;
    paletteSet();
}

void GraphCanvas::paletteSet()
{
    m_frame.setPalette(palette());
    emit paletteChanged();
    prepare();
    update();
}

Faira::GraphPalette GraphCanvas::palette() const
{
    Faira::GraphPalette palette;
    palette.background = rgbOf(m_background);
    palette.rampStart = rgbOf(m_rampStart);
    palette.rampMiddle = rgbOf(m_rampMiddle);
    palette.rampEnd = rgbOf(m_rampEnd);
    palette.edge = rgbOf(m_edge);
    palette.pulse = rgbOf(m_pulse);
    palette.star = rgbOf(m_star);
    palette.labelBright = rgbOf(m_labelColor);
    palette.labelDim = rgbOf(m_labelDimColor);
    palette.selection = rgbOf(m_selection);
    palette.floor = rgbOf(m_floor);
    palette.edgeAlpha = m_edgeAlpha;
    palette.glowAlpha = m_glowAlpha;
    palette.style = m_style;
    palette.pulses = m_pulseStyle;
    palette.edges = m_edgeShape;
    palette.trunkInEdge = m_trunkInEdge;
    return palette;
}

void GraphCanvas::setLabelFamily(const QString &family)
{
    if (family == m_labelFont.family())
        return;
    m_labelFont.setFamily(family);
    labelFontSet();
}

void GraphCanvas::setLabelPixelSize(int pixels)
{
    if (pixels <= 0 || pixels == m_labelFont.pixelSize())
        return;
    m_labelFont.setPixelSize(pixels);
    labelFontSet();
}

void GraphCanvas::labelFontSet()
{
    // The laid-out names were measured in the old font.
    m_layouts.clear();
    emit labelFontChanged();
    prepare();
    update();
}

void GraphCanvas::setBuilder(Faira::GraphBuilder *builder)
{
    if (builder == m_builder)
        return;
    if (m_builder)
        disconnect(m_builder, nullptr, this, nullptr);
    m_builder = builder;
    if (m_builder)
        connect(m_builder, &Faira::GraphBuilder::built, this, &GraphCanvas::graphBuilt);
    emit builderChanged();
    graphBuilt();
}

void GraphCanvas::setSelected(int node)
{
    if (node == m_selected)
        return;
    m_selected = node;
    m_frameDirty = true;
    emit selectedChanged();
}

void GraphCanvas::setTooltipNode(int node)
{
    if (node == m_tooltipNode)
        return;
    m_tooltipNode = node;
    emit tooltipChanged();
    prepare();
    update();
}

void GraphCanvas::setTooltipSize(const QSizeF &size)
{
    if (size == m_tooltipSize)
        return;
    m_tooltipSize = size;
    emit tooltipChanged();
    prepare();
    update();
}

void GraphCanvas::setTooltipHovered(bool hovered)
{
    if (hovered == m_tooltipHovered)
        return;
    m_tooltipHovered = hovered;
    emit tooltipChanged();
    prepare();
    update();
}

void GraphCanvas::setTooltipPicture(GraphTooltipPicture *picture)
{
    if (picture == m_tooltipPicture)
        return;
    m_tooltipPicture = picture;
    emit tooltipChanged();
}

void GraphCanvas::setStill(bool still)
{
    if (still == m_motion.still())
        return;
    m_motion.setStill(still);
    emit stillChanged();
    prepare();
    update();
}

QRectF GraphCanvas::tooltipRect() const
{
    const Faira::GraphLook::Box box = m_frame.tooltip();
    if (box.isEmpty())
        return { };
    return QRectF(QPointF(box.left, box.top), QPointF(box.right, box.bottom));
}

void GraphCanvas::graphBuilt()
{
    const bool wasGrowing = m_growth.running();
    m_growth.stop();
    QList<Faira::GraphPoint> points;
    QList<int> sizes;
    QList<int> groups;
    QStringList names;
    QList<QPair<int, int>> edges;
    if (m_builder) {
        const Faira::GraphTree &tree = m_builder->tree();
        points = m_builder->layoutPositions();
        const int n = int(std::min<qsizetype>(tree.size(), points.size()));
        points.resize(n);
        sizes = m_builder->sizes();
        groups = m_builder->groups();
        names.reserve(n);
        for (int i = 0; i < n; ++i)
            names.append(tree.node(i).name);
        for (const auto &edge : tree.edges()) {
            if (edge.first < n && edge.second < n)
                edges.append(edge);
        }
    }
    m_frame.setGraph(points, sizes, groups, names, edges);
    QStringList paths;
    QList<bool> files;
    paths.reserve(points.size());
    files.reserve(points.size());
    for (int i = 0; i < int(points.size()); ++i) {
        paths.append(m_builder ? m_builder->pathOf(i) : QString());
        files.append(m_builder && !m_builder->isFolder(i));
    }
    m_cards.setGraph(paths, files);
    m_flash.resize(int(points.size()));
    m_pulses.setEdges(edges);
    m_layouts.clear();
    m_hover = -1;
    m_frameDirty = true;
    if (wasGrowing)
        emit growthChanged();
    prepare();
    update();
}

int GraphCanvas::shownCount() const
{
    return m_growth.running() ? m_growth.shownCount() : m_frame.nodeCount();
}

void GraphCanvas::advance(double ms)
{
    const double dt = std::clamp(ms, 0.0, Faira::GraphMotion::LongestStepMs);
    m_time += dt;
    m_motion.step(dt);
    m_flash.fade(dt);
    // With pulses off nothing about them is worked out at all.
    if (m_pulseStyle != Faira::GraphPulseStyle::Off)
        m_pulses.step(dt, &m_flash);
    m_sky.step(dt);
    if (m_growth.running()) {
        const QString before = m_growth.caption();
        const int shownBefore = m_growth.shownCount();
        if (m_growth.finished()) {
            m_growthHeld += dt;
            if (m_growthHeld >= GrowthHoldMs) {
                m_growth.stop();
                emit growthChanged();
            }
        } else {
            m_growth.step(dt, &m_flash);
            if (m_growth.caption() != before || m_growth.shownCount() != shownBefore)
                emit growthChanged();
        }
    }
    prepare();
    // The node under a mouse that stays still changes as the graph turns.
    if (m_hovering)
        setHover(nodeAt(m_hoverAt.x(), m_hoverAt.y()));
    update();
    emit advanced();
}

void GraphCanvas::setCardsShown(bool shown)
{
    if (shown == m_cards.enabled())
        return;
    // The window's thumbnailer, so the cards share the grid's queue and cache.
    if (shown && !m_cards.hasThumbnailer()) {
        if (QQmlEngine *engine = qmlEngine(this)) {
            if (const auto *provider = dynamic_cast<ThumbnailProvider *>(
                        engine->imageProvider(ThumbnailProvider::id())))
                m_cards.setThumbnailer(provider->thumbnailer());
        }
    }
    m_cards.setEnabled(shown);
    emit cardsShownChanged();
    prepare();
    update();
}

QStringList GraphCanvas::layers() const
{
    QStringList layers;
    if (m_frame.drawnStars() > 0)
        layers.append(QStringLiteral("sky"));
    if (m_frame.drawnGridLines() > 0)
        layers.append(QStringLiteral("floor"));
    if (m_frame.drawnEdges() > 0)
        layers.append(QStringLiteral("edges"));
    if (m_frame.drawnPulses() > 0)
        layers.append(QStringLiteral("pulses"));
    if (m_frame.drawnNodes() > 0)
        layers.append(QStringLiteral("nodes"));
    if (m_cards.enabled())
        layers.append(QStringLiteral("cards"));
    layers.append(QStringLiteral("labels"));
    return layers;
}

void GraphCanvas::prepare()
{
    QElapsedTimer clock;
    clock.start();
    Faira::GraphFrame::View view;
    view.width = width();
    view.height = height();
    view.rotY = m_motion.rotY();
    view.rotX = m_motion.rotX();
    view.zoom = m_motion.zoom();
    view.timeMs = m_time;
    view.selected = m_selected;
    view.tooltipNode = m_tooltipNode;
    view.tooltipWidth = m_tooltipSize.width();
    view.tooltipHeight = m_tooltipSize.height();
    view.tooltipClearsLabels = m_tooltipHovered;
    const bool pulsing = m_pulseStyle != Faira::GraphPulseStyle::Off;
    m_frame.prepare(view, &m_flash, pulsing ? &m_pulses : nullptr, &m_sky,
                    m_growth.running() ? &m_growth : nullptr,
                    [this](const QString &text) { return measure(text); });
    m_cards.update(m_frame, width(), height(), m_motion.zoom(), m_motion.zoomTarget());
    for (const Faira::GraphLook::Label &label : m_frame.labels())
        layoutFor(label.text);
    m_times.append(double(clock.nsecsElapsed()) / 1e6);
    if (m_times.size() > TimesKept)
        m_times.remove(0, m_times.size() - TimesKept);
    m_frameDirty = true;
    ++m_revision;
    emit framed();
}

double GraphCanvas::measure(const QString &text)
{
    QTextLayout *layout = layoutFor(text);
    return layout->lineCount() > 0 ? layout->lineAt(0).naturalTextWidth() : 0.0;
}

QTextLayout *GraphCanvas::layoutFor(const QString &text)
{
    auto found = m_layouts.find(text);
    if (found != m_layouts.end())
        return found->get();
    auto layout = std::make_shared<QTextLayout>(text, m_labelFont);
    layout->setCacheEnabled(true);
    layout->beginLayout();
    QTextLine line = layout->createLine();
    if (line.isValid()) {
        line.setLineWidth(1e6);
        line.setPosition(QPointF(0, 0));
    }
    layout->endLayout();
    // Names come and go with the folder shown; the cache never grows past a few screens of them.
    if (m_layouts.size() > 4000)
        m_layouts.clear();
    return m_layouts.insert(text, layout)->get();
}

QPointF GraphCanvas::screenPointOf(int node) const
{
    return m_frame.pointOf(node);
}

int GraphCanvas::nodeAt(qreal x, qreal y) const
{
    // Cards lie over the nodes.
    if (const int card = m_cards.cardAt(x, y); card >= 0)
        return card;
    return m_frame.nodeAt(x, y);
}

void GraphCanvas::watchItGrow()
{
    if (!m_builder || m_frame.nodeCount() == 0)
        return;
    m_motion.touch();
    m_growthHeld = 0;
    m_growth.start(m_builder->bornTimes());
    m_growth.seek(0, &m_flash);
    emit growthChanged();
    prepare();
    update();
}

void GraphCanvas::seekGrowth(double ms)
{
    if (!m_growth.running())
        return;
    m_growthHeld = 0;
    m_growth.seek(ms, &m_flash);
    emit growthChanged();
    prepare();
    update();
}

void GraphCanvas::stopGrowth()
{
    if (!m_growth.running())
        return;
    m_growth.stop();
    emit growthChanged();
    prepare();
    update();
}

void GraphCanvas::setHover(int node)
{
    if (node == m_hover)
        return;
    m_hover = node;
    emit hovered(node);
}

void GraphCanvas::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        m_sky.build(newGeometry.width(), newGeometry.height());
        prepare();
        update();
    }
}

void GraphCanvas::mousePressEvent(QMouseEvent *event)
{
    m_motion.press();
    m_pressAt = m_dragAt = event->position();
    m_dragged = false;
    event->accept();
}

void GraphCanvas::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF at = event->position();
    if (!m_dragged && QLineF(at, m_pressAt).length() < ClickSlack)
        return;
    m_dragged = true;
    m_motion.dragBy(at.x() - m_dragAt.x(), at.y() - m_dragAt.y());
    m_dragAt = at;
    event->accept();
}

void GraphCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    m_motion.release();
    if (!m_dragged)
        emit clicked(nodeAt(event->position().x(), event->position().y()));
    event->accept();
}

void GraphCanvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    m_motion.touch();
    emit activated(nodeAt(event->position().x(), event->position().y()));
    event->accept();
}

void GraphCanvas::hoverMoveEvent(QHoverEvent *event)
{
    m_motion.touch();
    m_hovering = true;
    m_hoverAt = event->position();
    setHover(nodeAt(m_hoverAt.x(), m_hoverAt.y()));
}

void GraphCanvas::hoverLeaveEvent(QHoverEvent *)
{
    m_hovering = false;
    setHover(-1);
}

void GraphCanvas::wheelEvent(QWheelEvent *event)
{
    // A browser's deltaY is the other way round from Qt's angle: up (away) is negative there.
    m_motion.wheel(-event->angleDelta().y());
    event->accept();
}

QSGNode *GraphCanvas::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *root = static_cast<CanvasNode *>(old);
    if (!root) {
        root = new CanvasNode;
        root->shapes = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0, 0,
                                         QSGGeometry::UnsignedIntType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        root->shapes->setGeometry(geometry);
        root->shapes->setFlag(QSGNode::OwnsGeometry);
        root->shapes->setMaterial(new QSGVertexColorMaterial);
        root->shapes->setFlag(QSGNode::OwnsMaterial);
        root->appendChildNode(root->shapes);
        root->cards = new QSGNode;
        root->appendChildNode(root->cards);
        root->halos = new QSGOpacityNode;
        root->appendChildNode(root->halos);
        root->bright = window()->createTextNode();
        root->dim = window()->createTextNode();
        root->appendChildNode(root->bright);
        root->appendChildNode(root->dim);
        m_frameDirty = true;
    }
    if (!m_frameDirty)
        return root;
    m_frameDirty = false;

    static_assert(sizeof(Faira::GraphVertex) == sizeof(QSGGeometry::ColoredPoint2D));
    QSGGeometry *geometry = root->shapes->geometry();
    const auto &vertices = m_frame.vertices();
    const auto &indices = m_frame.indices();
    geometry->allocate(int(vertices.size()), int(indices.size()));
    if (!vertices.empty())
        std::memcpy(geometry->vertexData(), vertices.data(),
                    vertices.size() * sizeof(Faira::GraphVertex));
    if (!indices.empty())
        std::memcpy(geometry->indexData(), indices.data(), indices.size() * sizeof(quint32));
    root->shapes->markDirty(QSGNode::DirtyGeometry);

    root->bright->clear();
    root->dim->clear();
    while (QSGNode *halo = root->halos->firstChild()) {
        root->halos->removeChildNode(halo);
        delete halo;
    }
    const QList<Faira::GraphLook::Label> &labels = m_frame.labels();
    const double alpha = labels.isEmpty() ? 0.0 : labels.first().alpha;
    const Faira::GraphPalette &colours = m_frame.palette();
    root->bright->setColor(colourOf(colours.labelBright, alpha));
    root->dim->setColor(colourOf(colours.labelDim, alpha));
    // The halos fade in with the labels.
    root->halos->setOpacity(Faira::GraphLook::LabelHaloAlpha * alpha);

    const QColor sky = colourOf(colours.background);
    const qreal ratio = window()->effectiveDevicePixelRatio();
    const QString haloKey =
            QStringLiteral("%1|%2|%3").arg(m_labelFont.toString(), sky.name()).arg(ratio);
    if (haloKey != root->haloKey || root->haloTextures.size() > 400) {
        root->clearHalos();
        root->haloKey = haloKey;
    }

    const QFontMetricsF metrics(m_labelFont);
    for (const Faira::GraphLook::Label &label : labels) {
        auto found = m_layouts.constFind(label.text);
        if (found == m_layouts.cend())
            continue;
        const QPointF at(label.x, label.y - metrics.height() / 2);
        QSGTextNode *node = label.bright ? root->bright : root->dim;
        node->addTextLayout(at, found->get());

        // A name drawn again reuses its halo: the outline is worked out once.
        CanvasNode::Halo halo = root->haloTextures.value(label.text);
        if (!halo.texture) {
            const QImage image = haloImage(*found->get(), sky, ratio, &halo.offset);
            if (image.isNull())
                continue;
            halo.texture = window()->createTextureFromImage(image);
            root->haloTextures.insert(label.text, halo);
        }
        auto *image = window()->createImageNode();
        image->setTexture(halo.texture);
        image->setOwnsTexture(false);
        image->setFiltering(QSGTexture::Linear);
        image->setRect(QRectF(at + halo.offset, QSizeF(halo.texture->textureSize()) / ratio));
        root->halos->appendChildNode(image);
    }
    // The cards, over the nodes and under the labels: each its border, then its picture, at its
    // opacity. A picture goes to the graphics card once, when it first shows; one no longer kept
    // is let go.
    while (QSGNode *card = root->cards->firstChild()) {
        root->cards->removeChildNode(card);
        delete card;
    }
    const QList<GraphCards::Card> &cards = m_cards.cards();
    QSet<int> drawn;
    for (const GraphCards::Card &card : cards) {
        const QImage image = m_cards.image(card.node);
        if (image.isNull())
            continue;
        drawn.insert(card.node);
        CanvasNode::CardTexture &texture = root->cardTextures[card.node];
        if (!texture.texture || texture.key != image.cacheKey()) {
            delete texture.texture;
            texture.texture = window()->createTextureFromImage(image);
            texture.key = image.cacheKey();
        }
        auto *fade = new QSGOpacityNode;
        fade->setOpacity(card.opacity);
        fade->setFlag(QSGNode::OwnedByParent);
        QSGRectangleNode *border = window()->createRectangleNode();
        const double w = GraphCards::BorderWidth;
        border->setRect(card.box.adjusted(-w, -w, w, w));
        border->setColor(colourOf(card.border));
        fade->appendChildNode(border);
        QSGImageNode *picture = window()->createImageNode();
        picture->setTexture(texture.texture);
        picture->setOwnsTexture(false);
        picture->setFiltering(QSGTexture::Linear);
        picture->setRect(card.box);
        fade->appendChildNode(picture);
        root->cards->appendChildNode(fade);
    }
    for (auto it = root->cardTextures.begin(); it != root->cardTextures.end();) {
        if (!drawn.contains(it.key()) && m_cards.image(it.key()).isNull()) {
            delete it->texture;
            it = root->cardTextures.erase(it);
        } else {
            ++it;
        }
    }
    return root;
}
