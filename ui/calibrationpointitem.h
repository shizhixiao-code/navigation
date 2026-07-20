#pragma once

#include <QColor>
#include <QGraphicsObject>
#include <QPointF>
#include <QString>

class QGraphicsSceneMouseEvent;
class QPainter;
class QStyleOptionGraphicsItem;
class QWidget;

enum class CalibrationStationType
{
    Metro,
    Bus
};

enum class CalibrationLabelPlacement
{
    Right,
    Left,
    AboveRight,
    AboveLeft,
    BelowRight,
    BelowLeft
};

class CalibrationPointItem final : public QGraphicsObject
{
    Q_OBJECT

public:
    CalibrationPointItem(
        int stationId,
        const QString &displayCode,
        const QString &lineId,
        CalibrationStationType stationType,
        const QColor &lineColor,
        CalibrationLabelPlacement labelPlacement = CalibrationLabelPlacement::Right,
        QGraphicsItem *parent = nullptr);

    QRectF boundingRect() const override;
    void paint(
        QPainter *painter,
        const QStyleOptionGraphicsItem *option,
        QWidget *widget = nullptr) override;

    int stationId() const;
    QString displayCode() const;
    QString lineId() const;
    CalibrationStationType stationType() const;
    QColor lineColor() const;
    CalibrationLabelPlacement labelPlacement() const;
    QPointF sceneCoordinate() const;

signals:
    void calibrationPositionChanged(int stationId, const QPointF &scenePosition);
    void positionCalibrationFinished(
        int stationId,
        const QString &displayCode,
        const QPointF &scenePosition);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;

private:
    int m_stationId;
    QString m_displayCode;
    QString m_lineId;
    CalibrationStationType m_stationType;
    QColor m_lineColor;
    CalibrationLabelPlacement m_labelPlacement;
    QPointF m_dragStartPosition;
};
