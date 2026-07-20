#pragma once

#include <QGraphicsObject>

class QPainter;
class QStyleOptionGraphicsItem;
class QWidget;

// Screen-size-stable, painter-drawn walking-transfer diamond.  It intentionally
// contains no route-planning behavior; 13D uses it only as a map annotation.
class TransferIconItem final : public QGraphicsObject
{
    Q_OBJECT

public:
    explicit TransferIconItem(QGraphicsItem *parent = nullptr);

    QRectF boundingRect() const override;

signals:
    void hoverChanged(bool hovered);

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option,
               QWidget *widget) override;
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    bool m_hovered = false;
};
