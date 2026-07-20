#pragma once

#include "types.h"

#include <QMetaType>
#include <QString>
#include <QTime>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

enum class RouteTransportMode
{
    Mixed,
    MetroOnly,
    BusOnly,
    TransferWalkOnly
};

enum class RouteOptimizeMode
{
    TimeFirst,
    EconomyFirst
};

inline constexpr double TIME_FIRST_COST_FACTOR = 0.0;
inline constexpr int MAX_ROUTE_STATIONS = 45;
inline constexpr int MAX_ROUTE_EDGES = 44;

struct RouteRequest
{
    int startStationId = -1;
    int endStationId = -1;
    RouteTransportMode transportMode = RouteTransportMode::Mixed;
    RouteOptimizeMode optimizeMode = RouteOptimizeMode::TimeFirst;
    QTime departureTime;
};

struct RoutePathEdge
{
    int edgeId = -1;
    int fromId = -1;
    int toId = -1;
    EdgeType type = EdgeType::Transfer;
    int lineId = -1;
    double time = 0.0;
    double cost = 0.0;
    double calculatedWeight = 0.0;
};

struct RouteResult
{
    bool found = false;
    QString errorMessage;
    int startStationId = -1;
    int endStationId = -1;
    int stationIds[MAX_ROUTE_STATIONS] {};
    int stationCount = 0;
    RoutePathEdge pathEdges[MAX_ROUTE_EDGES] {};
    int edgeCount = 0;
    double totalWeight = 0.0;
    double totalTime = 0.0;
    double totalCost = 0.0;
    int transferCount = 0;
    int visitedNodeCount = 0;
    int relaxCount = 0;
    int heapPushCount = 0;
    int heapPopCount = 0;
    qint64 elapsedMicroseconds = 0;
    QTime departureTime;
    QTime arrivalTime;

    // Presentation-ready route data.  The fixed arrays above remain the
    // algorithm's compact storage and these containers mirror the recovered
    // path for the multi-route Qt interface.
    QVector<int> stationIdList;
    QVector<int> edgeIds;
    int totalMinutes = 0;
    int walkingMinutes = 0;
    double walkingDistanceKm = 0.0;
    QStringList lineNames;
    QStringList tags;
    QString departureTimeText;
    QString arrivalTimeText;
};

inline bool isEdgeAllowed(const EdgeType edgeType,
                          const RouteTransportMode mode)
{
    switch (mode) {
    case RouteTransportMode::Mixed:
        return true;
    case RouteTransportMode::MetroOnly:
        return edgeType == EdgeType::Metro || edgeType == EdgeType::Transfer;
    case RouteTransportMode::BusOnly:
        return edgeType == EdgeType::Bus || edgeType == EdgeType::Transfer;
    case RouteTransportMode::TransferWalkOnly:
        return false;
    }
    return false;
}

inline double edgeWeight(const Edge &edge, const RouteOptimizeMode mode)
{
    if (edge.time < 0.0 || edge.cost < 0.0) return -1.0;
    return mode == RouteOptimizeMode::TimeFirst ? edge.time : edge.cost;
}

Q_DECLARE_METATYPE(RouteRequest)
Q_DECLARE_METATYPE(RouteResult)
