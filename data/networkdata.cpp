#include "networkdata.h"

#include "../core/graph.h"

#include <QDebug>
#include <QFile>
#include <QPointF>
#include <QStringList>
#include <QTextStream>
#include <QtGlobal>

#include <array>

namespace
{
constexpr int kStationCount = 45;
constexpr int kLineCount = 5;
constexpr int kStationsPerLine = 9;
constexpr int kExpectedDirectedLineEdges = 80;
constexpr int kExpectedDirectedTransferEdges = 14;
constexpr int kExpectedDirectedEdgeCount =
    kExpectedDirectedLineEdges + kExpectedDirectedTransferEdges;

constexpr int kLineM1 = 1;
constexpr int kLineM2 = 2;
constexpr int kLineB1 = 101;
constexpr int kLineB2 = 102;
constexpr int kLineB3 = 103;
constexpr int kTransferLine = -1;

struct LineDefinition
{
    const char *code;
    EdgeType edgeType;
    int lineId;
    int stationIds[kStationsPerLine];
};

constexpr LineDefinition kLines[kLineCount] = {
    {"M1", EdgeType::Metro, kLineM1, {0, 1, 2, 3, 4, 5, 6, 7, 8}},
    {"M2", EdgeType::Metro, kLineM2, {9, 10, 11, 12, 13, 14, 15, 16, 17}},
    {"B1", EdgeType::Bus, kLineB1, {18, 19, 20, 21, 22, 23, 24, 25, 26}},
    {"B2", EdgeType::Bus, kLineB2, {27, 28, 29, 30, 31, 32, 33, 34, 35}},
    {"B3", EdgeType::Bus, kLineB3, {36, 37, 38, 39, 40, 41, 42, 43, 44}}
};

struct TransferPair
{
    int metroStationId;
    int busStationId;
};

constexpr TransferPair kTransfers[] = {
    {9, 21},   // M2-01 <-> B1-04
    {12, 25},  // M2-04 <-> B1-08
    {1, 29},   // M1-02 <-> B2-03
    {3, 31},   // M1-04 <-> B2-05
    {5, 33},   // M1-06 <-> B2-07
    {7, 40},   // M1-08 <-> B3-05
    {16, 42}   // M2-08 <-> B3-07
};

constexpr int kTransferPairCount =
    static_cast<int>(sizeof(kTransfers) / sizeof(kTransfers[0]));

const char *const kStationNames[kStationCount] = {
    "大学园", "学府路", "五角场", "科技园", "市民广场",
    "中心医院", "滨江公园", "东部社区", "东城门",

    "北部社区", "书香里", "文化中心", "星河广场", "云栖路",
    "南部商业区", "会展中心", "临港新城", "东部客运中心",

    "北城起点", "北城住区", "书香社区", "北站接驳", "大学园北门",
    "科技园北门", "中央商务区", "星河广场北", "河畔花园",

    "西南社区", "大学城南门", "老城区公交站", "市民广场南", "科技园公交枢纽",
    "中心医院南门", "滨江中路", "东门公交站", "临港大道",

    "南部社区", "杨浦公园南", "江湾路", "市民广场东", "滨江公园东",
    "会展南路", "临港枢纽", "东部居住区", "滨海社区"
};

QString expectedLineCode(const int stationId)
{
    return QString::fromLatin1(kLines[stationId / kStationsPerLine].code);
}

QString expectedDisplayCode(const int stationId)
{
    const QString lineCode = expectedLineCode(stationId);
    return QStringLiteral("%1-%2")
        .arg(lineCode)
        .arg(stationId % kStationsPerLine + 1, 2, 10, QLatin1Char('0'));
}

StationType stationTypeForLine(const QString &lineCode)
{
    return lineCode.startsWith(QLatin1Char('M'))
        ? StationType::Metro
        : StationType::Bus;
}

bool loadFrozenStations(Station stations[kStationCount], QString &error)
{
    QFile file(QStringLiteral(":/assets/calibration_points_final.csv"));

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        error = QStringLiteral("无法打开冻结校准坐标资源");
        return false;
    }

    QTextStream stream(&file);
    const QString header = stream.readLine().trimmed();

    if (header != QStringLiteral("stationId,displayCode,line,type,x,y")) {
        error = QStringLiteral("冻结校准坐标表表头无效");
        return false;
    }

    bool seen[kStationCount] = {};
    int rowCount = 0;

    while (!stream.atEnd()) {
        const QString row = stream.readLine().trimmed();

        if (row.isEmpty()) {
            continue;
        }

        const QStringList fields = row.split(QLatin1Char(','));

        if (fields.size() != 6 || rowCount >= kStationCount) {
            error = QStringLiteral("冻结校准坐标表第%1行格式无效").arg(rowCount + 2);
            return false;
        }

        bool idOk = false;
        bool xOk = false;
        bool yOk = false;
        const int stationId = fields.at(0).toInt(&idOk);
        const double x = fields.at(4).toDouble(&xOk);
        const double y = fields.at(5).toDouble(&yOk);
        const QString displayCode = fields.at(1);
        const QString lineCode = fields.at(2);
        const QString typeCode = fields.at(3);

        if (!idOk || !xOk || !yOk || stationId < 0 || stationId >= kStationCount
            || seen[stationId]) {
            error = QStringLiteral("冻结校准坐标表包含无效或重复stationId");
            return false;
        }

        if (lineCode != expectedLineCode(stationId)
            || displayCode != expectedDisplayCode(stationId)
            || (stationTypeForLine(lineCode) == StationType::Metro
                && typeCode != QStringLiteral("metro"))
            || (stationTypeForLine(lineCode) == StationType::Bus
                && typeCode != QStringLiteral("bus"))) {
            error = QStringLiteral("冻结校准坐标表的线路或显示编号不匹配：%1")
                        .arg(displayCode);
            return false;
        }

        stations[stationId] = {
            stationId,
            QString::fromUtf8(kStationNames[stationId]),
            stationTypeForLine(lineCode),
            QPointF(x, y),
            lineCode,
            displayCode
        };
        seen[stationId] = true;
        ++rowCount;
    }

    if (rowCount != kStationCount) {
        error = QStringLiteral("冻结校准坐标表应包含45个站点，实际为%1个").arg(rowCount);
        return false;
    }

    for (int stationId = 0; stationId < kStationCount; ++stationId) {
        if (!seen[stationId]) {
            error = QStringLiteral("冻结校准坐标表缺少stationId=%1").arg(stationId);
            return false;
        }
    }

    return true;
}

bool addLine(Graph &graph, const LineDefinition &line)
{
    const double time = line.edgeType == EdgeType::Metro ? 2.0 : 5.0;
    const double cost = line.edgeType == EdgeType::Metro ? 1.0 : 0.3;

    for (int index = 0; index + 1 < kStationsPerLine; ++index) {
        if (!graph.addUndirectedEdge(
                line.stationIds[index],
                line.stationIds[index + 1],
                line.edgeType,
                line.lineId,
                time,
                cost)) {
            return false;
        }
    }

    return true;
}

int lineIndexForId(const int lineId)
{
    for (int index = 0; index < kLineCount; ++index) {
        if (kLines[index].lineId == lineId) {
            return index;
        }
    }

    return -1;
}

bool isExpectedLineEdge(const Edge &edge)
{
    const int lineIndex = lineIndexForId(edge.lineId);

    if (lineIndex < 0 || edge.type != kLines[lineIndex].edgeType) {
        return false;
    }

    const LineDefinition &line = kLines[lineIndex];

    for (int index = 0; index + 1 < kStationsPerLine; ++index) {
        const int first = line.stationIds[index];
        const int second = line.stationIds[index + 1];

        if ((edge.from == first && edge.to == second)
            || (edge.from == second && edge.to == first)) {
            return true;
        }
    }

    return false;
}

bool areConnectedByExpectedTransfer(const int first, const int second)
{
    for (const TransferPair &transfer : kTransfers) {
        if ((first == transfer.metroStationId && second == transfer.busStationId)
            || (first == transfer.busStationId && second == transfer.metroStationId)) {
            return true;
        }
    }

    return false;
}

bool isWholeGraphConnected(const Graph &graph)
{
    bool visited[Graph::MAX_VERTICES] = {};
    int queue[Graph::MAX_VERTICES] = {};
    int queueHead = 0;
    int queueTail = 0;

    queue[queueTail++] = 0;
    visited[0] = true;

    while (queueHead < queueTail) {
        const int current = queue[queueHead++];

        for (int edgeIndex = graph.getFirstEdgeIndex(current);
             edgeIndex != -1;) {
            const Edge *edge = graph.getEdge(edgeIndex);

            if (edge == nullptr) {
                return false;
            }

            if (!visited[edge->to]) {
                visited[edge->to] = true;
                queue[queueTail++] = edge->to;
            }

            edgeIndex = edge->next;
        }
    }

    for (int stationId = 0; stationId < graph.getVertexCount(); ++stationId) {
        if (!visited[stationId]) {
            return false;
        }
    }

    return true;
}
}

bool NetworkData::validateNetwork(const Graph &graph, QString *errorMessage)
{
    QString error;

    if (graph.getVertexCount() != kStationCount) {
        error = QStringLiteral("站点总数应为45，实际为%1").arg(graph.getVertexCount());
    }

    int lineStationCounts[kLineCount] = {};

    for (int stationId = 0; error.isEmpty() && stationId < graph.getVertexCount(); ++stationId) {
        const Station *station = graph.getStation(stationId);

        if (station == nullptr || station->id != stationId) {
            error = QStringLiteral("stationId不连续，期望%1").arg(stationId);
            break;
        }

        if (station->name.isEmpty() || station->lineCode.isEmpty()
            || station->displayCode.isEmpty()) {
            error = QStringLiteral("站点%1缺少正式名称或校准编号").arg(stationId);
            break;
        }

        if (station->position.x() < 0.0 || station->position.x() > 1600.0
            || station->position.y() < 0.0 || station->position.y() > 1000.0) {
            error = QStringLiteral("站点%1坐标超出1600×1000逻辑区域").arg(station->displayCode);
            break;
        }

        const int lineIndex = lineIndexForId(
            station->lineCode == QStringLiteral("M1") ? kLineM1
                : station->lineCode == QStringLiteral("M2") ? kLineM2
                : station->lineCode == QStringLiteral("B1") ? kLineB1
                : station->lineCode == QStringLiteral("B2") ? kLineB2
                : station->lineCode == QStringLiteral("B3") ? kLineB3
                : 0);

        if (lineIndex < 0 || station->lineCode != expectedLineCode(stationId)
            || station->displayCode != expectedDisplayCode(stationId)) {
            error = QStringLiteral("站点%1线路编号不符合冻结数据").arg(stationId);
            break;
        }

        ++lineStationCounts[lineIndex];

        for (int otherId = 0; otherId < stationId; ++otherId) {
            const Station *other = graph.getStation(otherId);

            if (other != nullptr && other->name == station->name) {
                error = QStringLiteral("存在重复站名：%1").arg(station->name);
                break;
            }

            if (other != nullptr && other->position == station->position) {
                error = QStringLiteral("存在重复校准坐标：%1").arg(station->displayCode);
                break;
            }
        }

        if (graph.getFirstEdgeIndex(stationId) == -1) {
            error = QStringLiteral("存在孤立站点：%1").arg(station->displayCode);
            break;
        }
    }

    for (int index = 0; error.isEmpty() && index < kLineCount; ++index) {
        if (lineStationCounts[index] != kStationsPerLine) {
            error = QStringLiteral("线路%1应有9个站，实际为%2")
                        .arg(QString::fromLatin1(kLines[index].code))
                        .arg(lineStationCounts[index]);
        }
    }

    int directedLineEdgeCounts[kLineCount] = {};
    int directedTransferEdgeCount = 0;

    for (int edgeIndex = 0; error.isEmpty() && edgeIndex < graph.getEdgeCount(); ++edgeIndex) {
        const Edge *edge = graph.getEdge(edgeIndex);

        if (edge == nullptr || graph.getStation(edge->from) == nullptr
            || graph.getStation(edge->to) == nullptr) {
            error = QStringLiteral("边%1引用不存在的节点").arg(edgeIndex);
            break;
        }

        if (edge->time < 0.0 || edge->cost < 0.0) {
            error = QStringLiteral("边%1的时间或费用为负").arg(edgeIndex);
            break;
        }

        if (edge->type == EdgeType::Transfer) {
            const Station *from = graph.getStation(edge->from);
            const Station *to = graph.getStation(edge->to);
            const bool isMetroBusPair =
                (from->type == StationType::Metro && to->type == StationType::Bus)
                || (from->type == StationType::Bus && to->type == StationType::Metro);

            if (!isMetroBusPair || edge->lineId != kTransferLine
                || edge->time != 6.0 || edge->cost != 0.0
                || !areConnectedByExpectedTransfer(edge->from, edge->to)) {
                error = QStringLiteral("换乘边%1不符合冻结的地铁—公交换乘关系").arg(edgeIndex);
                break;
            }

            ++directedTransferEdgeCount;
            continue;
        }

        const int lineIndex = lineIndexForId(edge->lineId);
        const bool expectedMetro = lineIndex >= 0 && kLines[lineIndex].edgeType == EdgeType::Metro;
        const bool expectedBus = lineIndex >= 0 && kLines[lineIndex].edgeType == EdgeType::Bus;

        if (!isExpectedLineEdge(*edge)
            || (expectedMetro && (edge->time != 2.0 || edge->cost != 1.0))
            || (expectedBus && (edge->time != 5.0 || edge->cost != 0.3))) {
            error = QStringLiteral("线路边%1不是相邻站点或参数不正确").arg(edgeIndex);
            break;
        }

        ++directedLineEdgeCounts[lineIndex];
    }

    for (int index = 0; error.isEmpty() && index < kLineCount; ++index) {
        if (directedLineEdgeCounts[index] != 16) {
            error = QStringLiteral("线路%1应有16条有向相邻边，实际为%2")
                        .arg(QString::fromLatin1(kLines[index].code))
                        .arg(directedLineEdgeCounts[index]);
        }
    }

    if (error.isEmpty() && directedTransferEdgeCount != kExpectedDirectedTransferEdges) {
        error = QStringLiteral("换乘有向边应为14条，实际为%1").arg(directedTransferEdgeCount);
    }

    if (error.isEmpty() && graph.getEdgeCount() != kExpectedDirectedEdgeCount) {
        error = QStringLiteral("Graph有向edgeCount应为94，实际为%1").arg(graph.getEdgeCount());
    }

    if (error.isEmpty() && !isWholeGraphConnected(graph)) {
        error = QStringLiteral("冻结交通图并非整体连通");
    }

    if (errorMessage != nullptr) {
        *errorMessage = error;
    }

    return error.isEmpty();
}

void NetworkData::buildDemoNetwork(Graph &graph)
{
    graph.clear();

    Station stations[kStationCount];
    QString loadError;

    if (!loadFrozenStations(stations, loadError)) {
        qFatal("Failed to load frozen calibration data: %s", qUtf8Printable(loadError));
    }

    for (const Station &station : stations) {
        if (!graph.addStation(station)) {
            qFatal("Failed to add frozen station with ID %d", station.id);
        }
    }

    for (const LineDefinition &line : kLines) {
        if (!addLine(graph, line)) {
            qFatal("Failed to add adjacent edges for line %s", line.code);
        }
    }

    for (const TransferPair &transfer : kTransfers) {
        if (!graph.addUndirectedEdge(
                transfer.metroStationId,
                transfer.busStationId,
                EdgeType::Transfer,
                kTransferLine,
                6.0,
                0.0)) {
            qFatal("Failed to add frozen transfer edge");
        }
    }

    QString validationError;

    if (!validateNetwork(graph, &validationError)) {
        qFatal("Frozen network validation failed: %s", qUtf8Printable(validationError));
    }

    qInfo().noquote()
        << QStringLiteral("第13A步正式网络验证通过：45个站点，40条线路无向边，7条换乘无向边，94条有向边。");
}
