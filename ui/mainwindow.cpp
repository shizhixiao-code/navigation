#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "mapview.h"
#include "routecardwidget.h"
#include "routepointlistwidget.h"
#include "routepointrowwidget.h"
#include "transitmaprenderer.h"

#include "../core/graph.h"
#include "../algorithm/routeplanner.h"

#include <QAbstractSpinBox>
#include <QAbstractItemView>
#include <QAction>
#include <QButtonGroup>
#include <QComboBox>
#include <QCompleter>
#include <QColor>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDebug>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QListView>
#include <QMouseEvent>
#include <QPalette>
#include <QSignalBlocker>
#include <QPushButton>
#include <QRegion>
#include <QScreen>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>
#include <cmath>

namespace {
constexpr int kNavigationPanelWidth = 520;
constexpr int kMapMinimumWidth = 620;
constexpr int kRoutePointFooterPadding = 7;

QLabel *makeLabel(const QString &text, const QString &name, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(name);
    return label;
}

QFrame *makeCard(const QString &name, QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName(name);
    card->setFrameShape(QFrame::NoFrame);
    return card;
}

void applyStationPopupMask(QWidget *popup)
{
    if (popup == nullptr || popup->width() <= 0 || popup->height() <= 0) return;
    constexpr int radius = 10;
    const int width = popup->width();
    const int height = popup->height();
    const int safeRadius = qMin(radius, qMin(width / 2, height / 2));

    // Keep the top edge square so it joins the input field. Only the two lower
    // corners are cut into matching rounded arcs.
    QRegion mask(0, 0, width, height - safeRadius);
    mask += QRegion(safeRadius, height - safeRadius,
                    qMax(0, width - safeRadius * 2), safeRadius);
    mask += QRegion(0, height - safeRadius * 2,
                    safeRadius * 2, safeRadius * 2, QRegion::Ellipse);
    mask += QRegion(width - safeRadius * 2, height - safeRadius * 2,
                    safeRadius * 2, safeRadius * 2, QRegion::Ellipse);
    popup->setMask(mask);
}
}

MainWindow::MainWindow(const Graph &graph, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_graph(&graph)
{
    ui->setupUi(this);
    ui->menubar->hide();
    setWindowTitle(QStringLiteral("城市多模态公共交通导航系统"));

    QScreen *screen = QGuiApplication::primaryScreen();
    const int screenWidth = screen == nullptr
        ? 1140 : static_cast<int>(screen->availableGeometry().width() * 0.55);
    const int screenHeight = screen == nullptr
        ? 700 : static_cast<int>(screen->availableGeometry().height() * 0.60);
    setMinimumSize(qMax(1140, screenWidth), qMax(700, screenHeight));

    auto *content = new QWidget(this);
    auto *mainLayout = new QHBoxLayout(content);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    m_navigationPanel = createNavigationPanel(content);
    m_mapContainer = createMapContainer(content);
    m_transitRenderer = new TransitMapRenderer(m_mapView->scene(), this);
    m_transitRenderer->drawAllLines(graph);
    m_transitRenderer->drawStations(graph);
    m_transitRenderer->drawTransfers(graph);
    // MapView owns hit testing so item groups, labels and panning cannot swallow
    // a click. TransitMapRenderer remains MainWindow's single click source.
    connect(m_mapView, &MapView::stationClicked,
            m_transitRenderer, &TransitMapRenderer::stationClicked);
    connect(m_transitRenderer, &TransitMapRenderer::stationClicked,
            this, [this](const int stationId) {
        if (m_activeRoutePointUniqueId.isEmpty() && !m_routePoints.isEmpty()) {
            setActiveRoutePoint(m_routePoints.first().uniqueId);
        }
        setRoutePointStation(m_activeRoutePointUniqueId, stationId);
    });
    mainLayout->addWidget(m_navigationPanel);
    mainLayout->addWidget(m_mapContainer, 1);
    setCentralWidget(content);
    populateStationSelectors();

    for (QToolButton *button : {
             m_mixedModeButton,
             m_metroModeButton,
             m_busModeButton,
             m_walkModeButton}) {
        connect(button, &QToolButton::toggled, this, [this](bool checked) {
            if (checked) {
                updateTransitLineVisibility();
                updateSelectionInterface();
                invalidateCurrentRouteResult();
                printSelectionState();
            }
        });
    }
    connect(m_mapView, &MapView::developmentModeChanged,
            this, [this](bool) { updateTransitLineVisibility(); });
    connect(m_mapView, &MapView::viewScaleChanged,
            m_transitRenderer, &TransitMapRenderer::updateStationLabelVisibility);
    updateTransitLineVisibility();
    updateSelectionInterface();
}

MainWindow::~MainWindow()
{
    // The renderer keeps a non-owning pointer to MapView's scene.  Destroy it
    // before QMainWindow tears down the central widget and its scene.
    delete m_transitRenderer;
    m_transitRenderer = nullptr;
    delete ui;
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (QWidget *focusedWidget = focusWidget()) focusedWidget->clearFocus();
        setFocus(Qt::OtherFocusReason);
        event->accept();
        return;
    }
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && m_planRouteButton != nullptr && m_planRouteButton->isEnabled()) {
        requestRoutePlan();
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::updateTransitLineVisibility()
{
    if (m_transitRenderer == nullptr || m_mapView == nullptr) {
        return;
    }

    const bool formalMode = !m_mapView->developmentMode();
    TransportDisplayMode mode = TransportDisplayMode::Mixed;
    if (m_metroModeButton->isChecked()) {
        mode = TransportDisplayMode::MetroOnly;
    } else if (m_busModeButton->isChecked()) {
        mode = TransportDisplayMode::BusOnly;
    } else if (m_walkModeButton->isChecked()) {
        mode = TransportDisplayMode::TransferWalk;
    }

    if (formalMode) {
        m_transitRenderer->setTransportDisplayMode(mode);
    } else {
        m_transitRenderer->setMetroLinesVisible(false);
        m_transitRenderer->setBusLinesVisible(false);
        m_transitRenderer->setMetroStationsVisible(false);
        m_transitRenderer->setBusStationsVisible(false);
        m_transitRenderer->setTransfersVisible(false);
    }

    if (m_transportModeHintLabel != nullptr) {
        const bool walkMode = formalMode && m_walkModeButton->isChecked();
        m_transportModeHintLabel->setVisible(walkMode);
        if (walkMode) {
            m_transportModeHintLabel->setText(
                QStringLiteral("当前仅展示地铁与公交之间的步行换乘连接。"));
        }
    }
}

RoutePointRole MainWindow::roleAt(const int index) const
{
    if (index <= 0) return RoutePointRole::Start;
    if (index >= m_routePoints.size() - 1) return RoutePointRole::End;
    return RoutePointRole::Via;
}

void MainWindow::initializeRoutePoints()
{
    if (!m_routePoints.isEmpty()) return;

    m_routePoints = {
        RoutePoint{-1, QString(), QUuid::createUuid().toString(QUuid::WithoutBraces)},
        RoutePoint{-1, QString(), QUuid::createUuid().toString(QUuid::WithoutBraces)}
    };
    m_activeRoutePointIndex = 0;
    m_activeRoutePointUniqueId = m_routePoints.first().uniqueId;
}

QVector<RoutePointStationOption> MainWindow::routePointStationOptions() const
{
    QVector<RoutePointStationOption> options;
    if (m_graph == nullptr) return options;

    options.reserve(m_graph->getVertexCount());
    for (int stationId = 0; stationId < m_graph->getVertexCount(); ++stationId) {
        options.append({stationId, stationDisplayText(stationId)});
    }
    return options;
}

int MainWindow::routePointIndexForUniqueId(const QString &uniqueId) const
{
    for (int index = 0; index < m_routePoints.size(); ++index) {
        if (m_routePoints.at(index).uniqueId == uniqueId) return index;
    }
    return -1;
}

void MainWindow::setActiveRoutePoint(const QString &uniqueId)
{
    const int index = routePointIndexForUniqueId(uniqueId);
    if (index < 0) return;
    m_activeRoutePointUniqueId = uniqueId;
    m_activeRoutePointIndex = index;
    if (m_routePointList == nullptr) return;
    for (int rowIndex = 0; rowIndex < m_routePointList->count(); ++rowIndex) {
        QListWidgetItem *item = m_routePointList->item(rowIndex);
        auto *row = qobject_cast<RoutePointRowWidget *>(m_routePointList->itemWidget(item));
        if (row != nullptr) row->setActive(row->uniqueId() == uniqueId);
    }
}

void MainWindow::rebuildRoutePointList(const bool focusActivePoint)
{
    if (m_routePointList == nullptr) return;

    initializeRoutePoints();
    if (routePointIndexForUniqueId(m_activeRoutePointUniqueId) < 0) {
        setActiveRoutePoint(m_routePoints.first().uniqueId);
    }

    const QVector<RoutePointStationOption> options = routePointStationOptions();
    m_isSynchronizingSelection = true;
    // QListWidget::clear() removes items but can defer deletion of widgets
    // installed with setItemWidget(). Remove them explicitly so no obsolete
    // input remains discoverable after clearing or rebuilding the route list.
    while (m_routePointList->count() > 0) {
        QListWidgetItem *oldItem = m_routePointList->item(0);
        QWidget *oldRow = m_routePointList->itemWidget(oldItem);
        if (oldRow != nullptr) {
            m_routePointList->removeItemWidget(oldItem);
            delete oldRow;
        }
        delete m_routePointList->takeItem(0);
    }
    for (int index = 0; index < m_routePoints.size(); ++index) {
        const RoutePoint &point = m_routePoints.at(index);
        auto *item = new QListWidgetItem(m_routePointList);
        item->setData(Qt::UserRole, point.uniqueId);
        item->setFlags(item->flags() | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled);

        auto *row = new RoutePointRowWidget(m_routePointList);
        row->setStationOptions(options);
        row->setRoutePoint(point, roleAt(index), m_routePoints.size() > 2,
                           index < m_routePoints.size() - 1);
        item->setSizeHint(row->sizeHint());
        m_routePointList->setItemWidget(item, row);
        row->setActive(point.uniqueId == m_activeRoutePointUniqueId);

        connect(row, &RoutePointRowWidget::rowActivated, this,
                [this](const QString &uniqueId) { setActiveRoutePoint(uniqueId); });
        connect(row, &RoutePointRowWidget::dragFinished, this,
                [this](const QString &uniqueId, const QPoint &globalPosition) {
                    if (m_routePointList == nullptr || m_routePointList->count() < 2) return;
                    const QPoint viewportPosition = m_routePointList->viewport()->mapFromGlobal(
                        globalPosition);
                    QListWidgetItem *targetItem = m_routePointList->itemAt(viewportPosition);
                    int insertionIndex = viewportPosition.y() < 0 ? 0 : m_routePointList->count();
                    if (targetItem != nullptr) {
                        const int targetRow = m_routePointList->row(targetItem);
                        insertionIndex = targetRow;
                        if (viewportPosition.y()
                            > m_routePointList->visualItemRect(targetItem).center().y()) {
                            ++insertionIndex;
                        }
                    }
                    const int sourceIndex = routePointIndexForUniqueId(uniqueId);
                    if (sourceIndex < 0) return;
                    int destinationIndex = insertionIndex;
                    if (destinationIndex > sourceIndex) --destinationIndex;
                    destinationIndex = qBound(0, destinationIndex, m_routePoints.size() - 1);
                    QTimer::singleShot(0, this, [this, uniqueId, destinationIndex] {
                        moveRoutePoint(uniqueId, destinationIndex);
                    });
                });
        connect(row, &RoutePointRowWidget::stationSelected, this,
                [this](const QString &uniqueId, const int stationId) {
                    // A combo box may still be processing its activated signal.
                    // Defer the rebuild so its row is never destroyed mid-event.
                    QTimer::singleShot(0, this, [this, uniqueId, stationId] {
                        setRoutePointStation(uniqueId, stationId);
                    });
                });
        connect(row, &RoutePointRowWidget::invalidStationText, this,
                [this](const QString &uniqueId, const QString &) {
                    QTimer::singleShot(0, this, [this, uniqueId] {
                        setActiveRoutePoint(uniqueId);
                        showSelectionFeedback(QStringLiteral("未找到该站点，请从列表中选择"), true);
                        rebuildRoutePointList(true);
                    });
                });
        connect(row, &RoutePointRowWidget::deleteRequested, this,
                [this](const QString &uniqueId) {
                    QTimer::singleShot(0, this, [this, uniqueId] { removeRoutePoint(uniqueId); });
                });
    }
    m_isSynchronizingSelection = false;

    const int rowCount = m_routePoints.size();
    int listHeight = 0;
    for (int index = 0; index < m_routePointList->count(); ++index) {
        listHeight += m_routePointList->item(index)->sizeHint().height();
    }
    // Keep one small, constant footer below the end point. Unlike the former
    // per-row estimate, this never grows when more via points are added.
    listHeight += kRoutePointFooterPadding;
    const int cardHeight = listHeight + 2; // one pixel for each card border
    // Use the actual item heights rather than an assumed 50 px. Even a small
    // per-row mismatch accumulates into a large blank footer as vias are added.
    m_routePointList->setFixedHeight(listHeight);
    if (m_routePointCard != nullptr) {
        m_routePointCard->setFixedHeight(cardHeight);
    }
    if (m_routePointArea != nullptr) {
        m_routePointArea->setFixedHeight(cardHeight);
    }
    if (m_addRoutePointButton != nullptr) {
        m_addRoutePointButton->setEnabled(rowCount < 6);
    }
    if (m_swapRouteEndpointsButton != nullptr) {
        m_swapRouteEndpointsButton->setEnabled(rowCount >= 2);
    }

    if (focusActivePoint) {
        const int activeIndex = routePointIndexForUniqueId(m_activeRoutePointUniqueId);
        if (activeIndex >= 0) {
            if (auto *item = m_routePointList->item(activeIndex)) {
                if (auto *row = qobject_cast<RoutePointRowWidget *>(m_routePointList->itemWidget(item))) {
                    row->focusStationInput();
                }
            }
        }
    }
}

void MainWindow::synchronizeRoutePointOrderFromView()
{
    if (m_routePointList == nullptr || m_routePointList->count() != m_routePoints.size()) return;

    QVector<RoutePoint> orderedPoints;
    orderedPoints.reserve(m_routePoints.size());
    for (int index = 0; index < m_routePointList->count(); ++index) {
        const QString uniqueId = m_routePointList->item(index)->data(Qt::UserRole).toString();
        const int pointIndex = routePointIndexForUniqueId(uniqueId);
        if (pointIndex >= 0) orderedPoints.append(m_routePoints.at(pointIndex));
    }
    if (orderedPoints.size() == m_routePoints.size()) m_routePoints = orderedPoints;
    m_activeRoutePointIndex = routePointIndexForUniqueId(m_activeRoutePointUniqueId);
}

void MainWindow::refreshRoutePointRoles()
{
    rebuildRoutePointList();
}

void MainWindow::handleRoutePointOrderChanged()
{
    if (m_isSynchronizingSelection) return;
    synchronizeRoutePointOrderFromView();
    synchronizeEndpointStateFromRoutePoints();
    invalidateCurrentRouteResult();
    rebuildRoutePointList();
    updateSelectionInterface();
}

void MainWindow::setRoutePointStation(const QString &uniqueId, const int stationId)
{
    const int index = routePointIndexForUniqueId(uniqueId);
    if (index < 0 || !isValidStationId(stationId)) return;

    RoutePoint &point = m_routePoints[index];
    const bool changed = point.stationId != stationId;
    point.stationId = stationId;
    point.stationName = stationDisplayText(stationId);
    const bool advanceToNextPoint = index < m_routePoints.size() - 1;
    if (advanceToNextPoint) {
        setActiveRoutePoint(m_routePoints.at(index + 1).uniqueId);
    } else {
        setActiveRoutePoint(uniqueId);
    }
    synchronizeEndpointStateFromRoutePoints();
    rebuildRoutePointList(advanceToNextPoint);
    updateSelectionInterface();
    if (changed) invalidateCurrentRouteResult();
}

void MainWindow::clearRoutePointStation(const QString &uniqueId)
{
    const int index = routePointIndexForUniqueId(uniqueId);
    if (index < 0) return;
    m_routePoints[index].stationId = -1;
    m_routePoints[index].stationName.clear();
    setActiveRoutePoint(uniqueId);
    synchronizeEndpointStateFromRoutePoints();
    invalidateCurrentRouteResult();
    rebuildRoutePointList();
    updateSelectionInterface();
}

void MainWindow::addRoutePoint()
{
    initializeRoutePoints();
    if (m_routePoints.size() >= 6) {
        showSelectionFeedback(QStringLiteral("最多添加4个途经点"), true);
        return;
    }

    RoutePoint point{-1, QString(), QUuid::createUuid().toString(QUuid::WithoutBraces)};
    m_routePoints.insert(m_routePoints.size() - 1, point);
    setActiveRoutePoint(point.uniqueId);
    invalidateCurrentRouteResult();
    rebuildRoutePointList(true);
    updateSelectionInterface();
}

void MainWindow::removeRoutePoint(const QString &uniqueId)
{
    if (m_routePoints.size() <= 2) return;
    const int index = routePointIndexForUniqueId(uniqueId);
    if (index < 0) return;
    m_routePoints.removeAt(index);
    if (m_activeRoutePointUniqueId == uniqueId) {
        const int nextIndex = qBound(0, index, m_routePoints.size() - 1);
        setActiveRoutePoint(m_routePoints.at(nextIndex).uniqueId);
    }
    synchronizeEndpointStateFromRoutePoints();
    invalidateCurrentRouteResult();
    rebuildRoutePointList();
    updateSelectionInterface();
}

void MainWindow::moveRoutePoint(const QString &uniqueId, const int destinationIndex)
{
    const int sourceIndex = routePointIndexForUniqueId(uniqueId);
    if (sourceIndex < 0 || destinationIndex < 0
        || destinationIndex >= m_routePoints.size() || sourceIndex == destinationIndex) {
        return;
    }
    m_routePoints.move(sourceIndex, destinationIndex);
    setActiveRoutePoint(uniqueId);
    synchronizeEndpointStateFromRoutePoints();
    invalidateCurrentRouteResult();
    rebuildRoutePointList();
    updateSelectionInterface();
}

void MainWindow::swapRouteEndpoints()
{
    initializeRoutePoints();
    if (m_routePoints.size() < 2) return;
    std::swap(m_routePoints.first(), m_routePoints.last());
    synchronizeEndpointStateFromRoutePoints();
    invalidateCurrentRouteResult();
    rebuildRoutePointList();
    updateSelectionInterface();
}

void MainWindow::synchronizeEndpointStateFromRoutePoints()
{
    if (m_routePoints.size() < 2) {
        m_startStationId = -1;
        m_endStationId = -1;
        return;
    }
    m_startStationId = m_routePoints.first().stationId;
    m_endStationId = m_routePoints.last().stationId;
}

bool MainWindow::routePointsReadyToPlan() const
{
    if (m_routePoints.size() < 2) return false;
    for (int index = 0; index < m_routePoints.size(); ++index) {
        if (!isValidStationId(m_routePoints.at(index).stationId)) return false;
        if (index > 0 && m_routePoints.at(index - 1).stationId == m_routePoints.at(index).stationId) {
            return false;
        }
    }
    return m_walkModeButton == nullptr || !m_walkModeButton->isChecked();
}

void MainWindow::populateStationSelectors()
{
    if (m_graph == nullptr || m_routePointList == nullptr) return;
    initializeRoutePoints();
    synchronizeEndpointStateFromRoutePoints();
    rebuildRoutePointList();
    return;

    if (m_graph == nullptr || m_startComboBox == nullptr || m_endComboBox == nullptr) return;

    m_isSynchronizingSelection = true;
    for (QComboBox *comboBox : {m_startComboBox, m_endComboBox}) {
        comboBox->clear();
    }
    for (int stationId = 0; stationId < m_graph->getVertexCount(); ++stationId) {
        const QString text = stationDisplayText(stationId);
        m_startComboBox->addItem(text, stationId);
        m_endComboBox->addItem(text, stationId);
    }

    const auto configureEmptyInput = [](QComboBox *comboBox, const QString &placeholder) {
        comboBox->setCurrentIndex(-1);
        QLineEdit *lineEdit = comboBox->lineEdit();
        lineEdit->clear();
        lineEdit->setPlaceholderText(placeholder);
        QPalette palette = lineEdit->palette();
        palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#5F6368")));
        lineEdit->setPalette(palette);
    };
    configureEmptyInput(m_startComboBox, QStringLiteral("选择起点，或在地图上点击起点"));
    configureEmptyInput(m_endComboBox, QStringLiteral("选择终点，或在地图上点击终点"));

    const auto installCompleter = [this](QComboBox *comboBox, const SelectionTarget target) {
        auto *completer = new QCompleter(comboBox->model(), comboBox);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setFilterMode(Qt::MatchContains);
        completer->setCompletionMode(QCompleter::PopupCompletion);
        comboBox->setCompleter(completer);
        connect(completer, QOverload<const QString &>::of(&QCompleter::activated), this,
                [this, target](const QString &text) {
            if (m_isSynchronizingSelection) return;
            const int stationId = stationIdFromInputText(text);
            if (target == SelectionTarget::Start) setStartStation(stationId);
            else setEndStation(stationId);
        });
    };
    installCompleter(m_startComboBox, SelectionTarget::Start);
    installCompleter(m_endComboBox, SelectionTarget::End);
    m_isSynchronizingSelection = false;
    synchronizeSelectionControls();
}

bool MainWindow::setStartStation(const int stationId)
{
    initializeRoutePoints();
    if (!isValidStationId(stationId)) return false;
    const bool changed = m_routePoints.first().stationId != stationId;
    setRoutePointStation(m_routePoints.first().uniqueId, stationId);
    return changed;

    if (!isValidStationId(stationId)) return false;
    const bool legacyChanged = m_startStationId != stationId;
    m_startStationId = stationId;
    m_selectionTarget = SelectionTarget::End;
    updateSelectionInterface();
    if (legacyChanged) invalidateCurrentRouteResult();
    printSelectionState();
    return true;
}

bool MainWindow::setEndStation(const int stationId)
{
    initializeRoutePoints();
    if (!isValidStationId(stationId)) return false;
    const bool changed = m_routePoints.last().stationId != stationId;
    setRoutePointStation(m_routePoints.last().uniqueId, stationId);
    return changed;

    if (!isValidStationId(stationId)) return false;
    const bool legacyChanged = m_endStationId != stationId;
    m_endStationId = stationId;
    m_selectionTarget = SelectionTarget::End;
    updateSelectionInterface();
    if (legacyChanged) invalidateCurrentRouteResult();
    printSelectionState();
    return true;
}

void MainWindow::clearStartStation()
{
    initializeRoutePoints();
    clearRoutePointStation(m_routePoints.first().uniqueId);
    return;

    clearCurrentRouteResult();
    m_startStationId = -1;
    m_selectionTarget = SelectionTarget::Start;
    updateSelectionInterface();
    printSelectionState();
}

void MainWindow::clearEndStation()
{
    initializeRoutePoints();
    clearRoutePointStation(m_routePoints.last().uniqueId);
    return;

    clearCurrentRouteResult();
    m_endStationId = -1;
    m_selectionTarget = SelectionTarget::End;
    updateSelectionInterface();
    printSelectionState();
}

void MainWindow::clearAllSelections()
{
    // Clearing a route is also the reset point for the dynamic editor. It must
    // remove all via rows rather than leave an empty multi-point shell behind.
    m_routePoints.clear();
    m_activeRoutePointIndex = -1;
    m_activeRoutePointUniqueId.clear();
    initializeRoutePoints();
    setActiveRoutePoint(m_routePoints.first().uniqueId);
    synchronizeEndpointStateFromRoutePoints();
    clearCurrentRouteResult();
    rebuildRoutePointList(true);
    updateSelectionInterface();
    return;

    m_startStationId = -1;
    m_endStationId = -1;
    m_selectionTarget = SelectionTarget::Start;
    clearCurrentRouteResult();
    if (m_resultStack != nullptr && m_emptyResultPage != nullptr) {
        m_resultStack->setCurrentWidget(m_emptyResultPage);
    }
    updateSelectionInterface();
    printSelectionState();
}

void MainWindow::swapSelections()
{
    swapRouteEndpoints();
    return;

    const bool hasStart = isValidStationId(m_startStationId);
    const bool hasEnd = isValidStationId(m_endStationId);
    if (hasStart && hasEnd) {
        std::swap(m_startStationId, m_endStationId);
        m_selectionTarget = SelectionTarget::End;
    } else if (hasStart) {
        m_endStationId = m_startStationId;
        m_startStationId = -1;
        m_selectionTarget = SelectionTarget::Start;
        showSelectionFeedback(QStringLiteral("请选择新的起点"));
    } else if (hasEnd) {
        m_startStationId = m_endStationId;
        m_endStationId = -1;
        m_selectionTarget = SelectionTarget::End;
        showSelectionFeedback(QStringLiteral("请选择新的终点"));
    } else {
        return;
    }
    updateSelectionInterface();
    invalidateCurrentRouteResult();
    printSelectionState();
}

void MainWindow::setSelectionTarget(const SelectionTarget target)
{
    m_selectionTarget = target;
    updateSelectionInterface();
}

void MainWindow::synchronizeSelectionControls()
{
    if (m_startComboBox == nullptr || m_endComboBox == nullptr) return;
    m_isSynchronizingSelection = true;
    m_startComboBox->setCurrentIndex(findComboIndexByStationId(m_startComboBox, m_startStationId));
    m_endComboBox->setCurrentIndex(findComboIndexByStationId(m_endComboBox, m_endStationId));
    m_isSynchronizingSelection = false;
}

void MainWindow::applySelectionStateToMap()
{
    if (m_transitRenderer == nullptr) return;
    if (m_transitRenderer->currentStartStationId() == m_startStationId
        && m_transitRenderer->currentEndStationId() == m_endStationId) {
        return;
    }

    // Reapply both markers as one operation. This is necessary for swapping,
    // because the previous start is temporarily the previous end.
    m_transitRenderer->clearSelectionMarkers();
    if (isValidStationId(m_startStationId)) {
        m_transitRenderer->setStartStation(m_startStationId);
    }
    if (isValidStationId(m_endStationId)) {
        m_transitRenderer->setEndStation(m_endStationId);
    }
}

void MainWindow::updateSelectionInterface()
{
    if (m_routePointList != nullptr) {
        synchronizeEndpointStateFromRoutePoints();
        applySelectionStateToMap();
        updateEmptyResultState();
        const bool canPlan = !m_isPlanning && routePointsReadyToPlan();
        if (m_planRouteButton != nullptr) m_planRouteButton->setEnabled(canPlan);
        if (m_addRoutePointButton != nullptr) m_addRoutePointButton->setEnabled(m_routePoints.size() < 6);
        if (m_swapRouteEndpointsButton != nullptr) m_swapRouteEndpointsButton->setEnabled(m_routePoints.size() >= 2);
        if (m_clearRouteButton != nullptr) {
            bool hasSelection = m_hasCurrentRoute || m_routePoints.size() > 2;
            for (const RoutePoint &point : m_routePoints) hasSelection = hasSelection || isValidStationId(point.stationId);
            m_clearRouteButton->setEnabled(hasSelection && !m_isPlanning);
        }
        if (m_clearAllButton != nullptr) {
            bool hasSelection = m_hasCurrentRoute || m_routePoints.size() > 2;
            for (const RoutePoint &point : m_routePoints) hasSelection = hasSelection || isValidStationId(point.stationId);
            m_clearAllButton->setEnabled(hasSelection);
        }
        return;
    }

    if (m_startComboBox == nullptr || m_endComboBox == nullptr) return;
    synchronizeSelectionControls();
    applySelectionStateToMap();
    updateEmptyResultState();
    const bool selectingStart = m_selectionTarget == SelectionTarget::Start;
    m_startTagLabel->setStyleSheet(QStringLiteral(
        "background: #E8F0FE; color: #1A73E8; border-radius: 8px; font-size: 16px; font-weight: 600;"
        "border: %1px solid %2;").arg(selectingStart ? 2 : 1).arg(selectingStart ? "#1A73E8" : "transparent"));
    m_endTagLabel->setStyleSheet(QStringLiteral(
        "background: #FDECEA; color: #D93025; border-radius: 8px; font-size: 16px; font-weight: 600;"
        "border: %1px solid %2;").arg(selectingStart ? 1 : 2).arg(selectingStart ? "transparent" : "#D93025"));
    // The active target is indicated by the \"起/终\" tag.  Avoid local combo-box
    // styles here so the shared focus border and search icon remain visible.
    m_startComboBox->setStyleSheet(QString());
    m_endComboBox->setStyleSheet(QString());

    const bool canPlan = !m_isPlanning
        && isValidStationId(m_startStationId)
        && isValidStationId(m_endStationId)
        && (m_walkModeButton == nullptr || !m_walkModeButton->isChecked());
    if (m_planRouteButton != nullptr) m_planRouteButton->setEnabled(canPlan);
    if (m_swapButton != nullptr) {
        m_swapButton->setEnabled(isValidStationId(m_startStationId)
                                 || isValidStationId(m_endStationId));
    }
    if (m_clearRouteButton != nullptr) {
        const bool hasAnythingToClear = isValidStationId(m_startStationId)
            || isValidStationId(m_endStationId)
            || m_hasCurrentRoute;
        m_clearRouteButton->setEnabled(hasAnythingToClear && !m_isPlanning);
    }
    if (m_clearAllButton != nullptr) {
        m_clearAllButton->setEnabled(isValidStationId(m_startStationId)
                                     || isValidStationId(m_endStationId)
                                     || m_hasCurrentRoute);
    }
}

void MainWindow::clearRouteHighlight()
{
    if (m_transitRenderer != nullptr) m_transitRenderer->clearRouteHighlight();
    if (m_resultStack != nullptr && m_emptyResultPage != nullptr) {
        m_resultStack->setCurrentWidget(m_emptyResultPage);
    }
}

void MainWindow::requestRoutePlan()
{
    handleRoutePlanRequest();
}

void MainWindow::handleRoutePlanRequest()
{
    if (m_isPlanning || m_planRouteButton == nullptr
        || !m_planRouteButton->isEnabled()) {
        if (!m_isPlanning) displayRouteError(QStringLiteral("请先选择有效的起点和终点"));
        return;
    }
    if (m_routePoints.size() > 2) {
        displayRouteError(QStringLiteral("多地点分段规划将在后续完成"));
        return;
    }
    RouteRequest baseRequest;
    baseRequest.startStationId = m_startStationId;
    baseRequest.endStationId = m_endStationId;
    baseRequest.transportMode = selectedTransportMode();
    baseRequest.departureTime = m_departureTimeEdit == nullptr
        ? QTime::currentTime()
        : m_departureTimeEdit->time();
    if (!isValidStationId(baseRequest.startStationId)) {
        displayRouteError(QStringLiteral("起点无效"));
        return;
    }
    if (!isValidStationId(baseRequest.endStationId)) {
        displayRouteError(QStringLiteral("终点无效"));
        return;
    }
    if (baseRequest.startStationId == baseRequest.endStationId) {
        displayRouteError(QStringLiteral("起点和终点不能相同"));
        return;
    }
    if (baseRequest.transportMode == RouteTransportMode::TransferWalkOnly) {
        displayRouteError(QStringLiteral("当前版本不支持纯步行全程导航"));
        return;
    }

    m_isPlanning = true;
    m_planRouteButton->setText(QStringLiteral("正在规划…"));
    updateSelectionInterface();
    clearCurrentRouteResult();
    const RoutePlanner planner(*m_graph);
    QVector<RouteResult> plannedResults;
    QString lastError;
    for (const RouteOptimizeMode mode : {RouteOptimizeMode::TimeFirst,
                                         RouteOptimizeMode::EconomyFirst}) {
        RouteRequest request = baseRequest;
        request.optimizeMode = mode;
        emit routePlanRequested(request);
        RouteResult result = planner.plan(request);
        if (result.found) {
            QString validationError;
            if (!validateRouteResult(*m_graph, request, result, &validationError)) {
#ifdef QT_DEBUG
                qCritical().noquote() << QStringLiteral("[UI Route Validation] %1")
                                             .arg(validationError);
#else
                qCritical() << "Route result validation failed";
#endif
                result.found = false;
                result.errorMessage = QStringLiteral("路线结果校验失败，请检查交通网络数据");
            }
        }
        if (!result.found) {
            lastError = result.errorMessage;
            continue;
        }
        enrichRouteResult(result, request,
                          mode == RouteOptimizeMode::TimeFirst
                              ? QStringLiteral("时间最快")
                              : QStringLiteral("费用最低"));
        bool duplicate = false;
        for (RouteResult &existing : plannedResults) {
            if (!sameStationPath(existing, result)) continue;
            for (const QString &tag : result.tags) {
                if (!existing.tags.contains(tag)) existing.tags.append(tag);
            }
            duplicate = true;
            break;
        }
        if (!duplicate) plannedResults.append(result);
    }
    m_planRouteButton->setText(QStringLiteral("开始规划"));
    m_isPlanning = false;
    if (plannedResults.isEmpty()) {
        displayRouteError(lastError.isEmpty()
                              ? QStringLiteral("当前交通方式下未找到可达路线")
                              : lastError);
        updateSelectionInterface();
        return;
    }
    m_routeResults = plannedResults;
    m_hasCurrentRoute = true;
    populateRouteCards();
    m_resultStack->setCurrentWidget(m_routeResultPage);
    selectRoute(0);
    updateSelectionInterface();
#ifdef QT_DEBUG
    const Station *start = m_graph->getStation(baseRequest.startStationId);
    const Station *end = m_graph->getStation(baseRequest.endStationId);
    qDebug().noquote() << QStringLiteral(
        "[UI Multi Route Plan]\nstartName=%1\nendName=%2\nrouteCount=%3")
        .arg(start == nullptr ? QStringLiteral("<none>") : start->name)
        .arg(end == nullptr ? QStringLiteral("<none>") : end->name)
        .arg(m_routeResults.size());
#endif
}

void MainWindow::invalidateCurrentRouteResult()
{
    if (!m_hasCurrentRoute) return;
    clearCurrentRouteResult();
    updateSelectionInterface();
    if (m_emptyTitleLabel != nullptr) {
        m_emptyTitleLabel->setText(QStringLiteral("规划条件已更改"));
    }
    if (m_emptyDescriptionLabel != nullptr) {
        m_emptyDescriptionLabel->setText(QStringLiteral("请点击“开始规划”重新计算推荐路线"));
    }
}

void MainWindow::clearCurrentRouteResult()
{
    m_currentRouteResult = RouteResult {};
    m_routeResults.clear();
    m_currentRouteIndex = -1;
    m_hasCurrentRoute = false;
    clearRouteCards();
    clearRouteHighlight();
    if (m_routeDetailsCard != nullptr) m_routeDetailsCard->setVisible(false);
}

void MainWindow::enrichRouteResult(RouteResult &result,
                                   const RouteRequest &request,
                                   const QString &tag) const
{
    result.tags = QStringList {tag};
    result.lineNames.clear();
    int lastLineId = -9999;
    EdgeType lastType = EdgeType::Transfer;
    for (int index = 0; index < result.edgeCount; ++index) {
        const RoutePathEdge &edge = result.pathEdges[index];
        if (index > 0 && edge.type == lastType && edge.lineId == lastLineId) continue;
        result.lineNames.append(edge.type == EdgeType::Transfer
            ? QStringLiteral("步行换乘") : lineDisplayName(edge.lineId));
        lastType = edge.type;
        lastLineId = edge.lineId;
    }
    result.totalMinutes = qRound(result.totalTime);
    result.departureTimeText = request.departureTime.toString(QStringLiteral("HH:mm"));
    result.arrivalTimeText = result.arrivalTime.toString(QStringLiteral("HH:mm"));
}

bool MainWindow::sameStationPath(const RouteResult &left, const RouteResult &right) const
{
    if (left.stationCount != right.stationCount) return false;
    for (int index = 0; index < left.stationCount; ++index) {
        if (left.stationIds[index] != right.stationIds[index]) return false;
    }
    return true;
}

void MainWindow::clearRouteCards()
{
    if (m_routeListLayout == nullptr) return;
    for (RouteCardWidget *card : std::as_const(m_routeCards)) {
        m_routeListLayout->removeWidget(card);
        delete card;
    }
    m_routeCards.clear();
}

void MainWindow::populateRouteCards()
{
    clearRouteCards();
    if (m_routeListLayout == nullptr) return;
    for (int index = 0; index < m_routeResults.size(); ++index) {
        auto *card = new RouteCardWidget(m_routeListContainer);
        card->setRouteResult(m_routeResults[index], index);
        connect(card, &RouteCardWidget::routeSelected,
                this, &MainWindow::selectRoute);
        m_routeListLayout->insertWidget(index, card);
        m_routeCards.append(card);
    }
}

void MainWindow::selectRoute(const int index)
{
    if (index < 0 || index >= m_routeResults.size()) return;
    m_currentRouteIndex = index;
    m_currentRouteResult = m_routeResults[index];
    for (RouteCardWidget *card : std::as_const(m_routeCards)) {
        card->setSelected(card->routeIndex() == index);
    }
    if (m_transitRenderer != nullptr) {
        m_transitRenderer->highlightRoute(m_currentRouteResult);
    }
    updateRouteGuide(m_currentRouteResult);
    if (m_routeDetailsCard != nullptr) m_routeDetailsCard->setVisible(true);
}

void MainWindow::updateRouteGuide(const RouteResult &result)
{
    if (m_routeGuideBrowser == nullptr || m_graph == nullptr) return;
    QString html = QStringLiteral("<div style='font-family:Microsoft YaHei UI;color:#202124;'>");
    int sectionStart = 0;
    while (sectionStart < result.edgeCount) {
        const RoutePathEdge &first = result.pathEdges[sectionStart];
        int sectionEnd = sectionStart;
        double minutes = 0.0;
        while (sectionEnd < result.edgeCount) {
            const RoutePathEdge &edge = result.pathEdges[sectionEnd];
            if (edge.type != first.type || edge.lineId != first.lineId) break;
            minutes += edge.time;
            ++sectionEnd;
        }
        const Station *from = m_graph->getStation(result.pathEdges[sectionStart].fromId);
        const Station *to = m_graph->getStation(result.pathEdges[sectionEnd - 1].toId);
        const QString title = first.type == EdgeType::Transfer
            ? QStringLiteral("步行换乘") : lineDisplayName(first.lineId);
        html += QStringLiteral(
            "<div style='border-left:3px solid %1;padding:4px 0 16px 14px;margin-left:4px;line-height:1.45;'>"
            "<b style='font-size:18px;'>%2</b><br>"
            "<span style='font-size:16px;color:#5F6368;'>%3 → %4 · 约%5分钟</span></div>")
            .arg(first.type == EdgeType::Transfer ? QStringLiteral("#F9AB00")
                                                   : QStringLiteral("#1A73E8"),
                 title,
                 from == nullptr ? QStringLiteral("未知站点") : from->name,
                 to == nullptr ? QStringLiteral("未知站点") : to->name,
                 QString::number(minutes, 'f', std::abs(minutes - qRound(minutes)) < 1e-6 ? 0 : 1));
        sectionStart = sectionEnd;
    }
    html += QStringLiteral("</div>");
    m_routeGuideBrowser->setHtml(html);
    if (m_routeDetailsTitle != nullptr) {
        m_routeDetailsTitle->setText(QStringLiteral("详细乘车指南 · %1 出发  %2 到达")
            .arg(result.departureTimeText, result.arrivalTimeText));
    }
    m_visitedCountValueLabel->setText(QStringLiteral("访问节点 %1个").arg(result.visitedNodeCount));
    m_algorithmTimeValueLabel->setText(QStringLiteral("算法耗时 %1")
        .arg(formatAlgorithmTime(result.elapsedMicroseconds)));
    m_algorithmExpandedValueLabel->setText(QStringLiteral(
        "访问节点：%1\n松弛次数：%2\n堆压入：%3\n堆弹出：%4\n算法耗时：%5")
        .arg(result.visitedNodeCount).arg(result.relaxCount)
        .arg(result.heapPushCount).arg(result.heapPopCount)
        .arg(formatAlgorithmTime(result.elapsedMicroseconds)));
    m_algorithmExpandedWidget->setVisible(false);
    m_algorithmDetailsButton->setText(QStringLiteral("展开 ›"));
}

QString MainWindow::formatAlgorithmTime(const qint64 microseconds) const
{
    if (microseconds < 1000) {
        return QStringLiteral("%1 μs").arg(qMax<qint64>(0, microseconds));
    }
    return QStringLiteral("%1 ms").arg(
        QString::number(microseconds / 1000.0, 'f', 2));
}

void MainWindow::displayRouteError(const QString &message)
{
    m_currentRouteResult = RouteResult {};
    m_routeResults.clear();
    m_currentRouteIndex = -1;
    clearRouteCards();
    m_hasCurrentRoute = false;
    clearRouteHighlight();
    if (m_routeDetailsCard != nullptr) m_routeDetailsCard->setVisible(false);
    if (m_emptyTitleLabel != nullptr) m_emptyTitleLabel->setText(QStringLiteral("未找到可用路线"));
    if (m_emptyDescriptionLabel != nullptr) m_emptyDescriptionLabel->setText(message);
    if (m_resultStack != nullptr) m_resultStack->setCurrentWidget(m_emptyResultPage);
}

RouteTransportMode MainWindow::selectedTransportMode() const
{
    if (m_metroModeButton != nullptr && m_metroModeButton->isChecked()) {
        return RouteTransportMode::MetroOnly;
    }
    if (m_busModeButton != nullptr && m_busModeButton->isChecked()) {
        return RouteTransportMode::BusOnly;
    }
    if (m_walkModeButton != nullptr && m_walkModeButton->isChecked()) {
        return RouteTransportMode::TransferWalkOnly;
    }
    return RouteTransportMode::Mixed;
}

void MainWindow::printSelectionState() const
{
#ifdef QT_DEBUG
    const Station *start = isValidStationId(m_startStationId) ? m_graph->getStation(m_startStationId) : nullptr;
    const Station *end = isValidStationId(m_endStationId) ? m_graph->getStation(m_endStationId) : nullptr;
    qDebug().noquote() << QStringLiteral("[Selection State]\nstartId=%1\nstartName=%2\nendId=%3\nendName=%4\ntarget=%5\nplanEnabled=%6")
                             .arg(m_startStationId)
                             .arg(start == nullptr ? QStringLiteral("<none>") : start->name)
                             .arg(m_endStationId)
                             .arg(end == nullptr ? QStringLiteral("<none>") : end->name)
                             .arg(m_selectionTarget == SelectionTarget::Start ? QStringLiteral("Start") : QStringLiteral("End"))
                             .arg(m_planRouteButton != nullptr && m_planRouteButton->isEnabled());
#endif
}

bool MainWindow::isValidStationId(const int stationId) const
{
    return m_graph != nullptr && stationId >= 0 && stationId < m_graph->getVertexCount()
        && m_graph->getStation(stationId) != nullptr;
}

int MainWindow::comboStationId(QComboBox *comboBox) const
{
    if (comboBox == nullptr) return -1;
    bool ok = false;
    const int stationId = comboBox->currentData(Qt::UserRole).toInt(&ok);
    return ok && isValidStationId(stationId) ? stationId : -1;
}

int MainWindow::findComboIndexByStationId(QComboBox *comboBox, const int stationId) const
{
    if (comboBox == nullptr || !isValidStationId(stationId)) return -1;
    for (int index = 0; index < comboBox->count(); ++index) {
        bool ok = false;
        const int currentId = comboBox->itemData(index, Qt::UserRole).toInt(&ok);
        if (ok && currentId == stationId) return index;
    }
    return -1;
}

QString MainWindow::lineDisplayName(const int lineId) const
{
    switch (lineId) {
    case 1: return QStringLiteral("地铁1号线");
    case 2: return QStringLiteral("地铁2号线");
    case 101: return QStringLiteral("公交1路");
    case 102: return QStringLiteral("公交2路");
    case 103: return QStringLiteral("公交3路");
    default: return QStringLiteral("未知线路");
    }
}

QString MainWindow::stationDisplayText(const int stationId) const
{
    const Station *station = isValidStationId(stationId) ? m_graph->getStation(stationId) : nullptr;
    if (station == nullptr) return QString();
    const int lineId = station->lineCode == QLatin1String("M1") ? 1
        : station->lineCode == QLatin1String("M2") ? 2
        : station->lineCode == QLatin1String("B1") ? 101
        : station->lineCode == QLatin1String("B2") ? 102 : 103;
    QString text = QStringLiteral("%1站 · %2").arg(station->name, lineDisplayName(lineId));
#ifdef QT_DEBUG
    text += QStringLiteral(" · %1").arg(station->displayCode);
#endif
    return text;
}

int MainWindow::stationIdFromInputText(const QString &text) const
{
    const QString normalized = text.trimmed();
    if (normalized.isEmpty() || m_graph == nullptr) return -1;
    for (int stationId = 0; stationId < m_graph->getVertexCount(); ++stationId) {
        const Station *station = m_graph->getStation(stationId);
        if (station != nullptr && (normalized == stationDisplayText(stationId)
            || normalized == station->name || normalized == station->name + QStringLiteral("站"))) {
            return stationId;
        }
    }
    return -1;
}

void MainWindow::showSelectionFeedback(const QString &text, const bool error)
{
    if (m_transportModeHintLabel == nullptr) return;
    m_transportModeHintLabel->setStyleSheet(error
        ? QStringLiteral("color: #D93025; font-size: 12px; padding: 1px 2px;")
        : QStringLiteral("color: #5F6368; font-size: 12px; padding: 1px 2px;"));
    m_transportModeHintLabel->setText(text);
    m_transportModeHintLabel->setVisible(true);
    QTimer::singleShot(2000, this, [this] {
        if (m_transportModeHintLabel == nullptr) return;
        m_transportModeHintLabel->setStyleSheet(
            QStringLiteral("color: #5F6368; font-size: 12px; padding: 1px 2px;"));
        if (m_walkModeButton != nullptr && m_walkModeButton->isChecked()) {
            m_transportModeHintLabel->setText(QStringLiteral("当前仅展示地铁与公交之间的步行换乘连接。"));
            m_transportModeHintLabel->setVisible(true);
        } else {
            m_transportModeHintLabel->setVisible(false);
        }
    });
}

QWidget *MainWindow::createNavigationPanel(QWidget *parent)
{
    auto *panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("navigationPanel"));
    panel->setFixedWidth(kNavigationPanelWidth);
    panel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    panel->setStyleSheet(R"(
        QWidget#navigationPanel {
            background: #FFFFFF; border-right: 1px solid #E2E5EA;
            font-family: "Microsoft YaHei UI";
        }
        QLabel { color: #202124; }
        QLabel#panelTitleLabel { font-size: 19px; font-weight: 600; }
        QLabel#transportModeHintLabel { color: #5F6368; font-size: 12px; padding: 1px 2px; }
        QLabel#cardCaption { color: #5F6368; font-size: 15px; font-weight: 500; }
        QLabel#emptyIcon {
            background: #E8F0FE; color: #1A73E8; border-radius: 21px;
            font-size: 28px; font-weight: 600;
        }
        QLabel#emptyTitle { font-size: 17px; font-weight: 600; }
        QLabel#emptyDescription { color: #80868B; font-size: 13px; }
        QLabel#routeDetailsTitle { color: #202124; font-size: 20px; font-weight: 600; }
        QFrame#algorithmSeparator { background: #ECEFF3; border: 0; }
        QLabel#algorithmDetailsTitle, QLabel#algorithmCompactText,
        QLabel#visitedCountValueLabel, QLabel#algorithmTimeValueLabel {
            color: #5F6368; font-size: 13px;
        }
        QToolButton#algorithmDetailsButton {
            border: 0; background: transparent; color: #5F6368;
            font-size: 12px; padding: 2px 0;
        }
        QToolButton#algorithmDetailsButton:hover { color: #1A73E8; }
        QWidget#algorithmExpandedWidget { background: transparent; border: 0; }
        QLabel#algorithmExpandedText {
            color: #5F6368; font-size: 12px;
        }
        QFrame#routeInputCard, QFrame#departureCard, QFrame#routePointCard {
            background: #FFFFFF; border: 1px solid #E5E9F0; border-radius: 12px;
        }
        QListWidget#routePointList {
            background: transparent; border: 0; outline: 0; padding: 0;
        }
        QListWidget#routePointList::item,
        QListWidget#routePointList::item:selected,
        QListWidget#routePointList::item:hover {
            background: transparent; border: 0;
        }
        QWidget#routePointRowWidget { background: transparent; }
        QFrame#routePointSeparator {
            background: #E8EAED; border: 0; margin-left: 42px; margin-right: 8px;
        }
        QToolButton#routePointDragHandle {
            border: 0; background: transparent; color: #80868B; font-size: 18px;
        }
        QToolButton#routePointDragHandle:hover { background: #F1F3F4; border-radius: 6px; }
        QLabel#routePointRoleBadge { min-width: 26px; min-height: 26px; }
        QComboBox#routePointStationInput, QComboBox#startComboBox,
        QComboBox#viaComboBox, QComboBox#endComboBox {
            min-height: 36px; background: transparent; border: 0; color: #202124;
            font-size: 15px; padding: 0 3px; border-radius: 8px;
        }
        QComboBox#routePointStationInput:hover, QComboBox#startComboBox:hover,
        QComboBox#viaComboBox:hover, QComboBox#endComboBox:hover { background: #F8F9FA; }
        QComboBox#routePointStationInput:focus, QComboBox#startComboBox:focus,
        QComboBox#viaComboBox:focus, QComboBox#endComboBox:focus { background: #FFFFFF; }
        QComboBox#routePointStationInput[routePointActive="true"],
        QComboBox#startComboBox[routePointActive="true"],
        QComboBox#viaComboBox[routePointActive="true"],
        QComboBox#endComboBox[routePointActive="true"] {
            background: #E8F0FE; border: 1px solid #AECBFA; padding: 0 3px;
        }
        QComboBox#routePointStationInput QLineEdit,
        QComboBox#startComboBox QLineEdit, QComboBox#viaComboBox QLineEdit,
        QComboBox#endComboBox QLineEdit {
            background: transparent; border: 0; padding: 0; selection-background-color: #D2E3FC;
        }
        QComboBox#routePointStationInput QLineEdit:focus,
        QComboBox#startComboBox QLineEdit:focus, QComboBox#viaComboBox QLineEdit:focus,
        QComboBox#endComboBox QLineEdit:focus { background: transparent; border: 0; }
        QToolButton#routePointSearchButton, QToolButton#routePointDeleteButton {
            border: 0; border-radius: 14px; background: transparent; color: #5F6368; font-size: 20px;
        }
        QToolButton#routePointSearchButton:hover, QToolButton#routePointDeleteButton:hover {
            background: #F1F3F4; color: #1A73E8;
        }
        QToolButton#addRoutePointButton, QPushButton#swapRouteEndpointsButton {
            min-width: 36px; max-width: 36px; min-height: 36px; max-height: 36px;
            background: #FFFFFF; border: 1px solid #DADCE0; border-radius: 18px;
            color: #1A73E8; font-size: 20px; font-weight: 600;
        }
        QToolButton#addRoutePointButton:hover, QPushButton#swapRouteEndpointsButton:hover {
            background: #E8F0FE; border-color: #AECBFA;
        }
        QToolButton#addRoutePointButton:disabled, QPushButton#swapRouteEndpointsButton:disabled {
            color: #9AA0A6; background: #F8F9FA; border-color: #E8EAED;
        }
        QFrame#departureCard QLabel#cardCaption { font-size: 16px; }
        QFrame#emptyStateCard {
            background: #FFFFFF; border: 1px solid #EEF1F5; border-radius: 14px;
        }
        QFrame#routeDetailsCard {
            background: #FFFFFF; border: 1px solid #E5E9F0; border-radius: 12px;
        }
        QWidget#algorithmDetailsWidget { background: transparent; border: 0; }
        QScrollArea#routeScrollArea { background: transparent; border: 0; }
        QScrollArea#routeScrollArea > QWidget > QWidget { background: transparent; }
        QFrame#inputSeparator { background: #E8EAED; border: 0; max-height: 1px; }
        QPushButton { color: #3C4043; border: 0; background: transparent; }
        QToolButton#menuButton, QToolButton#clearAllButton {
            min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;
            border: 0; border-radius: 16px; background: transparent; color: #3C4043; font-size: 19px;
        }
        QToolButton#menuButton:hover, QToolButton#clearAllButton:hover { background: #F1F3F4; }
        QFrame#transportModeSwitcher {
            background: #F5F6F8; border: 0; border-radius: 14px;
        }
        QToolButton#transportModeButton {
            min-height: 52px; min-width: 0; border: 0; border-radius: 12px; background: transparent;
            color: #3C4043; font-size: 17px; font-weight: 500; padding: 0 5px;
        }
        QToolButton#transportModeButton:checked { background: #DCE8FD; color: #1A73E8; font-weight: 600; }
        QToolButton#transportModeButton:hover:!checked {
            background: transparent; color: #1A73E8;
        }
        QComboBox {
            min-height: 55px; background: transparent; border: 1px solid transparent; color: #3C4043;
            font-size: 17px; padding: 0 13px; border-radius: 9px;
        }
        QComboBox::drop-down { border: 0; width: 0; }
        QComboBox::down-arrow { image: none; border: 0; }
        QComboBox:hover { background: #F8F9FA; }
        QComboBox:focus { background: #FFFFFF; border-color: #0B7895; }
        QComboBox[popupOpen="true"] {
            background: #FFFFFF; border-color: #0B7895;
            border-bottom-left-radius: 0; border-bottom-right-radius: 0;
        }
        QPushButton#swapButton {
            min-width: 46px; max-width: 46px; min-height: 46px; max-height: 46px;
            border-radius: 23px; background: #F1F3F4; color: #1A73E8;
            font-size: 23px; font-weight: 600;
        }
        QPushButton#swapButton:hover { background: #E8EAED; }
        QDateTimeEdit#departureTimeEdit {
            min-height: 48px; border: 0; background: transparent; color: #202124;
            font-size: 17px; font-weight: 600; padding: 0 4px;
        }
        QPushButton#planRouteButton {
            min-height: 56px; border: 1px solid transparent; border-radius: 13px;
            background: #1A73E8; color: #FFFFFF; font-size: 17px; font-weight: 600;
            padding-top: 0;
        }
        QPushButton#planRouteButton:hover { background: #1765CC; }
        QPushButton#planRouteButton:pressed {
            background: #0B57D0; border: 2px solid #0842A0; padding-top: 2px;
        }
        QPushButton#planRouteButton:disabled { background: #DADCE0; color: #80868B; }
        QPushButton#clearRouteButton {
            min-width: 126px; max-width: 126px; min-height: 56px; max-height: 56px;
            border: 1px solid #E5E9F0; border-radius: 13px; background: #FFFFFF;
            color: #5F6368; font-size: 16px; font-weight: 600; padding-top: 0;
        }
        QPushButton#clearRouteButton:hover { background: #F8F9FA; color: #202124; }
        QPushButton#clearRouteButton:pressed {
            background: #E8EAED; border: 2px solid #BDC1C6;
            color: #202124; padding-top: 2px;
        }
        QTextBrowser#routeGuideBrowser {
            background: transparent; border: 0;
            color: #5F6368; font-size: 16px; padding: 2px;
        }
    )");

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(20, 10, 20, 14);
    layout->setSpacing(10);

    auto *headerWidget = new QWidget(panel);
    headerWidget->setFixedHeight(50);
    auto *header = new QHBoxLayout(headerWidget);
    header->setContentsMargins(0, 0, 0, 0);
    header->setSpacing(10);
    m_menuButton = new QToolButton(panel);
    m_menuButton->setText(QStringLiteral("≡"));
    m_menuButton->setObjectName(QStringLiteral("menuButton"));
    m_menuButton->setToolTip(QStringLiteral("菜单"));
    m_panelTitleLabel = makeLabel(QStringLiteral("公共交通导航"), QStringLiteral("panelTitleLabel"), panel);
    header->addWidget(m_menuButton);
    header->addWidget(m_panelTitleLabel, 1);
    m_clearAllButton = new QToolButton(panel);
    m_clearAllButton->setObjectName(QStringLiteral("clearAllButton"));
    m_clearAllButton->setText(QStringLiteral("×"));
    m_clearAllButton->setToolTip(QStringLiteral("清除起点、终点和路线"));
    header->addWidget(m_clearAllButton);
    layout->addWidget(headerWidget);

    auto *transportSwitcher = new QFrame(panel);
    transportSwitcher->setObjectName(QStringLiteral("transportModeSwitcher"));
    transportSwitcher->setFixedHeight(60);
    auto *transportModes = new QHBoxLayout(transportSwitcher);
    transportModes->setContentsMargins(4, 4, 4, 4);
    // Keep a visible seam between neighbouring transparent mode buttons so
    // the rounded selection indicator never bleeds underneath the next one.
    transportModes->setSpacing(4);
    m_mixedModeButton = new QToolButton(panel);
    m_metroModeButton = new QToolButton(panel);
    m_busModeButton = new QToolButton(panel);
    m_walkModeButton = new QToolButton(panel);
    const auto setupTransportButton = [](QToolButton *button, const QString &text, const QString &grayIcon) {
        button->setText(text);
        button->setObjectName(QStringLiteral("transportModeButton"));
        // All four segments must share the available row width equally.  Using
        // Ignored keeps all four transport choices at equal width.
        // segment outside the rounded switcher and clipping its right edge.
        button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        button->setMinimumWidth(0);
        button->setCheckable(true);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setLayoutDirection(Qt::RightToLeft);
        button->setIcon(QIcon(grayIcon));
        button->setIconSize(QSize(20, 20));
    };
    setupTransportButton(m_mixedModeButton, QStringLiteral("综合换乘"), QStringLiteral(":/assets/icons/transfer_gray.svg"));
    setupTransportButton(m_metroModeButton, QStringLiteral("地铁"), QStringLiteral(":/assets/icons/metro_gray.svg"));
    setupTransportButton(m_busModeButton, QStringLiteral("公交"), QStringLiteral(":/assets/icons/bus_gray.svg"));
    setupTransportButton(m_walkModeButton, QStringLiteral("步行"), QStringLiteral(":/assets/icons/walk_gray.svg"));
    auto *transportGroup = new QButtonGroup(panel);
    transportGroup->setExclusive(true);
    for (QToolButton *button : {m_mixedModeButton, m_metroModeButton, m_busModeButton, m_walkModeButton}) {
        transportGroup->addButton(button);
        transportModes->addWidget(button, 1);
    }
    m_mixedModeButton->setChecked(true);
    m_walkModeButton->setToolTip(QStringLiteral("仅查看地铁与公交之间的换乘步行连接"));
    const auto refreshTransportIcons = [this] {
        m_mixedModeButton->setIcon(QIcon(m_mixedModeButton->isChecked()
            ? QStringLiteral(":/assets/icons/transfer_blue.svg") : QStringLiteral(":/assets/icons/transfer_gray.svg")));
        m_metroModeButton->setIcon(QIcon(m_metroModeButton->isChecked()
            ? QStringLiteral(":/assets/icons/metro_blue.svg") : QStringLiteral(":/assets/icons/metro_gray.svg")));
        m_busModeButton->setIcon(QIcon(m_busModeButton->isChecked()
            ? QStringLiteral(":/assets/icons/bus_blue.svg") : QStringLiteral(":/assets/icons/bus_gray.svg")));
        m_walkModeButton->setIcon(QIcon(m_walkModeButton->isChecked()
            ? QStringLiteral(":/assets/icons/walk_blue.svg") : QStringLiteral(":/assets/icons/walk_gray.svg")));
    };
    for (QToolButton *button : {m_mixedModeButton, m_metroModeButton, m_busModeButton, m_walkModeButton}) {
        connect(button, &QToolButton::toggled, panel, [refreshTransportIcons](bool) { refreshTransportIcons(); });
    }
    refreshTransportIcons();
    layout->addWidget(transportSwitcher);
    m_transportModeHintLabel = makeLabel(QString(), QStringLiteral("transportModeHintLabel"), panel);
    m_transportModeHintLabel->setWordWrap(true);
    m_transportModeHintLabel->setVisible(false);
    layout->addWidget(m_transportModeHintLabel);
    m_routePointArea = new QWidget(panel);
    m_routePointArea->setObjectName(QStringLiteral("routePointArea"));
    auto *routePointAreaLayout = new QHBoxLayout(m_routePointArea);
    routePointAreaLayout->setContentsMargins(0, 0, 0, 0);
    routePointAreaLayout->setSpacing(8);

    m_routePointCard = makeCard(QStringLiteral("routePointCard"), m_routePointArea);
    auto *routePointCardLayout = new QVBoxLayout(m_routePointCard);
    routePointCardLayout->setContentsMargins(0, 0, 0, 0);
    routePointCardLayout->setSpacing(0);
    m_routePointList = new RoutePointListWidget(m_routePointCard);
    m_routePointList->setObjectName(QStringLiteral("routePointList"));
    routePointCardLayout->addWidget(m_routePointList);
    routePointAreaLayout->addWidget(m_routePointCard, 1);

    // Adding a via point and swapping the two endpoints are sibling actions:
    // they deliberately share one horizontal row beside the ordered list.
    auto *routePointActions = new QWidget(m_routePointArea);
    auto *routePointActionsLayout = new QHBoxLayout(routePointActions);
    routePointActionsLayout->setContentsMargins(0, 0, 0, 0);
    routePointActionsLayout->setSpacing(6);
    m_addRoutePointButton = new QToolButton(routePointActions);
    m_addRoutePointButton->setObjectName(QStringLiteral("addRoutePointButton"));
    m_addRoutePointButton->setText(QStringLiteral("+"));
    m_addRoutePointButton->setToolTip(QStringLiteral("添加途经点（最多4个）"));
    m_swapRouteEndpointsButton = new QPushButton(QStringLiteral("⇅"), routePointActions);
    m_swapRouteEndpointsButton->setObjectName(QStringLiteral("swapRouteEndpointsButton"));
    m_swapRouteEndpointsButton->setToolTip(QStringLiteral("交换首尾地点"));
    routePointActionsLayout->addWidget(m_addRoutePointButton);
    routePointActionsLayout->addWidget(m_swapRouteEndpointsButton);
    routePointAreaLayout->addWidget(routePointActions, 0, Qt::AlignVCenter);
    layout->addWidget(m_routePointArea);

    auto *departureCard = makeCard(QStringLiteral("departureCard"), panel);
    departureCard->setFixedHeight(60);
    auto *departureLayout = new QHBoxLayout(departureCard);
    departureLayout->setContentsMargins(18, 6, 18, 6);
    m_departureLabel = makeLabel(QStringLiteral("出发时间"), QStringLiteral("cardCaption"), departureCard);
    m_departureTimeEdit = new QDateTimeEdit(QDateTime::currentDateTime(), departureCard);
    m_departureTimeEdit->setObjectName(QStringLiteral("departureTimeEdit"));
    m_departureTimeEdit->setDisplayFormat(QStringLiteral("HH:mm"));
    m_departureTimeEdit->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_departureTimeEdit->setFixedWidth(94);
    departureLayout->addWidget(m_departureLabel);
    departureLayout->addStretch(1);
    departureLayout->addWidget(m_departureTimeEdit);
    layout->addWidget(departureCard);

    m_planRouteButton = new QPushButton(QStringLiteral("开始规划"), panel);
    m_planRouteButton->setObjectName(QStringLiteral("planRouteButton"));
    m_clearRouteButton = new QPushButton(QStringLiteral("清除路线"), panel);
    m_clearRouteButton->setObjectName(QStringLiteral("clearRouteButton"));
    m_clearRouteButton->setToolTip(QStringLiteral("清除起点、终点和规划结果"));
    auto *routeActionRow = new QHBoxLayout;
    routeActionRow->setContentsMargins(0, 0, 0, 0);
    routeActionRow->setSpacing(10);
    routeActionRow->addWidget(m_planRouteButton, 1);
    routeActionRow->addWidget(m_clearRouteButton);
    layout->addLayout(routeActionRow);

    m_resultStack = new QStackedWidget(panel);
    m_resultStack->setObjectName(QStringLiteral("resultStack"));
    m_resultStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_emptyResultPage = createEmptyResultPage(m_resultStack);
    m_routeResultPage = createRouteResultPage(m_resultStack);
    m_resultStack->addWidget(m_emptyResultPage);
    m_resultStack->addWidget(m_routeResultPage);
    m_resultStack->setCurrentWidget(m_emptyResultPage);
    layout->addWidget(m_resultStack, 1);

    connect(m_clearRouteButton, &QPushButton::clicked, this, [this] {
        clearAllSelections();
    });
    connect(m_clearAllButton, &QToolButton::clicked, this, [this] {
        clearAllSelections();
    });
    connect(m_addRoutePointButton, &QToolButton::clicked, this, &MainWindow::addRoutePoint);
    connect(m_swapRouteEndpointsButton, &QPushButton::clicked,
            this, &MainWindow::swapRouteEndpoints);
    connect(m_routePointList, &RoutePointListWidget::routePointOrderChanged,
            this, &MainWindow::handleRoutePointOrderChanged);
    connect(m_planRouteButton, &QPushButton::clicked, this, [this] {
        requestRoutePlan();
    });
    connect(m_departureTimeEdit, &QDateTimeEdit::timeChanged,
            this, [this](const QTime &) { invalidateCurrentRouteResult(); });
    setTabOrder(m_departureTimeEdit, m_planRouteButton);
    setTabOrder(m_planRouteButton, m_clearRouteButton);
    return panel;
}

QWidget *MainWindow::createEmptyResultPage(QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("emptyResultPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 10, 0, 0);
    auto *card = makeCard(QStringLiteral("emptyStateCard"), page);
    card->setFixedHeight(160);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 16, 24, 16);
    cardLayout->setSpacing(6);
    auto *icon = makeLabel(QStringLiteral("◎"), QStringLiteral("emptyIcon"), card);
    icon->setFixedSize(42, 42);
    icon->setAlignment(Qt::AlignCenter);
    m_emptyTitleLabel = makeLabel(QStringLiteral("还没有规划路线"), QStringLiteral("emptyTitle"), card);
    m_emptyTitleLabel->setAlignment(Qt::AlignCenter);
    m_emptyDescriptionLabel = makeLabel(
        QStringLiteral("请先选择起点和终点\n也可以直接在地图上点击站点进行选择"),
        QStringLiteral("emptyDescription"), card);
    m_emptyDescriptionLabel->setAlignment(Qt::AlignCenter);
    m_emptyDescriptionLabel->setWordWrap(true);
    cardLayout->addWidget(icon, 0, Qt::AlignHCenter);
    cardLayout->addWidget(m_emptyTitleLabel);
    cardLayout->addWidget(m_emptyDescriptionLabel);
    layout->addWidget(card);
    layout->addStretch(1);
    return page;
}

void MainWindow::updateEmptyResultState()
{
    if (m_emptyTitleLabel == nullptr || m_emptyDescriptionLabel == nullptr) {
        return;
    }

    const bool hasStart = isValidStationId(m_startStationId);
    const bool hasEnd = isValidStationId(m_endStationId);
    if (hasStart && !hasEnd) {
        m_emptyTitleLabel->setText(QStringLiteral("已选择起点"));
        m_emptyDescriptionLabel->setText(QStringLiteral("请选择终点，或在地图上点击终点站"));
    } else if (!hasStart && hasEnd) {
        m_emptyTitleLabel->setText(QStringLiteral("已选择终点"));
        m_emptyDescriptionLabel->setText(QStringLiteral("请选择起点，或在地图上点击起点站"));
    } else if (hasStart && hasEnd) {
        m_emptyTitleLabel->setText(QStringLiteral("起点和终点已选择"));
        m_emptyDescriptionLabel->setText(QStringLiteral("点击开始规划以计算推荐路线"));
    } else {
        m_emptyTitleLabel->setText(QStringLiteral("还没有规划路线"));
        m_emptyDescriptionLabel->setText(
            QStringLiteral("请先选择起点和终点\n也可以直接在地图上点击站点进行选择"));
    }
}

#if 0
QWidget *MainWindow::createRouteResultPage(QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("routeResultPage"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 4, 20, 0);
    layout->setSpacing(10);

    auto *summary = makeCard(QStringLiteral("routeSummaryCard"), page);
    auto *summaryLayout = new QVBoxLayout(summary);
    summaryLayout->setContentsMargins(18, 18, 18, 18);
    summaryLayout->setSpacing(0);

    auto *titleRow = new QHBoxLayout;
    titleRow->setContentsMargins(0, 0, 0, 0);
    titleRow->setSpacing(8);
    m_routeTitleLabel = makeLabel(QStringLiteral("推荐路线"), QStringLiteral("routeTitleLabel"), summary);
    m_routeOptimizeBadge = makeLabel(QStringLiteral("时间最快"), QStringLiteral("routeOptimizeBadge"), summary);
    m_routeOptimizeBadge->setAlignment(Qt::AlignCenter);
    titleRow->addWidget(m_routeTitleLabel);
    titleRow->addStretch(1);
    titleRow->addWidget(m_routeOptimizeBadge);
    summaryLayout->addLayout(titleRow);

    m_routeModeLabel = makeLabel(QStringLiteral("—"), QStringLiteral("routeModeLabel"), summary);
    summaryLayout->addSpacing(4);
    summaryLayout->addWidget(m_routeModeLabel);

    m_totalTimeValueLabel = makeLabel(QStringLiteral("—"), QStringLiteral("totalTimeValueLabel"), summary);
    summaryLayout->addSpacing(14);
    summaryLayout->addWidget(m_totalTimeValueLabel);

    auto *timeRange = new QHBoxLayout;
    timeRange->setContentsMargins(0, 0, 0, 0);
    timeRange->setSpacing(7);
    m_departureValueLabel = makeLabel(QStringLiteral("— 出发"), QStringLiteral("departureValueLabel"), summary);
    m_arrivalValueLabel = makeLabel(QStringLiteral("— 到达"), QStringLiteral("arrivalValueLabel"), summary);
    auto *timeDot = makeLabel(QStringLiteral("·"), QStringLiteral("timeRangeLabel"), summary);
    timeRange->addWidget(m_departureValueLabel);
    timeRange->addWidget(timeDot);
    timeRange->addWidget(m_arrivalValueLabel);
    timeRange->addStretch(1);
    summaryLayout->addSpacing(6);
    summaryLayout->addLayout(timeRange);

    auto *stats = new QFrame(summary);
    stats->setObjectName(QStringLiteral("routeStatsWidget"));
    stats->setFixedHeight(76);
    auto *statsLayout = new QHBoxLayout(stats);
    statsLayout->setContentsMargins(0, 0, 0, 0);
    statsLayout->setSpacing(0);
    const auto makeStat = [stats](const QString &caption,
                                  const QString &valueObjectName,
                                  QLabel **valueLabel) {
        auto *item = new QWidget(stats);
        item->setObjectName(QStringLiteral("routeStatItem"));
        auto *itemLayout = new QVBoxLayout(item);
        itemLayout->setContentsMargins(6, 8, 6, 8);
        itemLayout->setSpacing(2);
        *valueLabel = makeLabel(QStringLiteral("—"), valueObjectName, item);
        (*valueLabel)->setAlignment(Qt::AlignCenter);
        auto *captionLabel = makeLabel(caption, QStringLiteral("routeStatCaption"), item);
        captionLabel->setAlignment(Qt::AlignCenter);
        itemLayout->addWidget(*valueLabel);
        itemLayout->addWidget(captionLabel);
        return item;
    };
    const auto makeVerticalSeparator = [stats] {
        auto *separator = new QFrame(stats);
        separator->setObjectName(QStringLiteral("routeStatSeparator"));
        separator->setFixedWidth(1);
        separator->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        return separator;
    };
    statsLayout->addWidget(makeStat(QStringLiteral("费用"),
                                    QStringLiteral("totalCostValueLabel"),
                                    &m_totalCostValueLabel), 1);
    statsLayout->addWidget(makeVerticalSeparator());
    statsLayout->addWidget(makeStat(QStringLiteral("换乘"),
                                    QStringLiteral("transferCountValueLabel"),
                                    &m_transferCountValueLabel), 1);
    statsLayout->addWidget(makeVerticalSeparator());
    statsLayout->addWidget(makeStat(QStringLiteral("经过站点"),
                                    QStringLiteral("stationCountValueLabel"),
                                    &m_stationCountValueLabel), 1);
    summaryLayout->addSpacing(16);
    summaryLayout->addWidget(stats);

    auto *transportSummary = new QWidget(summary);
    transportSummary->setObjectName(QStringLiteral("transportSummaryWidget"));
    auto *transportLayout = new QHBoxLayout(transportSummary);
    transportLayout->setContentsMargins(0, 0, 0, 0);
    transportLayout->setSpacing(14);
    const auto makeTransportItem = [transportSummary](const QString &iconPath,
                                                       const QString &text) {
        auto *item = new QWidget(transportSummary);
        item->setObjectName(QStringLiteral("transportSummaryItem"));
        auto *itemLayout = new QHBoxLayout(item);
        itemLayout->setContentsMargins(0, 0, 0, 0);
        itemLayout->setSpacing(5);
        auto *icon = new QLabel(item);
        icon->setFixedSize(16, 16);
        icon->setPixmap(QIcon(iconPath).pixmap(QSize(16, 16)));
        auto *label = makeLabel(text, QStringLiteral("transportSummaryText"), item);
        itemLayout->addWidget(icon);
        itemLayout->addWidget(label);
        return item;
    };
    m_metroSummaryItem = makeTransportItem(
        QStringLiteral(":/assets/icons/metro_gray.svg"), QStringLiteral("地铁"));
    m_walkSummaryItem = makeTransportItem(
        QStringLiteral(":/assets/icons/walk_gray.svg"), QStringLiteral("步行换乘"));
    m_busSummaryItem = makeTransportItem(
        QStringLiteral(":/assets/icons/bus_gray.svg"), QStringLiteral("公交"));
    m_metroSummaryItem->setObjectName(QStringLiteral("metroSummaryItem"));
    m_walkSummaryItem->setObjectName(QStringLiteral("walkSummaryItem"));
    m_busSummaryItem->setObjectName(QStringLiteral("busSummaryItem"));
    transportLayout->addWidget(m_metroSummaryItem);
    transportLayout->addWidget(m_walkSummaryItem);
    transportLayout->addWidget(m_busSummaryItem);
    transportLayout->addStretch(1);
    summaryLayout->addSpacing(12);
    summaryLayout->addWidget(transportSummary);

    auto *algorithmSeparator = new QFrame(summary);
    algorithmSeparator->setObjectName(QStringLiteral("algorithmSeparator"));
    algorithmSeparator->setFixedHeight(1);
    summaryLayout->addSpacing(14);
    summaryLayout->addWidget(algorithmSeparator);
    summaryLayout->addSpacing(10);

    auto *algorithmHeader = new QHBoxLayout;
    algorithmHeader->setContentsMargins(0, 0, 0, 0);
    algorithmHeader->setSpacing(8);
    auto *algorithmTitle = makeLabel(
        QStringLiteral("算法详情"), QStringLiteral("algorithmDetailsTitle"), summary);
    m_algorithmDetailsButton = new QToolButton(summary);
    m_algorithmDetailsButton->setObjectName(QStringLiteral("algorithmDetailsButton"));
    m_algorithmDetailsButton->setText(QStringLiteral("展开 ›"));
    algorithmHeader->addWidget(algorithmTitle);
    algorithmHeader->addStretch(1);
    algorithmHeader->addWidget(m_algorithmDetailsButton);
    summaryLayout->addLayout(algorithmHeader);

    auto *algorithmCompact = new QHBoxLayout;
    algorithmCompact->setContentsMargins(0, 0, 0, 0);
    algorithmCompact->setSpacing(7);
    m_visitedCountValueLabel = makeLabel(
        QStringLiteral("访问节点 —"), QStringLiteral("visitedCountValueLabel"), summary);
    m_algorithmTimeValueLabel = makeLabel(
        QStringLiteral("算法耗时 —"), QStringLiteral("algorithmTimeValueLabel"), summary);
    algorithmCompact->addWidget(m_visitedCountValueLabel);
    algorithmCompact->addWidget(makeLabel(
        QStringLiteral("·"), QStringLiteral("algorithmCompactText"), summary));
    algorithmCompact->addWidget(m_algorithmTimeValueLabel);
    algorithmCompact->addStretch(1);
    summaryLayout->addSpacing(4);
    summaryLayout->addLayout(algorithmCompact);

    m_algorithmExpandedWidget = new QWidget(summary);
    m_algorithmExpandedWidget->setObjectName(QStringLiteral("algorithmExpandedWidget"));
    auto *expandedLayout = new QVBoxLayout(m_algorithmExpandedWidget);
    expandedLayout->setContentsMargins(0, 8, 0, 0);
    expandedLayout->setSpacing(0);
    m_algorithmExpandedValueLabel = makeLabel(
        QStringLiteral("—"), QStringLiteral("algorithmExpandedText"), m_algorithmExpandedWidget);
    expandedLayout->addWidget(m_algorithmExpandedValueLabel);
    m_algorithmExpandedWidget->setVisible(false);
    summaryLayout->addWidget(m_algorithmExpandedWidget);
    connect(m_algorithmDetailsButton, &QToolButton::clicked, this, [this] {
        const bool expanded = !m_algorithmExpandedWidget->isVisible();
        m_algorithmExpandedWidget->setVisible(expanded);
        m_algorithmDetailsButton->setText(expanded
            ? QStringLiteral("收起 ⌃") : QStringLiteral("展开 ›"));
    });

    m_routeGuideBrowser = new QTextBrowser(page);
    m_routeGuideBrowser->setObjectName(QStringLiteral("routeGuideBrowser"));
    m_routeGuideBrowser->setPlainText(QStringLiteral("详细乘车指南将在下一步生成。"));
    layout->addWidget(summary);
    layout->addWidget(m_routeGuideBrowser, 1);
    return page;
}

#endif

QWidget *MainWindow::createRouteResultPage(QWidget *parent)
{
    auto *page = new QWidget(parent);
    page->setObjectName(QStringLiteral("routeResultPage"));
    page->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(0, 4, 0, 0);
    pageLayout->setSpacing(10);

    m_routeScrollArea = new QScrollArea(page);
    m_routeScrollArea->setObjectName(QStringLiteral("routeScrollArea"));
    m_routeScrollArea->setWidgetResizable(true);
    m_routeScrollArea->setFrameShape(QFrame::NoFrame);
    m_routeScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_routeScrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_routeListContainer = new QWidget(m_routeScrollArea);
    m_routeListContainer->setObjectName(QStringLiteral("routeListContainer"));
    m_routeListContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_routeListLayout = new QVBoxLayout(m_routeListContainer);
    m_routeListLayout->setContentsMargins(0, 0, 6, 0);
    m_routeListLayout->setSpacing(12);
    m_routeScrollArea->setWidget(m_routeListContainer);
    pageLayout->addWidget(m_routeScrollArea, 1);

    m_routeDetailsCard = makeCard(QStringLiteral("routeDetailsCard"), m_routeListContainer);
    m_routeDetailsCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_routeDetailsCard->setVisible(false);
    auto *detailsLayout = new QVBoxLayout(m_routeDetailsCard);
    detailsLayout->setContentsMargins(14, 14, 14, 14);
    detailsLayout->setSpacing(10);
    m_routeDetailsTitle = makeLabel(QStringLiteral("详细乘车指南"),
                                    QStringLiteral("routeDetailsTitle"), m_routeDetailsCard);
    m_routeDetailsTitle->setWordWrap(true);
    detailsLayout->addWidget(m_routeDetailsTitle);
    m_routeGuideBrowser = new QTextBrowser(m_routeDetailsCard);
    m_routeGuideBrowser->setObjectName(QStringLiteral("routeGuideBrowser"));
    m_routeGuideBrowser->setFrameShape(QFrame::NoFrame);
    m_routeGuideBrowser->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    detailsLayout->addWidget(m_routeGuideBrowser, 1);

    m_algorithmDetailsWidget = new QWidget(m_routeDetailsCard);
    m_algorithmDetailsWidget->setObjectName(QStringLiteral("algorithmDetailsWidget"));
    auto *algorithmLayout = new QVBoxLayout(m_algorithmDetailsWidget);
    algorithmLayout->setContentsMargins(0, 0, 0, 0);
    algorithmLayout->setSpacing(7);
    auto *separator = new QFrame(m_algorithmDetailsWidget);
    separator->setObjectName(QStringLiteral("algorithmSeparator"));
    separator->setFixedHeight(1);
    algorithmLayout->addWidget(separator);
    auto *algorithmHeader = new QHBoxLayout;
    auto *algorithmTitle = makeLabel(QStringLiteral("算法详情"),
                                     QStringLiteral("algorithmDetailsTitle"), m_algorithmDetailsWidget);
    m_algorithmDetailsButton = new QToolButton(m_algorithmDetailsWidget);
    m_algorithmDetailsButton->setObjectName(QStringLiteral("algorithmDetailsButton"));
    m_algorithmDetailsButton->setText(QStringLiteral("展开 ›"));
    algorithmHeader->addWidget(algorithmTitle);
    algorithmHeader->addStretch(1);
    algorithmHeader->addWidget(m_algorithmDetailsButton);
    algorithmLayout->addLayout(algorithmHeader);

    auto *algorithmCompact = new QHBoxLayout;
    m_visitedCountValueLabel = makeLabel(QStringLiteral("访问节点 —"),
        QStringLiteral("visitedCountValueLabel"), m_algorithmDetailsWidget);
    m_algorithmTimeValueLabel = makeLabel(QStringLiteral("算法耗时 —"),
        QStringLiteral("algorithmTimeValueLabel"), m_algorithmDetailsWidget);
    algorithmCompact->addWidget(m_visitedCountValueLabel);
    algorithmCompact->addWidget(makeLabel(QStringLiteral("·"),
        QStringLiteral("algorithmCompactText"), m_algorithmDetailsWidget));
    algorithmCompact->addWidget(m_algorithmTimeValueLabel);
    algorithmCompact->addStretch(1);
    algorithmLayout->addLayout(algorithmCompact);
    m_algorithmExpandedWidget = new QWidget(m_algorithmDetailsWidget);
    m_algorithmExpandedWidget->setObjectName(QStringLiteral("algorithmExpandedWidget"));
    auto *expandedLayout = new QVBoxLayout(m_algorithmExpandedWidget);
    expandedLayout->setContentsMargins(0, 3, 0, 0);
    m_algorithmExpandedValueLabel = makeLabel(QStringLiteral("—"),
        QStringLiteral("algorithmExpandedText"), m_algorithmExpandedWidget);
    expandedLayout->addWidget(m_algorithmExpandedValueLabel);
    m_algorithmExpandedWidget->setVisible(false);
    algorithmLayout->addWidget(m_algorithmExpandedWidget);
    connect(m_algorithmDetailsButton, &QToolButton::clicked, this, [this] {
        const bool expanded = !m_algorithmExpandedWidget->isVisible();
        m_algorithmExpandedWidget->setVisible(expanded);
        m_algorithmDetailsButton->setText(expanded ? QStringLiteral("收起 ⌃")
                                                   : QStringLiteral("展开 ›"));
    });
#ifdef QT_DEBUG
    m_algorithmDetailsWidget->setVisible(true);
#else
    m_algorithmDetailsWidget->setVisible(false);
#endif
    detailsLayout->addWidget(m_algorithmDetailsWidget);
    m_routeListLayout->addWidget(m_routeDetailsCard, 1);
    return page;
}

QWidget *MainWindow::createMapContainer(QWidget *parent)
{
    auto *container = new QWidget(parent);
    container->setObjectName(QStringLiteral("mapContainer"));
    container->setMinimumWidth(kMapMinimumWidth);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *layout = new QGridLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_mapView = new MapView(container);
    m_mapView->setMinimumWidth(kMapMinimumWidth);
    m_mapView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    layout->addWidget(m_mapView, 0, 0);

    m_legendPanel = new QFrame(container);
    m_legendPanel->setObjectName(QStringLiteral("mapLegendPanel"));
    m_legendPanel->setFixedWidth(172);
    m_legendPanel->setStyleSheet(R"(
        QFrame#mapLegendPanel {
            background: rgba(255, 255, 255, 240);
            border: 1px solid #DADCE0; border-radius: 10px;
            margin: 16px 16px 0 0;
            font-family: "Microsoft YaHei UI";
        }
        QLabel#legendTitle { color: #3C4043; font-size: 13px; font-weight: 600; }
        QLabel#legendText { color: #3C4043; font-size: 12px; }
        QToolButton#legendToggleButton {
            border: 0; border-radius: 12px; color: #5F6368;
            min-width: 24px; max-width: 24px; min-height: 24px; max-height: 24px;
            font-size: 16px;
        }
        QToolButton#legendToggleButton:hover { background: #F1F3F4; }
        QFrame#legendMetroSample { background: #1976D2; border-radius: 3px; min-height: 6px; max-height: 6px; }
        QFrame#legendBusSample { background: #2E7D32; border-radius: 2px; min-height: 4px; max-height: 4px; }
        QFrame#legendTransferSample { border-top: 2px dashed #F9AB00; max-height: 2px; }
    )");
    auto *legendLayout = new QVBoxLayout(m_legendPanel);
    legendLayout->setContentsMargins(11, 8, 11, 9);
    legendLayout->setSpacing(6);
    auto *legendHeader = new QHBoxLayout;
    legendHeader->setContentsMargins(0, 0, 0, 0);
    auto *legendTitle = makeLabel(QStringLiteral("交通图例"), QStringLiteral("legendTitle"), m_legendPanel);
    m_legendToggleButton = new QToolButton(m_legendPanel);
    m_legendToggleButton->setObjectName(QStringLiteral("legendToggleButton"));
    m_legendToggleButton->setText(QStringLiteral("⌃"));
    m_legendToggleButton->setToolTip(QStringLiteral("收起图例"));
    legendHeader->addWidget(legendTitle);
    legendHeader->addStretch(1);
    legendHeader->addWidget(m_legendToggleButton);
    legendLayout->addLayout(legendHeader);

    m_legendContent = new QWidget(m_legendPanel);
    auto *legendRows = new QVBoxLayout(m_legendContent);
    legendRows->setContentsMargins(0, 0, 0, 0);
    legendRows->setSpacing(5);
    const auto addLegendRow = [legendRows, this](const QColor &color, const qreal width,
                                                  const bool dashed, const QString &text) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(8);
        auto *sample = new QFrame(m_legendContent);
        sample->setFixedWidth(28);
        sample->setFixedHeight(8);
        sample->setStyleSheet(QStringLiteral(
            "background: transparent; border: 0; border-top: %1px %2 %3;")
            .arg(width, 0, 'f', 1)
            .arg(dashed ? QStringLiteral("dashed") : QStringLiteral("solid"))
            .arg(color.name()));
        auto *caption = makeLabel(text, QStringLiteral("legendText"), m_legendContent);
        row->addWidget(sample, 0, Qt::AlignVCenter);
        row->addWidget(caption, 1);
        legendRows->addLayout(row);
    };
    addLegendRow(QColor(QStringLiteral("#1976D2")), 6.0, false, QStringLiteral("地铁 1 号线"));
    addLegendRow(QColor(QStringLiteral("#E53935")), 6.0, false, QStringLiteral("地铁 2 号线"));
    addLegendRow(QColor(QStringLiteral("#2E7D32")), 3.5, false, QStringLiteral("公交 1 路"));
    addLegendRow(QColor(QStringLiteral("#F57C00")), 3.5, false, QStringLiteral("公交 2 路"));
    addLegendRow(QColor(QStringLiteral("#7B1FA2")), 3.5, false, QStringLiteral("公交 3 路"));
    addLegendRow(QColor(QStringLiteral("#F9AB00")), 2.0, true, QStringLiteral("步行换乘"));
    legendLayout->addWidget(m_legendContent);
    connect(m_legendToggleButton, &QToolButton::clicked, this, [this] {
        const bool expanding = !m_legendContent->isVisible();
        m_legendContent->setVisible(expanding);
        m_legendToggleButton->setText(expanding ? QStringLiteral("⌃") : QStringLiteral("⌄"));
        m_legendToggleButton->setToolTip(expanding ? QStringLiteral("收起图例") : QStringLiteral("展开图例"));
    });
    layout->addWidget(m_legendPanel, 0, 0, Qt::AlignTop | Qt::AlignRight);

    auto *controlGroup = new QFrame(container);
    controlGroup->setObjectName(QStringLiteral("mapControlGroup"));
    controlGroup->setStyleSheet(R"(
        QFrame#mapControlGroup { background: transparent; }
        QPushButton#mapControlButton {
            min-width: 44px; max-width: 44px; min-height: 44px; max-height: 44px;
            background: #FFFFFF; border: 1px solid #DADCE0; border-radius: 6px;
            color: #3C4043; font-size: 22px; font-family: "Microsoft YaHei UI";
        }
        QPushButton#mapControlButton:hover { background: #F1F3F4; }
    )");
    auto *controls = new QVBoxLayout(controlGroup);
    controls->setContentsMargins(0, 0, 16, 16);
    controls->setSpacing(6);
    m_zoomInButton = new QPushButton(QStringLiteral("＋"), controlGroup);
    m_zoomOutButton = new QPushButton(QStringLiteral("－"), controlGroup);
    m_resetMapButton = new QPushButton(QStringLiteral("↻"), controlGroup);
    for (QPushButton *button : {m_zoomInButton, m_zoomOutButton, m_resetMapButton}) {
        button->setObjectName(QStringLiteral("mapControlButton"));
    }
    m_zoomInButton->setToolTip(QStringLiteral("放大"));
    m_zoomOutButton->setToolTip(QStringLiteral("缩小"));
    m_resetMapButton->setToolTip(QStringLiteral("复位地图"));
    controls->addWidget(m_zoomInButton, 0, Qt::AlignRight);
    controls->addWidget(m_zoomOutButton, 0, Qt::AlignRight);
    controls->addWidget(m_resetMapButton, 0, Qt::AlignRight);
    layout->addWidget(controlGroup, 0, 0, Qt::AlignRight | Qt::AlignBottom);

    // OSM 署名已烘焙在离线底图右下角，此处不重复叠加第二份文字。
    m_mapAttributionLabel = nullptr;
    connect(m_zoomInButton, &QPushButton::clicked, m_mapView, &MapView::zoomIn);
    connect(m_zoomOutButton, &QPushButton::clicked, m_mapView, &MapView::zoomOut);
    connect(m_resetMapButton, &QPushButton::clicked, m_mapView, &MapView::resetMapView);
    return container;
}
