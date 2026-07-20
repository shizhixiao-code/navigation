#include "stationitem.h"

#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QCursor>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

StationItem::StationItem(const int stationId, const QString &stationName,
                         const StationType stationType, const int primaryLineId,
                         QGraphicsItem *parent)
    : QGraphicsObject(parent)
    , m_stationId(stationId)
    , m_stationName(stationName)
    , m_stationType(stationType)
    , m_primaryLineId(primaryLineId)
{
    setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(Qt::PointingHandCursor);
}

QRectF StationItem::boundingRect() const
{
    return QRectF(-22.0, -22.0, 36.0, 36.0);
}

QPainterPath StationItem::shape() const
{
    QPainterPath path;
    // Keep hit testing close to the visible station symbol. The larger
    // boundingRect is only needed for the status badge and must not become an
    // invisible rectangle that steals clicks from nearby station labels.
    path.addEllipse(QRectF(-11.5, -11.5, 23.0, 23.0));
    if (m_isStart || m_isEnd) {
        path.addRoundedRect(QRectF(-21.0, -21.0, 16.0, 16.0), 4.0, 4.0);
    }
    return path;
}

int StationItem::stationId() const { return m_stationId; }
QString StationItem::stationName() const { return m_stationName; }
StationType StationItem::stationType() const { return m_stationType; }
int StationItem::primaryLineId() const { return m_primaryLineId; }
bool StationItem::isTerminal() const { return m_isTerminal; }
bool StationItem::isTransferEndpoint() const { return m_isTransferEndpoint; }
bool StationItem::isStart() const { return m_isStart; }
bool StationItem::isEnd() const { return m_isEnd; }
bool StationItem::isOnCurrentRoute() const { return m_isOnCurrentRoute; }
bool StationItem::isHovered() const { return m_isHovered; }

void StationItem::updateState(bool &state, const bool value)
{
    if (state != value) {
        state = value;
        update();
    }
}

void StationItem::setTerminal(const bool terminal) { updateState(m_isTerminal, terminal); }
void StationItem::setTransferEndpoint(const bool endpoint) { updateState(m_isTransferEndpoint, endpoint); }
void StationItem::setStart(const bool start)
{
    updateState(m_isStart, start);
    updateVisualPriority();
}

void StationItem::setEnd(const bool end)
{
    updateState(m_isEnd, end);
    updateVisualPriority();
}

void StationItem::setOnCurrentRoute(const bool onRoute)
{
    updateState(m_isOnCurrentRoute, onRoute);
    updateVisualPriority();
}

void StationItem::updateVisualPriority()
{
    setZValue(m_isEnd ? 30.0 : (m_isStart ? 20.0 : (m_isOnCurrentRoute ? 10.0 : 0.0)));
}

QColor StationItem::lineColor() const
{
    switch (m_primaryLineId) {
    case 1: return QColor(QStringLiteral("#1976D2"));
    case 2: return QColor(QStringLiteral("#E53935"));
    case 101: return QColor(QStringLiteral("#2E7D32"));
    case 102: return QColor(QStringLiteral("#F57C00"));
    case 103: return QColor(QStringLiteral("#7B1FA2"));
    default: return QColor(QStringLiteral("#5F6368"));
    }
}

void StationItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing, true);

    if (m_isOnCurrentRoute || m_isStart || m_isEnd) {
        QColor ring = m_isEnd ? QColor(QStringLiteral("#D93025"))
                               : (m_isStart ? QColor(QStringLiteral("#188038"))
                                            : QColor(QStringLiteral("#0B6CFF")));
        QPen ringPen(ring, 2.5);
        ringPen.setCosmetic(true);
        painter->setPen(ringPen);
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(QRectF(-11.5, -11.5, 23.0, 23.0));
    }

    const QColor color = lineColor();
    const qreal size = m_isTerminal
        ? (m_stationType == StationType::Metro ? 18.0 : 12.0)
        : (m_stationType == StationType::Metro ? 16.0 : 10.0);
    const qreal border = m_stationType == StationType::Metro
        ? (m_isTerminal ? 3.5 : 3.2) : 2.0;
    QPen pen(color, border);
    pen.setCosmetic(true);
    painter->setPen(pen);
    painter->setBrush(Qt::white);

    const QRectF iconRect(-size / 2.0, -size / 2.0, size, size);
    if (m_stationType == StationType::Metro) {
        painter->drawEllipse(iconRect);
    } else {
        painter->drawRoundedRect(iconRect, 2.0, 2.0);
    }

    if (m_isStart || m_isEnd) {
        const QColor badgeColor = m_isEnd ? QColor(QStringLiteral("#D93025"))
                                           : QColor(QStringLiteral("#188038"));
        const QRectF badgeRect(-21.0, -21.0, 16.0, 16.0);
        painter->setPen(Qt::NoPen);
        painter->setBrush(badgeColor);
        painter->drawRoundedRect(badgeRect, 4.0, 4.0);
        QFont badgeFont(QStringLiteral("Microsoft YaHei UI"));
        badgeFont.setPixelSize(10);
        badgeFont.setBold(true);
        painter->setFont(badgeFont);
        painter->setPen(Qt::white);
        painter->drawText(badgeRect, Qt::AlignCenter,
                          m_isEnd ? QStringLiteral("终") : QStringLiteral("起"));
    }
}

void StationItem::hoverEnterEvent(QGraphicsSceneHoverEvent *event)
{
    m_isHovered = true;
    update();
    emit hovered(m_stationId);
    QGraphicsObject::hoverEnterEvent(event);
}

void StationItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
    m_isHovered = false;
    update();
    emit hoverLeft(m_stationId);
    QGraphicsObject::hoverLeaveEvent(event);
}

void StationItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_mousePressed = true;
        m_pressScreenPosition = event->screenPos();
        event->accept();
        return;
    }
    QGraphicsObject::mousePressEvent(event);
}

void StationItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    const bool inside = boundingRect().contains(event->pos());
    const bool isClick = m_mousePressed && inside
        && (event->screenPos() - m_pressScreenPosition).manhattanLength() <= 5;
    m_mousePressed = false;
    if (event->button() == Qt::LeftButton) {
        if (isClick) {
            emit clicked(m_stationId);
        }
        event->accept();
        return;
    }
    QGraphicsObject::mouseReleaseEvent(event);
}
