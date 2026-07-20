#pragma once

#include <QListWidget>

class RoutePointListWidget final : public QListWidget
{
    Q_OBJECT

public:
    explicit RoutePointListWidget(QWidget *parent = nullptr);

signals:
    void routePointOrderChanged();

protected:
    void dropEvent(QDropEvent *event) override;
};
