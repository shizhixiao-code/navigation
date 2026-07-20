#include "dijkstra.h"

#include "minheap.h"
#include "routetypes.h"

#include <limits>

PathResult Dijkstra::dijkstra(
    const Graph &graph,
    int startId,
    int endId,
    OptimizeMode mode
)
{
    PathResult result;

    if (graph.getVertexCount() == 0
        || graph.getStation(startId) == nullptr
        || graph.getStation(endId) == nullptr) {
        return result;
    }

    if (startId == endId) {
        result.found = true;
        result.vertexPath[0] = startId;
        result.vertexCount = 1;
        result.visitedCount = 1;
        return result;
    }

    const double infinity = std::numeric_limits<double>::infinity();

    for (int i = 0; i < Graph::MAX_VERTICES; ++i) {
        dist[i] = infinity;
        previousVertex[i] = -1;
        previousEdge[i] = -1;
        settled[i] = false;
    }

    MinHeap heap;
    dist[startId] = 0.0;

    if (!heap.push({startId, 0.0})) {
        return result;
    }

    while (!heap.empty()) {
        const HeapNode node = heap.pop();
        const int current = node.stationId;

        if (current < 0 || current >= Graph::MAX_VERTICES
            || settled[current]
            || node.distance > dist[current]) {
            continue;
        }

        settled[current] = true;
        ++result.visitedCount;

        if (current == endId) {
            break;
        }

        for (int edgeIndex = graph.getFirstEdgeIndex(current);
             edgeIndex != -1;) {
            const Edge *edge = graph.getEdge(edgeIndex);

            if (edge == nullptr) {
                return result;
            }

            const int nextStation = edge->to;

            if (!settled[nextStation]) {
                const double candidateDistance =
                    dist[current] + calculateWeight(*edge, mode);

                if (candidateDistance < dist[nextStation]) {
                    dist[nextStation] = candidateDistance;
                    previousVertex[nextStation] = current;
                    previousEdge[nextStation] = edgeIndex;

                    if (!heap.push({nextStation, candidateDistance})) {
                        return result;
                    }
                }
            }

            edgeIndex = edge->next;
        }
    }

    if (!settled[endId]) {
        return result;
    }

    int reversedVertices[60];
    int reversedEdges[60];
    int reversedVertexCount = 0;
    int reversedEdgeCount = 0;
    int current = endId;

    while (current != -1 && reversedVertexCount < 60) {
        reversedVertices[reversedVertexCount] = current;
        ++reversedVertexCount;

        if (current == startId) {
            break;
        }

        const int edgeIndex = previousEdge[current];

        if (edgeIndex == -1 || reversedEdgeCount >= 60) {
            return result;
        }

        reversedEdges[reversedEdgeCount] = edgeIndex;
        ++reversedEdgeCount;
        current = previousVertex[current];
    }

    if (current != startId) {
        return result;
    }

    result.vertexCount = reversedVertexCount;
    result.edgeCount = reversedEdgeCount;

    for (int i = 0; i < reversedVertexCount; ++i) {
        result.vertexPath[i] = reversedVertices[reversedVertexCount - 1 - i];
    }

    for (int i = 0; i < reversedEdgeCount; ++i) {
        result.edgePath[i] = reversedEdges[reversedEdgeCount - 1 - i];
    }

    result.totalWeight = dist[endId];

    for (int i = 0; i < result.edgeCount; ++i) {
        const Edge *edge = graph.getEdge(result.edgePath[i]);

        if (edge == nullptr) {
            return result;
        }

        result.totalTime += edge->time;
        result.totalCost += edge->cost;

        if (edge->type == EdgeType::Transfer) {
            ++result.transferCount;
        }
    }

    result.found = true;
    return result;
}

double Dijkstra::calculateWeight(const Edge &edge, OptimizeMode mode) const
{
    return edgeWeight(edge,
                      mode == OptimizeMode::TimeFirst
                          ? RouteOptimizeMode::TimeFirst
                          : RouteOptimizeMode::EconomyFirst);
}
