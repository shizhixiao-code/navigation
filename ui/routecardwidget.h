#pragma once

#include "../core/routetypes.h"

#include <QFrame>

class QLabel;
class QHBoxLayout;

class RouteCardWidget final : public QFrame
{
    Q_OBJECT

public:
    explicit RouteCardWidget(QWidget *parent = nullptr);

    void setRouteResult(const RouteResult &result, int routeIndex);
    void setSelected(bool selected);
    int routeIndex() const;

signals:
    void routeSelected(int routeIndex);

protected:
    void mouseReleaseEvent(QMouseEvent *event) override;
    void enterEvent(QEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void rebuildTags(const QStringList &tags);
    void refreshStyle();
    QString walkingText(const RouteResult &result) const;

    int m_routeIndex = -1;
    bool m_selected = false;
    bool m_hovered = false;
    QLabel *m_totalTimeLabel = nullptr;
    QLabel *m_walkingLabel = nullptr;
    QLabel *m_lineSequenceLabel = nullptr;
    QLabel *m_statsLabel = nullptr;
    QHBoxLayout *m_tagLayout = nullptr;
};
