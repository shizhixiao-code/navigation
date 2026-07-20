#include "transitmaprenderer.h"

#include "stationitem.h"
#include "stationlabelitem.h"
#include "transfericonitem.h"
#include "transferpathitem.h"

#include "../core/graph.h"
#include "../core/routetypes.h"

#include <QColor>
#include <QGraphicsItemGroup>
#include <QGraphicsEllipseItem>
#include <QGraphicsPathItem>
#include <QGraphicsScene>
#include <QDebug>
#include <QPen>
#include <array>

namespace
{
constexpr int kMetro1LineId = 1;
constexpr int kMetro2LineId = 2;
constexpr int kBus1LineId = 101;
constexpr int kBus2LineId = 102;
constexpr int kBus3LineId = 103;

constexpr int kLines[][9] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8},
    {9, 10, 11, 12, 13, 14, 15, 16, 17},
    {18, 19, 20, 21, 22, 23, 24, 25, 26},
    {27, 28, 29, 30, 31, 32, 33, 34, 35},
    {36, 37, 38, 39, 40, 41, 42, 43, 44}
};

constexpr int kLineIds[] = {
    kMetro1LineId, kMetro2LineId, kBus1LineId, kBus2LineId, kBus3LineId
};

constexpr std::array<std::pair<int, int>, 7> kTransferPairs {{
    {9, 21}, {12, 25}, {1, 29}, {3, 31},
    {5, 33}, {7, 40}, {16, 42}
}};

QColor lineColor(const int lineId)
{
    switch (lineId) {
    case kMetro1LineId:
        return QColor(QStringLiteral("#1976D2"));
    case kMetro2LineId:
        return QColor(QStringLiteral("#E53935"));
    case kBus1LineId:
        return QColor(QStringLiteral("#2E7D32"));
    case kBus2LineId:
        return QColor(QStringLiteral("#F57C00"));
    case kBus3LineId:
        return QColor(QStringLiteral("#7B1FA2"));
    default:
        return Qt::transparent;
    }
}

bool isMetroLine(const int lineId)
{
    return lineId == kMetro1LineId || lineId == kMetro2LineId;
}

bool isTerminalStation(const int stationId)
{
    switch (stationId) {
    case 0: case 8: case 9: case 17: case 18: case 26:
    case 27: case 35: case 36: case 44:
        return true;
    default:
        return false;
    }
}

bool isTransferEndpoint(const int stationId)
{
    switch (stationId) {
    case 9: case 21: case 12: case 25: case 1: case 29: case 3:
    case 31: case 5: case 33: case 7: case 40: case 16: case 42:
        return true;
    default:
        return false;
    }
}

bool hasTransferEdge(const Graph &graph, const int fromId, const int toId)
{
    for (int edgeIndex = graph.getFirstEdgeIndex(fromId); edgeIndex >= 0; ) {
        const Edge *edge = graph.getEdge(edgeIndex);
        if (edge == nullptr) break;
        if (edge->to == toId && edge->type == EdgeType::Transfer
            && edge->lineId == -1 && edge->time == 6.0 && edge->cost == 0.0) {
            return true;
        }
        edgeIndex = edge->next;
    }
    return false;
}

QString transferToolTip(const Station &metroStation, const Station &busStation)
{
    return QStringLiteral("步行换乘\n从：%1\n到：%2\n预计耗时：6分钟\n费用：0元")
        .arg(metroStation.name, busStation.name);
}

int primaryLineIdForStation(const int stationId)
{
    if (stationId >= 0 && stationId <= 8) return kMetro1LineId;
    if (stationId >= 9 && stationId <= 17) return kMetro2LineId;
    if (stationId >= 18 && stationId <= 26) return kBus1LineId;
    if (stationId >= 27 && stationId <= 35) return kBus2LineId;
    if (stationId >= 36 && stationId <= 44) return kBus3LineId;
    return 0;
}

QString lineDisplayName(const int lineId)
{
    switch (lineId) {
    case kMetro1LineId: return QStringLiteral("地铁1号线");
    case kMetro2LineId: return QStringLiteral("地铁2号线");
    case kBus1LineId: return QStringLiteral("公交1路");
    case kBus2LineId: return QStringLiteral("公交2路");
    case kBus3LineId: return QStringLiteral("公交3路");
    default: return QStringLiteral("未知线路");
    }
}

QPen linePen(const QColor &color, const qreal width)
{
    QPen pen(color);
    pen.setWidthF(width);
    pen.setStyle(Qt::SolidLine);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    pen.setCosmetic(true);
    return pen;
}

QPointF midpoint(const QPointF &from, const QPointF &to, qreal offsetX = 0.0, qreal offsetY = 0.0)
{
    return QPointF((from.x() + to.x()) * 0.5 + offsetX,
                   (from.y() + to.y()) * 0.5 + offsetY);
}
}

TransitMapRenderer::TransitMapRenderer(QGraphicsScene *scene, QObject *parent)
    : QObject(parent)
    , m_scene(scene)
{
}

TransitMapRenderer::~TransitMapRenderer()
{
    clearTransfers();
    clearStations();
    clearLines();
}

void TransitMapRenderer::drawAllLines(const Graph &graph)
{
    clearLines();

    if (m_scene == nullptr || graph.getVertexCount() != 45) {
        return;
    }

    createLineGroups();

    for (int lineIndex = 0; lineIndex < 5; ++lineIndex) {
        const int lineId = kLineIds[lineIndex];
        const bool metro = isMetroLine(lineId);
        const QPen casingPen = linePen(Qt::white, metro ? 9.0 : 6.0);
        const QPen colorPen = linePen(lineColor(lineId), metro ? 6.0 : 3.5);

        for (int segmentIndex = 0; segmentIndex < 8; ++segmentIndex) {
            if (m_segmentCount >= MAX_VISUAL_SEGMENTS) {
                return;
            }

            const int fromId = kLines[lineIndex][segmentIndex];
            const int toId = kLines[lineIndex][segmentIndex + 1];
            const QPainterPath path = buildSegmentPath(
                graph, fromId, toId, lineId, segmentIndex);

            auto *casing = new QGraphicsPathItem(path, casingGroupForLine(lineId));
            casing->setPen(casingPen);
            casing->setAcceptedMouseButtons(Qt::NoButton);

            auto *color = new QGraphicsPathItem(path, colorGroupForLine(lineId));
            color->setPen(colorPen);
            color->setAcceptedMouseButtons(Qt::NoButton);

            VisualSegment &segment = m_segments[m_segmentCount++];
            segment.fromId = fromId;
            segment.toId = toId;
            segment.lineId = lineId;
            segment.path = path;
            segment.casingItem = casing;
            segment.colorItem = color;
        }
    }
}

void TransitMapRenderer::clearLines()
{
    const auto deleteGroup = [this](QGraphicsItemGroup *&group) {
        if (group == nullptr) {
            return;
        }

        if (m_scene != nullptr) {
            m_scene->removeItem(group);
        }
        delete group;
        group = nullptr;
    };

    deleteGroup(m_metroLineCasingGroup);
    deleteGroup(m_busLineCasingGroup);
    deleteGroup(m_metroLineGroup);
    deleteGroup(m_busLineGroup);
    deleteGroup(m_routeHighlightGroup);

    for (VisualSegment &segment : m_segments) {
        segment = VisualSegment{};
    }
    m_segmentCount = 0;
}

void TransitMapRenderer::clearRouteHighlight()
{
    if (m_routeHighlightGroup != nullptr) {
        const QList<QGraphicsItem *> highlightItems = m_routeHighlightGroup->childItems();
        for (QGraphicsItem *item : highlightItems) delete item;
    }
    for (int stationId = 0; stationId < m_stationVisualCount; ++stationId) {
        setStationOnRoute(stationId, false);
    }
    setBaseNetworkDimmed(false);
}

void TransitMapRenderer::highlightRoute(const RouteResult &result)
{
    clearRouteHighlight();
    if (!result.found || m_routeHighlightGroup == nullptr) return;
    const auto addPath = [this](const QPainterPath &path, const QColor &color,
                                const qreal width, const Qt::PenStyle style) {
        auto *item = new QGraphicsPathItem(path, m_routeHighlightGroup);
        QPen pen(color, width, style, Qt::RoundCap, Qt::RoundJoin);
        pen.setCosmetic(true);
        item->setPen(pen);
        item->setBrush(Qt::NoBrush);
        item->setAcceptedMouseButtons(Qt::NoButton);
        return item;
    };

    for (int index = 0; index < result.edgeCount; ++index) {
        const RoutePathEdge &edge = result.pathEdges[index];
        if (edge.type == EdgeType::Transfer) {
            for (int transferIndex = 0; transferIndex < m_transferVisualCount; ++transferIndex) {
                const TransferVisual &visual = m_transferVisuals[transferIndex];
                const bool matches = (visual.metroStationId == edge.fromId
                                      && visual.busStationId == edge.toId)
                    || (visual.metroStationId == edge.toId
                        && visual.busStationId == edge.fromId);
                if (!matches) continue;
                addPath(visual.path, QColor(QStringLiteral("#FFFFFF")), 7.0, Qt::SolidLine);
                addPath(visual.path, QColor(QStringLiteral("#F9AB00")), 4.0, Qt::DashLine);
                break;
            }
            continue;
        }
        const VisualSegment *segment = findSegment(edge.fromId, edge.toId, edge.lineId);
        if (segment == nullptr) continue;
        addPath(segment->path, QColor(QStringLiteral("#FFFFFF")), 14.0, Qt::SolidLine);
        addPath(segment->path, QColor(QStringLiteral("#0B6CFF")), 8.5, Qt::SolidLine);
    }
    for (int index = 0; index < result.stationCount; ++index) {
        setStationOnRoute(result.stationIds[index], true);
    }
    setBaseNetworkDimmed(true);
}

void TransitMapRenderer::setBaseNetworkDimmed(const bool dimmed)
{
    // 路线规划后让完整交通网络退到背景层，当前路线仍由独立高亮组以100%不透明度绘制。
    m_baseNetworkDimmed = dimmed;
    const qreal casingOpacity = dimmed ? 0.20 : 1.0;
    const qreal colorOpacity = dimmed ? 0.11 : 1.0;
    const qreal transferLineOpacity = dimmed ? 0.10 : 1.0;
    const qreal transferMarkerOpacity = dimmed ? 0.18 : 1.0;

    if (m_metroLineCasingGroup != nullptr) m_metroLineCasingGroup->setOpacity(casingOpacity);
    if (m_busLineCasingGroup != nullptr) m_busLineCasingGroup->setOpacity(casingOpacity);
    if (m_metroLineGroup != nullptr) m_metroLineGroup->setOpacity(colorOpacity);
    if (m_busLineGroup != nullptr) m_busLineGroup->setOpacity(colorOpacity);
    if (m_transferLineGroup != nullptr) m_transferLineGroup->setOpacity(transferLineOpacity);
    if (m_transferEndpointHaloGroup != nullptr) {
        m_transferEndpointHaloGroup->setOpacity(transferMarkerOpacity);
    }
    if (m_transferIconGroup != nullptr) m_transferIconGroup->setOpacity(transferMarkerOpacity);

    for (int stationId = 0; stationId < m_stationVisualCount; ++stationId) {
        StationVisual &visual = m_stationVisuals[stationId];
        const bool emphasized = visual.item != nullptr
            && (visual.item->isOnCurrentRoute()
                || visual.item->isStart()
                || visual.item->isEnd());
        const qreal stationOpacity = dimmed && !emphasized ? 0.18 : 1.0;
        const qreal labelOpacity = dimmed && !emphasized ? 0.13 : 1.0;
        if (visual.item != nullptr) visual.item->setOpacity(stationOpacity);
        if (visual.labelItem != nullptr) visual.labelItem->setOpacity(labelOpacity);
        if (visual.hoverRing != nullptr) visual.hoverRing->setOpacity(stationOpacity);
    }
}

void TransitMapRenderer::drawStations(const Graph &graph)
{
    clearStations();
    if (m_scene == nullptr || graph.getVertexCount() != MAX_STATION_VISUALS) {
        return;
    }

    m_stationStateGroup = new QGraphicsItemGroup;
    m_metroStationGroup = new QGraphicsItemGroup;
    m_busStationGroup = new QGraphicsItemGroup;
    m_stationLabelGroup = new QGraphicsItemGroup;
    m_stationStateGroup->setData(0, QStringLiteral("stationStateGroup"));
    m_metroStationGroup->setData(0, QStringLiteral("metroStationGroup"));
    m_busStationGroup->setData(0, QStringLiteral("busStationGroup"));
    m_stationLabelGroup->setData(0, QStringLiteral("stationLabelGroup"));
    m_stationStateGroup->setZValue(29.0);
    m_metroStationGroup->setZValue(30.0);
    m_busStationGroup->setZValue(30.0);
    m_stationLabelGroup->setZValue(40.0);

    // QGraphicsItemGroup handles its children's mouse events by default.  The
    // station and label objects own the click/drag threshold logic, so their
    // groups must only provide visibility/z-order and must not swallow events.
    m_metroStationGroup->setHandlesChildEvents(false);
    m_busStationGroup->setHandlesChildEvents(false);
    m_stationLabelGroup->setHandlesChildEvents(false);
    m_scene->addItem(m_stationStateGroup);
    m_scene->addItem(m_metroStationGroup);
    m_scene->addItem(m_busStationGroup);
    m_scene->addItem(m_stationLabelGroup);

    for (int stationId = 0; stationId < MAX_STATION_VISUALS; ++stationId) {
        const Station *station = graph.getStation(stationId);
        if (station == nullptr) {
            continue;
        }
        const int lineId = primaryLineIdForStation(stationId);
        const bool metro = station->type == StationType::Metro;
        auto *item = new StationItem(stationId, station->name, station->type,
                                     lineId, metro ? m_metroStationGroup : m_busStationGroup);
        item->setPos(station->position);
        item->setTerminal(isTerminalStation(stationId));
        item->setTransferEndpoint(isTransferEndpoint(stationId));
        item->setToolTip(QStringLiteral("%1\n类型：%2\n线路：%3\n点击选择此站")
                             .arg(station->name,
                                  metro ? QStringLiteral("地铁站") : QStringLiteral("公交站"),
                                  lineDisplayName(lineId)));

        auto *ring = new QGraphicsEllipseItem(QRectF(-10.0, -10.0, 20.0, 20.0),
                                               m_stationStateGroup);
        QColor ringColor = lineColor(lineId);
        ringColor.setAlphaF(0.20);
        QPen ringPen(ringColor, 2.0);
        ringPen.setCosmetic(true);
        ring->setPen(ringPen);
        ring->setBrush(Qt::NoBrush);
        ring->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        ring->setAcceptedMouseButtons(Qt::NoButton);
        ring->setPos(station->position);
        ring->setVisible(false);

        auto *label = new StationLabelItem(stationId, station->name, station->type,
                                           lineColor(lineId), m_stationLabelGroup);
        // Center labels on the route's vertical band: they deliberately cover a
        // small part of the line instead of floating as a separate upper caption.
        QPointF labelOffset = metro ? QPointF(7.0, -7.0) : QPointF(7.0, -7.0);
        if (station->position.x() < 90.0) labelOffset.setX(9.0);
        if (station->position.x() > 1480.0) labelOffset.setX(-88.0);
        if (station->position.y() < 55.0) labelOffset.setY(8.0);
        if (station->position.y() > 955.0) labelOffset.setY(-20.0);
        label->setPos(station->position + labelOffset);
        label->setToolTip(item->toolTip());

        connect(item, &StationItem::hovered, this, [ring](int) { ring->setVisible(true); });
        connect(item, &StationItem::hoverLeft, this, [ring](int) { ring->setVisible(false); });
        connect(item, &StationItem::clicked, this, &TransitMapRenderer::stationClicked);
        connect(label, &StationLabelItem::clicked, this, &TransitMapRenderer::stationClicked);

        StationVisual &visual = m_stationVisuals[m_stationVisualCount++];
        visual.stationId = stationId;
        visual.lineId = lineId;
        visual.item = item;
        visual.labelItem = label;
        visual.hoverRing = ring;
        visual.isTerminal = isTerminalStation(stationId);
        visual.visible = true;
        visual.labelForcedVisible = false;
    }
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::clearStations()
{
    const auto deleteGroup = [this](QGraphicsItemGroup *&group) {
        if (group == nullptr) return;
        if (m_scene != nullptr) m_scene->removeItem(group);
        delete group;
        group = nullptr;
    };
    deleteGroup(m_stationStateGroup);
    deleteGroup(m_metroStationGroup);
    deleteGroup(m_busStationGroup);
    deleteGroup(m_stationLabelGroup);
    for (StationVisual &visual : m_stationVisuals) visual = StationVisual{};
    m_stationVisualCount = 0;
    m_currentStartStationId = -1;
    m_currentEndStationId = -1;
}

void TransitMapRenderer::drawTransfers(const Graph &graph)
{
    clearTransfers();
    if (m_scene == nullptr || graph.getVertexCount() != MAX_STATION_VISUALS) {
        return;
    }

    m_transferLineGroup = new QGraphicsItemGroup;
    m_transferEndpointHaloGroup = new QGraphicsItemGroup;
    m_transferIconGroup = new QGraphicsItemGroup;
    m_transferLineGroup->setData(0, QStringLiteral("transferLineGroup"));
    m_transferEndpointHaloGroup->setData(0, QStringLiteral("transferEndpointHaloGroup"));
    m_transferIconGroup->setData(0, QStringLiteral("transferIconGroup"));
    m_transferLineGroup->setZValue(15.0);
    m_transferEndpointHaloGroup->setZValue(29.0);
    m_transferIconGroup->setZValue(42.0);
    m_scene->addItem(m_transferLineGroup);
    m_scene->addItem(m_transferEndpointHaloGroup);
    m_scene->addItem(m_transferIconGroup);

    QPen transferPen(QColor(QStringLiteral("#F9AB00")), 2.0, Qt::DashLine,
                     Qt::RoundCap, Qt::RoundJoin);
    transferPen.setDashPattern({3.0, 2.5});
    transferPen.setCosmetic(true);
    QColor haloColor(QStringLiteral("#F9AB00"));
    haloColor.setAlpha(170);
    QPen haloPen(haloColor, 2.0);
    haloPen.setCosmetic(true);

    for (const auto &[metroId, busId] : kTransferPairs) {
        if (m_transferVisualCount >= MAX_TRANSFER_VISUALS) break;
        const Station *metroStation = graph.getStation(metroId);
        const Station *busStation = graph.getStation(busId);
        if (metroStation == nullptr || busStation == nullptr
            || metroStation->type != StationType::Metro || busStation->type != StationType::Bus
            || !hasTransferEdge(graph, metroId, busId) || !hasTransferEdge(graph, busId, metroId)) {
            qWarning() << "Skipping invalid transfer visual:" << metroId << busId;
            continue;
        }

        QPainterPath path(metroStation->position);
        path.lineTo(busStation->position);
        const QString tooltip = transferToolTip(*metroStation, *busStation);

        auto *line = new TransferPathItem(path, m_transferLineGroup);
        line->setTransferPen(transferPen);
        line->setToolTip(tooltip);

        auto *icon = new TransferIconItem(m_transferIconGroup);
        icon->setPos(path.pointAtPercent(0.5));
        icon->setToolTip(tooltip);

        const auto createHalo = [this, &haloPen](const QPointF &position) {
            auto *halo = new QGraphicsEllipseItem(QRectF(-9.0, -9.0, 18.0, 18.0),
                                                   m_transferEndpointHaloGroup);
            halo->setPen(haloPen);
            halo->setBrush(Qt::NoBrush);
            halo->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
            halo->setAcceptedMouseButtons(Qt::NoButton);
            halo->setPos(position);
            return halo;
        };
        auto *metroHalo = createHalo(metroStation->position);
        auto *busHalo = createHalo(busStation->position);

        // Hovering either part keeps the visual feedback local to the
        // transfer annotation.  It never selects a route or alters Graph.
        connect(icon, &TransferIconItem::hoverChanged, this, [line, transferPen](const bool hovered) {
            if (hovered) {
                QPen pen = transferPen;
                pen.setColor(QColor(QStringLiteral("#F29900")));
                pen.setWidthF(3.0);
                line->setPen(pen);
            } else {
                line->setTransferPen(transferPen);
            }
        });

        TransferVisual &visual = m_transferVisuals[m_transferVisualCount++];
        visual.metroStationId = metroId;
        visual.busStationId = busId;
        visual.path = path;
        visual.lineItem = line;
        visual.iconItem = icon;
        visual.metroHalo = metroHalo;
        visual.busHalo = busHalo;
    }

    updateTransferEndpointStates();
    setTransfersVisible(m_displayMode == TransportDisplayMode::Mixed
                        || m_displayMode == TransportDisplayMode::TransferWalk);
}

void TransitMapRenderer::clearTransfers()
{
    const auto deleteGroup = [this](QGraphicsItemGroup *&group) {
        if (group == nullptr) return;
        if (m_scene != nullptr) m_scene->removeItem(group);
        delete group;
        group = nullptr;
    };
    deleteGroup(m_transferLineGroup);
    deleteGroup(m_transferEndpointHaloGroup);
    deleteGroup(m_transferIconGroup);
    for (TransferVisual &visual : m_transferVisuals) visual = TransferVisual{};
    m_transferVisualCount = 0;
}

void TransitMapRenderer::setTransfersVisible(const bool visible)
{
    if (m_transferLineGroup != nullptr) m_transferLineGroup->setVisible(visible);
    if (m_transferEndpointHaloGroup != nullptr) m_transferEndpointHaloGroup->setVisible(visible);
    if (m_transferIconGroup != nullptr) m_transferIconGroup->setVisible(visible);
}

int TransitMapRenderer::transferVisualCount() const
{
    return m_transferVisualCount;
}

const TransferVisual *TransitMapRenderer::transferVisual(const int index) const
{
    return index >= 0 && index < m_transferVisualCount ? &m_transferVisuals[index] : nullptr;
}

void TransitMapRenderer::updateTransferEndpointStates()
{
    for (int stationId = 0; stationId < m_stationVisualCount; ++stationId) {
        if (StationItem *item = m_stationVisuals[stationId].item) {
            item->setTransferEndpoint(isTransferEndpoint(stationId));
        }
    }
}

void TransitMapRenderer::setMetroStationsVisible(const bool visible)
{
    for (int index = 0; index < m_stationVisualCount; ++index) {
        if (isMetroLine(m_stationVisuals[index].lineId)) setStationVisible(index, visible);
    }
}

void TransitMapRenderer::setBusStationsVisible(const bool visible)
{
    for (int index = 0; index < m_stationVisualCount; ++index) {
        if (!isMetroLine(m_stationVisuals[index].lineId)) setStationVisible(index, visible);
    }
}

void TransitMapRenderer::setStationVisible(const int stationId, const bool visible)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    StationVisual &visual = m_stationVisuals[stationId];
    visual.visible = visible;
    applyStationVisibility(stationId);
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::applyStationVisibility(const int stationId)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    StationVisual &visual = m_stationVisuals[stationId];
    const bool selected = stationId == m_currentStartStationId
        || stationId == m_currentEndStationId;
    const bool actualVisible = visual.visible || selected;
    if (visual.item != nullptr) visual.item->setVisible(actualVisible);
    if (visual.hoverRing != nullptr) {
        visual.hoverRing->setVisible(actualVisible && visual.item != nullptr
                                     && visual.item->isHovered());
    }
}

StationItem *TransitMapRenderer::stationItem(const int stationId) const
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return nullptr;
    return m_stationVisuals[stationId].item;
}

int TransitMapRenderer::stationVisualCount() const { return m_stationVisualCount; }

void TransitMapRenderer::updateStationLabelVisibility(const qreal relativeScale)
{
    m_lastRelativeScale = relativeScale;
    for (int index = 0; index < m_stationVisualCount; ++index) {
        const StationVisual &visual = m_stationVisuals[index];
        if (visual.labelItem == nullptr) continue;
        const bool selected = visual.stationId == m_currentStartStationId
            || visual.stationId == m_currentEndStationId;
        const bool metro = isMetroLine(visual.lineId);
        bool show = false;
        if (selected || visual.labelForcedVisible) {
            show = true;
        } else if (m_displayMode == TransportDisplayMode::TransferWalk) {
            show = visual.visible && isTransferEndpoint(visual.stationId);
        } else if (m_displayMode == TransportDisplayMode::MetroOnly) {
            show = visual.visible && metro;
        } else if (m_displayMode == TransportDisplayMode::BusOnly) {
            show = visual.visible && (relativeScale > 1.95 || visual.isTerminal);
        } else {
            show = visual.visible && (relativeScale > 1.95
                || (relativeScale >= 1.45 && (metro || visual.isTerminal))
                || (relativeScale < 1.45 && visual.isTerminal));
        }
        visual.labelItem->setVisible(show);
    }
}

void TransitMapRenderer::resetStationStates()
{
    clearSelectionMarkers();
    for (int index = 0; index < m_stationVisualCount; ++index) {
        StationItem *item = m_stationVisuals[index].item;
        if (item == nullptr) continue;
        item->setStart(false);
        item->setEnd(false);
        item->setOnCurrentRoute(false);
    }
}

void TransitMapRenderer::setStationAsStart(const int stationId, const bool enabled)
{
    if (enabled) {
        setStartStation(stationId);
    } else if (stationId == m_currentStartStationId) {
        clearStartStation();
    }
}

void TransitMapRenderer::setStationAsEnd(const int stationId, const bool enabled)
{
    if (enabled) {
        setEndStation(stationId);
    } else if (stationId == m_currentEndStationId) {
        clearEndStation();
    }
}

void TransitMapRenderer::setStartStation(const int stationId)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    const int oldId = m_currentStartStationId;
    m_currentStartStationId = stationId;
    if (oldId >= 0 && oldId != stationId) {
        StationVisual &oldVisual = m_stationVisuals[oldId];
        if (oldVisual.item != nullptr) oldVisual.item->setStart(false);
        oldVisual.labelForcedVisible = oldId == m_currentEndStationId;
        applyStationVisibility(oldId);
    }
    StationVisual &visual = m_stationVisuals[stationId];
    if (visual.item != nullptr) visual.item->setStart(true);
    visual.labelForcedVisible = true;
    applyStationVisibility(stationId);
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::setEndStation(const int stationId)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    const int oldId = m_currentEndStationId;
    m_currentEndStationId = stationId;
    if (oldId >= 0 && oldId != stationId) {
        StationVisual &oldVisual = m_stationVisuals[oldId];
        if (oldVisual.item != nullptr) oldVisual.item->setEnd(false);
        oldVisual.labelForcedVisible = oldId == m_currentStartStationId;
        applyStationVisibility(oldId);
    }
    StationVisual &visual = m_stationVisuals[stationId];
    if (visual.item != nullptr) visual.item->setEnd(true);
    visual.labelForcedVisible = true;
    applyStationVisibility(stationId);
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::clearStartStation()
{
    if (m_currentStartStationId < 0 || m_currentStartStationId >= m_stationVisualCount) {
        m_currentStartStationId = -1;
        return;
    }
    const int oldId = m_currentStartStationId;
    m_currentStartStationId = -1;
    StationVisual &visual = m_stationVisuals[oldId];
    if (visual.item != nullptr) visual.item->setStart(false);
    visual.labelForcedVisible = oldId == m_currentEndStationId;
    applyStationVisibility(oldId);
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::clearEndStation()
{
    if (m_currentEndStationId < 0 || m_currentEndStationId >= m_stationVisualCount) {
        m_currentEndStationId = -1;
        return;
    }
    const int oldId = m_currentEndStationId;
    m_currentEndStationId = -1;
    StationVisual &visual = m_stationVisuals[oldId];
    if (visual.item != nullptr) visual.item->setEnd(false);
    visual.labelForcedVisible = oldId == m_currentStartStationId;
    applyStationVisibility(oldId);
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::clearSelectionMarkers()
{
    clearStartStation();
    clearEndStation();
}

void TransitMapRenderer::forceStationLabelVisible(const int stationId, const bool visible)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    m_stationVisuals[stationId].labelForcedVisible = visible;
    updateStationLabelVisibility(m_lastRelativeScale);
}

int TransitMapRenderer::currentStartStationId() const
{
    return m_currentStartStationId;
}

int TransitMapRenderer::currentEndStationId() const
{
    return m_currentEndStationId;
}

void TransitMapRenderer::setStationOnRoute(const int stationId, const bool enabled)
{
    if (stationId < 0 || stationId >= m_stationVisualCount) return;
    StationVisual &visual = m_stationVisuals[stationId];
    if (visual.item == nullptr) return;
    visual.item->setOnCurrentRoute(enabled);

    const bool emphasized = visual.item->isOnCurrentRoute()
        || visual.item->isStart()
        || visual.item->isEnd();
    const qreal stationOpacity = m_baseNetworkDimmed && !emphasized ? 0.18 : 1.0;
    const qreal labelOpacity = m_baseNetworkDimmed && !emphasized ? 0.13 : 1.0;
    visual.item->setOpacity(stationOpacity);
    if (visual.labelItem != nullptr) visual.labelItem->setOpacity(labelOpacity);
    if (visual.hoverRing != nullptr) visual.hoverRing->setOpacity(stationOpacity);
}

void TransitMapRenderer::setMetroLinesVisible(const bool visible)
{
    if (m_metroLineCasingGroup != nullptr) {
        m_metroLineCasingGroup->setVisible(visible);
    }
    if (m_metroLineGroup != nullptr) {
        m_metroLineGroup->setVisible(visible);
    }
}

void TransitMapRenderer::setBusLinesVisible(const bool visible)
{
    if (m_busLineCasingGroup != nullptr) {
        m_busLineCasingGroup->setVisible(visible);
    }
    if (m_busLineGroup != nullptr) {
        m_busLineGroup->setVisible(visible);
    }
}

void TransitMapRenderer::setTransportDisplayMode(const TransportDisplayMode mode)
{
    m_displayMode = mode;
    switch (mode) {
    case TransportDisplayMode::Mixed:
        setMetroLinesVisible(true);
        setBusLinesVisible(true);
        setMetroStationsVisible(true);
        setBusStationsVisible(true);
        setTransfersVisible(true);
        break;
    case TransportDisplayMode::MetroOnly:
        setMetroLinesVisible(true);
        setBusLinesVisible(false);
        setMetroStationsVisible(true);
        setBusStationsVisible(false);
        setTransfersVisible(false);
        break;
    case TransportDisplayMode::BusOnly:
        setMetroLinesVisible(false);
        setBusLinesVisible(true);
        setMetroStationsVisible(false);
        setBusStationsVisible(true);
        setTransfersVisible(false);
        break;
    case TransportDisplayMode::TransferWalk:
        setMetroLinesVisible(false);
        setBusLinesVisible(false);
        for (int stationId = 0; stationId < m_stationVisualCount; ++stationId) {
            setStationVisible(stationId, isTransferEndpoint(stationId));
        }
        setTransfersVisible(true);
        break;
    }
    updateStationLabelVisibility(m_lastRelativeScale);
}

void TransitMapRenderer::setLineVisible(const int lineId, const bool visible)
{
    for (int index = 0; index < m_segmentCount; ++index) {
        VisualSegment &segment = m_segments[index];

        if (segment.lineId == lineId) {
            segment.casingItem->setVisible(visible);
            segment.colorItem->setVisible(visible);
        }
    }
}

int TransitMapRenderer::segmentCount() const
{
    return m_segmentCount;
}

int TransitMapRenderer::pathItemCount() const
{
    return m_segmentCount * 2;
}

const VisualSegment *TransitMapRenderer::findSegment(
    const int fromId,
    const int toId,
    const int lineId
) const
{
    for (int index = 0; index < m_segmentCount; ++index) {
        const VisualSegment &segment = m_segments[index];

        if (segment.lineId == lineId
            && ((segment.fromId == fromId && segment.toId == toId)
                || (segment.fromId == toId && segment.toId == fromId))) {
            return &segment;
        }
    }

    return nullptr;
}

void TransitMapRenderer::createLineGroups()
{
    m_metroLineCasingGroup = new QGraphicsItemGroup;
    m_busLineCasingGroup = new QGraphicsItemGroup;
    m_metroLineGroup = new QGraphicsItemGroup;
    m_busLineGroup = new QGraphicsItemGroup;
    m_routeHighlightGroup = new QGraphicsItemGroup;

    m_metroLineCasingGroup->setData(0, QStringLiteral("metroLineCasingGroup"));
    m_busLineCasingGroup->setData(0, QStringLiteral("busLineCasingGroup"));
    m_metroLineGroup->setData(0, QStringLiteral("metroLineGroup"));
    m_busLineGroup->setData(0, QStringLiteral("busLineGroup"));
    m_routeHighlightGroup->setData(0, QStringLiteral("routeHighlightGroup"));

    m_metroLineCasingGroup->setZValue(9.0);
    m_busLineCasingGroup->setZValue(9.0);
    m_metroLineGroup->setZValue(10.0);
    m_busLineGroup->setZValue(10.0);
    m_routeHighlightGroup->setZValue(20.0);

    m_scene->addItem(m_metroLineCasingGroup);
    m_scene->addItem(m_busLineCasingGroup);
    m_scene->addItem(m_metroLineGroup);
    m_scene->addItem(m_busLineGroup);
    m_scene->addItem(m_routeHighlightGroup);
}

QPainterPath TransitMapRenderer::buildSegmentPath(
    const Graph &graph,
    const int fromId,
    const int toId,
    const int lineId,
    const int segmentIndex
) const
{
    const Station *fromStation = graph.getStation(fromId);
    const Station *toStation = graph.getStation(toId);

    if (fromStation == nullptr || toStation == nullptr) {
        return QPainterPath();
    }

    const QPointF from = fromStation->position;
    const QPointF to = toStation->position;
    QPainterPath path(from);

    // 所有控制点仅改变视觉形状；算法仍然只拥有两个端点之间的一条边。
    switch (lineId) {
    case kMetro1LineId:
        // M1-07 -> M1-08 intentionally stays a direct segment.  The two red
        // M2 segments meet just below it, creating two close visual crossings
        // rather than one merged junction when the map is magnified.
        if (segmentIndex == 0 || segmentIndex == 1 || segmentIndex == 4) {
            path.quadTo(midpoint(from, to, 0.0, segmentIndex == 1 ? -9.0 : -5.0), to);
        } else {
            path.lineTo(to);
        }
        break;

    case kMetro2LineId:
        if (segmentIndex == 1 || segmentIndex == 3) {
            path.quadTo(midpoint(from, to, 8.0, -7.0), to);
        } else if (segmentIndex == 4) {
            // M2-05 -> M2-06：向桥梁/高架通道方向轻微弯折的跨河视觉段。
            path.quadTo(QPointF(885.0, 465.0), to);
        } else if (segmentIndex == 5) {
            // M2-06 -> M2-07: approach the relocated exhibition-center
            // station with a nearly horizontal tangent, avoiding a sharp V.
            path.cubicTo(QPointF(970.0, 514.0), QPointF(1020.0, 500.0), to);
        } else if (segmentIndex == 6) {
            // M2-07 -> M2-08 continues with the same tangent direction so
            // the two visual segments read as one smooth route through the station.
            path.cubicTo(QPointF(1100.0, 500.0), QPointF(1160.0, 500.0), to);
        } else {
            path.lineTo(to);
        }
        break;

    case kBus1LineId:
        if (segmentIndex == 0) {
            path.quadTo(QPointF(78.0, 315.0), to);
        } else if (segmentIndex == 1 || segmentIndex == 2) {
            path.quadTo(midpoint(from, to, 0.0, -12.0), to);
        } else if (segmentIndex == 4) {
            path.quadTo(QPointF(450.0, 212.0), to);
        } else if (segmentIndex == 5 || segmentIndex == 6 || segmentIndex == 7) {
            path.quadTo(midpoint(from, to, 10.0, 13.0), to);
        } else {
            path.lineTo(to);
        }
        break;

    case kBus2LineId:
        if (segmentIndex == 0 || segmentIndex == 1) {
            path.quadTo(midpoint(from, to, 0.0, -10.0), to);
        } else if (segmentIndex == 2 || segmentIndex == 3) {
            path.quadTo(midpoint(from, to, 8.0, -13.0), to);
        } else if (segmentIndex == 5 || segmentIndex == 6) {
            path.quadTo(midpoint(from, to, 4.0, 13.0), to);
        } else if (segmentIndex == 7) {
            path.quadTo(midpoint(from, to, 12.0, -8.0), to);
        } else {
            path.lineTo(to);
        }
        break;

    case kBus3LineId:
        if (segmentIndex == 0 || segmentIndex == 1 || segmentIndex == 2) {
            path.quadTo(midpoint(from, to, -4.0, 9.0), to);
        } else if (segmentIndex == 3 || segmentIndex == 4 || segmentIndex == 5) {
            path.quadTo(midpoint(from, to, 8.0, -11.0), to);
        } else if (segmentIndex == 6 || segmentIndex == 7) {
            path.quadTo(midpoint(from, to, 9.0, 10.0), to);
        } else {
            path.lineTo(to);
        }
        break;

    default:
        path.lineTo(to);
        break;
    }

    return path;
}

QGraphicsItemGroup *TransitMapRenderer::casingGroupForLine(const int lineId) const
{
    return isMetroLine(lineId) ? m_metroLineCasingGroup : m_busLineCasingGroup;
}

QGraphicsItemGroup *TransitMapRenderer::colorGroupForLine(const int lineId) const
{
    return isMetroLine(lineId) ? m_metroLineGroup : m_busLineGroup;
}
