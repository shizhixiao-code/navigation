#include "routepointlistwidget.h"

#include <QAbstractItemView>
#include <QDropEvent>

RoutePointListWidget::RoutePointListWidget(QWidget *parent)
    : QListWidget(parent)
{
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
    setDragDropOverwriteMode(false);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSpacing(0);
    setFrameShape(QFrame::NoFrame);
    setDropIndicatorShown(true);
}

void RoutePointListWidget::dropEvent(QDropEvent *event)
{
    QListWidget::dropEvent(event);
    if (event->isAccepted()) emit routePointOrderChanged();
}
