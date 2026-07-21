#pragma once

#include <QListWidget>

class RoutePointListWidget final : public QListWidget
{
    Q_OBJECT

public:
    explicit RoutePointListWidget(QWidget *parent = nullptr);

signals:
    void routePointOrderChanged();
    void routePointDropRequested(const QString &uniqueId, int insertionIndex);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    int insertionIndexAt(const QPoint &viewportPosition) const;
    void setDropIndicatorIndex(int index);

    int m_dropIndicatorIndex = -1;
};
