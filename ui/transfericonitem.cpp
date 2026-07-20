#include "transfericonitem.h"

#include <QGraphicsSceneHoverEvent>
#include <QCursor>
#include <QPainter>
#include <QPen>
#include <QPolygonF>

TransferIconItem::TransferIconItem(QGraphicsItem *parent)
    : QGraphicsObject(parent)
{
    setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::NoButton);
    setCursor(Qt::PointingHandCursor);
}

QRectF TransferIconItem::boundingRect() const
{
    return QRectF(-11.0, -11.0, 22.0, 22.0);
}

void TransferIconItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    if (m_hovered) {
        painter->scale(1.13, 1.13);
    }

    QPolygonF diamond;
    diamond << QPointF(0.0, -7.0) << QPointF(7.0, 0.0)
            << QPointF(0.0, 7.0) << QPointF(-7.0, 0.0);
    QPen border(Qt::white, 1.5);
    border.setCosmetic(true);
    painter->setPen(border);
    painter->setBrush(QColor(QStringLiteral("#F9AB00")));
    painter->drawPolygon(diamond);

    // Minimal white walking person, drawn locally rather than using an emoji.
    painter->setPen(QPen(Qt::white, 1.25));
    painter->setBrush(Qt::white);
    painter->drawEllipse(QRectF(-1.1, -4.8, 2.2, 2.2));
    painter->drawLine(QPointF(0.0, -2.3), QPointF(-0.2, 1.3));
    painter->drawLine(QPointF(-0.1, -0.8), QPointF(-3.0, 0.5));
    painter->drawLine(QPointF(-0.1, -0.8), QPointF(2.6, 0.0));
    painter->drawLine(QPointF(-0.2, 1.1), QPointF(-2.6, 4.0));
    painter->drawLine(QPointF(-0.2, 1.1), QPointF(2.4, 3.7));
}

void TransferIconItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = true;
    update();
    emit hoverChanged(true);
    QGraphicsObject::hoverEnterEvent(event);
}

void TransferIconItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    m_hovered = false;
    update();
    emit hoverChanged(false);
    QGraphicsObject::hoverLeaveEvent(event);
}
