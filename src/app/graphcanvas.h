// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (C) 2026 Marc Mironescu

#pragma once

#include "graphbuilder.h"
#include "graphcards.h"
#include "graphframe.h"
#include "graphgrowth.h"
#include "graphmotion.h"
#include "graphsky.h"
#include "graphtooltippicture.h"

#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QPointer>
#include <QRectF>
#include <QSizeF>
#include <QQuickItem>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

class QTextLayout;

// The graph view's drawing: a starry sky (or, in the grid style, a floor grid), the tree's edges, the nodes coloured by top-level folder
// along a ramp of the theme's colours in three depth bands, pulses running along the edges, labels
// when zoomed in, and "Watch it grow". Everything it shows is worked out in faira-graph
// (GraphFrame and the classes it draws from); this item keeps the time, takes the mouse, and
// copies each frame to the scene graph as one batch of triangles and two of text. Its colours and
// label font come from the QML around it, bound to the theme, and it redraws when they change.
//
// advance() moves it on by one frame; the QML around it calls it on every frame shown.
class GraphCanvas : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Faira::GraphBuilder *builder READ builder WRITE setBuilder NOTIFY builderChanged)
    // The node the keys are on, ringed; -1 for none.
    Q_PROPERTY(int selected READ selected WRITE setSelected NOTIFY selectedChanged)
    // The node the tooltip is about (-1 for none) and the tooltip's size; tooltipRect is where it
    // goes in this item (empty for none), worked out with each frame. While the mouse is on its
    // node, the labels keep clear of it.
    Q_PROPERTY(int tooltipNode READ tooltipNode WRITE setTooltipNode NOTIFY tooltipChanged)
    Q_PROPERTY(QSizeF tooltipSize READ tooltipSize WRITE setTooltipSize NOTIFY tooltipChanged)
    Q_PROPERTY(QRectF tooltipRect READ tooltipRect NOTIFY framed)
    // Whether the tooltip is the pointer's (Browser.graphHover), not the keys': then the labels
    // keep clear of it and its node's own label is not drawn.
    Q_PROPERTY(
            bool tooltipHovered READ tooltipHovered WRITE setTooltipHovered NOTIFY tooltipChanged)
    // The picture in the tooltip, and its thumbnail requests waiting or being made now.
    Q_PROPERTY(GraphTooltipPicture *tooltipPicture READ tooltipPicture WRITE setTooltipPicture
                       NOTIFY tooltipChanged)
    Q_PROPERTY(int previewRequests READ previewRequests NOTIFY framed)
    // Held still (Faira::GraphMotion::setStill): no turning of its own, no inertia, the zoom at
    // once. For tests and pictures that need the graph where they left it.
    Q_PROPERTY(bool still READ still WRITE setStill NOTIFY stillChanged)
    // Preview cards on the files nearest the camera (GraphCards), drawn over the nodes and under
    // the labels.
    Q_PROPERTY(bool cardsShown READ cardsShown WRITE setCardsShown NOTIFY cardsShownChanged)
    // "Watch it grow": whether it runs, the month it is at ("2020-03"), the nodes it has shown.
    Q_PROPERTY(bool growing READ growing NOTIFY growthChanged)
    Q_PROPERTY(QString growthCaption READ growthCaption NOTIFY growthChanged)
    Q_PROPERTY(int shownCount READ shownCount NOTIFY growthChanged)
    // Goes up by one with every frame made, for what is placed on the nodes.
    Q_PROPERTY(int revision READ revision NOTIFY framed)
    Q_PROPERTY(double zoom READ zoom NOTIFY framed)
    // The colours drawn in (see Faira::GraphPalette); the alpha of each is ignored.
    Q_PROPERTY(QColor background READ background WRITE setBackground NOTIFY paletteChanged)
    Q_PROPERTY(QColor rampStart READ rampStart WRITE setRampStart NOTIFY paletteChanged)
    Q_PROPERTY(QColor rampMiddle READ rampMiddle WRITE setRampMiddle NOTIFY paletteChanged)
    Q_PROPERTY(QColor rampEnd READ rampEnd WRITE setRampEnd NOTIFY paletteChanged)
    Q_PROPERTY(QColor edge READ edge WRITE setEdge NOTIFY paletteChanged)
    Q_PROPERTY(QColor pulse READ pulse WRITE setPulse NOTIFY paletteChanged)
    Q_PROPERTY(QColor star READ star WRITE setStar NOTIFY paletteChanged)
    Q_PROPERTY(QColor labelColor READ labelColor WRITE setLabelColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor labelDimColor READ labelDimColor WRITE setLabelDimColor NOTIFY paletteChanged)
    Q_PROPERTY(QColor selection READ selection WRITE setSelection NOTIFY paletteChanged)
    Q_PROPERTY(QColor floor READ floor WRITE setFloor NOTIFY paletteChanged)
    // How strongly the edges are drawn, 0..1.
    Q_PROPERTY(double edgeAlpha READ edgeAlpha WRITE setEdgeAlpha NOTIFY paletteChanged)
    // How strongly the glow under each pulse is drawn, 0..1.
    Q_PROPERTY(double glowAlpha READ glowAlpha WRITE setGlowAlpha NOTIFY paletteChanged)
    // "galaxy" (a starry sky) or "grid" (a floor grid, glowing edges, lit discs); any other
    // value is galaxy.
    Q_PROPERTY(QString graphStyle READ graphStyle WRITE setGraphStyle NOTIFY paletteChanged)
    // "dots", "trails" or "off": how pulses are drawn; off also stops their timer work.
    Q_PROPERTY(QString graphPulses READ graphPulses WRITE setGraphPulses NOTIFY paletteChanged)
    // "straight", "curved" or "circuit": the shape of every edge.
    Q_PROPERTY(QString graphEdges READ graphEdges WRITE setGraphEdges NOTIFY paletteChanged)
    // Whether the edges from the folder shown to its top-level items are drawn in edge.
    Q_PROPERTY(bool trunkInEdge READ trunkInEdge WRITE setTrunkInEdge NOTIFY paletteChanged)
    // The labels' monospace font: its family and its size in pixels.
    Q_PROPERTY(QString labelFamily READ labelFamily WRITE setLabelFamily NOTIFY labelFontChanged)
    Q_PROPERTY(
            int labelPixelSize READ labelPixelSize WRITE setLabelPixelSize NOTIFY labelFontChanged)

public:
    // How long the last frame of "Watch it grow" stays before the whole graph is back.
    static constexpr double GrowthHoldMs = 1500;
    // Frame preparation times kept, for tests.
    static constexpr int TimesKept = 600;

    explicit GraphCanvas(QQuickItem *parent = nullptr);
    ~GraphCanvas() override;

    Faira::GraphBuilder *builder() const { return m_builder; }
    void setBuilder(Faira::GraphBuilder *builder);
    int selected() const { return m_selected; }
    void setSelected(int node);
    int tooltipNode() const { return m_tooltipNode; }
    void setTooltipNode(int node);
    QSizeF tooltipSize() const { return m_tooltipSize; }
    void setTooltipSize(const QSizeF &size);
    QRectF tooltipRect() const;
    bool tooltipHovered() const { return m_tooltipHovered; }
    void setTooltipHovered(bool hovered);
    GraphTooltipPicture *tooltipPicture() const { return m_tooltipPicture; }
    void setTooltipPicture(GraphTooltipPicture *picture);
    int previewRequests() const { return m_tooltipPicture ? m_tooltipPicture->requests() : 0; }
    bool still() const { return m_motion.still(); }
    void setStill(bool still);
    bool cardsShown() const { return m_cards.enabled(); }
    void setCardsShown(bool shown);
    // For tests: the cards of the last frame, and what is drawn, in drawing order: sky or floor,
    // edges, pulses and nodes as the frame has them, then the cards (while they are on) and
    // the labels.
    const GraphCards &cards() const { return m_cards; }
    QStringList layers() const;
    bool growing() const { return m_growth.running(); }
    QString growthCaption() const { return m_growth.caption(); }
    int shownCount() const;
    int revision() const { return m_revision; }
    double zoom() const { return m_motion.zoom(); }

    QColor background() const { return m_background; }
    void setBackground(const QColor &colour) { setColour(m_background, colour); }
    QColor rampStart() const { return m_rampStart; }
    void setRampStart(const QColor &colour) { setColour(m_rampStart, colour); }
    QColor rampMiddle() const { return m_rampMiddle; }
    void setRampMiddle(const QColor &colour) { setColour(m_rampMiddle, colour); }
    QColor rampEnd() const { return m_rampEnd; }
    void setRampEnd(const QColor &colour) { setColour(m_rampEnd, colour); }
    QColor edge() const { return m_edge; }
    void setEdge(const QColor &colour) { setColour(m_edge, colour); }
    QColor pulse() const { return m_pulse; }
    void setPulse(const QColor &colour) { setColour(m_pulse, colour); }
    QColor star() const { return m_star; }
    void setStar(const QColor &colour) { setColour(m_star, colour); }
    QColor labelColor() const { return m_labelColor; }
    void setLabelColor(const QColor &colour) { setColour(m_labelColor, colour); }
    QColor labelDimColor() const { return m_labelDimColor; }
    void setLabelDimColor(const QColor &colour) { setColour(m_labelDimColor, colour); }
    QColor selection() const { return m_selection; }
    void setSelection(const QColor &colour) { setColour(m_selection, colour); }
    QColor floor() const { return m_floor; }
    void setFloor(const QColor &colour) { setColour(m_floor, colour); }
    double edgeAlpha() const { return m_edgeAlpha; }
    void setEdgeAlpha(double alpha);
    double glowAlpha() const { return m_glowAlpha; }
    void setGlowAlpha(double alpha);
    QString graphStyle() const { return Faira::graphStyleName(m_style); }
    QString graphPulses() const { return Faira::graphPulsesName(m_pulseStyle); }
    void setGraphPulses(const QString &name);
    QString graphEdges() const { return Faira::graphEdgesName(m_edgeShape); }
    void setGraphEdges(const QString &name);
    // The pulses travelling now (none while they are off).
    int pulseCount() const { return int(m_pulses.pulses().size()); }
    void setGraphStyle(const QString &name);
    bool trunkInEdge() const { return m_trunkInEdge; }
    void setTrunkInEdge(bool inEdge);
    QString labelFamily() const { return m_labelFont.family(); }
    void setLabelFamily(const QString &family);
    int labelPixelSize() const { return m_labelFont.pixelSize(); }
    void setLabelPixelSize(int pixels);

    // The palette the colour properties make, as the frame is drawn in.
    Faira::GraphPalette palette() const;

    // Moves time on by ms and makes the next frame.
    Q_INVOKABLE void advance(double ms);
    // Where a node is drawn in this item, (-1, -1) for none.
    Q_INVOKABLE QPointF screenPointOf(int node) const;
    // The node drawn under (x, y) of this item, or -1; a card is its node.
    Q_INVOKABLE int nodeAt(qreal x, qreal y) const;
    // A label's width in the label font, as the labels are placed with.
    Q_INVOKABLE double labelWidth(const QString &text) { return measure(text); }
    // Starts "Watch it grow" over (G or the button); seekGrowth jumps within it.
    Q_INVOKABLE void watchItGrow();
    Q_INVOKABLE void seekGrowth(double ms);
    Q_INVOKABLE void stopGrowth();

    // For tests: the frame last made, the motion, and how long each recent frame took to make (ms).
    const Faira::GraphFrame &frame() const { return m_frame; }
    Faira::GraphMotion &motion() { return m_motion; }
    QList<double> prepareTimes() const { return m_times; }
    void clearPrepareTimes() { m_times.clear(); }

signals:
    void builderChanged();
    void selectedChanged();
    void tooltipChanged();
    void stillChanged();
    void cardsShownChanged();
    // Time moved on and a frame was made (advance()).
    void advanced();
    void growthChanged();
    void framed();
    void paletteChanged();
    void labelFontChanged();
    // The mouse came over a node (-1: over none), clicked one, or double-clicked one.
    void hovered(int node);
    void clicked(int node);
    void activated(int node);

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void graphBuilt();
    void prepare();
    void setHover(int node);
    void setColour(QColor &field, const QColor &colour);
    void paletteSet();
    void labelFontSet();
    QTextLayout *layoutFor(const QString &text);
    double measure(const QString &text);

    QPointer<Faira::GraphBuilder> m_builder;
    Faira::GraphFrame m_frame;
    Faira::GraphMotion m_motion;
    Faira::GraphFlash m_flash;
    Faira::GraphPulses m_pulses;
    Faira::GraphSky m_sky;
    Faira::GrowthReplay m_growth;
    double m_growthHeld = 0;
    double m_time = 0;
    int m_selected = -1;
    int m_tooltipNode = -1;
    QSizeF m_tooltipSize;
    bool m_tooltipHovered = false;
    QPointer<GraphTooltipPicture> m_tooltipPicture;
    int m_hover = -1;
    int m_revision = 0;
    bool m_hovering = false;
    QPointF m_hoverAt;
    QPointF m_pressAt;
    QPointF m_dragAt;
    bool m_dragged = false;
    QList<double> m_times;
    bool m_frameDirty = true;

    QColor m_background;
    QColor m_rampStart;
    QColor m_rampMiddle;
    QColor m_rampEnd;
    QColor m_edge;
    QColor m_pulse;
    QColor m_star;
    QColor m_labelColor;
    QColor m_labelDimColor;
    QColor m_selection;
    QColor m_floor;
    double m_edgeAlpha = Faira::GraphLook::EdgeAlphaDark;
    double m_glowAlpha = Faira::GraphLook::GlowAlphaDark;
    Faira::GraphStyle m_style = Faira::GraphStyle::Galaxy;
    Faira::GraphPulseStyle m_pulseStyle = Faira::GraphPulseStyle::Dots;
    Faira::GraphEdgeShape m_edgeShape = Faira::GraphEdgeShape::Straight;
    bool m_trunkInEdge = false;
    QFont m_labelFont;
    QHash<QString, std::shared_ptr<QTextLayout>> m_layouts;
    GraphCards m_cards;
};
