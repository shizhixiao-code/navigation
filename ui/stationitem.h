#pragma once

#include "../core/types.h"

#include <QColor>
#include <QGraphicsObject>
#include <QPoint>

class QGraphicsSceneHoverEvent;
class QGraphicsSceneMouseEvent;
class QPainter;
class QPainterPath;
class QStyleOptionGraphicsItem;
class QWidget;

class StationItem final : public QGraphicsObject
{
    Q_OBJECT

public:
    explicit StationItem(
        int stationId,
        const QString &stationName,
        StationType stationType,
        int primaryLineId,
        QGraphicsItem *parent = nullptr);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;

    int stationId() const;
    QString stationName() const;
    StationType stationType() const;
    int primaryLineId() const;

    void setTerminal(bool terminal);
    void setTransferEndpoint(bool transferEndpoint);
    void setStart(bool start);
    void setEnd(bool end);
    void setOnCurrentRoute(bool onRoute);

    bool isTerminal() const;
    bool isTransferEndpoint() const;
    bool isStart() const;
    bool isEnd() const;
    bool isOnCurrentRoute() const;
    bool isHovered() const;

signals:
    void clicked(int stationId);
    void hovered(int stationId);
    void hoverLeft(int stationId);

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    QColor lineColor() const;
    void updateState(bool &state, bool value);
    void updateVisualPriority();

    int m_stationId = -1;
    QString m_stationName;
    StationType m_stationType = StationType::Metro;
    int m_primaryLineId = 0;
    bool m_isTerminal = false;
    bool m_isTransferEndpoint = false;
    bool m_isStart = false;
    bool m_isEnd = false;
    bool m_isOnCurrentRoute = false;
    bool m_isHovered = false;
    bool m_mousePressed = false;
    QPoint m_pressScreenPosition;
};
