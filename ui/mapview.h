#pragma once

#include <QGraphicsView>
#include <QPoint>
#include <QRectF>
#include <QVector>

class CalibrationPointItem;
class StationItem;
class QGraphicsItemGroup;
class QGraphicsLineItem;
class QGraphicsPathItem;
class QGraphicsPixmapItem;
class QGraphicsScene;
class QMouseEvent;
class QResizeEvent;
class QWheelEvent;

class MapView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit MapView(QWidget *parent = nullptr);

    bool loadBaseMap();
    void fitMapToViewCover();
    void resetMapView();
    void zoomIn();
    void zoomOut();
    QRectF logicalMapRect() const;
    bool developmentMode() const;
    void setDevelopmentMode(bool enabled);

signals:
    void developmentModeChanged(bool enabled);
    void viewScaleChanged(qreal relativeScale);
    void stationClicked(int stationId);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    int stationIdAt(const QPoint &viewportPosition) const;

private:
    void applyZoomFactor(qreal factor, const QPoint &viewportAnchor);
    void createDebugGrid();
    void createCalibrationPoints();
    void createCalibrationPreview();
    void createCityLabels();
    void updateCalibrationPreview();
    void exportCalibrationCoordinates();
    void updateDevelopmentLayerVisibility();
    void showCoordinateFeedback(const QPointF &scenePosition, const QPoint &viewportPosition);
    CalibrationPointItem *calibrationPointAt(const QPoint &viewportPosition) const;

    static constexpr qreal LOGICAL_MAP_WIDTH = 1600.0;
    static constexpr qreal LOGICAL_MAP_HEIGHT = 1000.0;

    QGraphicsScene *m_scene;
    QGraphicsPixmapItem *m_baseMapItem;
    QGraphicsItemGroup *m_debugGridGroup = nullptr;
    QGraphicsItemGroup *m_cityLabelGroup = nullptr;
    QGraphicsItemGroup *m_previewLineGroup = nullptr;
    QGraphicsItemGroup *m_transferPreviewGroup = nullptr;
    QVector<CalibrationPointItem *> m_calibrationPoints;
    QVector<QGraphicsPathItem *> m_previewLineItems;
    QVector<QGraphicsLineItem *> m_transferPreviewItems;
    QRectF m_logicalMapRect;
    qreal m_fitScale = 1.0;
    qreal m_currentScale = 1.0;
    qreal m_maxScale = 3.0;
    bool m_panning = false;
    bool m_hasUserInteracted = false;
    bool m_developmentMode = false;
    bool m_interactingWithCalibrationPoint = false;
    bool m_interactingWithStationItem = false;
    int m_pressedStationId = -1;
    QPoint m_stationPressPosition;
    bool m_panMoved = false;
    QPoint m_pressPosition;
    QPoint m_lastPanPosition;
};
