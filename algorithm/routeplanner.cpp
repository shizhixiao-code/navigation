#include "routeplanner.h"

#include "../core/graph.h"
#include "../core/minheap.h"

#include <QElapsedTimer>
#include <QDebug>
#include <QTextStream>

#include <cmath>
#include <limits>

namespace {
constexpr double EPSILON = 1e-9;
constexpr double RESULT_EPSILON = 1e-6;
#ifndef NDEBUG
thread_local bool diagnosticsSuppressed = false;
#endif

QString transportModeName(const RouteTransportMode mode)
{
    switch (mode) {
    case RouteTransportMode::Mixed: return QStringLiteral("Mixed");
    case RouteTransportMode::MetroOnly: return QStringLiteral("MetroOnly");
    case RouteTransportMode::BusOnly: return QStringLiteral("BusOnly");
    case RouteTransportMode::TransferWalkOnly: return QStringLiteral("TransferWalkOnly");
    }
    return QStringLiteral("Unknown");
}

QString optimizeModeName(const RouteOptimizeMode mode)
{
    return mode == RouteOptimizeMode::TimeFirst
        ? QStringLiteral("TimeFirst")
        : QStringLiteral("EconomyFirst");
}

QString edgeTypeName(const EdgeType type)
{
    switch (type) {
    case EdgeType::Metro: return QStringLiteral("Metro");
    case EdgeType::Bus: return QStringLiteral("Bus");
    case EdgeType::Transfer: return QStringLiteral("Transfer");
    }
    return QStringLiteral("Unknown");
}

void printResult(const RouteRequest &request, const RouteResult &result)
{
#ifdef NDEBUG
    Q_UNUSED(request);
    Q_UNUSED(result);
    return;
#else
    if (diagnosticsSuppressed) return;
    QTextStream output(stderr);
    QString path;
    for (int index = 0; index < result.stationCount; ++index) {
        if (!path.isEmpty()) path += QStringLiteral(" -> ");
        path += QString::number(result.stationIds[index]);
    }

    output << "[RoutePlanner]\n"
           << "startId=" << request.startStationId << '\n'
           << "endId=" << request.endStationId << '\n'
           << "transportMode=" << transportModeName(request.transportMode) << '\n'
           << "optimizeMode=" << optimizeModeName(request.optimizeMode) << '\n'
           << "found=" << (result.found ? "true" : "false") << '\n'
           << "stationPath:\n"
           << (path.isEmpty() ? QStringLiteral("<empty>") : path) << '\n';

    if (!result.errorMessage.isEmpty()) {
        output << "errorMessage=" << result.errorMessage << '\n';
    }
    output << "edges:\n";
    for (int index = 0; index < result.edgeCount; ++index) {
        const RoutePathEdge &edge = result.pathEdges[index];
        output << "from=" << edge.fromId
               << " to=" << edge.toId
               << " type=" << edgeTypeName(edge.type)
               << " lineId=" << edge.lineId
               << " time=" << edge.time
               << " cost=" << edge.cost
               << " weight=" << edge.calculatedWeight << '\n';
    }
    output << "visitedNodeCount=" << result.visitedNodeCount << '\n'
           << "relaxCount=" << result.relaxCount << '\n'
           << "heapPushCount=" << result.heapPushCount << '\n'
           << "heapPopCount=" << result.heapPopCount << '\n'
           << "elapsedMicroseconds=" << result.elapsedMicroseconds << '\n';
    output.flush();
#endif
}

bool sameStationPath(const RouteResult &first, const RouteResult &second)
{
    if (first.stationCount != second.stationCount) return false;
    for (int index = 0; index < first.stationCount; ++index) {
        if (first.stationIds[index] != second.stationIds[index]) return false;
    }
    return true;
}

QString stationPathText(const RouteResult &result)
{
    QString text;
    for (int index = 0; index < result.stationCount; ++index) {
        if (!text.isEmpty()) text += QStringLiteral(" -> ");
        text += QString::number(result.stationIds[index]);
    }
    return text;
}
}

RoutePlanner::RoutePlanner(const Graph &graph)
    : m_graph(graph)
{
}

RouteResult RoutePlanner::plan(const RouteRequest &request) const
{
    RouteResult result;
    result.startStationId = request.startStationId;
    result.endStationId = request.endStationId;
    result.departureTime = request.departureTime;

    if (request.startStationId < 0
        || request.startStationId >= MAX_ROUTE_STATIONS
        || m_graph.getStation(request.startStationId) == nullptr) {
        result.errorMessage = QStringLiteral("起点无效");
        printResult(request, result);
        return result;
    }
    if (request.endStationId < 0
        || request.endStationId >= MAX_ROUTE_STATIONS
        || m_graph.getStation(request.endStationId) == nullptr) {
        result.errorMessage = QStringLiteral("终点无效");
        printResult(request, result);
        return result;
    }
    if (request.startStationId == request.endStationId) {
        result.errorMessage = QStringLiteral("起点和终点不能相同");
        printResult(request, result);
        return result;
    }
    if (request.transportMode == RouteTransportMode::TransferWalkOnly) {
        result.errorMessage = QStringLiteral("当前版本不支持纯步行全程导航");
        printResult(request, result);
        return result;
    }
    if (m_graph.getVertexCount() != MAX_ROUTE_STATIONS) {
        result.errorMessage = QStringLiteral("交通网络站点数量异常");
        printResult(request, result);
        return result;
    }

    QElapsedTimer timer;
    timer.start();

    double dist[MAX_ROUTE_STATIONS];
    bool finalized[MAX_ROUTE_STATIONS];
    int previousNode[MAX_ROUTE_STATIONS];
    EdgeType previousEdgeType[MAX_ROUTE_STATIONS];
    int previousLineId[MAX_ROUTE_STATIONS];
    double previousEdgeTime[MAX_ROUTE_STATIONS];
    double previousEdgeCost[MAX_ROUTE_STATIONS];
    int previousEdgeIndex[MAX_ROUTE_STATIONS];
    const double infinity = std::numeric_limits<double>::infinity();

    for (int index = 0; index < MAX_ROUTE_STATIONS; ++index) {
        dist[index] = infinity;
        finalized[index] = false;
        previousNode[index] = -1;
        previousEdgeType[index] = EdgeType::Transfer;
        previousLineId[index] = -1;
        previousEdgeTime[index] = 0.0;
        previousEdgeCost[index] = 0.0;
        previousEdgeIndex[index] = -1;
    }

    MinHeap heap;
    heap.clear();
    dist[request.startStationId] = 0.0;
    if (!heap.push({request.startStationId, 0.0})) {
        result.errorMessage = QStringLiteral("最小堆容量不足");
        result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
        printResult(request, result);
        return result;
    }
    ++result.heapPushCount;

    while (!heap.empty()) {
        const HeapNode current = heap.pop();
        ++result.heapPopCount;
        if (current.stationId < 0 || current.stationId >= MAX_ROUTE_STATIONS) continue;
        if (current.distance > dist[current.stationId] + EPSILON) continue;
        if (finalized[current.stationId]) continue;

        finalized[current.stationId] = true;
        ++result.visitedNodeCount;
        if (current.stationId == request.endStationId) break;

        for (int edgeIndex = m_graph.getFirstEdgeIndex(current.stationId);
             edgeIndex != -1;) {
            const Edge *edge = m_graph.getEdge(edgeIndex);
            if (edge == nullptr) {
                result.errorMessage = QStringLiteral("邻接表边数据异常");
                result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
                printResult(request, result);
                return result;
            }
            const int currentEdgeIndex = edgeIndex;
            edgeIndex = edge->next;
            if (!isEdgeAllowed(edge->type, request.transportMode)) continue;
            if (edge->to < 0 || edge->to >= MAX_ROUTE_STATIONS) continue;

            const double weight = edgeWeight(*edge, request.optimizeMode);
            if (weight < 0.0) {
                result.errorMessage = QStringLiteral("边权重无效");
                result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
                printResult(request, result);
                return result;
            }
            const double candidate = dist[current.stationId] + weight;
            if (candidate + EPSILON >= dist[edge->to]) continue;

            dist[edge->to] = candidate;
            previousNode[edge->to] = current.stationId;
            previousEdgeType[edge->to] = edge->type;
            previousLineId[edge->to] = edge->lineId;
            previousEdgeTime[edge->to] = edge->time;
            previousEdgeCost[edge->to] = edge->cost;
            previousEdgeIndex[edge->to] = currentEdgeIndex;
            ++result.relaxCount;
            if (!heap.push({edge->to, candidate})) {
                result.errorMessage = QStringLiteral("最小堆容量不足");
                result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
                printResult(request, result);
                return result;
            }
            ++result.heapPushCount;
        }
    }

    if (!std::isfinite(dist[request.endStationId])) {
        result.errorMessage = QStringLiteral("当前交通方式下未找到可达路线");
        result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
        printResult(request, result);
        return result;
    }

    int reversedStations[MAX_ROUTE_STATIONS];
    int reversedCount = 0;
    int currentId = request.endStationId;
    while (currentId != -1 && reversedCount < MAX_ROUTE_STATIONS) {
        reversedStations[reversedCount++] = currentId;
        if (currentId == request.startStationId) break;
        currentId = previousNode[currentId];
    }
    if (reversedCount <= 0
        || reversedStations[reversedCount - 1] != request.startStationId) {
        result.errorMessage = QStringLiteral("路径前驱数据异常");
        result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;
        printResult(request, result);
        return result;
    }

    result.stationCount = reversedCount;
    for (int index = 0; index < reversedCount; ++index) {
        result.stationIds[index] = reversedStations[reversedCount - 1 - index];
        result.stationIdList.append(result.stationIds[index]);
    }
    result.edgeCount = result.stationCount - 1;
    for (int index = 0; index < result.edgeCount; ++index) {
        const int toId = result.stationIds[index + 1];
        RoutePathEdge &pathEdge = result.pathEdges[index];
        pathEdge.edgeId = previousEdgeIndex[toId];
        pathEdge.fromId = previousNode[toId];
        pathEdge.toId = toId;
        pathEdge.type = previousEdgeType[toId];
        pathEdge.lineId = previousLineId[toId];
        pathEdge.time = previousEdgeTime[toId];
        pathEdge.cost = previousEdgeCost[toId];
        const Edge restoredEdge {
            pathEdge.fromId, pathEdge.toId, -1, pathEdge.type,
            pathEdge.lineId, pathEdge.time, pathEdge.cost
        };
        pathEdge.calculatedWeight = edgeWeight(restoredEdge, request.optimizeMode);
        result.totalTime += pathEdge.time;
        result.totalCost += pathEdge.cost;
        result.totalWeight += pathEdge.calculatedWeight;
        if (pathEdge.type == EdgeType::Transfer) ++result.transferCount;
        if (pathEdge.type == EdgeType::Transfer) {
            result.walkingMinutes += qRound(pathEdge.time);
        }
        result.edgeIds.append(pathEdge.edgeId);
    }

    result.found = true;
    result.arrivalTime = result.departureTime.isValid()
        ? result.departureTime.addSecs(qRound64(result.totalTime * 60.0))
        : QTime();
    result.totalMinutes = qRound(result.totalTime);
    // A conservative urban interchange walking speed of 80 m/minute gives a
    // useful summary without changing any graph weight.
    result.walkingDistanceKm = result.walkingMinutes * 0.08;
    result.departureTimeText = result.departureTime.toString(QStringLiteral("HH:mm"));
    result.arrivalTimeText = result.arrivalTime.toString(QStringLiteral("HH:mm"));
    result.elapsedMicroseconds = timer.nsecsElapsed() / 1000;

#ifndef NDEBUG
    if (std::abs(result.totalWeight - dist[request.endStationId]) > RESULT_EPSILON) {
        QTextStream(stderr) << "[RoutePlanner Warning] recovered totalWeight differs from dist[endId]\n";
    }
#endif
    QString validationError;
    if (!validateRouteResult(m_graph, request, result, &validationError)) {
#ifndef NDEBUG
        qCritical().noquote() << QStringLiteral("[RoutePlanner Validation] FAIL: %1")
                                     .arg(validationError);
#else
        qCritical() << "RoutePlanner result validation failed";
#endif
        const qint64 elapsedMicroseconds = result.elapsedMicroseconds;
        result = RouteResult {};
        result.startStationId = request.startStationId;
        result.endStationId = request.endStationId;
        result.departureTime = request.departureTime;
        result.elapsedMicroseconds = elapsedMicroseconds;
        result.errorMessage = QStringLiteral("路线结果校验失败，请检查交通网络数据");
    }
    printResult(request, result);
    return result;
}

bool validateRouteResult(const Graph &graph,
                         const RouteRequest &request,
                         const RouteResult &result,
                         QString *errorMessage)
{
    QString error;
    const auto fail = [&](const QString &message) {
        error = message;
        return false;
    };

    if (!result.found) {
        if (result.stationCount != 0 || result.edgeCount != 0) {
            fail(QStringLiteral("未找到路径时站点和边数量必须为0"));
        }
        if (errorMessage != nullptr) *errorMessage = error;
        return error.isEmpty();
    }

    if (result.stationCount < 2 || result.stationCount > MAX_ROUTE_STATIONS) {
        fail(QStringLiteral("stationCount超出有效范围"));
    } else if (result.edgeCount != result.stationCount - 1
               || result.edgeCount > MAX_ROUTE_EDGES) {
        fail(QStringLiteral("edgeCount必须等于stationCount-1"));
    } else if (result.stationIds[0] != request.startStationId) {
        fail(QStringLiteral("路径首站不是请求起点"));
    } else if (result.stationIds[result.stationCount - 1] != request.endStationId) {
        fail(QStringLiteral("路径末站不是请求终点"));
    }

    bool seen[MAX_ROUTE_STATIONS] {};
    double totalTime = 0.0;
    double totalCost = 0.0;
    double totalWeight = 0.0;
    int transferCount = 0;

    for (int index = 0; error.isEmpty() && index < result.stationCount; ++index) {
        const int stationId = result.stationIds[index];
        if (stationId < 0 || stationId >= MAX_ROUTE_STATIONS
            || graph.getStation(stationId) == nullptr) {
            fail(QStringLiteral("路径包含无效站点ID"));
        } else if (seen[stationId]) {
            fail(QStringLiteral("路径中存在重复节点或前驱循环"));
        } else {
            seen[stationId] = true;
        }
    }

    for (int index = 0; error.isEmpty() && index < result.edgeCount; ++index) {
        const RoutePathEdge &pathEdge = result.pathEdges[index];
        if (pathEdge.fromId != result.stationIds[index]
            || pathEdge.toId != result.stationIds[index + 1]) {
            fail(QStringLiteral("路径边与站点序列不一致"));
            break;
        }
        if (!isEdgeAllowed(pathEdge.type, request.transportMode)) {
            fail(QStringLiteral("路径包含当前交通方式禁止的边"));
            break;
        }

        bool matchingGraphEdge = false;
        for (int edgeIndex = graph.getFirstEdgeIndex(pathEdge.fromId);
             edgeIndex != -1;) {
            const Edge *graphEdge = graph.getEdge(edgeIndex);
            if (graphEdge == nullptr) break;
            edgeIndex = graphEdge->next;
            if (graphEdge->to == pathEdge.toId
                && graphEdge->type == pathEdge.type
                && graphEdge->lineId == pathEdge.lineId
                && std::abs(graphEdge->time - pathEdge.time) <= RESULT_EPSILON
                && std::abs(graphEdge->cost - pathEdge.cost) <= RESULT_EPSILON) {
                matchingGraphEdge = true;
                break;
            }
        }
        if (!matchingGraphEdge) {
            fail(QStringLiteral("路径边与Graph邻接表不一致"));
            break;
        }

        const Edge edgeForWeight {
            pathEdge.fromId, pathEdge.toId, -1, pathEdge.type,
            pathEdge.lineId, pathEdge.time, pathEdge.cost
        };
        const double expectedWeight = edgeWeight(edgeForWeight, request.optimizeMode);
        if (std::abs(expectedWeight - pathEdge.calculatedWeight) > RESULT_EPSILON) {
            fail(QStringLiteral("路径边综合权重不一致"));
            break;
        }
        totalTime += pathEdge.time;
        totalCost += pathEdge.cost;
        totalWeight += pathEdge.calculatedWeight;
        if (pathEdge.type == EdgeType::Transfer) ++transferCount;
    }

    if (error.isEmpty() && std::abs(totalTime - result.totalTime) > RESULT_EPSILON) {
        fail(QStringLiteral("totalTime与路径边求和不一致"));
    }
    if (error.isEmpty() && std::abs(totalCost - result.totalCost) > RESULT_EPSILON) {
        fail(QStringLiteral("totalCost与路径边求和不一致"));
    }
    if (error.isEmpty() && std::abs(totalWeight - result.totalWeight) > RESULT_EPSILON) {
        fail(QStringLiteral("totalWeight与路径边求和不一致"));
    }
    if (error.isEmpty() && transferCount != result.transferCount) {
        fail(QStringLiteral("transferCount与换乘边数量不一致"));
    }

    if (errorMessage != nullptr) *errorMessage = error;
    return error.isEmpty();
}

void findOptimizationDifferenceCases(const Graph &graph,
                                     const RoutePlanner &planner)
{
    Q_UNUSED(graph);
#ifdef NDEBUG
    Q_UNUSED(planner);
    return;
#else
    diagnosticsSuppressed = true;
    int foundCount = 0;
    QTextStream output(stderr);
    for (int startId = 0; startId < MAX_ROUTE_STATIONS && foundCount < 3; ++startId) {
        for (int endId = 0; endId < MAX_ROUTE_STATIONS && foundCount < 3; ++endId) {
            if (startId == endId) continue;
            RouteRequest timeRequest;
            timeRequest.startStationId = startId;
            timeRequest.endStationId = endId;
            timeRequest.transportMode = RouteTransportMode::Mixed;
            timeRequest.optimizeMode = RouteOptimizeMode::TimeFirst;
            timeRequest.departureTime = QTime(8, 30);
            RouteRequest economyRequest = timeRequest;
            economyRequest.optimizeMode = RouteOptimizeMode::EconomyFirst;
            const RouteResult timeResult = planner.plan(timeRequest);
            const RouteResult economyResult = planner.plan(economyRequest);
            if (!timeResult.found || !economyResult.found) continue;
            const bool differs = !sameStationPath(timeResult, economyResult)
                || std::abs(timeResult.totalTime - economyResult.totalTime) > RESULT_EPSILON
                || std::abs(timeResult.totalCost - economyResult.totalCost) > RESULT_EPSILON;
            if (!differs) continue;

            output << "[Optimization Difference]\n"
                   << "startId=" << startId << '\n'
                   << "endId=" << endId << '\n'
                   << "TimeFirst:\npath=" << stationPathText(timeResult) << '\n'
                   << "time=" << timeResult.totalTime << '\n'
                   << "cost=" << timeResult.totalCost << '\n'
                   << "EconomyFirst:\npath=" << stationPathText(economyResult) << '\n'
                   << "time=" << economyResult.totalTime << '\n'
                   << "cost=" << economyResult.totalCost << '\n';
            ++foundCount;
        }
    }
    diagnosticsSuppressed = false;
    output.flush();
#endif
}
