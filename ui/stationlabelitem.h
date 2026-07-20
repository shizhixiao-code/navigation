#pragma once

#include "../core/types.h"

#include <QColor>
#include <QFont>
#include <QGraphicsObject>
#include <QPoint>

class QGraphicsSceneMouseEvent;
class QPainter;
class QStyleOptionGraphicsItem;
class QWidget;

// A compact map label which deliberately covers a small portion of a line so the
// station name remains readable on the light offline base map.
class StationLabelItem final : public QGraphicsObject
{
    Q_OBJECT

public:
    StationLabelItem(int stationId, const QString &stationName, StationType stationType,
                     const QColor &lineColor, QGraphicsItem *parent = nullptr);

    QRectF boundingRect() const override;
    int stationId() const;

signals:
    void clicked(int stationId);

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    int m_stationId = -1;
    QString m_stationName;
    StationType m_stationType = StationType::Metro;
    QColor m_lineColor;
    QFont m_font;
    QRectF m_bounds;
    bool m_mousePressed = false;
    QPoint m_pressScreenPosition;
};
