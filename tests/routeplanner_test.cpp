#include "../algorithm/routeplanner.h"
#include "../core/graph.h"
#include "../data/networkdata.h"
#include "../ui/mapview.h"
#include "../ui/mainwindow.h"
#include "../ui/transitmaprenderer.h"

#include <QApplication>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QFrame>
#include <QGraphicsItemGroup>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextStream>
#include <QTextBrowser>
#include <QToolButton>

#include <cmath>

namespace {
bool structurallyValid(const RouteResult &result, const int startId, const int endId)
{
    if (!result.found || result.stationCount < 2
        || result.stationCount != result.edgeCount + 1
        || result.stationIds[0] != startId
        || result.stationIds[result.stationCount - 1] != endId) {
        return false;
    }
    for (int index = 0; index < result.edgeCount; ++index) {
        if (result.pathEdges[index].fromId != result.stationIds[index]
            || result.pathEdges[index].toId != result.stationIds[index + 1]
            || result.pathEdges[index].calculatedWeight < 0.0) {
            return false;
        }
    }
    return true;
}

RouteRequest request(const int startId,
                     const int endId,
                     const RouteTransportMode transport,
                     const RouteOptimizeMode optimize)
{
    RouteRequest value;
    value.startStationId = startId;
    value.endStationId = endId;
    value.transportMode = transport;
    value.optimizeMode = optimize;
    value.departureTime = QTime(8, 30);
    return value;
}

bool sameRoute(const RouteResult &left, const RouteResult &right)
{
    if (left.found != right.found || left.stationCount != right.stationCount
        || left.edgeCount != right.edgeCount
        || std::abs(left.totalWeight - right.totalWeight) > 1e-9) {
        return false;
    }
    for (int index = 0; index < left.stationCount; ++index) {
        if (left.stationIds[index] != right.stationIds[index]) return false;
    }
    for (int index = 0; index < left.edgeCount; ++index) {
        const RoutePathEdge &a = left.pathEdges[index];
        const RoutePathEdge &b = right.pathEdges[index];
        if (a.fromId != b.fromId || a.toId != b.toId
            || a.type != b.type || a.lineId != b.lineId
            || std::abs(a.calculatedWeight - b.calculatedWeight) > 1e-9) {
            return false;
        }
    }
    return true;
}

bool sumsMatchEdges(const RouteResult &result)
{
    double time = 0.0;
    double cost = 0.0;
    double weight = 0.0;
    int transfers = 0;
    for (int index = 0; index < result.edgeCount; ++index) {
        time += result.pathEdges[index].time;
        cost += result.pathEdges[index].cost;
        weight += result.pathEdges[index].calculatedWeight;
        if (result.pathEdges[index].type == EdgeType::Transfer) ++transfers;
    }
    return std::abs(time - result.totalTime) <= 1e-6
        && std::abs(cost - result.totalCost) <= 1e-6
        && std::abs(weight - result.totalWeight) <= 1e-6
        && transfers == result.transferCount;
}

int comboIndexForStation(QComboBox *comboBox, const int stationId)
{
    if (comboBox == nullptr) return -1;
    for (int index = 0; index < comboBox->count(); ++index) {
        if (comboBox->itemData(index).toInt() == stationId) return index;
    }
    return -1;
}

void activateStation(QComboBox *comboBox, const int stationId)
{
    const int index = comboIndexForStation(comboBox, stationId);
    comboBox->setCurrentIndex(index);
    QMetaObject::invokeMethod(comboBox, "activated", Qt::DirectConnection,
                              Q_ARG(int, index));
}

QToolButton *transportButton(MainWindow &window, const QString &text)
{
    for (QToolButton *button : window.findChildren<QToolButton *>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

QPushButton *buttonByText(MainWindow &window, const QString &text)
{
    for (QPushButton *button : window.findChildren<QPushButton *>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

QString pathText(const RouteResult &result)
{
    QString text;
    for (int index = 0; index < result.stationCount; ++index) {
        if (!text.isEmpty()) text += QStringLiteral(" -> ");
        text += QString::number(result.stationIds[index]);
    }
    return text;
}
}

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QTextStream output(stdout);
    Graph graph;
    NetworkData::buildDemoNetwork(graph);
    const RoutePlanner planner(graph);

    const RouteResult metroMixed = planner.plan(request(
        0, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    QString metroValidationError;
    const bool test1 = structurallyValid(metroMixed, 0, 8)
        && sumsMatchEdges(metroMixed)
        && validateRouteResult(graph, request(
            0, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst),
            metroMixed, &metroValidationError);

    const RouteResult busMixed = planner.plan(request(
        18, 26, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    QString busValidationError;
    const bool test2 = structurallyValid(busMixed, 18, 26)
        && sumsMatchEdges(busMixed)
        && validateRouteResult(graph, request(
            18, 26, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst),
            busMixed, &busValidationError);

    const RouteResult crossTime = planner.plan(request(
        18, 44, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    QString crossValidationError;
    const bool test3 = structurallyValid(crossTime, 18, 44)
        && crossTime.transferCount >= 2
        && sumsMatchEdges(crossTime)
        && validateRouteResult(graph, request(
            18, 44, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst),
            crossTime, &crossValidationError);

    const RouteResult crossEconomy = planner.plan(request(
        18, 44, RouteTransportMode::Mixed, RouteOptimizeMode::EconomyFirst));
    const bool test4 = structurallyValid(crossEconomy, 18, 44)
        && std::abs(crossEconomy.totalWeight - crossEconomy.totalCost) <= 1e-6
        && sumsMatchEdges(crossEconomy);

    const RouteRequest m2ToB2Request = request(
        9, 35, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult m2ToB2 = planner.plan(m2ToB2Request);
    QString m2ToB2ValidationError;
    const bool m2ToB2Test = structurallyValid(m2ToB2, 9, 35)
        && validateRouteResult(graph, m2ToB2Request, m2ToB2,
                               &m2ToB2ValidationError);

    const RouteResult metroOnly = planner.plan(request(
        0, 8, RouteTransportMode::MetroOnly, RouteOptimizeMode::TimeFirst));
    bool test5 = structurallyValid(metroOnly, 0, 8);
    for (int index = 0; index < metroOnly.edgeCount; ++index) {
        test5 = test5 && metroOnly.pathEdges[index].type != EdgeType::Bus;
    }

    const RouteResult busOnly = planner.plan(request(
        18, 26, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst));
    bool test6 = structurallyValid(busOnly, 18, 26);
    for (int index = 0; index < busOnly.edgeCount; ++index) {
        test6 = test6 && busOnly.pathEdges[index].type != EdgeType::Metro;
    }

    const RouteResult sameStation = planner.plan(request(
        4, 4, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    const bool test7 = !sameStation.found && sameStation.stationCount == 0
        && sameStation.edgeCount == 0
        && sameStation.errorMessage == QStringLiteral("起点和终点不能相同");

    const RouteResult walkOnly = planner.plan(request(
        0, 8, RouteTransportMode::TransferWalkOnly, RouteOptimizeMode::TimeFirst));
    const bool test8 = !walkOnly.found && walkOnly.stationCount == 0
        && walkOnly.edgeCount == 0
        && walkOnly.errorMessage == QStringLiteral("当前版本不支持纯步行全程导航");

    bool test9 = true;
    const RouteRequest repeatedRequest = request(
        18, 44, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult baseline = planner.plan(repeatedRequest);
    for (int run = 0; run < 10; ++run) {
        test9 = test9 && sameRoute(baseline, planner.plan(repeatedRequest));
    }

    const RouteResult unreachable = planner.plan(request(
        0, 9, RouteTransportMode::MetroOnly, RouteOptimizeMode::TimeFirst));
    const bool unreachableTest = !unreachable.found
        && unreachable.stationCount == 0 && unreachable.edgeCount == 0
        && unreachable.errorMessage == QStringLiteral("当前交通方式下未找到可达路线");

    RouteRequest midnightRequest = request(
        0, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    midnightRequest.departureTime = QTime(23, 55);
    const RouteResult midnightResult = planner.plan(midnightRequest);
    const QTime expectedMidnightArrival = midnightRequest.departureTime.addSecs(
        qRound64(midnightResult.totalTime * 60.0));
    const bool midnightTest = midnightResult.found
        && midnightResult.arrivalTime == expectedMidnightArrival
        && midnightResult.arrivalTime < midnightResult.departureTime;

    int differenceStartId = -1;
    int differenceEndId = -1;
    RouteResult differenceTime;
    RouteResult differenceEconomy;
    for (int startId = 0; startId < MAX_ROUTE_STATIONS && differenceStartId < 0; ++startId) {
        for (int endId = 0; endId < MAX_ROUTE_STATIONS; ++endId) {
            if (startId == endId) continue;
            const RouteRequest timeRequest = request(
                startId, endId, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
            const RouteRequest economyRequest = request(
                startId, endId, RouteTransportMode::Mixed, RouteOptimizeMode::EconomyFirst);
            const RouteResult timeResult = planner.plan(timeRequest);
            const RouteResult economyResult = planner.plan(economyRequest);
            if (!timeResult.found || !economyResult.found) continue;
            bool samePath = timeResult.stationCount == economyResult.stationCount;
            for (int index = 0; samePath && index < timeResult.stationCount; ++index) {
                samePath = timeResult.stationIds[index] == economyResult.stationIds[index];
            }
            if (samePath
                && std::abs(timeResult.totalTime - economyResult.totalTime) <= 1e-6
                && std::abs(timeResult.totalCost - economyResult.totalCost) <= 1e-6) {
                continue;
            }
            differenceStartId = startId;
            differenceEndId = endId;
            differenceTime = timeResult;
            differenceEconomy = economyResult;
            break;
        }
    }
    const bool optimizationDifferenceTest = differenceStartId >= 0
        && differenceTime.found && differenceEconomy.found;

    MainWindow routeWindow(graph);
    routeWindow.resize(1280, 760);
    routeWindow.show();
    application.processEvents();
    QComboBox *startCombo = routeWindow.findChild<QComboBox *>("startComboBox");
    QComboBox *endCombo = routeWindow.findChild<QComboBox *>("endComboBox");
    QPushButton *planButton = routeWindow.findChild<QPushButton *>("planRouteButton");
    QPushButton *clearRouteButton = routeWindow.findChild<QPushButton *>("clearRouteButton");
    QToolButton *clearAllButton = routeWindow.findChild<QToolButton *>("clearAllButton");
    QStackedWidget *resultStack = routeWindow.findChild<QStackedWidget *>("resultStack");
    QDateTimeEdit *departureEdit = routeWindow.findChild<QDateTimeEdit *>("departureTimeEdit");
    QLabel *algorithmTimeLabel = routeWindow.findChild<QLabel *>("algorithmTimeValueLabel");
    QToolButton *algorithmDetailsButton =
        routeWindow.findChild<QToolButton *>("algorithmDetailsButton");
    QWidget *algorithmDetailsWidget =
        routeWindow.findChild<QWidget *>("algorithmDetailsWidget");
    QWidget *algorithmExpandedWidget =
        routeWindow.findChild<QWidget *>("algorithmExpandedWidget");
    QTextBrowser *guideBrowser = routeWindow.findChild<QTextBrowser *>("routeGuideBrowser");
    RouteRequest emittedRequest;
    bool requestEmitted = false;
    bool timeRequestEmitted = false;
    bool economyRequestEmitted = false;
    QObject::connect(&routeWindow, &MainWindow::routePlanRequested,
                     [&emittedRequest, &requestEmitted, &timeRequestEmitted,
                      &economyRequestEmitted](const RouteRequest &value) {
        emittedRequest = value;
        requestEmitted = true;
        timeRequestEmitted = timeRequestEmitted
            || value.optimizeMode == RouteOptimizeMode::TimeFirst;
        economyRequestEmitted = economyRequestEmitted
            || value.optimizeMode == RouteOptimizeMode::EconomyFirst;
    });

    activateStation(startCombo, 0);
    activateStation(endCombo, 8);
    const QTime uiDeparture(9, 15);
    departureEdit->setTime(uiDeparture);
    planButton->click();
    application.processEvents();
    const bool uiPlanSuccess = requestEmitted
        && emittedRequest.startStationId == 0 && emittedRequest.endStationId == 8
        && emittedRequest.transportMode == RouteTransportMode::Mixed
        && emittedRequest.departureTime == uiDeparture
        && timeRequestEmitted && economyRequestEmitted
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage")
        && algorithmTimeLabel != nullptr
        && (algorithmTimeLabel->text().contains(QStringLiteral("μs"))
            || algorithmTimeLabel->text().contains(QStringLiteral("ms")))
        && algorithmTimeLabel->text() != QStringLiteral("算法耗时 0.00毫秒")
        && guideBrowser != nullptr && !guideBrowser->toPlainText().isEmpty();
    const bool algorithmInitiallyCollapsed = algorithmExpandedWidget != nullptr
        && !algorithmExpandedWidget->isVisible();
#ifdef QT_DEBUG
    if (algorithmDetailsButton != nullptr) algorithmDetailsButton->click();
    application.processEvents();
    const bool performanceDetailsObeyBuildMode = algorithmDetailsWidget != nullptr
        && algorithmDetailsWidget->isVisible()
        && algorithmExpandedWidget != nullptr && algorithmExpandedWidget->isVisible();
#else
    const bool performanceDetailsObeyBuildMode = algorithmDetailsWidget != nullptr
        && !algorithmDetailsWidget->isVisible();
#endif
    const bool resultPresentationWorks =
        !routeWindow.findChildren<QFrame *>(QStringLiteral("routeCardWidget")).isEmpty()
        && algorithmInitiallyCollapsed
        && performanceDetailsObeyBuildMode;

    const int savedStart = startCombo->currentData().toInt();
    const int savedEnd = endCombo->currentData().toInt();
    clearRouteButton->click();
    application.processEvents();
    const bool clearRoutePreservesEndpoints = startCombo->currentData().toInt() == savedStart
        && endCombo->currentData().toInt() == savedEnd
        && resultStack->currentWidget()->objectName() == QLatin1String("emptyResultPage");

    planButton->click();
    application.processEvents();
    departureEdit->setTime(QTime(9, 20));
    application.processEvents();
    QLabel *emptyTitle = routeWindow.findChild<QLabel *>("emptyTitle");
    const bool conditionChangeInvalidates = resultStack->currentWidget()->objectName()
            == QLatin1String("emptyResultPage")
        && emptyTitle != nullptr
        && emptyTitle->text() == QStringLiteral("规划条件已更改");

    QToolButton *metroButton = transportButton(routeWindow, QStringLiteral("地铁"));
    clearAllButton->click();
    application.processEvents();
    activateStation(startCombo, 0);
    activateStation(endCombo, 9);
    metroButton->click();
    planButton->click();
    application.processEvents();
    const bool uiPlanFailure = unreachableTest
        && resultStack->currentWidget()->objectName() == QLatin1String("emptyResultPage");

    QToolButton *mixedButton = transportButton(routeWindow, QStringLiteral("综合换乘"));
    mixedButton->click();
    activateStation(startCombo, 0);
    activateStation(endCombo, 5);
    requestEmitted = false;
    planButton->click();
    application.processEvents();
    const bool uiModesCorrect = requestEmitted && timeRequestEmitted && economyRequestEmitted
        && emittedRequest.transportMode == RouteTransportMode::Mixed
        && emittedRequest.optimizeMode == RouteOptimizeMode::EconomyFirst;

    bool highlightStillEmpty = false;
    MapView *mapView = routeWindow.findChild<MapView *>();
    if (mapView != nullptr && mapView->scene() != nullptr) {
        for (QGraphicsItem *item : mapView->scene()->items()) {
            if (item->data(0).toString() != QLatin1String("routeHighlightGroup")) continue;
            const auto *highlightGroup = dynamic_cast<QGraphicsItemGroup *>(item);
            highlightStillEmpty = highlightGroup != nullptr
                && !highlightGroup->childItems().isEmpty();
            break;
        }
    }
    clearAllButton->click();
    application.processEvents();
    const bool clearAllWorks = startCombo->currentIndex() == -1
        && endCombo->currentIndex() == -1
        && resultStack->currentWidget()->objectName() == QLatin1String("emptyResultPage");
    routeWindow.close();

    const bool tests[] {test1, test2, test3, test4, test5, test6, test7, test8, test9};
    for (int index = 0; index < 9; ++index) {
        output << "test" << index + 1 << '=' << (tests[index] ? "PASS" : "FAIL") << '\n';
    }
    output << "unreachableTest=" << (unreachableTest ? "PASS" : "FAIL") << '\n';
    output << "m2ToB2Test=" << (m2ToB2Test ? "PASS" : "FAIL") << '\n';
    output << "midnightTest=" << (midnightTest ? "PASS" : "FAIL") << '\n';
    output << "midnightDeparture=" << midnightResult.departureTime.toString("HH:mm") << '\n';
    output << "midnightArrival=" << midnightResult.arrivalTime.toString("HH:mm") << '\n';
    output << "optimizationDifferenceTest=" << (optimizationDifferenceTest ? "PASS" : "FAIL") << '\n';
    output << "uiPlanSuccess=" << (uiPlanSuccess ? "PASS" : "FAIL") << '\n';
    output << "resultPresentationWorks=" << (resultPresentationWorks ? "PASS" : "FAIL") << '\n';
    output << "clearRoutePreservesEndpoints=" << (clearRoutePreservesEndpoints ? "PASS" : "FAIL") << '\n';
    output << "conditionChangeInvalidates=" << (conditionChangeInvalidates ? "PASS" : "FAIL") << '\n';
    output << "uiPlanFailure=" << (uiPlanFailure ? "PASS" : "FAIL") << '\n';
    output << "uiModesCorrect=" << (uiModesCorrect ? "PASS" : "FAIL") << '\n';
    output << "routeHighlightEmpty=" << (highlightStillEmpty ? "PASS" : "FAIL") << '\n';
    output << "clearAllWorks=" << (clearAllWorks ? "PASS" : "FAIL") << '\n';
    output << "differenceStartId=" << differenceStartId << '\n';
    output << "differenceEndId=" << differenceEndId << '\n';
    output << "timeFirstPath=" << pathText(differenceTime) << '\n';
    output << "timeFirstTime=" << differenceTime.totalTime << '\n';
    output << "timeFirstCost=" << differenceTime.totalCost << '\n';
    output << "economyFirstPath=" << pathText(differenceEconomy) << '\n';
    output << "economyFirstTime=" << differenceEconomy.totalTime << '\n';
    output << "economyFirstCost=" << differenceEconomy.totalCost << '\n';
    output << "crossTimeStationCount=" << crossTime.stationCount << '\n';
    output << "crossTimeEdgeCount=" << crossTime.edgeCount << '\n';
    output << "crossTimeTotalWeight=" << crossTime.totalWeight << '\n';
    output << "crossEconomyTotalWeight=" << crossEconomy.totalWeight << '\n';
    output << "visitedNodeCount=" << crossTime.visitedNodeCount << '\n';
    output << "relaxCount=" << crossTime.relaxCount << '\n';
    output << "heapPushCount=" << crossTime.heapPushCount << '\n';
    output << "heapPopCount=" << crossTime.heapPopCount << '\n';
    output << "elapsedMicroseconds=" << crossTime.elapsedMicroseconds << '\n';
    output.flush();

    bool allPassed = unreachableTest && m2ToB2Test && midnightTest
        && optimizationDifferenceTest && uiPlanSuccess
        && resultPresentationWorks
        && clearRoutePreservesEndpoints && conditionChangeInvalidates
        && uiPlanFailure && uiModesCorrect && highlightStillEmpty && clearAllWorks;
    for (const bool passed : tests) allPassed = allPassed && passed;
    return allPassed ? 0 : 1;
}
