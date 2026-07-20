#pragma once

#include <QPointF>
#include <QString>

enum class StationType
{
    Metro,
    Bus
};

enum class EdgeType
{
    Metro,
    Bus,
    Transfer
};

enum class OptimizeMode
{
    TimeFirst,
    EconomyFirst
};

struct Station
{
    int id;
    QString name;
    StationType type;
    QPointF position;

    // 正式网络保留校准阶段的线路及显示编号，方便后续绘制和调试。
    QString lineCode;
    QString displayCode;
};

struct Edge
{
    int from;
    int to;
    int next;

    EdgeType type;
    int lineId;

    double time;
    double cost;
};

struct HeapNode
{
    int stationId;
    double distance;
};

struct PathResult
{
    bool found = false;

    int vertexPath[60];
    int edgePath[60];

    int vertexCount = 0;
    int edgeCount = 0;

    double totalWeight = 0;
    double totalTime = 0;
    double totalCost = 0;

    int transferCount = 0;
    int visitedCount = 0;
};
