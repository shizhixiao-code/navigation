#include "graph.h"

Graph::Graph()
{
    clear();
}

void Graph::clear()
{
    for (int i = 0; i < MAX_VERTICES; ++i) {
        head[i] = -1;
    }

    vertexCount = 0;
    edgeCount = 0;
}

bool Graph::addStation(const Station &station)
{
    if (vertexCount >= MAX_VERTICES || station.id != vertexCount) {
        return false;
    }

    vertices[vertexCount] = station;
    head[vertexCount] = -1;
    ++vertexCount;
    return true;
}

bool Graph::addDirectedEdge(
    int from,
    int to,
    EdgeType type,
    int lineId,
    double time,
    double cost
)
{
    if (edgeCount >= MAX_EDGES
        || from < 0 || from >= vertexCount
        || to < 0 || to >= vertexCount) {
        return false;
    }

    edges[edgeCount].from = from;
    edges[edgeCount].to = to;
    edges[edgeCount].next = head[from];
    edges[edgeCount].type = type;
    edges[edgeCount].lineId = lineId;
    edges[edgeCount].time = time;
    edges[edgeCount].cost = cost;

    head[from] = edgeCount;
    ++edgeCount;
    return true;
}

bool Graph::addUndirectedEdge(
    int from,
    int to,
    EdgeType type,
    int lineId,
    double time,
    double cost
)
{
    if (edgeCount > MAX_EDGES - 2
        || from < 0 || from >= vertexCount
        || to < 0 || to >= vertexCount) {
        return false;
    }

    return addDirectedEdge(from, to, type, lineId, time, cost)
        && addDirectedEdge(to, from, type, lineId, time, cost);
}

const Station *Graph::getStation(int id) const
{
    if (id < 0 || id >= vertexCount) {
        return nullptr;
    }

    return &vertices[id];
}

const Edge *Graph::getEdge(int edgeIndex) const
{
    if (edgeIndex < 0 || edgeIndex >= edgeCount) {
        return nullptr;
    }

    return &edges[edgeIndex];
}

int Graph::getFirstEdgeIndex(int stationId) const
{
    if (stationId < 0 || stationId >= vertexCount) {
        return -1;
    }

    return head[stationId];
}

int Graph::getVertexCount() const
{
    return vertexCount;
}

int Graph::getEdgeCount() const
{
    return edgeCount;
}
