#pragma once

#include "../core/routetypes.h"

class Graph;

class RoutePlanner
{
public:
    explicit RoutePlanner(const Graph &graph);

    RouteResult plan(const RouteRequest &request) const;

private:
    const Graph &m_graph;
};

bool validateRouteResult(const Graph &graph,
                         const RouteRequest &request,
                         const RouteResult &result,
                         QString *errorMessage = nullptr);

void findOptimizationDifferenceCases(const Graph &graph,
                                     const RoutePlanner &planner);
