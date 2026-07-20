#include "core/dijkstra.h"
#include "data/networkdata.h"

#include <QCoreApplication>
#include <QTextStream>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

#include <cmath>

namespace
{
struct ExpectedResult
{
    bool found;
    const int *vertexPath;
    int vertexCount;
    double totalWeight;
    double totalTime;
    double totalCost;
    int transferCount;
    int visitedCount;
};

bool approximatelyEqual(double left, double right)
{
    return std::abs(left - right) < 0.000001;
}

QString optimizeModeName(OptimizeMode mode)
{
    return mode == OptimizeMode::TimeFirst
        ? QStringLiteral("时间优先")
        : QStringLiteral("经济优先");
}

QString stationDescription(const Graph &graph, int stationId)
{
    const Station *station = graph.getStation(stationId);

    if (station == nullptr) {
        return QStringLiteral("%1（不存在）").arg(stationId);
    }

    return QStringLiteral("%1（%2）")
        .arg(stationId)
        .arg(station->name);
}

QString pathDescription(const Graph &graph, const PathResult &result)
{
    if (!result.found || result.vertexCount == 0) {
        return QStringLiteral("无");
    }

    QString description;

    for (int i = 0; i < result.vertexCount; ++i) {
        if (i > 0) {
            description += QStringLiteral(" → ");
        }

        description += stationDescription(graph, result.vertexPath[i]);
    }

    return description;
}

bool resultMatches(
    const Graph &graph,
    const PathResult &actual,
    const ExpectedResult &expected
)
{
    if (actual.found != expected.found
        || actual.vertexCount != expected.vertexCount
        || !approximatelyEqual(actual.totalWeight, expected.totalWeight)
        || !approximatelyEqual(actual.totalTime, expected.totalTime)
        || !approximatelyEqual(actual.totalCost, expected.totalCost)
        || actual.transferCount != expected.transferCount) {
        return false;
    }

    if (actual.found && actual.edgeCount != actual.vertexCount - 1) {
        return false;
    }

    for (int i = 0; i < expected.vertexCount; ++i) {
        if (actual.vertexPath[i] != expected.vertexPath[i]) {
            return false;
        }
    }

    if (expected.visitedCount >= 0) {
        return actual.visitedCount == expected.visitedCount;
    }

    return actual.visitedCount > 0
        && actual.visitedCount <= graph.getVertexCount();
}

bool runTest(
    QTextStream &output,
    const QString &testName,
    const Graph &graph,
    Dijkstra &solver,
    int startId,
    int endId,
    OptimizeMode mode,
    const ExpectedResult &expected,
    PathResult *actualResult = nullptr
)
{
    const PathResult result = solver.dijkstra(graph, startId, endId, mode);
    const bool passed = resultMatches(graph, result, expected);

    output << QStringLiteral("测试名称：") << testName << '\n';
    output << QStringLiteral("起点：")
           << stationDescription(graph, startId) << '\n';
    output << QStringLiteral("终点：")
           << stationDescription(graph, endId) << '\n';
    output << QStringLiteral("优化模式：") << optimizeModeName(mode) << '\n';
    output << QStringLiteral("节点路径：")
           << pathDescription(graph, result) << '\n';
    output << QStringLiteral("总时间：") << result.totalTime
           << QStringLiteral(" 分钟\n");
    output << QStringLiteral("总费用：") << result.totalCost
           << QStringLiteral(" 元\n");
    output << QStringLiteral("换乘次数：") << result.transferCount << '\n';
    output << QStringLiteral("访问节点：") << result.visitedCount << '\n';
    output << QStringLiteral("测试结果：")
           << (passed ? QStringLiteral("通过") : QStringLiteral("失败"))
           << "\n\n";

    if (actualResult != nullptr) {
        *actualResult = result;
    }

    return passed;
}

bool pathsAreDifferent(const PathResult &left, const PathResult &right)
{
    if (left.vertexCount != right.vertexCount) {
        return true;
    }

    for (int i = 0; i < left.vertexCount; ++i) {
        if (left.vertexPath[i] != right.vertexPath[i]) {
            return true;
        }
    }

    return false;
}
}

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    QTextStream output(stdout);

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    output.setEncoding(QStringConverter::Utf8);
#else
    output.setCodec("UTF-8");
#endif

    output.setRealNumberNotation(QTextStream::FixedNotation);
    output.setRealNumberPrecision(2);

    Graph graph;
    NetworkData::buildDemoNetwork(graph);
    Dijkstra solver;

    int passedCount = 0;
    constexpr int testCount = 10;

    const int sameMetroPath[] = {0, 1, 2};
    passedCount += runTest(
        output,
        QStringLiteral("同一地铁线路"),
        graph,
        solver,
        0,
        2,
        OptimizeMode::TimeFirst,
        {true, sameMetroPath, 3, 4.0, 4.0, 2.0, 0, -1}
    );

    const int sameBusPath[] = {17, 18, 19, 20};
    passedCount += runTest(
        output,
        QStringLiteral("同一公交线路"),
        graph,
        solver,
        17,
        20,
        OptimizeMode::TimeFirst,
        {true, sameBusPath, 4, 15.0, 15.0, 0.9, 0, -1}
    );

    const int metroToBusPath[] = {0, 17, 18};
    passedCount += runTest(
        output,
        QStringLiteral("地铁转公交"),
        graph,
        solver,
        0,
        18,
        OptimizeMode::TimeFirst,
        {true, metroToBusPath, 3, 11.0, 11.0, 0.3, 1, -1}
    );

    const int busToMetroPath[] = {18, 17, 0};
    passedCount += runTest(
        output,
        QStringLiteral("公交转地铁"),
        graph,
        solver,
        18,
        0,
        OptimizeMode::TimeFirst,
        {true, busToMetroPath, 3, 11.0, 11.0, 0.3, 1, -1}
    );

    const int twoTransferPath[] = {0, 1, 2, 3, 22, 23, 29, 6};
    passedCount += runTest(
        output,
        QStringLiteral("经过两次换乘"),
        graph,
        solver,
        0,
        6,
        OptimizeMode::EconomyFirst,
        {true, twoTransferPath, 8, 56.8, 28.0, 3.6, 2, -1}
    );

    const int timeFirstPath[] = {9, 10, 11, 12, 3, 4, 5, 6, 7, 8};
    PathResult timeFirstResult;
    passedCount += runTest(
        output,
        QStringLiteral("时间优先对比"),
        graph,
        solver,
        9,
        8,
        OptimizeMode::TimeFirst,
        {true, timeFirstPath, 10, 18.0, 18.0, 9.0, 0, -1},
        &timeFirstResult
    );

    const int economyFirstPath[] = {9, 10, 11, 12, 3, 22, 28, 29, 38, 7, 8};
    PathResult economyFirstResult;
    passedCount += runTest(
        output,
        QStringLiteral("经济优先对比"),
        graph,
        solver,
        9,
        8,
        OptimizeMode::EconomyFirst,
        {true, economyFirstPath, 11, 84.2, 37.0, 5.9, 2, -1},
        &economyFirstResult
    );

    const int sameStationPath[] = {3};
    passedCount += runTest(
        output,
        QStringLiteral("起点等于终点"),
        graph,
        solver,
        3,
        3,
        OptimizeMode::TimeFirst,
        {true, sameStationPath, 1, 0.0, 0.0, 0.0, 0, 1}
    );

    Graph disconnectedGraph;
    disconnectedGraph.addStation(
        {0, QStringLiteral("孤立起点"), StationType::Metro, QPointF(0, 0)});
    disconnectedGraph.addStation(
        {1, QStringLiteral("孤立终点"), StationType::Bus, QPointF(1, 0)});
    passedCount += runTest(
        output,
        QStringLiteral("不可达路径"),
        disconnectedGraph,
        solver,
        0,
        1,
        OptimizeMode::TimeFirst,
        {false, nullptr, 0, 0.0, 0.0, 0.0, 0, 1}
    );

    passedCount += runTest(
        output,
        QStringLiteral("非法站点编号"),
        graph,
        solver,
        -1,
        8,
        OptimizeMode::TimeFirst,
        {false, nullptr, 0, 0.0, 0.0, 0.0, 0, 0}
    );

    const bool modesProduceDifferentPaths =
        pathsAreDifferent(timeFirstResult, economyFirstResult);

    output << QStringLiteral("关键验收：时间优先与经济优先路径不同：")
           << (modesProduceDifferentPaths
                   ? QStringLiteral("通过")
                   : QStringLiteral("失败"))
           << '\n';
    output << QStringLiteral("汇总：%1/%2 项测试通过")
              .arg(passedCount)
              .arg(testCount)
           << '\n';

    const bool allPassed =
        passedCount == testCount && modesProduceDifferentPaths;
    output << (allPassed
                   ? QStringLiteral("ALGORITHM_TESTS_PASS")
                   : QStringLiteral("ALGORITHM_TESTS_FAIL"))
           << '\n';
    output.flush();

    return allPassed ? 0 : 1;
}
