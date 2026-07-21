#pragma once

#include "../core/routetypes.h"
#include "routepointtypes.h"

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QLabel;
class QComboBox;
class QDateTimeEdit;
class QPushButton;
class QToolButton;
class QStackedWidget;
class QTextBrowser;
class QWidget;
class QFrame;
class QScrollArea;
class QVBoxLayout;
class QEvent;
class QKeyEvent;
class Graph;
class MapView;
class TransitMapRenderer;
class RouteCardWidget;
class RoutePointListWidget;
class RoutePointRowWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const Graph &graph, QWidget *parent = nullptr);
    ~MainWindow() override;

signals:
    void routePlanRequested(const RouteRequest &request);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    // Kept as compatibility state for the existing single-segment planner.
    // The active UI now derives these values from m_routePoints' first/last item.
    enum class SelectionTarget
    {
        Start,
        End
    };

    QWidget *createNavigationPanel(QWidget *parent);
    QWidget *createMapContainer(QWidget *parent);
    QWidget *createEmptyResultPage(QWidget *parent);
    QWidget *createRouteResultPage(QWidget *parent);
    void updateEmptyResultState();
    void updateTransitLineVisibility();
    void populateStationSelectors();
    RoutePointRole roleAt(int index) const;
    void initializeRoutePoints();
    void rebuildRoutePointList(bool focusActivePoint = false);
    void synchronizeRoutePointOrderFromView();
    void refreshRoutePointRoles();
    void handleRoutePointOrderChanged();
    void setActiveRoutePoint(const QString &uniqueId);
    void setRoutePointStation(const QString &uniqueId, int stationId);
    void clearRoutePointStation(const QString &uniqueId);
    void addRoutePoint();
    void removeRoutePoint(const QString &uniqueId);
    void moveRoutePoint(const QString &uniqueId, int destinationIndex);
    void swapRouteEndpoints();
    void synchronizeEndpointStateFromRoutePoints();
    bool routePointsReadyToPlan() const;
    int routePointIndexForUniqueId(const QString &uniqueId) const;
    QVector<RoutePointStationOption> routePointStationOptions() const;
    bool setStartStation(int stationId);
    bool setEndStation(int stationId);
    void clearStartStation();
    void clearEndStation();
    void clearAllSelections();
    void swapSelections();
    void setSelectionTarget(SelectionTarget target);
    void synchronizeSelectionControls();
    void applySelectionStateToMap();
    void updateSelectionInterface();
    void clearRouteHighlight();
    void requestRoutePlan();
    void handleRoutePlanRequest();
    void invalidateCurrentRouteResult();
    void clearCurrentRouteResult();
    void populateRouteCards();
    void clearRouteCards();
    void selectRoute(int index);
    void updateRouteGuide(const RouteResult &result);
    void enrichRouteResult(RouteResult &result,
                           const RouteRequest &request,
                           const QString &tag) const;
    bool sameStationPath(const RouteResult &left, const RouteResult &right) const;
    void displayRouteError(const QString &message);
    QString formatAlgorithmTime(qint64 microseconds) const;
    void printSelectionState() const;
    RouteTransportMode selectedTransportMode() const;
    bool isValidStationId(int stationId) const;
    int comboStationId(QComboBox *comboBox) const;
    int findComboIndexByStationId(QComboBox *comboBox, int stationId) const;
    QString stationDisplayText(int stationId) const;
    QString lineDisplayName(int lineId) const;
    int stationIdFromInputText(const QString &text) const;
    void showSelectionFeedback(const QString &text, bool error = false);

    Ui::MainWindow *ui;
    QWidget *m_navigationPanel = nullptr;
    QWidget *m_mapContainer = nullptr;
    MapView *m_mapView = nullptr;
    TransitMapRenderer *m_transitRenderer = nullptr;
    const Graph *m_graph = nullptr;

    int m_startStationId = -1;
    int m_endStationId = -1;
    SelectionTarget m_selectionTarget = SelectionTarget::Start;
    QVector<RoutePoint> m_routePoints;
    int m_activeRoutePointIndex = -1;
    QString m_activeRoutePointUniqueId;
    bool m_isSynchronizingSelection = false;
    bool m_isPlanning = false;
    RouteResult m_currentRouteResult;
    bool m_hasCurrentRoute = false;
    QVector<RouteResult> m_routeResults;
    QVector<RouteCardWidget *> m_routeCards;
    int m_currentRouteIndex = -1;

    QToolButton *m_menuButton = nullptr;
    QToolButton *m_clearAllButton = nullptr;
    QLabel *m_panelTitleLabel = nullptr;
    QPushButton *m_clearRouteButton = nullptr;
    QToolButton *m_mixedModeButton = nullptr;
    QToolButton *m_metroModeButton = nullptr;
    QToolButton *m_busModeButton = nullptr;
    QToolButton *m_walkModeButton = nullptr;
    QLabel *m_transportModeHintLabel = nullptr;
    // Legacy pointers remain null after the dynamic RoutePoint UI is created.
    // They preserve compatibility with the established planner test surface.
    QComboBox *m_startComboBox = nullptr;
    QComboBox *m_endComboBox = nullptr;
    QLabel *m_startTagLabel = nullptr;
    QLabel *m_endTagLabel = nullptr;
    QWidget *m_startMarker = nullptr;
    QWidget *m_endMarker = nullptr;
    QWidget *m_routeConnector = nullptr;
    QPushButton *m_swapButton = nullptr;
    QWidget *m_routePointArea = nullptr;
    QFrame *m_routePointCard = nullptr;
    RoutePointListWidget *m_routePointList = nullptr;
    QToolButton *m_addRoutePointButton = nullptr;
    QPushButton *m_swapRouteEndpointsButton = nullptr;
    QLabel *m_departureLabel = nullptr;
    QDateTimeEdit *m_departureTimeEdit = nullptr;
    QPushButton *m_planRouteButton = nullptr;
    QStackedWidget *m_resultStack = nullptr;

    QWidget *m_emptyResultPage = nullptr;
    QLabel *m_emptyTitleLabel = nullptr;
    QLabel *m_emptyDescriptionLabel = nullptr;
    QWidget *m_routeResultPage = nullptr;
    QScrollArea *m_routeScrollArea = nullptr;
    QWidget *m_routeListContainer = nullptr;
    QVBoxLayout *m_routeListLayout = nullptr;
    QFrame *m_routeDetailsCard = nullptr;
    QLabel *m_routeDetailsTitle = nullptr;
    QLabel *m_visitedCountValueLabel = nullptr;
    QLabel *m_algorithmTimeValueLabel = nullptr;
    QLabel *m_algorithmExpandedValueLabel = nullptr;
    QToolButton *m_algorithmDetailsButton = nullptr;
    QWidget *m_algorithmDetailsWidget = nullptr;
    QWidget *m_algorithmExpandedWidget = nullptr;
    QWidget *m_metroSummaryItem = nullptr;
    QWidget *m_busSummaryItem = nullptr;
    QWidget *m_walkSummaryItem = nullptr;
    QTextBrowser *m_routeGuideBrowser = nullptr;

    QPushButton *m_resetMapButton = nullptr;
    QPushButton *m_zoomInButton = nullptr;
    QPushButton *m_zoomOutButton = nullptr;
    QLabel *m_mapAttributionLabel = nullptr;
    QFrame *m_legendPanel = nullptr;
    QWidget *m_legendContent = nullptr;
    QToolButton *m_legendToggleButton = nullptr;
};
