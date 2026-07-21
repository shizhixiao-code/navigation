#include "routepointlistwidget.h"

#include <QAbstractItemView>
#include <QDropEvent>

RoutePointListWidget::RoutePointListWidget(QWidget *parent)
    : QListWidget(parent)
{
    setDragDropMode(QAbstractItemView::InternalMove);
    setDefaultDropAction(Qt::MoveAction);
    setDragDropOverwriteMode(false);
    // Rows are activated through their own controls. Keeping the QListWidget
    // unselected prevents Qt's default blue selection rectangle from covering
    // a row divider when an input gains focus.
    setSelectionMode(QAbstractItemView::NoSelection);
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
