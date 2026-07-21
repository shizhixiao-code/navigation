#include "../algorithm/routeplanner.h"
#include "../core/graph.h"
#include "../data/networkdata.h"
#include "../ui/mainwindow.h"
#include "../ui/mapview.h"
#include "../ui/routepointrowwidget.h"
#include "../ui/transitmaprenderer.h"

#include <QApplication>
#include <QCoreApplication>
#include <QComboBox>
#include <QFrame>
#include <QGraphicsItemGroup>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTextStream>
#include <QToolButton>

#include <cmath>

namespace {
RouteRequest makeRequest(const int startId,
                         const int endId,
                         const RouteTransportMode transportMode,
                         const RouteOptimizeMode optimizeMode,
                         const QTime departure = QTime(8, 30))
{
    RouteRequest request;
    request.startStationId = startId;
    request.endStationId = endId;
    request.transportMode = transportMode;
    request.optimizeMode = optimizeMode;
    request.departureTime = departure;
    return request;
}

bool validatedFound(const Graph &graph,
                    const RouteRequest &request,
                    const RouteResult &result)
{
    QString error;
    return result.found && validateRouteResult(graph, request, result, &error);
}

bool routeContains(const RouteResult &result, const EdgeType type)
{
    for (int index = 0; index < result.edgeCount; ++index) {
        if (result.pathEdges[index].type == type) return true;
    }
    return false;
}

bool sameStableResult(const RouteResult &left, const RouteResult &right)
{
    if (left.found != right.found
        || left.stationCount != right.stationCount
        || left.edgeCount != right.edgeCount
        || std::abs(left.totalTime - right.totalTime) > 1e-9
        || std::abs(left.totalCost - right.totalCost) > 1e-9
        || std::abs(left.totalWeight - right.totalWeight) > 1e-9
        || left.transferCount != right.transferCount
        || left.visitedNodeCount != right.visitedNodeCount
        || left.relaxCount != right.relaxCount
        || left.heapPushCount != right.heapPushCount
        || left.heapPopCount != right.heapPopCount) {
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
            || std::abs(a.time - b.time) > 1e-9
            || std::abs(a.cost - b.cost) > 1e-9
            || std::abs(a.calculatedWeight - b.calculatedWeight) > 1e-9) {
            return false;
        }
    }
    return true;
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

void activateStationByRole(MainWindow &window, const QString &roleObjectName, const int stationId)
{
    activateStation(window.findChild<QComboBox *>(roleObjectName), stationId);
    // Route point controls defer their rebuild until activated() returns.
    // Let the queued UI update settle before the next scripted interaction.
    QCoreApplication::processEvents();
}

QToolButton *toolButtonByText(MainWindow &window, const QString &text)
{
    for (QToolButton *button : window.findChildren<QToolButton *>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

QPushButton *pushButtonByText(MainWindow &window, const QString &text)
{
    for (QPushButton *button : window.findChildren<QPushButton *>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

bool routeHighlightIsEmpty(MapView *mapView)
{
    if (mapView == nullptr || mapView->scene() == nullptr) return false;
    for (QGraphicsItem *item : mapView->scene()->items()) {
        if (item->data(0).toString() != QLatin1String("routeHighlightGroup")) continue;
        const auto *group = dynamic_cast<QGraphicsItemGroup *>(item);
        return group != nullptr && group->childItems().isEmpty();
    }
    return false;
}

struct TestResult
{
    const char *name;
    bool passed;
};
}

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QTextStream output(stdout);
    Graph graph;
    NetworkData::buildDemoNetwork(graph);
    const RoutePlanner planner(graph);

    const RouteRequest m1Request = makeRequest(
        0, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult m1Result = planner.plan(m1Request);
    const RouteRequest m2Request = makeRequest(
        9, 17, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult m2Result = planner.plan(m2Request);
    const RouteRequest b1Request = makeRequest(
        18, 26, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst);
    const RouteResult b1Result = planner.plan(b1Request);
    const RouteRequest b2Request = makeRequest(
        27, 35, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst);
    const RouteResult b2Result = planner.plan(b2Request);
    const RouteRequest b3Request = makeRequest(
        36, 44, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst);
    const RouteResult b3Result = planner.plan(b3Request);

    const RouteRequest metroToBusRequest = makeRequest(
        0, 30, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult metroToBusResult = planner.plan(metroToBusRequest);
    const RouteRequest busToMetroRequest = makeRequest(
        30, 0, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult busToMetroResult = planner.plan(busToMetroRequest);
    const RouteRequest twoTransferRequest = makeRequest(
        18, 44, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult twoTransferResult = planner.plan(twoTransferRequest);

    const RouteRequest mixedTimeRequest = makeRequest(
        0, 5, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst);
    const RouteResult mixedTimeResult = planner.plan(mixedTimeRequest);
    const RouteRequest mixedEconomyRequest = makeRequest(
        0, 5, RouteTransportMode::Mixed, RouteOptimizeMode::EconomyFirst);
    const RouteResult mixedEconomyResult = planner.plan(mixedEconomyRequest);

    const RouteRequest metroReachableRequest = makeRequest(
        0, 8, RouteTransportMode::MetroOnly, RouteOptimizeMode::TimeFirst);
    const RouteResult metroReachableResult = planner.plan(metroReachableRequest);
    const RouteResult metroUnreachableResult = planner.plan(makeRequest(
        0, 9, RouteTransportMode::MetroOnly, RouteOptimizeMode::TimeFirst));
    const RouteRequest busReachableRequest = makeRequest(
        18, 26, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst);
    const RouteResult busReachableResult = planner.plan(busReachableRequest);
    const RouteResult busUnreachableResult = planner.plan(makeRequest(
        18, 27, RouteTransportMode::BusOnly, RouteOptimizeMode::TimeFirst));
    const RouteResult walkOnlyResult = planner.plan(makeRequest(
        0, 8, RouteTransportMode::TransferWalkOnly, RouteOptimizeMode::TimeFirst));
    const RouteResult missingStartResult = planner.plan(makeRequest(
        -1, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    const RouteResult missingEndResult = planner.plan(makeRequest(
        0, -1, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));
    const RouteResult sameStationResult = planner.plan(makeRequest(
        4, 4, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst));

    const RouteRequest midnightRequest = makeRequest(
        0, 8, RouteTransportMode::Mixed, RouteOptimizeMode::TimeFirst, QTime(23, 55));
    const RouteResult midnightResult = planner.plan(midnightRequest);

    bool fiftyRunsStable = validatedFound(graph, twoTransferRequest, twoTransferResult);
    for (int run = 0; run < 50; ++run) {
        const RouteResult repeated = planner.plan(twoTransferRequest);
        fiftyRunsStable = fiftyRunsStable
            && validatedFound(graph, twoTransferRequest, repeated)
            && sameStableResult(twoTransferResult, repeated);
    }
    const RouteResult afterDifferentRequest = planner.plan(m2Request);
    fiftyRunsStable = fiftyRunsStable
        && validatedFound(graph, m2Request, afterDifferentRequest)
        && afterDifferentRequest.stationIds[0] == 9
        && afterDifferentRequest.stationIds[afterDifferentRequest.stationCount - 1] == 17;

    MainWindow window(graph);
    window.resize(1280, 760);
    window.show();
    application.processEvents();
    QPushButton *planButton = window.findChild<QPushButton *>("planRouteButton");
    QPushButton *swapButton = window.findChild<QPushButton *>("swapRouteEndpointsButton");
    QPushButton *clearRouteButton = window.findChild<QPushButton *>("clearRouteButton");
    QStackedWidget *resultStack = window.findChild<QStackedWidget *>("resultStack");
    QToolButton *mixedButton = toolButtonByText(window, QStringLiteral("综合换乘"));
    QToolButton *metroButton = toolButtonByText(window, QStringLiteral("地铁"));
    MapView *mapView = window.findChild<MapView *>();
    QTextBrowser *guideBrowser = window.findChild<QTextBrowser *>("routeGuideBrowser");
    RouteRequest lastUiRequest;
    int requestCount = 0;
    QObject::connect(&window, &MainWindow::routePlanRequested,
                     [&lastUiRequest, &requestCount](const RouteRequest &request) {
        lastUiRequest = request;
        ++requestCount;
    });

    if (mixedButton != nullptr) mixedButton->click();
    activateStationByRole(window, QStringLiteral("startComboBox"), 0);
    activateStationByRole(window, QStringLiteral("endComboBox"), 8);
    if (swapButton != nullptr) swapButton->click();
    if (planButton != nullptr) planButton->click();
    application.processEvents();
    const bool swapThenPlan = lastUiRequest.startStationId == 8
        && lastUiRequest.endStationId == 0
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage");

    if (clearRouteButton != nullptr) clearRouteButton->click();
    application.processEvents();
    const bool clearReturnedToDefault = resultStack->currentWidget()->objectName()
            == QLatin1String("emptyResultPage")
        && planButton != nullptr && !planButton->isEnabled()
        && clearRouteButton != nullptr && !clearRouteButton->isEnabled();

    activateStationByRole(window, QStringLiteral("startComboBox"), 0);
    activateStationByRole(window, QStringLiteral("endComboBox"), 8);
    application.processEvents();
    const bool clearAvailableBeforePlan = clearRouteButton != nullptr
        && clearRouteButton->isEnabled();
    if (planButton != nullptr) planButton->click();
    application.processEvents();
    const bool clearThenReplan = clearReturnedToDefault
        && clearAvailableBeforePlan
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage");

    activateStationByRole(window, QStringLiteral("endComboBox"), 5);
    const bool optimizeInvalidated = resultStack->currentWidget()->objectName()
        == QLatin1String("emptyResultPage");
    const int requestsBeforeDualPlan = requestCount;
    if (planButton != nullptr) planButton->click();
    application.processEvents();
    const bool optimizeThenReplan = optimizeInvalidated
        && requestCount == requestsBeforeDualPlan + 2
        && lastUiRequest.optimizeMode == RouteOptimizeMode::EconomyFirst
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage");

    activateStationByRole(window, QStringLiteral("startComboBox"), 0);
    activateStationByRole(window, QStringLiteral("endComboBox"), 8);
    if (metroButton != nullptr) metroButton->click();
    const bool transportInvalidated = resultStack->currentWidget()->objectName()
        == QLatin1String("emptyResultPage");
    if (planButton != nullptr) planButton->click();
    application.processEvents();
    const bool transportThenReplan = transportInvalidated
        && lastUiRequest.transportMode == RouteTransportMode::MetroOnly
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage");

    if (mixedButton != nullptr) mixedButton->click();
    activateStationByRole(window, QStringLiteral("startComboBox"), 0);
    activateStationByRole(window, QStringLiteral("endComboBox"), 8);
    const qreal scaleBefore = mapView == nullptr ? 0.0 : mapView->transform().m11();
    if (mapView != nullptr) {
        mapView->zoomIn();
        const QPoint startPoint(mapView->viewport()->width() / 2,
                                mapView->viewport()->height() / 2);
        const QPoint endPoint = startPoint + QPoint(45, 28);
        QMouseEvent press(QEvent::MouseButtonPress, QPointF(startPoint),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent move(QEvent::MouseMove, QPointF(endPoint),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, QPointF(endPoint),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(mapView->viewport(), &press);
        QApplication::sendEvent(mapView->viewport(), &move);
        QApplication::sendEvent(mapView->viewport(), &release);
    }
    if (planButton != nullptr) planButton->click();
    application.processEvents();
    const bool mapInteractionThenPlan = mapView != nullptr
        && mapView->transform().m11() > scaleBefore
        && resultStack->currentWidget()->objectName() == QLatin1String("routeResultPage");

    // Regression: selecting a via point and then selecting the end point on
    // the map must not rebuild/destroy a combo box during its activated event.
    MainWindow sequenceWindow(graph);
    sequenceWindow.resize(1280, 760);
    sequenceWindow.show();
    application.processEvents();
    QToolButton *addPointButton = sequenceWindow.findChild<QToolButton *>("addRoutePointButton");
    if (addPointButton != nullptr) addPointButton->click();
    application.processEvents();
    activateStationByRole(sequenceWindow, QStringLiteral("viaComboBox"), 3);
    application.processEvents();
    TransitMapRenderer *sequenceRenderer = sequenceWindow.findChild<TransitMapRenderer *>();
    if (sequenceRenderer != nullptr) {
        QMetaObject::invokeMethod(sequenceRenderer, "stationClicked", Qt::DirectConnection,
                                  Q_ARG(int, 8));
    }
    application.processEvents();
    QComboBox *sequenceEndCombo = sequenceWindow.findChild<QComboBox *>("endComboBox");
    const bool viaThenMapEndSelection = sequenceEndCombo != nullptr
        && sequenceEndCombo->currentData(Qt::UserRole).toInt() == 8;
    sequenceWindow.close();

    // Regression: adding all four via points must grow the editor by rows only;
    // the route-point parent may not absorb spare panel height below the end.
    MainWindow compactWindow(graph);
    compactWindow.resize(1280, 760);
    compactWindow.show();
    application.processEvents();
    bool initialRoutePointSelectionIsNeutral = true;
    for (QComboBox *combo : compactWindow.findChildren<QComboBox *>()) {
        if ((combo->objectName() == QLatin1String("startComboBox")
             || combo->objectName() == QLatin1String("endComboBox"))
            && combo->property("routePointActive").toBool()) {
            initialRoutePointSelectionIsNeutral = false;
        }
    }
    QToolButton *compactAddButton = compactWindow.findChild<QToolButton *>("addRoutePointButton");
    for (int index = 0; index < 4 && compactAddButton != nullptr; ++index) {
        compactAddButton->click();
        application.processEvents();
    }
    QFrame *compactCard = compactWindow.findChild<QFrame *>("routePointCard");
    QListWidget *compactList = compactWindow.findChild<QListWidget *>("routePointList");
    QPushButton *compactClearButton = compactWindow.findChild<QPushButton *>("clearRouteButton");
    int compactExpectedHeight = 0;
    if (compactList != nullptr) {
        for (int index = 0; index < compactList->count(); ++index) {
            compactExpectedHeight += compactList->item(index)->sizeHint().height();
        }
    }
    const QRect compactLastRect = compactList == nullptr || compactList->count() == 0
        ? QRect() : compactList->visualItemRect(compactList->item(compactList->count() - 1));
    const int compactBottomGap = compactList == nullptr
        ? 999 : compactList->viewport()->height() - compactLastRect.bottom() - 1;
    const bool routePointHeightIsCompact = compactCard != nullptr && compactList != nullptr
        && compactList->count() == 6
        && compactList->height() == compactExpectedHeight + 7
        && compactCard->height() == compactExpectedHeight + 9
        && compactBottomGap >= 6 && compactBottomGap <= 8;
    const bool clearEnabledForEmptyVias = compactClearButton != nullptr
        && compactClearButton->isEnabled();
    if (compactClearButton != nullptr) compactClearButton->click();
    application.processEvents();
    const bool clearRemovesAllVias = compactList != nullptr
        && compactList->count() == 2
        && compactWindow.findChildren<QComboBox *>("viaComboBox").isEmpty();
    bool clearedRoutePointSelectionIsNeutral = true;
    for (QComboBox *combo : compactWindow.findChildren<QComboBox *>()) {
        if ((combo->objectName() == QLatin1String("startComboBox")
             || combo->objectName() == QLatin1String("endComboBox"))
            && combo->property("routePointActive").toBool()) {
            clearedRoutePointSelectionIsNeutral = false;
        }
    }
    compactWindow.close();

    // Regression: after both endpoints are already selected, clicking either
    // endpoint input must choose which endpoint the next map click replaces.
    MainWindow endpointWindow(graph);
    endpointWindow.resize(1280, 760);
    endpointWindow.show();
    application.processEvents();
    activateStationByRole(endpointWindow, QStringLiteral("startComboBox"), 0);
    activateStationByRole(endpointWindow, QStringLiteral("endComboBox"), 8);
    application.processEvents();
    QComboBox *endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    QComboBox *endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    TransitMapRenderer *endpointRenderer = endpointWindow.findChild<TransitMapRenderer *>();
    if (endpointStartCombo != nullptr && endpointStartCombo->lineEdit() != nullptr) {
        QMouseEvent selectStartEvent(QEvent::MouseButtonPress, QPointF(4, 4),
                                     Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(endpointStartCombo->lineEdit(), &selectStartEvent);
    }
    const bool startSelectionIsVisible = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && endpointStartCombo->property("routePointActive").toBool()
        && !endpointEndCombo->property("routePointActive").toBool();
    if (endpointRenderer != nullptr) {
        QMetaObject::invokeMethod(endpointRenderer, "stationClicked", Qt::DirectConnection,
                                  Q_ARG(int, 2));
    }
    application.processEvents();
    endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    const bool mapReplacesSelectedStart = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && endpointStartCombo->currentData(Qt::UserRole).toInt() == 2
        && endpointEndCombo->currentData(Qt::UserRole).toInt() == 8;

    endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    endpointRenderer = endpointWindow.findChild<TransitMapRenderer *>();
    if (endpointEndCombo != nullptr && endpointEndCombo->lineEdit() != nullptr) {
        QMouseEvent selectEndEvent(QEvent::MouseButtonPress, QPointF(4, 4),
                                   Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(endpointEndCombo->lineEdit(), &selectEndEvent);
    }
    endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    const bool endSelectionIsVisible = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && !endpointStartCombo->property("routePointActive").toBool()
        && endpointEndCombo->property("routePointActive").toBool();
    if (endpointRenderer != nullptr) {
        QMetaObject::invokeMethod(endpointRenderer, "stationClicked", Qt::DirectConnection,
                                  Q_ARG(int, 7));
    }
    application.processEvents();
    endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    const bool mapReplacesSelectedEnd = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && endpointStartCombo->currentData(Qt::UserRole).toInt() == 2
        && endpointEndCombo->currentData(Qt::UserRole).toInt() == 7;
    QToolButton *endpointAddButton = endpointWindow.findChild<QToolButton *>("addRoutePointButton");
    if (endpointAddButton != nullptr) endpointAddButton->click();
    application.processEvents();
    QComboBox *endpointViaCombo = endpointWindow.findChild<QComboBox *>("viaComboBox");
    endpointRenderer = endpointWindow.findChild<TransitMapRenderer *>();
    if (endpointViaCombo != nullptr && endpointViaCombo->lineEdit() != nullptr) {
        QMouseEvent selectViaEvent(QEvent::MouseButtonPress, QPointF(4, 4),
                                   Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(endpointViaCombo->lineEdit(), &selectViaEvent);
    }
    endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    const bool viaSelectionIsVisible = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && endpointViaCombo != nullptr
        && !endpointStartCombo->property("routePointActive").toBool()
        && !endpointEndCombo->property("routePointActive").toBool()
        && endpointViaCombo->property("routePointActive").toBool();
    if (endpointRenderer != nullptr) {
        QMetaObject::invokeMethod(endpointRenderer, "stationClicked", Qt::DirectConnection,
                                  Q_ARG(int, 4));
    }
    application.processEvents();
    endpointStartCombo = endpointWindow.findChild<QComboBox *>("startComboBox");
    endpointEndCombo = endpointWindow.findChild<QComboBox *>("endComboBox");
    endpointViaCombo = endpointWindow.findChild<QComboBox *>("viaComboBox");
    const bool mapReplacesSelectedVia = endpointStartCombo != nullptr
        && endpointEndCombo != nullptr
        && endpointViaCombo != nullptr
        && endpointStartCombo->currentData(Qt::UserRole).toInt() == 2
        && endpointViaCombo->currentData(Qt::UserRole).toInt() == 4
        && endpointEndCombo->currentData(Qt::UserRole).toInt() == 7;
    endpointWindow.close();

    // Regression: an internal row move changes the route roles by position:
    // first is start, last is end, and every row between them is a via point.
    MainWindow reorderWindow(graph);
    reorderWindow.resize(1280, 760);
    reorderWindow.show();
    application.processEvents();
    activateStationByRole(reorderWindow, QStringLiteral("startComboBox"), 0);
    activateStationByRole(reorderWindow, QStringLiteral("endComboBox"), 8);
    QToolButton *reorderAddButton = reorderWindow.findChild<QToolButton *>("addRoutePointButton");
    if (reorderAddButton != nullptr) reorderAddButton->click();
    application.processEvents();
    activateStationByRole(reorderWindow, QStringLiteral("viaComboBox"), 4);
    application.processEvents();
    auto *reorderList = reorderWindow.findChild<QListWidget *>("routePointList");
    if (reorderList != nullptr && reorderList->count() == 3) {
        auto *startRow = qobject_cast<RoutePointRowWidget *>(
            reorderList->itemWidget(reorderList->item(0)));
        if (startRow != nullptr) {
            QMetaObject::invokeMethod(reorderList, "routePointDropRequested", Qt::DirectConnection,
                                      Q_ARG(QString, startRow->uniqueId()), Q_ARG(int, 2));
        }
    }
    application.processEvents();
    application.processEvents();
    QComboBox *reorderedStart = reorderWindow.findChild<QComboBox *>("startComboBox");
    QComboBox *reorderedVia = reorderWindow.findChild<QComboBox *>("viaComboBox");
    QComboBox *reorderedEnd = reorderWindow.findChild<QComboBox *>("endComboBox");
    const int reorderedStartId = reorderedStart == nullptr ? -99
        : reorderedStart->currentData(Qt::UserRole).toInt();
    const int reorderedViaId = reorderedVia == nullptr ? -99
        : reorderedVia->currentData(Qt::UserRole).toInt();
    const int reorderedEndId = reorderedEnd == nullptr ? -99
        : reorderedEnd->currentData(Qt::UserRole).toInt();
    const bool dragReassignsRoutePointRoles = reorderedStart != nullptr
        && reorderedVia != nullptr && reorderedEnd != nullptr
        && reorderedStartId == 4
        && reorderedViaId == 8
        && reorderedEndId == 0;
    const bool dragPreviewIsConfigured = reorderList != nullptr
        && reorderList->acceptDrops()
        && reorderList->dragDropMode() == QAbstractItemView::DropOnly;
    reorderWindow.close();

    const bool differenceCase = validatedFound(graph, mixedTimeRequest, mixedTimeResult)
        && validatedFound(graph, mixedEconomyRequest, mixedEconomyResult)
        && !sameStableResult(mixedTimeResult, mixedEconomyResult)
        && mixedTimeResult.totalTime < mixedEconomyResult.totalTime
        && mixedTimeResult.totalCost > mixedEconomyResult.totalCost;

    const TestResult tests[] = {
        {"01_M1_same_line", validatedFound(graph, m1Request, m1Result)},
        {"02_M2_same_line", validatedFound(graph, m2Request, m2Result)},
        {"03_B1_same_line", validatedFound(graph, b1Request, b1Result)},
        {"04_B2_same_line", validatedFound(graph, b2Request, b2Result)},
        {"05_B3_same_line", validatedFound(graph, b3Request, b3Result)},
        {"06_metro_to_bus", validatedFound(graph, metroToBusRequest, metroToBusResult)
            && routeContains(metroToBusResult, EdgeType::Metro)
            && routeContains(metroToBusResult, EdgeType::Bus)
            && routeContains(metroToBusResult, EdgeType::Transfer)},
        {"07_bus_to_metro", validatedFound(graph, busToMetroRequest, busToMetroResult)
            && routeContains(busToMetroResult, EdgeType::Metro)
            && routeContains(busToMetroResult, EdgeType::Bus)
            && routeContains(busToMetroResult, EdgeType::Transfer)},
        {"08_two_transfers", validatedFound(graph, twoTransferRequest, twoTransferResult)
            && twoTransferResult.transferCount >= 2},
        {"09_mixed_time_first", validatedFound(graph, mixedTimeRequest, mixedTimeResult)},
        {"10_mixed_economy_first", validatedFound(graph, mixedEconomyRequest, mixedEconomyResult)},
        {"11_metro_only_reachable", validatedFound(graph, metroReachableRequest, metroReachableResult)},
        {"12_metro_only_unreachable", !metroUnreachableResult.found
            && metroUnreachableResult.stationCount == 0},
        {"13_bus_only_reachable", validatedFound(graph, busReachableRequest, busReachableResult)},
        {"14_bus_only_unreachable", !busUnreachableResult.found
            && busUnreachableResult.stationCount == 0},
        {"15_transfer_walk_only", !walkOnlyResult.found
            && walkOnlyResult.errorMessage.contains(QStringLiteral("不支持纯步行"))},
        {"16_missing_start", !missingStartResult.found
            && missingStartResult.errorMessage == QStringLiteral("起点无效")},
        {"17_missing_end", !missingEndResult.found
            && missingEndResult.errorMessage == QStringLiteral("终点无效")},
        {"18_same_start_end", !sameStationResult.found
            && sameStationResult.errorMessage == QStringLiteral("起点和终点不能相同")},
        {"19_midnight", validatedFound(graph, midnightRequest, midnightResult)
            && midnightResult.arrivalTime == QTime(0, 11)},
        {"20_fifty_consecutive", fiftyRunsStable},
        {"21_swap_then_plan", swapThenPlan},
        {"22_clear_then_replan", clearThenReplan},
        {"23_optimize_then_replan", optimizeThenReplan},
        {"24_transport_then_replan", transportThenReplan},
        {"25_map_interaction_then_plan", mapInteractionThenPlan},
        {"26_via_then_map_end_selection", viaThenMapEndSelection},
        {"27_route_point_height_is_compact", routePointHeightIsCompact},
        {"28_clear_removes_all_vias", clearEnabledForEmptyVias && clearRemovesAllVias},
        {"29_map_replaces_clicked_endpoint", mapReplacesSelectedStart && mapReplacesSelectedEnd},
        {"30_map_replaces_clicked_via", mapReplacesSelectedVia},
        {"31_active_route_point_visual", startSelectionIsVisible
            && endSelectionIsVisible && viaSelectionIsVisible},
        {"32_drag_reassigns_route_point_roles", dragReassignsRoutePointRoles
            && dragPreviewIsConfigured},
        {"33_route_point_selection_starts_neutral", initialRoutePointSelectionIsNeutral
            && clearedRoutePointSelectionIsNeutral}
    };

    bool allPassed = differenceCase && !routeHighlightIsEmpty(mapView)
        && guideBrowser != nullptr
        && !guideBrowser->toPlainText().isEmpty()
        && requestCount >= 5;
    for (const TestResult &test : tests) {
        output << test.name << '=' << (test.passed ? "PASS" : "FAIL") << '\n';
        allPassed = allPassed && test.passed;
    }
    const Station *differenceStart = graph.getStation(mixedTimeRequest.startStationId);
    const Station *differenceEnd = graph.getStation(mixedTimeRequest.endStationId);
    output << "differenceStart=" << (differenceStart == nullptr ? QString() : differenceStart->name) << '\n';
    output << "differenceEnd=" << (differenceEnd == nullptr ? QString() : differenceEnd->name) << '\n';
    output << "timeFirstPath=" << pathText(mixedTimeResult) << '\n';
    output << "timeFirstTime=" << mixedTimeResult.totalTime << '\n';
    output << "timeFirstCost=" << mixedTimeResult.totalCost << '\n';
    output << "timeFirstTransfers=" << mixedTimeResult.transferCount << '\n';
    output << "economyFirstPath=" << pathText(mixedEconomyResult) << '\n';
    output << "economyFirstTime=" << mixedEconomyResult.totalTime << '\n';
    output << "economyFirstCost=" << mixedEconomyResult.totalCost << '\n';
    output << "economyFirstTransfers=" << mixedEconomyResult.transferCount << '\n';
    output << "performancePath=" << pathText(twoTransferResult) << '\n';
    output << "performanceVisited=" << twoTransferResult.visitedNodeCount << '\n';
    output << "performanceRelax=" << twoTransferResult.relaxCount << '\n';
    output << "performanceHeapPush=" << twoTransferResult.heapPushCount << '\n';
    output << "performanceHeapPop=" << twoTransferResult.heapPopCount << '\n';
    output << "performanceElapsedMicroseconds=" << twoTransferResult.elapsedMicroseconds << '\n';
    output << "routeHighlightVisible=" << (!routeHighlightIsEmpty(mapView) ? "PASS" : "FAIL") << '\n';
    output << "guideGenerated="
           << (guideBrowser != nullptr
               && !guideBrowser->toPlainText().isEmpty()
                   ? "PASS" : "FAIL") << '\n';
    output.flush();
    window.close();
    return allPassed ? 0 : 1;
}
