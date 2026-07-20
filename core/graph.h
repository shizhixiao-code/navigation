#pragma once

#include "types.h"

class Graph
{
public:
    static constexpr int MAX_VERTICES = 50;
    static constexpr int MAX_EDGES = 400;

    Graph();

    void clear();

    bool addStation(const Station &station);

    bool addDirectedEdge(
        int from,
        int to,
        EdgeType type,
        int lineId,
        double time,
        double cost
    );

    bool addUndirectedEdge(
        int from,
        int to,
        EdgeType type,
        int lineId,
        double time,
        double cost
    );

    const Station *getStation(int id) const;
    const Edge *getEdge(int edgeIndex) const;

    int getFirstEdgeIndex(int stationId) const;
    int getVertexCount() const;
    int getEdgeCount() const;

private:
    Station vertices[MAX_VERTICES];
    int head[MAX_VERTICES];
    Edge edges[MAX_EDGES];

    int vertexCount;
    int edgeCount;
};
