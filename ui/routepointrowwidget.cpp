#include "routepointrowwidget.h"

#include <QComboBox>
#include <QCompleter>
#include <QApplication>
#include <QDrag>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QSignalBlocker>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
constexpr auto kRoutePointMimeType = "application/x-transit-route-point";

QString placeholderForRole(const RoutePointRole role)
{
    switch (role) {
    case RoutePointRole::Start:
        return QStringLiteral("选择起点，或在地图上点击起点");
    case RoutePointRole::Via:
        return QStringLiteral("选择途经点，或在地图中点击站点");
    case RoutePointRole::End:
        return QStringLiteral("选择终点，或在地图上点击终点");
    }
    return QString();
}
}

RoutePointRowWidget::RoutePointRowWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("routePointRowWidget"));
    setFixedHeight(50);

    m_outerLayout = new QVBoxLayout(this);
    // Lower the interactive controls slightly while preserving a clear gap
    // above the divider. The last row retains only this small, intentional
    // breathing space instead of a visually oversized blank footer.
    m_outerLayout->setContentsMargins(8, 3, 8, 0);
    m_outerLayout->setSpacing(0);

    auto *rowLayout = new QHBoxLayout;
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->setSpacing(8);

    m_dragHandleButton = new QToolButton(this);
    m_dragHandleButton->setObjectName(QStringLiteral("routePointDragHandle"));
    m_dragHandleButton->setText(QStringLiteral("⠿"));
    m_dragHandleButton->setToolTip(QStringLiteral("拖动调整地点顺序"));
    m_dragHandleButton->setCursor(Qt::OpenHandCursor);
    m_dragHandleButton->setFixedSize(26, 32);
    m_dragHandleButton->installEventFilter(this);

    m_roleBadgeLabel = new QLabel(this);
    m_roleBadgeLabel->setObjectName(QStringLiteral("routePointRoleBadge"));
    m_roleBadgeLabel->setFixedSize(26, 26);
    m_roleBadgeLabel->setAlignment(Qt::AlignCenter);
    m_roleBadgeLabel->setCursor(Qt::PointingHandCursor);
    m_roleBadgeLabel->installEventFilter(this);

    m_stationInput = new QComboBox(this);
    m_stationInput->setObjectName(QStringLiteral("routePointStationInput"));
    m_stationInput->setEditable(true);
    m_stationInput->setInsertPolicy(QComboBox::NoInsert);
    m_stationInput->setMaxVisibleItems(8);
    m_stationInput->lineEdit()->installEventFilter(this);

    auto *completer = new QCompleter(m_stationInput->model(), m_stationInput);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setCompletionMode(QCompleter::PopupCompletion);
    m_stationInput->setCompleter(completer);

    m_searchButton = new QToolButton(this);
    m_searchButton->setObjectName(QStringLiteral("routePointSearchButton"));
    m_searchButton->setIcon(QIcon(QStringLiteral(":/assets/icons/search_blue.svg")));
    m_searchButton->setIconSize(QSize(18, 18));
    m_searchButton->setToolTip(QStringLiteral("搜索或展开站点列表"));
    m_searchButton->setFixedSize(30, 30);

    m_deleteButton = new QToolButton(this);
    m_deleteButton->setObjectName(QStringLiteral("routePointDeleteButton"));
    m_deleteButton->setText(QStringLiteral("−"));
    m_deleteButton->setToolTip(QStringLiteral("删除此地点"));
    m_deleteButton->setFixedSize(28, 28);

    rowLayout->addWidget(m_dragHandleButton);
    rowLayout->addWidget(m_roleBadgeLabel);
    rowLayout->addWidget(m_stationInput, 1);
    rowLayout->addWidget(m_searchButton);
    rowLayout->addWidget(m_deleteButton);

    m_separator = new QFrame(this);
    m_separator->setObjectName(QStringLiteral("routePointSeparator"));
    m_separator->setFrameShape(QFrame::HLine);
    m_separator->setFixedHeight(1);

    m_outerLayout->addLayout(rowLayout, 1);
    m_outerLayout->addWidget(m_separator);

    connect(m_stationInput, QOverload<int>::of(&QComboBox::activated), this, [this](const int index) {
        const int stationId = m_stationInput->itemData(index, Qt::UserRole).toInt();
        emit rowActivated(m_point.uniqueId);
        emit stationSelected(m_point.uniqueId, stationId);
    });
    connect(m_stationInput->lineEdit(), &QLineEdit::editingFinished,
            this, &RoutePointRowWidget::commitTypedStation);
    connect(m_searchButton, &QToolButton::clicked, this, [this] {
        emit rowActivated(m_point.uniqueId);
        m_stationInput->showPopup();
    });
    connect(m_deleteButton, &QToolButton::clicked, this, [this] {
        emit deleteRequested(m_point.uniqueId);
    });
    connect(m_dragHandleButton, &QToolButton::pressed, this, [this] {
        emit rowActivated(m_point.uniqueId);
    });
}

void RoutePointRowWidget::setStationOptions(const QVector<RoutePointStationOption> &options)
{
    const QSignalBlocker blocker(m_stationInput);
    m_stationInput->clear();
    for (const RoutePointStationOption &option : options) {
        m_stationInput->addItem(option.displayText, option.stationId);
    }
}

void RoutePointRowWidget::setRoutePoint(const RoutePoint &point, const RoutePointRole role,
                                        const bool canDelete, const bool showSeparator)
{
    m_point = point;
    m_role = role;
    applyRoleAppearance(role);
    m_separator->setVisible(showSeparator);
    m_deleteButton->setEnabled(canDelete);
    m_deleteButton->setVisible(canDelete);

    const QSignalBlocker blocker(m_stationInput);
    const int index = m_stationInput->findData(point.stationId, Qt::UserRole);
    m_stationInput->setCurrentIndex(index);
    if (index < 0) {
        m_stationInput->lineEdit()->clear();
        m_stationInput->lineEdit()->setPlaceholderText(placeholderForRole(role));
        m_stationInput->lineEdit()->setCursorPosition(0);
    }
}

void RoutePointRowWidget::focusStationInput()
{
    m_stationInput->setFocus(Qt::OtherFocusReason);
    if (m_point.stationId < 0) m_stationInput->lineEdit()->setCursorPosition(0);
}

void RoutePointRowWidget::setActive(const bool active)
{
    if (m_stationInput->property("routePointActive").toBool() == active) return;
    m_stationInput->setProperty("routePointActive", active);
    m_stationInput->style()->unpolish(m_stationInput);
    m_stationInput->style()->polish(m_stationInput);
    m_stationInput->update();
}

QString RoutePointRowWidget::uniqueId() const
{
    return m_point.uniqueId;
}

bool RoutePointRowWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_dragHandleButton) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                m_dragPressGlobalPosition = mouseEvent->globalPos();
                m_dragPressPosition = mouseEvent->pos();
                m_dragStarted = false;
                m_dragHandleButton->setCursor(Qt::ClosedHandCursor);
                emit rowActivated(m_point.uniqueId);
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (!m_dragStarted && mouseEvent->buttons().testFlag(Qt::LeftButton)
                && (mouseEvent->globalPos() - m_dragPressGlobalPosition)
                       .manhattanLength() >= QApplication::startDragDistance()) {
                m_dragStarted = true;
                startVisualDrag(m_dragPressPosition);
                m_dragHandleButton->setCursor(Qt::OpenHandCursor);
                m_dragStarted = false;
                return true;
            }
            if (m_dragStarted) return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_dragHandleButton->setCursor(Qt::OpenHandCursor);
            m_dragStarted = false;
        }
    }
    if ((watched == m_stationInput->lineEdit() || watched == m_roleBadgeLabel)
        && (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonPress)) {
        emit rowActivated(m_point.uniqueId);
    }
    return QWidget::eventFilter(watched, event);
}

void RoutePointRowWidget::startVisualDrag(const QPoint &hotSpot)
{
    constexpr qreal previewScale = 0.88;
    constexpr int margin = 5;
    const QSize previewContentSize(qMax(1, qRound(width() * previewScale)),
                                   qMax(1, qRound(height() * previewScale)));
    QPixmap rowSnapshot(size());
    rowSnapshot.fill(Qt::transparent);
    render(&rowSnapshot, QPoint(), QRegion(rect()), QWidget::DrawChildren);

    QPixmap preview(previewContentSize + QSize(margin * 2, margin * 2));
    preview.fill(Qt::transparent);
    QPainter painter(&preview);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    const QRectF previewRect(margin, margin,
                             previewContentSize.width(), previewContentSize.height());
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(32, 33, 36, 34));
    painter.drawRoundedRect(previewRect.translated(2, 3), 9, 9);
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(previewRect, 9, 9);
    painter.drawPixmap(previewRect.toRect(), rowSnapshot, rowSnapshot.rect());
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(QStringLiteral("#1A73E8")), 1.5));
    painter.drawRoundedRect(previewRect.adjusted(0.75, 0.75, -0.75, -0.75), 9, 9);
    painter.end();

    auto *mimeData = new QMimeData;
    mimeData->setData(kRoutePointMimeType, m_point.uniqueId.toUtf8());
    QDrag drag(this);
    drag.setMimeData(mimeData);
    drag.setPixmap(preview);
    drag.setHotSpot(QPoint(margin + qRound(hotSpot.x() * previewScale),
                           margin + qRound(hotSpot.y() * previewScale)));
    drag.exec(Qt::MoveAction);
}

void RoutePointRowWidget::applyRoleAppearance(const RoutePointRole role)
{
    QString text;
    QString style;
    switch (role) {
    case RoutePointRole::Start:
        text = QStringLiteral("起");
        style = QStringLiteral("background:#E8F0FE;color:#1A73E8;border-radius:7px;font-size:13px;font-weight:600;");
        m_stationInput->setObjectName(QStringLiteral("startComboBox"));
        // Keep the fixed divider where it is and lift the first row away from it.
        m_outerLayout->setContentsMargins(8, 3, 8, 0);
        break;
    case RoutePointRole::Via:
        text = QStringLiteral("经");
        style = QStringLiteral("background:#F3E8FF;color:#7E57C2;border-radius:7px;font-size:13px;font-weight:600;");
        m_stationInput->setObjectName(QStringLiteral("viaComboBox"));
        // Subsequent locations sit slightly lower than the divider above them.
        m_outerLayout->setContentsMargins(8, 7, 8, 0);
        break;
    case RoutePointRole::End:
        text = QStringLiteral("终");
        style = QStringLiteral("background:#FDECEA;color:#D93025;border-radius:7px;font-size:13px;font-weight:600;");
        m_stationInput->setObjectName(QStringLiteral("endComboBox"));
        // The endpoint follows the same lower rhythm but retains a compact footer.
        m_outerLayout->setContentsMargins(8, 7, 8, 0);
        break;
    }
    m_roleBadgeLabel->setText(text);
    m_roleBadgeLabel->setStyleSheet(style);
    m_stationInput->lineEdit()->setPlaceholderText(placeholderForRole(role));
}

void RoutePointRowWidget::commitTypedStation()
{
    const QString text = m_stationInput->currentText().trimmed();
    if (text.isEmpty()) return;
    const int index = m_stationInput->findText(text, Qt::MatchExactly);
    if (index >= 0) {
        emit rowActivated(m_point.uniqueId);
        emit stationSelected(m_point.uniqueId,
                             m_stationInput->itemData(index, Qt::UserRole).toInt());
        return;
    }
    emit invalidStationText(m_point.uniqueId, text);
}
