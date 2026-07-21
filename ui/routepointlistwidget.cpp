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
    if (targetItem == m_dropPlaceholderItem) return m_previewDestinationIndex;
    const int destinationCount = qMax(0, count() - (m_dragSourceItem == nullptr ? 0 : 1)
                                          - (m_dropPlaceholderItem == nullptr ? 0 : 1));
    if (targetItem == nullptr) return viewportPosition.y() < 0 ? 0 : destinationCount;

    int insertionIndex = 0;
    const int targetRow = row(targetItem);
    for (int index = 0; index < targetRow; ++index) {
        QListWidgetItem *candidate = item(index);
        if (candidate != m_dragSourceItem && candidate != m_dropPlaceholderItem) {
            ++insertionIndex;
        }
    }
    if (viewportPosition.y() > visualItemRect(targetItem).center().y()) ++insertionIndex;
    return qBound(0, insertionIndex, destinationCount);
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
        beginDragPreview(QString::fromUtf8(event->mimeData()->data(kRoutePointMimeType)));
        updateDragPreview(insertionIndexAt(event->pos()));
        event->setDropAction(Qt::MoveAction);
        event->accept();
        return;
    }
    event->ignore();
}

void RoutePointListWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(kRoutePointMimeType)) {
        updateDragPreview(insertionIndexAt(event->pos()));
        event->setDropAction(Qt::MoveAction);
        event->accept();
        return;
    }
    event->ignore();
}

void RoutePointListWidget::dragLeaveEvent(QDragLeaveEvent *event)
{
    clearDragPreview();
    event->accept();
}

void RoutePointListWidget::dropEvent(QDropEvent *event)
{
    if (!event->mimeData()->hasFormat(kRoutePointMimeType)) {
        event->ignore();
        return;
    }
    const QString uniqueId = QString::fromUtf8(event->mimeData()->data(kRoutePointMimeType));
    const int destinationIndex = m_previewDestinationIndex >= 0
        ? m_previewDestinationIndex : insertionIndexAt(event->pos());
    clearDragPreview();
    event->setDropAction(Qt::MoveAction);
    event->accept();
    emit routePointDropRequested(uniqueId, destinationIndex);
}

void RoutePointListWidget::beginDragPreview(const QString &uniqueId)
{
    if (m_dragSourceItem != nullptr) return;
    for (int index = 0; index < count(); ++index) {
        QListWidgetItem *candidate = item(index);
        if (candidate != nullptr && candidate->data(Qt::UserRole).toString() == uniqueId) {
            m_dragSourceItem = candidate;
            m_dragSourceSize = candidate->sizeHint();
            m_previewDestinationIndex = index;
            candidate->setHidden(true);
            m_dropPlaceholderItem = new QListWidgetItem;
            m_dropPlaceholderItem->setFlags(Qt::NoItemFlags);
            m_dropPlaceholderItem->setSizeHint(m_dragSourceSize);
            insertItem(visualRowForDestination(m_previewDestinationIndex),
                       m_dropPlaceholderItem);
            setDropIndicatorIndex(row(m_dropPlaceholderItem));
            return;
        }
    }
}

int RoutePointListWidget::visualRowForDestination(const int destinationIndex) const
{
    int visibleIndex = 0;
    for (int index = 0; index < count(); ++index) {
        QListWidgetItem *candidate = item(index);
        if (candidate == m_dragSourceItem || candidate == m_dropPlaceholderItem) continue;
        if (visibleIndex == destinationIndex) return index;
        ++visibleIndex;
    }
    return count();
}

void RoutePointListWidget::updateDragPreview(const int destinationIndex)
{
    if (m_dragSourceItem == nullptr || m_dropPlaceholderItem == nullptr) return;
    const int maximumDestination = qMax(0, count() - 2);
    const int boundedDestination = qBound(0, destinationIndex, maximumDestination);
    if (boundedDestination == m_previewDestinationIndex
        && row(m_dropPlaceholderItem) >= 0) return;

    const int placeholderRow = row(m_dropPlaceholderItem);
    if (placeholderRow >= 0) takeItem(placeholderRow);
    m_previewDestinationIndex = boundedDestination;
    insertItem(visualRowForDestination(boundedDestination), m_dropPlaceholderItem);
    setDropIndicatorIndex(row(m_dropPlaceholderItem));
    viewport()->update();
}

void RoutePointListWidget::clearDragPreview()
{
    if (m_dropPlaceholderItem != nullptr) {
        const int placeholderRow = row(m_dropPlaceholderItem);
        if (placeholderRow >= 0) delete takeItem(placeholderRow);
        else delete m_dropPlaceholderItem;
    }
    if (m_dragSourceItem != nullptr) m_dragSourceItem->setHidden(false);
    m_dragSourceItem = nullptr;
    m_dropPlaceholderItem = nullptr;
    m_previewDestinationIndex = -1;
    m_dragSourceSize = QSize();
    setDropIndicatorIndex(-1);
}

void RoutePointListWidget::paintEvent(QPaintEvent *event)
{
    QListWidget::paintEvent(event);
    if (m_dropIndicatorIndex < 0 || m_dropPlaceholderItem == nullptr) return;

    const QRect placeholderRect = visualItemRect(m_dropPlaceholderItem);
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(QColor(QStringLiteral("#AECBFA")), 1.0));
    painter.setBrush(QColor(QStringLiteral("#F4F8FF")));
    painter.drawRoundedRect(placeholderRect.adjusted(43, 3, -10, -3), 9, 9);
    painter.setPen(QPen(QColor(QStringLiteral("#1A73E8")), 2.0));
    painter.drawLine(QPoint(44, placeholderRect.top()),
                     QPoint(viewport()->width() - 12, placeholderRect.top()));
}
