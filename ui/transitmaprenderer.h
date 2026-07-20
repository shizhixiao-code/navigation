#pragma once

#include <QPainterPath>

class Graph;
class QGraphicsItemGroup;
class QGraphicsEllipseItem;
class QGraphicsPathItem;
class QGraphicsScene;
class QObject;
class StationItem;
class StationLabelItem;
class TransferIconItem;
class TransferPathItem;
struct RouteResult;

enum class TransportDisplayMode
{
    Mixed,
    MetroOnly,
    BusOnly,
    TransferWalk
};

struct VisualSegment
{
    int fromId = -1;
    int toId = -1;
    int lineId = 0;

    QPainterPath path;

    QGraphicsPathItem *casingItem = nullptr;
    QGraphicsPathItem *colorItem = nullptr;
};

struct StationVisual
{
    int stationId = -1;
    int lineId = 0;
    StationItem *item = nullptr;
    StationLabelItem *labelItem = nullptr;
    QGraphicsEllipseItem *hoverRing = nullptr;
    bool isTerminal = false;
    bool visible = true;
    bool labelForcedVisible = false;
};

// A single visual annotation for one bidirectional graph transfer pair.  The
// graph owns the two directed Transfer edges; this object only owns their one
// short, map-facing representation.
struct TransferVisual
{
    int metroStationId = -1;
    int busStationId = -1;
    QPainterPath path;
    TransferPathItem *lineItem = nullptr;
    TransferIconItem *iconItem = nullptr;
    QGraphicsEllipseItem *metroHalo = nullptr;
    QGraphicsEllipseItem *busHalo = nullptr;
};

class TransitMapRenderer final : public QObject
{
    Q_OBJECT

public:
    static constexpr int MAX_VISUAL_SEGMENTS = 40;
    static constexpr int MAX_STATION_VISUALS = 45;
    static constexpr int MAX_TRANSFER_VISUALS = 7;

    explicit TransitMapRenderer(QGraphicsScene *scene, QObject *parent = nullptr);
    ~TransitMapRenderer() override;

    void drawAllLines(const Graph &graph);
    void clearLines();
    void clearRouteHighlight();
    void highlightRoute(const RouteResult &result);

    void setMetroLinesVisible(bool visible);
    void setBusLinesVisible(bool visible);
    void setLineVisible(int lineId, bool visible);

    void drawStations(const Graph &graph);
    void clearStations();
    void setMetroStationsVisible(bool visible);
    void setBusStationsVisible(bool visible);
    void setStationVisible(int stationId, bool visible);
    StationItem *stationItem(int stationId) const;
    int stationVisualCount() const;
    void updateStationLabelVisibility(qreal relativeScale);
    void resetStationStates();
    void setStationAsStart(int stationId, bool enabled);
    void setStationAsEnd(int stationId, bool enabled);
    void setStationOnRoute(int stationId, bool enabled);
    void setStartStation(int stationId);
    void setEndStation(int stationId);
    void clearStartStation();
    void clearEndStation();
    void clearSelectionMarkers();
    void forceStationLabelVisible(int stationId, bool visible);
    int currentStartStationId() const;
    int currentEndStationId() const;

    void drawTransfers(const Graph &graph);
    void clearTransfers();
    void setTransfersVisible(bool visible);
    int transferVisualCount() const;
    const TransferVisual *transferVisual(int index) const;
    void updateTransferEndpointStates();
    void setTransportDisplayMode(TransportDisplayMode mode);

    int segmentCount() const;
    int pathItemCount() const;
    const VisualSegment *findSegment(int fromId, int toId, int lineId) const;

signals:
    void stationClicked(int stationId);

private:
    void createLineGroups();
    QPainterPath buildSegmentPath(
        const Graph &graph,
        int fromId,
        int toId,
        int lineId,
        int segmentIndex
    ) const;
    QGraphicsItemGroup *casingGroupForLine(int lineId) const;
    QGraphicsItemGroup *colorGroupForLine(int lineId) const;
    void setBaseNetworkDimmed(bool dimmed);
    void applyStationVisibility(int stationId);

    QGraphicsScene *m_scene = nullptr;
    QGraphicsItemGroup *m_metroLineCasingGroup = nullptr;
    QGraphicsItemGroup *m_busLineCasingGroup = nullptr;
    QGraphicsItemGroup *m_metroLineGroup = nullptr;
    QGraphicsItemGroup *m_busLineGroup = nullptr;
    QGraphicsItemGroup *m_routeHighlightGroup = nullptr;
    QGraphicsItemGroup *m_transferLineGroup = nullptr;
    QGraphicsItemGroup *m_transferEndpointHaloGroup = nullptr;
    QGraphicsItemGroup *m_transferIconGroup = nullptr;
    QGraphicsItemGroup *m_stationStateGroup = nullptr;
    QGraphicsItemGroup *m_metroStationGroup = nullptr;
    QGraphicsItemGroup *m_busStationGroup = nullptr;
    QGraphicsItemGroup *m_stationLabelGroup = nullptr;
    VisualSegment m_segments[MAX_VISUAL_SEGMENTS];
    StationVisual m_stationVisuals[MAX_STATION_VISUALS];
    TransferVisual m_transferVisuals[MAX_TRANSFER_VISUALS];
    int m_segmentCount = 0;
    int m_stationVisualCount = 0;
    int m_transferVisualCount = 0;
    qreal m_lastRelativeScale = 1.0;
    bool m_baseNetworkDimmed = false;
    TransportDisplayMode m_displayMode = TransportDisplayMode::Mixed;
    int m_currentStartStationId = -1;
    int m_currentEndStationId = -1;
};
