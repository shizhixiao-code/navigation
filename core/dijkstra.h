#pragma once

#include "graph.h"

class Dijkstra
{
public:
    PathResult dijkstra(
        const Graph &graph,
        int startId,
        int endId,
        OptimizeMode mode
    );

private:
    double dist[Graph::MAX_VERTICES];
    int previousVertex[Graph::MAX_VERTICES];
    int previousEdge[Graph::MAX_VERTICES];
    bool settled[Graph::MAX_VERTICES];

    double calculateWeight(const Edge &edge, OptimizeMode mode) const;
};
