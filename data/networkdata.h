#pragma once

class Graph;
class QString;

class NetworkData
{
public:
    static void buildDemoNetwork(Graph &graph);
    static bool validateNetwork(const Graph &graph, QString *errorMessage = nullptr);
};
