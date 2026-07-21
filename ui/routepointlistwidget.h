#pragma once

#include <QListWidget>

class RoutePointListWidget final : public QListWidget
{
    Q_OBJECT

public:
    explicit RoutePointListWidget(QWidget *parent = nullptr);

signals:
    void routePointOrderChanged();
    void routePointDropRequested(const QString &uniqueId, int destinationIndex);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    int insertionIndexAt(const QPoint &viewportPosition) const;
    void setDropIndicatorIndex(int index);
    void beginDragPreview(const QString &uniqueId);
    void updateDragPreview(int destinationIndex);
    void clearDragPreview();
    int visualRowForDestination(int destinationIndex) const;

    int m_dropIndicatorIndex = -1;
    int m_previewDestinationIndex = -1;
    QListWidgetItem *m_dragSourceItem = nullptr;
    QListWidgetItem *m_dropPlaceholderItem = nullptr;
    QSize m_dragSourceSize;
};
