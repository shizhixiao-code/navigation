#include "routepointlistwidget.h"

#include <QAbstractItemView>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QPainter>
#include <QPaintEvent>

namespace {
constexpr auto kRoutePointMimeType = "application/x-transit-route-point";
}

RoutePointListWidget::RoutePointListWidget(QWidget *parent)
    : QListWidget(parent)
{
    setDragDropMode(QAbstractItemView::DropOnly);
    setDefaultDropAction(Qt::MoveAction);
    setDragDropOverwriteMode(false);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    // Rows are activated through their own controls. Keeping the QListWidget
    // unselected prevents Qt's default blue selection rectangle from covering
    // a row divider when an input gains focus.
    setSelectionMode(QAbstractItemView::NoSelection);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSpacing(0);
    setFrameShape(QFrame::NoFrame);
    setDropIndicatorShown(false);
}

int RoutePointListWidget::insertionIndexAt(const QPoint &viewportPosition) const
{
    QListWidgetItem *targetItem = itemAt(viewportPosition);
    if (targetItem == nullptr) return viewportPosition.y() < 0 ? 0 : count();
    int insertionIndex = row(targetItem);
    if (viewportPosition.y() > visualItemRect(targetItem).center().y()) ++insertionIndex;
    return insertionIndex;
}

void RoutePointListWidget::setDropIndicatorIndex(const int index)
{
    if (m_dropIndicatorIndex == index) return;
    m_dropIndicatorIndex = index;
    viewport()->update();
}

void RoutePointListWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(kRoutePointMimeType)) {
        event->setDropAction(Qt::MoveAction);
        event->accept();
        setDropIndicatorIndex(insertionIndexAt(event->pos()));
        return;
    }
    event->ignore();
}

void RoutePointListWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(kRoutePointMimeType)) {
        event->setDropAction(Qt::MoveAction);
        event->accept();
        setDropIndicatorIndex(insertionIndexAt(event->pos()));
        return;
    }
    event->ignore();
}

void RoutePointListWidget::dragLeaveEvent(QDragLeaveEvent *event)
{
    setDropIndicatorIndex(-1);
    event->accept();
}

void RoutePointListWidget::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasFormat(kRoutePointMimeType)) {
        event->ignore();
        return;
    }
    const QString uniqueId = QString::fromUtf8(event->mimeData()->data(kRoutePointMimeType));
    const int insertionIndex = insertionIndexAt(event->pos());
    setDropIndicatorIndex(-1);
    event->setDropAction(Qt::MoveAction);
    event->accept();
    emit routePointDropRequested(uniqueId, insertionIndex);
}

void RoutePointListWidget::paintEvent(QPaintEvent *event)
{
    QListWidget::paintEvent(event);
    if (m_dropIndicatorIndex < 0) return;

    int y = 1;
    if (m_dropIndicatorIndex >= count()) {
        y = count() == 0 ? 1 : visualItemRect(item(count() - 1)).bottom();
    } else {
        y = visualItemRect(item(m_dropIndicatorIndex)).top();
    }
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(QColor(QStringLiteral("#1A73E8")), 2.0));
    painter.drawLine(QPoint(44, y), QPoint(viewport()->width() - 12, y));
}
