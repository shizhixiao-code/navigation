#include "../core/graph.h"
#include "../core/routetypes.h"
#include "../data/networkdata.h"
#include "../ui/transitmaprenderer.h"
#include "../ui/mapview.h"
#include "../ui/stationitem.h"
#include "../ui/stationlabelitem.h"

#include <QApplication>
#include <QCoreApplication>
#include <QGraphicsItemGroup>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QTextStream>
#include <array>
#include <utility>

class TestableMapView final : public MapView
{
public:
    using MapView::mousePressEvent;
    using MapView::mouseMoveEvent;
    using MapView::mouseReleaseEvent;
    using MapView::stationIdAt;
};

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QTextStream output(stdout);

    Graph graph;
    NetworkData::buildDemoNetwork(graph);

    const Edge metroEdge {0, 1, -1, EdgeType::Metro, 1, 2.0, 1.0};
    const Edge busEdge {18, 19, -1, EdgeType::Bus, 101, 5.0, 0.3};
    const Edge transferEdge {9, 21, -1, EdgeType::Transfer, -1, 6.0, 0.0};
    const bool weightValidation =
        qFuzzyCompare(edgeWeight(metroEdge, RouteOptimizeMode::TimeFirst) + 1.0, 3.0)
        && qFuzzyCompare(edgeWeight(metroEdge, RouteOptimizeMode::EconomyFirst) + 1.0, 2.0)
        && qFuzzyCompare(edgeWeight(busEdge, RouteOptimizeMode::TimeFirst) + 1.0, 6.0)
        && qFuzzyCompare(edgeWeight(busEdge, RouteOptimizeMode::EconomyFirst) + 1.0, 1.3)
        && qFuzzyCompare(edgeWeight(transferEdge, RouteOptimizeMode::TimeFirst) + 1.0, 7.0)
        && qFuzzyCompare(edgeWeight(transferEdge, RouteOptimizeMode::EconomyFirst) + 1.0, 1.0);
    const bool filterValidation =
        isEdgeAllowed(EdgeType::Metro, RouteTransportMode::Mixed)
        && isEdgeAllowed(EdgeType::Bus, RouteTransportMode::Mixed)
        && isEdgeAllowed(EdgeType::Transfer, RouteTransportMode::Mixed)
        && isEdgeAllowed(EdgeType::Metro, RouteTransportMode::MetroOnly)
        && !isEdgeAllowed(EdgeType::Bus, RouteTransportMode::MetroOnly)
        && isEdgeAllowed(EdgeType::Transfer, RouteTransportMode::MetroOnly)
        && !isEdgeAllowed(EdgeType::Metro, RouteTransportMode::BusOnly)
        && isEdgeAllowed(EdgeType::Bus, RouteTransportMode::BusOnly)
        && isEdgeAllowed(EdgeType::Transfer, RouteTransportMode::BusOnly)
        && !isEdgeAllowed(EdgeType::Metro, RouteTransportMode::TransferWalkOnly)
        && !isEdgeAllowed(EdgeType::Bus, RouteTransportMode::TransferWalkOnly)
        && !isEdgeAllowed(EdgeType::Transfer, RouteTransportMode::TransferWalkOnly);

    QString validationError;
    const bool valid = NetworkData::validateNetwork(graph, &validationError);
    const bool countsMatch = graph.getVertexCount() == 45
        && graph.getEdgeCount() == 94;

    QGraphicsScene scene;
    TransitMapRenderer renderer(&scene);
    renderer.drawAllLines(graph);
    renderer.drawStations(graph);
    renderer.drawTransfers(graph);

    QGraphicsItemGroup *routeHighlightGroup = nullptr;
    const QList<QGraphicsItem *> sceneItems = scene.items();
    for (QGraphicsItem *item : sceneItems) {
        if (item->data(0).toString() == QLatin1String("routeHighlightGroup")) {
            routeHighlightGroup = dynamic_cast<QGraphicsItemGroup *>(item);
            break;
        }
    }

    const bool rendererMatches = renderer.segmentCount() == 40
        && renderer.pathItemCount() == 80
        && renderer.findSegment(0, 1, 1) != nullptr
        && renderer.findSegment(1, 0, 1) != nullptr
        && renderer.findSegment(9, 10, 2) != nullptr
        && renderer.findSegment(44, 43, 103) != nullptr
        && routeHighlightGroup != nullptr
        && routeHighlightGroup->childItems().isEmpty()
        && renderer.stationVisualCount() == 45
        && renderer.stationItem(0) != nullptr
        && renderer.stationItem(17) != nullptr
        && renderer.stationItem(44) != nullptr
        && renderer.transferVisualCount() == 7;

    constexpr std::array<std::pair<int, int>, 7> expectedTransferPairs {{
        {9, 21}, {12, 25}, {1, 29}, {3, 31}, {5, 33}, {7, 40}, {16, 42}
    }};
    bool transferVisualsMatch = renderer.transferVisualCount() == 7;
    for (int index = 0; index < renderer.transferVisualCount(); ++index) {
        const TransferVisual *visual = renderer.transferVisual(index);
        if (visual == nullptr || visual->metroStationId != expectedTransferPairs[index].first
            || visual->busStationId != expectedTransferPairs[index].second
            || visual->lineItem == nullptr || visual->iconItem == nullptr) {
            transferVisualsMatch = false;
        }
    }

    int metroStationCount = 0;
    int busStationCount = 0;
    for (int stationId = 0; stationId < 45; ++stationId) {
        const StationItem *item = renderer.stationItem(stationId);
        if (item != nullptr && item->stationType() == StationType::Metro) {
            ++metroStationCount;
        } else if (item != nullptr) {
            ++busStationCount;
        }
    }

    int forwardedStationId = -1;
    QObject::connect(&renderer, &TransitMapRenderer::stationClicked,
                     [&forwardedStationId](const int stationId) {
        forwardedStationId = stationId;
    });

    // Exercise the same MapView viewport path used by the application. Calling
    // clicked() directly would miss hit-testing and panning conflicts.
    TestableMapView interactionView;
    interactionView.resize(900, 620);
    TransitMapRenderer interactionRenderer(interactionView.scene());
    interactionRenderer.drawAllLines(graph);
    interactionRenderer.drawStations(graph);
    interactionRenderer.drawTransfers(graph);
    QObject::connect(&interactionView, &MapView::stationClicked,
                     &interactionRenderer, &TransitMapRenderer::stationClicked);
    QObject::connect(&interactionView, &MapView::viewScaleChanged,
                     &interactionRenderer, &TransitMapRenderer::updateStationLabelVisibility);
    int mapViewClickedId = -1;
    QObject::connect(&interactionView, &MapView::stationClicked,
                     [&mapViewClickedId](const int stationId) {
        mapViewClickedId = stationId;
    });
    QObject::connect(&interactionRenderer, &TransitMapRenderer::stationClicked,
                     [&forwardedStationId](const int stationId) {
        forwardedStationId = stationId;
    });
    bool nextClickSelectsStart = true;
    QObject::connect(&interactionRenderer, &TransitMapRenderer::stationClicked,
                     [&interactionRenderer, &nextClickSelectsStart](const int stationId) {
        if (nextClickSelectsStart) {
            interactionRenderer.setStartStation(stationId);
            nextClickSelectsStart = false;
        } else {
            interactionRenderer.setEndStation(stationId);
        }
    });
    interactionView.show();
    application.processEvents();
    interactionView.setDevelopmentMode(false);
    interactionView.fitMapToViewCover();

    bool syntheticButtonsValid = true;
    const auto clickViewportPosition = [&interactionView, &application, &syntheticButtonsValid](const QPoint &position) {
        QMouseEvent pressEvent(QEvent::MouseButtonPress,
                               QPointF(position), Qt::LeftButton,
                               Qt::LeftButton, Qt::NoModifier);
        syntheticButtonsValid = syntheticButtonsValid
            && pressEvent.button() == Qt::LeftButton;
        interactionView.mousePressEvent(&pressEvent);
        QMouseEvent releaseEvent(QEvent::MouseButtonRelease,
                                 QPointF(position), Qt::LeftButton,
                                 Qt::NoButton, Qt::NoModifier);
        syntheticButtonsValid = syntheticButtonsValid
            && releaseEvent.button() == Qt::LeftButton;
        interactionView.mouseReleaseEvent(&releaseEvent);
        application.processEvents();
    };

    const QPoint stationViewportPosition = interactionView.mapFromScene(
        interactionRenderer.stationItem(4)->scenePos());
    bool stationHitCandidatePresent = false;
    for (QGraphicsItem *hitItem : interactionView.items(stationViewportPosition)) {
        QGraphicsItem *current = hitItem;
        while (current != nullptr) {
            if (dynamic_cast<StationItem *>(current) != nullptr) {
                stationHitCandidatePresent = true;
                break;
            }
            current = current->parentItem();
        }
        if (stationHitCandidatePresent) break;
    }
    const int mapViewHitStationId = interactionView.stationIdAt(stationViewportPosition);
    const bool mapViewHitTestPassed = mapViewHitStationId == 4;
    clickViewportPosition(stationViewportPosition);
    const bool mapViewStationClickEmitted = mapViewClickedId == 4;
    const bool stationItemClickForwarded = forwardedStationId == 4;

    for (int zoomStep = 0; zoomStep < 5; ++zoomStep) interactionView.zoomIn();
    interactionView.centerOn(interactionRenderer.stationItem(12));
    application.processEvents();

    StationLabelItem *labelItem = nullptr;
    for (QGraphicsItem *item : interactionView.scene()->items()) {
        auto *candidate = dynamic_cast<StationLabelItem *>(item);
        if (candidate != nullptr && candidate->stationId() == 12) {
            labelItem = candidate;
            break;
        }
    }
    forwardedStationId = -1;
    mapViewClickedId = -1;
    if (labelItem != nullptr) {
        const QPoint labelViewportPosition = labelItem->deviceTransform(
            interactionView.viewportTransform()).map(
                labelItem->boundingRect().center()).toPoint();
        clickViewportPosition(labelViewportPosition);
    }
    const bool labelClickForwarded = forwardedStationId == 12;
    const int labelMapViewClickedId = mapViewClickedId;
    const bool clickedSelectionMarkersVisible =
        interactionRenderer.currentStartStationId() == 4
        && interactionRenderer.currentEndStationId() == 12
        && interactionRenderer.stationItem(4)->isStart()
        && interactionRenderer.stationItem(12)->isEnd();
    interactionView.close();

    renderer.setStartStation(0);
    renderer.setEndStation(9);
    renderer.setTransportDisplayMode(TransportDisplayMode::BusOnly);
    const bool selectedStationsSurviveMode = renderer.stationItem(0)->isVisible()
        && renderer.stationItem(9)->isVisible()
        && renderer.stationItem(0)->isStart()
        && renderer.stationItem(9)->isEnd();
    renderer.setEndStation(10);
    const bool endpointReplacementWorks = !renderer.stationItem(9)->isEnd()
        && renderer.stationItem(10)->isEnd()
        && renderer.currentStartStationId() == 0
        && renderer.currentEndStationId() == 10;
    renderer.clearSelectionMarkers();
    const bool selectionClearWorks = renderer.currentStartStationId() == -1
        && renderer.currentEndStationId() == -1
        && !renderer.stationItem(0)->isStart()
        && !renderer.stationItem(10)->isEnd();
    const bool clickSignalValidation = stationItemClickForwarded && labelClickForwarded;
    const bool selectionVisualValidation = selectedStationsSurviveMode
        && endpointReplacementWorks && selectionClearWorks;

    output << "vertexCount=" << graph.getVertexCount() << '\n';
    output << "edgeCount=" << graph.getEdgeCount() << '\n';
    output << "validation=" << (valid ? "PASS" : "FAIL") << '\n';
    output << "visualSegmentCount=" << renderer.segmentCount() << '\n';
    output << "formalPathItemCount=" << renderer.pathItemCount() << '\n';
    output << "formalStationItemCount=" << renderer.stationVisualCount() << '\n';
    output << "metroStationCount=" << metroStationCount << '\n';
    output << "busStationCount=" << busStationCount << '\n';
    output << "transferVisualCount=" << renderer.transferVisualCount() << '\n';
    output << "transferVisualValidation=" << (transferVisualsMatch ? "PASS" : "FAIL") << '\n';
    output << "rendererValidation=" << (rendererMatches ? "PASS" : "FAIL") << '\n';
    output << "stationHitCandidatePresent=" << (stationHitCandidatePresent ? "PASS" : "FAIL") << '\n';
    output << "mapViewHitTest=" << (mapViewHitTestPassed ? "PASS" : "FAIL") << '\n';
    output << "mapViewHitStationId=" << mapViewHitStationId << '\n';
    output << "syntheticButtonsValid=" << (syntheticButtonsValid ? "PASS" : "FAIL") << '\n';
    output << "formalInteractionMode=" << (!interactionView.developmentMode() ? "PASS" : "FAIL") << '\n';
    output << "mapViewStationClickEmitted=" << (mapViewStationClickEmitted ? "PASS" : "FAIL") << '\n';
    output << "stationItemViewportClick=" << (stationItemClickForwarded ? "PASS" : "FAIL") << '\n';
    output << "stationLabelViewportClick=" << (labelClickForwarded ? "PASS" : "FAIL") << '\n';
    output << "labelMapViewClickedId=" << labelMapViewClickedId << '\n';
    output << "stationClickSignalValidation=" << (clickSignalValidation ? "PASS" : "FAIL") << '\n';
    output << "clickedSelectionMarkersVisible=" << (clickedSelectionMarkersVisible ? "PASS" : "FAIL") << '\n';
    output << "selectionVisualValidation=" << (selectionVisualValidation ? "PASS" : "FAIL") << '\n';
    output << "metroTimeFirstWeight=" << edgeWeight(metroEdge, RouteOptimizeMode::TimeFirst) << '\n';
    output << "metroEconomyFirstWeight=" << edgeWeight(metroEdge, RouteOptimizeMode::EconomyFirst) << '\n';
    output << "busTimeFirstWeight=" << edgeWeight(busEdge, RouteOptimizeMode::TimeFirst) << '\n';
    output << "busEconomyFirstWeight=" << edgeWeight(busEdge, RouteOptimizeMode::EconomyFirst) << '\n';
    output << "transferTimeFirstWeight=" << edgeWeight(transferEdge, RouteOptimizeMode::TimeFirst) << '\n';
    output << "transferEconomyFirstWeight=" << edgeWeight(transferEdge, RouteOptimizeMode::EconomyFirst) << '\n';
    output << "routeWeightValidation=" << (weightValidation ? "PASS" : "FAIL") << '\n';
    output << "routeFilterValidation=" << (filterValidation ? "PASS" : "FAIL") << '\n';

    if (!valid) {
        output << "validationError=" << validationError << '\n';
    }

    output.flush();
    return valid && countsMatch && rendererMatches && transferVisualsMatch
        && clickSignalValidation && clickedSelectionMarkersVisible && selectionVisualValidation
        && weightValidation && filterValidation
        && metroStationCount == 18 && busStationCount == 27 ? 0 : 1;
}
