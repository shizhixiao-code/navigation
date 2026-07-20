#include "routecardwidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>

RouteCardWidget::RouteCardWidget(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("routeCardWidget"));
    setFixedHeight(158);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(9);

    auto *firstRow = new QHBoxLayout;
    firstRow->setContentsMargins(0, 0, 0, 0);
    firstRow->setSpacing(7);
    m_totalTimeLabel = new QLabel(this);
    m_totalTimeLabel->setObjectName(QStringLiteral("routeCardTime"));
    m_walkingLabel = new QLabel(this);
    m_walkingLabel->setObjectName(QStringLiteral("routeCardWalking"));
    auto *tagHost = new QWidget(this);
    tagHost->setObjectName(QStringLiteral("routeTagHost"));
    m_tagLayout = new QHBoxLayout(tagHost);
    m_tagLayout->setContentsMargins(0, 0, 0, 0);
    m_tagLayout->setSpacing(5);
    firstRow->addWidget(m_totalTimeLabel);
    firstRow->addWidget(m_walkingLabel, 0, Qt::AlignBottom);
    firstRow->addStretch(1);
    firstRow->addWidget(tagHost, 0, Qt::AlignTop);

    m_lineSequenceLabel = new QLabel(this);
    m_lineSequenceLabel->setObjectName(QStringLiteral("routeCardLines"));
    m_lineSequenceLabel->setWordWrap(true);
    m_statsLabel = new QLabel(this);
    m_statsLabel->setObjectName(QStringLiteral("routeCardStats"));
    layout->addLayout(firstRow);
    layout->addWidget(m_lineSequenceLabel);
    layout->addWidget(m_statsLabel);
    layout->addStretch(1);

    for (QLabel *label : {m_totalTimeLabel, m_walkingLabel,
                          m_lineSequenceLabel, m_statsLabel}) {
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    refreshStyle();
}

void RouteCardWidget::setRouteResult(const RouteResult &result, const int routeIndex)
{
    m_routeIndex = routeIndex;
    m_totalTimeLabel->setText(QStringLiteral("%1分钟").arg(result.totalMinutes));
    m_walkingLabel->setText(walkingText(result));
    QStringList conciseLineNames;
    for (const QString &lineName : result.lineNames) {
        if (lineName != QStringLiteral("步行换乘")) conciseLineNames.append(lineName);
    }
    m_lineSequenceLabel->setText(conciseLineNames.isEmpty()
        ? QStringLiteral("步行换乘") : conciseLineNames.join(QStringLiteral(" · ")));
    m_statsLabel->setText(QStringLiteral("%1站  ·  %2元  ·  换乘%3次")
        .arg(result.stationCount)
        .arg(QString::number(result.totalCost, 'f', 2))
        .arg(result.transferCount));
    rebuildTags(result.tags);
}

void RouteCardWidget::setSelected(const bool selected)
{
    if (m_selected == selected) return;
    m_selected = selected;
    refreshStyle();
}

int RouteCardWidget::routeIndex() const
{
    return m_routeIndex;
}

void RouteCardWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->pos())) {
        emit routeSelected(m_routeIndex);
        event->accept();
        return;
    }
    QFrame::mouseReleaseEvent(event);
}

void RouteCardWidget::enterEvent(QEvent *event)
{
    m_hovered = true;
    refreshStyle();
    QFrame::enterEvent(event);
}

void RouteCardWidget::leaveEvent(QEvent *event)
{
    m_hovered = false;
    refreshStyle();
    QFrame::leaveEvent(event);
}

void RouteCardWidget::rebuildTags(const QStringList &tags)
{
    while (QLayoutItem *item = m_tagLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    // 一张摘要卡片只呈现一个当前优化目标；合并结果中的其他标签仍保留在RouteResult中。
    for (const QString &tag : tags.mid(0, 1)) {
        auto *label = new QLabel(tag, this);
        label->setObjectName(QStringLiteral("routeCardTag"));
        label->setAlignment(Qt::AlignCenter);
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        label->setStyleSheet(QStringLiteral(
            "background:#E8F0FE;color:#1A73E8;border:0;border-radius:6px;"
            "padding:3px 7px;font-size:12px;font-weight:500;"));
        m_tagLayout->addWidget(label);
    }
}

void RouteCardWidget::refreshStyle()
{
    const QString border = m_selected ? QStringLiteral("#1A73E8")
        : m_hovered ? QStringLiteral("#AECBFA") : QStringLiteral("#E5E9F0");
    const int width = m_selected ? 2 : 1;
    const QString background = m_selected ? QStringLiteral("#F5F9FF")
                                           : QStringLiteral("#FFFFFF");
    setStyleSheet(QStringLiteral(R"(
        QFrame#routeCardWidget {
            background: %1; border: %2px solid %3; border-radius: 12px;
        }
        QLabel#routeCardTime {
            color: #202124; border: 0; background: transparent;
            font-family: "Microsoft YaHei UI"; font-size: 23px; font-weight: 600;
        }
        QLabel#routeCardWalking {
            color: #5F6368; border: 0; background: transparent;
            font-family: "Microsoft YaHei UI"; font-size: 13px;
        }
        QLabel#routeCardStats {
            color: #5F6368; border: 0; background: transparent;
            font-family: "Microsoft YaHei UI"; font-size: 17px;
        }
        QLabel#routeCardLines {
            color: #3C4043; border: 0; background: transparent;
            font-family: "Microsoft YaHei UI"; font-size: 18px; font-weight: 500;
        }
        QWidget#routeTagHost { background: transparent; border: 0; }
    )").arg(background).arg(width).arg(border));
}

QString RouteCardWidget::walkingText(const RouteResult &result) const
{
    if (result.walkingDistanceKm <= 0.0) return QStringLiteral("步行 0米");
    if (result.walkingDistanceKm < 1.0) {
        return QStringLiteral("步行 %1米").arg(qRound(result.walkingDistanceKm * 1000.0));
    }
    return QStringLiteral("步行 %1公里")
        .arg(QString::number(result.walkingDistanceKm, 'f', 1));
}
