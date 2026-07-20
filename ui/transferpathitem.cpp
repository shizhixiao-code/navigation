#include "transferpathitem.h"

#include <QGraphicsSceneHoverEvent>
#include <QCursor>
#include <QPen>

TransferPathItem::TransferPathItem(const QPainterPath &path, QGraphicsItem *parent)
    : QGraphicsPathItem(path, parent)
{
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::NoButton);
    setCursor(Qt::PointingHandCursor);
}

void TransferPathItem::setTransferPen(const QPen &pen)
{
    m_normalPen = pen;
    setPen(m_normalPen);
}

void TransferPathItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    QPen hoverPen = m_normalPen;
    hoverPen.setColor(QColor(QStringLiteral("#F29900")));
    hoverPen.setWidthF(3.0);
    setPen(hoverPen);
    QGraphicsPathItem::hoverEnterEvent(event);
}

void TransferPathItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    setPen(m_normalPen);
    QGraphicsPathItem::hoverLeaveEvent(event);
}
