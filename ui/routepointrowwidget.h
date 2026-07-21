#pragma once

#include "routepointtypes.h"

#include <QPoint>
#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QToolButton;
class QVBoxLayout;

class RoutePointRowWidget final : public QWidget
{
    Q_OBJECT

public:
    explicit RoutePointRowWidget(QWidget *parent = nullptr);

    void setStationOptions(const QVector<RoutePointStationOption> &options);
    void setRoutePoint(const RoutePoint &point, RoutePointRole role,
                       bool canDelete, bool showSeparator);
    void setActive(bool active);
    void focusStationInput();
    QString uniqueId() const;

signals:
    void rowActivated(const QString &uniqueId);
    void stationSelected(const QString &uniqueId, int stationId);
    void invalidStationText(const QString &uniqueId, const QString &text);
    void deleteRequested(const QString &uniqueId);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void applyRoleAppearance(RoutePointRole role);
    void commitTypedStation();
    void startVisualDrag(const QPoint &hotSpot);

    RoutePoint m_point;
    RoutePointRole m_role = RoutePointRole::Start;
    QVBoxLayout *m_outerLayout = nullptr;
    QToolButton *m_dragHandleButton = nullptr;
    QLabel *m_roleBadgeLabel = nullptr;
    QComboBox *m_stationInput = nullptr;
    QToolButton *m_searchButton = nullptr;
    QToolButton *m_deleteButton = nullptr;
    QFrame *m_separator = nullptr;
    QPoint m_dragPressGlobalPosition;
    QPoint m_dragPressPosition;
    bool m_dragStarted = false;
};
