#include "calibrationpointitem.h"

#include <QFont>
#include <QCursor>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QLineF>
#include <QPainter>
#include <QPen>
#include <QtGlobal>

CalibrationPointItem::CalibrationPointItem(
    int stationId,
    const QString &displayCode,
    const QString &lineId,
    CalibrationStationType stationType,
    const QColor &lineColor,
    CalibrationLabelPlacement labelPlacement,
    QGraphicsItem *parent)
    : QGraphicsObject(parent)
    , m_stationId(stationId)
    , m_displayCode(displayCode)
    , m_lineId(lineId)
    , m_stationType(stationType)
    , m_lineColor(lineColor)
    , m_labelPlacement(labelPlacement)
{
    setFlags(
        QGraphicsItem::ItemIsMovable
        | QGraphicsItem::ItemIsSelectable
        | QGraphicsItem::ItemSendsGeometryChanges
        | QGraphicsItem::ItemIgnoresTransformations);
    setAcceptedMouseButtons(Qt::LeftButton);
    setCursor(QCursor(Qt::OpenHandCursor));
    setZValue(30.0);
}

QRectF CalibrationPointItem::boundingRect() const
{
    return QRectF(-56.0, -40.0, 112.0, 80.0);
}

void CalibrationPointItem::paint(
    QPainter *painter,
    const QStyleOptionGraphicsItem *,
    QWidget *)
{
    painter->setRenderHint(QPainter::Antialiasing, true);

    QPen outlinePen(isSelected() ? QColor(QStringLiteral("#202124")) : Qt::white);
    outlinePen.setWidthF(isSelected() ? 2.4 : 2.0);
    outlinePen.setCosmetic(true);
    painter->setPen(outlinePen);
    painter->setBrush(m_lineColor);

    const QRectF markerRect(-9.0, -9.0, 18.0, 18.0);
    if (m_stationType == CalibrationStationType::Metro) {
        painter->drawEllipse(markerRect);
    } else {
        painter->drawRect(markerRect);
    }

    QRectF labelRect(12.0, -11.0, 40.0, 22.0);
    switch (m_labelPlacement) {
    case CalibrationLabelPlacement::Left:
        labelRect.moveLeft(-52.0);
        break;
    case CalibrationLabelPlacement::AboveRight:
        labelRect.moveTop(-35.0);
        break;
    case CalibrationLabelPlacement::AboveLeft:
        labelRect.moveLeft(-52.0);
        labelRect.moveTop(-35.0);
        break;
    case CalibrationLabelPlacement::BelowRight:
        labelRect.moveTop(13.0);
        break;
    case CalibrationLabelPlacement::BelowLeft:
        labelRect.moveLeft(-52.0);
        labelRect.moveTop(13.0);
        break;
    case CalibrationLabelPlacement::Right:
        break;
    }
    painter->setPen(QPen(QColor(215, 221, 229, 220), 1.0));
    painter->setBrush(QColor(255, 255, 255, 232));
    painter->drawRoundedRect(labelRect, 3.0, 3.0);

    QFont codeFont(QStringLiteral("Microsoft YaHei UI"));
    codeFont.setPixelSize(10);
    codeFont.setWeight(QFont::DemiBold);
    painter->setFont(codeFont);
    painter->setPen(QColor(QStringLiteral("#202124")));
    painter->drawText(labelRect, Qt::AlignCenter, m_displayCode);
}

int CalibrationPointItem::stationId() const
{
    return m_stationId;
}

QString CalibrationPointItem::displayCode() const
{
    return m_displayCode;
}

QString CalibrationPointItem::lineId() const
{
    return m_lineId;
}

CalibrationStationType CalibrationPointItem::stationType() const
{
    return m_stationType;
}

QColor CalibrationPointItem::lineColor() const
{
    return m_lineColor;
}

CalibrationLabelPlacement CalibrationPointItem::labelPlacement() const
{
    return m_labelPlacement;
}

QPointF CalibrationPointItem::sceneCoordinate() const
{
    return scenePos();
}

void CalibrationPointItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    m_dragStartPosition = pos();
    setCursor(QCursor(Qt::ClosedHandCursor));
    QGraphicsObject::mousePressEvent(event);
}

void CalibrationPointItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    QGraphicsObject::mouseReleaseEvent(event);
    setCursor(QCursor(Qt::OpenHandCursor));
    if (QLineF(m_dragStartPosition, pos()).length() > 0.1) {
        emit positionCalibrationFinished(m_stationId, m_displayCode, scenePos());
    }
}

QVariant CalibrationPointItem::itemChange(
    GraphicsItemChange change,
    const QVariant &value)
{
    if (change == QGraphicsItem::ItemPositionChange && scene() != nullptr) {
        QPointF requested = value.toPointF();
        const QRectF bounds = scene()->sceneRect();
        requested.setX(qBound(bounds.left(), requested.x(), bounds.right()));
        requested.setY(qBound(bounds.top(), requested.y(), bounds.bottom()));
        return requested;
    }
    if (change == QGraphicsItem::ItemPositionHasChanged) {
        emit calibrationPositionChanged(m_stationId, scenePos());
    }
    return QGraphicsObject::itemChange(change, value);
}
