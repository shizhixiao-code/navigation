#include "stationlabelitem.h"

#include <QCursor>
#include <QFontMetricsF>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QPen>

StationLabelItem::StationLabelItem(const int stationId, const QString &stationName,
                                   const StationType stationType,
                                   const QColor &lineColor,
                                   QGraphicsItem *parent)
    : QGraphicsObject(parent)
    , m_stationId(stationId)
    , m_stationName(stationName)
    , m_stationType(stationType)
    , m_lineColor(lineColor)
    , m_font(QStringLiteral("Microsoft YaHei UI"))
{
    m_font.setPixelSize(stationType == StationType::Metro ? 12 : 10);
    m_font.setWeight(QFont::Medium);
    const QFontMetricsF metrics(m_font);
    const qreal textWidth = metrics.horizontalAdvance(m_stationName);
    const qreal iconSize = stationType == StationType::Metro ? 15.0 : 13.0;
    const qreal height = qMax<qreal>(stationType == StationType::Metro ? 20.0 : 18.0,
                                      metrics.height() + 4.0);
    m_bounds = QRectF(-3.0, -2.0, iconSize + 4.0 + textWidth + 6.0, height);
    setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(false);
    setCursor(Qt::PointingHandCursor);
}

QRectF StationLabelItem::boundingRect() const
{
    return m_bounds;
}

int StationLabelItem::stationId() const
{
    return m_stationId;
}

void StationLabelItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(Qt::NoPen);
    // Keep the label in the same soft gray-white family as the map, avoiding a
    // bright card-like patch while retaining enough contrast over the route.
    painter->setBrush(QColor(246, 248, 249, 184));
    painter->drawRoundedRect(m_bounds, 3.0, 3.0);

    const bool metro = m_stationType == StationType::Metro;
    const QRectF iconRect(0.0, metro ? 1.5 : 1.0, metro ? 15.0 : 13.0,
                          metro ? 15.0 : 13.0);
    QPen iconPen(m_lineColor, 1.5);
    iconPen.setCosmetic(true);
    painter->setPen(iconPen);
    painter->setBrush(Qt::white);

    if (metro) {
        // Metro: train front inside a rounded square, rather than a generic "M".
        painter->drawRoundedRect(iconRect, 2.2, 2.2);
        const QRectF trainBody(3.8, 3.4, 7.4, 8.0);
        painter->drawRoundedRect(trainBody, 1.2, 1.2);
        painter->drawLine(QPointF(5.0, 5.8), QPointF(10.0, 5.8));
        painter->drawLine(QPointF(5.6, 11.4), QPointF(4.2, 13.5));
        painter->drawLine(QPointF(9.4, 11.4), QPointF(10.8, 13.5));
        painter->setBrush(m_lineColor);
        painter->setPen(Qt::NoPen);
        painter->drawEllipse(QRectF(5.0, 9.2, 1.6, 1.6));
        painter->drawEllipse(QRectF(8.4, 9.2, 1.6, 1.6));
    } else {
        painter->drawRoundedRect(iconRect, 2.0, 2.0);
        painter->drawLine(QPointF(2.5, 5.0), QPointF(10.5, 5.0));
        painter->setBrush(m_lineColor);
        painter->setPen(Qt::NoPen);
        painter->drawEllipse(QRectF(2.0, 10.5, 2.5, 2.5));
        painter->drawEllipse(QRectF(8.5, 10.5, 2.5, 2.5));
    }

    painter->setFont(m_font);
    painter->setPen(QColor(QStringLiteral("#3C4043")));
    painter->drawText(QPointF(metro ? 19.0 : 17.0, metro ? 13.5 : 11.5), m_stationName);
}

void StationLabelItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_mousePressed = true;
        m_pressScreenPosition = event->screenPos();
        event->accept();
        return;
    }
    QGraphicsObject::mousePressEvent(event);
}

void StationLabelItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    const bool inside = boundingRect().contains(event->pos());
    const bool isClick = m_mousePressed && inside
        && (event->screenPos() - m_pressScreenPosition).manhattanLength() <= 5;
    m_mousePressed = false;
    if (event->button() == Qt::LeftButton) {
        if (isClick) emit clicked(m_stationId);
        event->accept();
        return;
    }
    QGraphicsObject::mouseReleaseEvent(event);
}
