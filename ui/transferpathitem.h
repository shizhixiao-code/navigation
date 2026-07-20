#pragma once

#include <QGraphicsPathItem>
#include <QPen>

// A cosmetic, dashed transfer connection with self-contained hover feedback.
class TransferPathItem final : public QGraphicsPathItem
{
public:
    explicit TransferPathItem(const QPainterPath &path, QGraphicsItem *parent = nullptr);
    void setTransferPen(const QPen &pen);

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override;
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override;

private:
    QPen m_normalPen;
};
