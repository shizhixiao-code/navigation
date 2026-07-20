#include "mapview.h"

#include "calibrationpointitem.h"
#include "stationitem.h"
#include "stationlabelitem.h"

#include <array>
#include <QColor>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFrame>
#include <QGraphicsItemGroup>
#include <QGraphicsLineItem>
#include <QGraphicsPathItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsTextItem>
#include <QKeySequence>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QTimer>
#include <QToolTip>
#include <QTransform>
#include <QWheelEvent>
#include <QTextStream>
#include <limits>
#include <QtMath>

namespace {
struct CalibrationSeed
{
    int stationId;
    const char *lineId;
    CalibrationStationType stationType;
    qreal x;
    qreal y;
    CalibrationLabelPlacement labelPlacement = CalibrationLabelPlacement::Right;
};

constexpr std::array<CalibrationSeed, 45> kCalibrationSeeds {{
    {0,  "M1", CalibrationStationType::Metro, 130.0, 650.0},
    {1,  "M1", CalibrationStationType::Metro, 260.0, 625.0, CalibrationLabelPlacement::AboveRight},
    {2,  "M1", CalibrationStationType::Metro, 440.0, 595.0},
    {3,  "M1", CalibrationStationType::Metro, 560.0, 610.0, CalibrationLabelPlacement::AboveRight},
    {4,  "M1", CalibrationStationType::Metro, 680.0, 625.0},
    {5,  "M1", CalibrationStationType::Metro, 830.0, 615.0, CalibrationLabelPlacement::AboveRight},
    {6,  "M1", CalibrationStationType::Metro, 990.0, 595.0, CalibrationLabelPlacement::AboveLeft},
    {7,  "M1", CalibrationStationType::Metro, 1120.0, 620.0, CalibrationLabelPlacement::BelowLeft},
    {8,  "M1", CalibrationStationType::Metro, 1290.0, 650.0, CalibrationLabelPlacement::BelowRight},

    {9,  "M2", CalibrationStationType::Metro, 310.0, 250.0, CalibrationLabelPlacement::BelowRight},
    {10, "M2", CalibrationStationType::Metro, 440.0, 285.0},
    {11, "M2", CalibrationStationType::Metro, 570.0, 330.0},
    {12, "M2", CalibrationStationType::Metro, 700.0, 375.0, CalibrationLabelPlacement::BelowRight},
    {13, "M2", CalibrationStationType::Metro, 800.0, 390.0},
    {14, "M2", CalibrationStationType::Metro, 930.0, 520.0, CalibrationLabelPlacement::BelowRight},
    {15, "M2", CalibrationStationType::Metro, 1060.0, 500.0, CalibrationLabelPlacement::AboveRight},
    {16, "M2", CalibrationStationType::Metro, 1215.0, 500.0, CalibrationLabelPlacement::AboveLeft},
    {17, "M2", CalibrationStationType::Metro, 1370.0, 520.0, CalibrationLabelPlacement::AboveRight},

    {18, "B1", CalibrationStationType::Bus, 40.0, 340.0},
    {19, "B1", CalibrationStationType::Bus, 130.0, 320.0},
    {20, "B1", CalibrationStationType::Bus, 210.0, 285.0},
    {21, "B1", CalibrationStationType::Bus, 285.0, 240.0, CalibrationLabelPlacement::AboveLeft},
    {22, "B1", CalibrationStationType::Bus, 405.0, 215.0},
    {23, "B1", CalibrationStationType::Bus, 490.0, 240.0},
    {24, "B1", CalibrationStationType::Bus, 590.0, 315.0},
    {25, "B1", CalibrationStationType::Bus, 700.0, 345.0, CalibrationLabelPlacement::AboveLeft},
    {26, "B1", CalibrationStationType::Bus, 810.0, 270.0},

    {27, "B2", CalibrationStationType::Bus, 80.0, 720.0},
    {28, "B2", CalibrationStationType::Bus, 180.0, 680.0},
    {29, "B2", CalibrationStationType::Bus, 280.0, 640.0, CalibrationLabelPlacement::BelowLeft},
    {30, "B2", CalibrationStationType::Bus, 470.0, 590.0},
    {31, "B2", CalibrationStationType::Bus, 560.0, 635.0, CalibrationLabelPlacement::BelowRight},
    {32, "B2", CalibrationStationType::Bus, 680.0, 660.0},
    {33, "B2", CalibrationStationType::Bus, 810.0, 640.0, CalibrationLabelPlacement::BelowRight},
    {34, "B2", CalibrationStationType::Bus, 900.0, 600.0},
    {35, "B2", CalibrationStationType::Bus, 1000.0, 540.0, CalibrationLabelPlacement::AboveRight},

    {36, "B3", CalibrationStationType::Bus, 816.0, 760.0, CalibrationLabelPlacement::Left},
    {37, "B3", CalibrationStationType::Bus, 890.0, 710.0, CalibrationLabelPlacement::BelowLeft},
    {38, "B3", CalibrationStationType::Bus, 970.0, 675.0, CalibrationLabelPlacement::BelowLeft},
    {39, "B3", CalibrationStationType::Bus, 1050.0, 635.0, CalibrationLabelPlacement::BelowLeft},
    {40, "B3", CalibrationStationType::Bus, 1120.0, 590.0, CalibrationLabelPlacement::BelowRight},
    {41, "B3", CalibrationStationType::Bus, 1180.0, 550.0, CalibrationLabelPlacement::AboveLeft},
    {42, "B3", CalibrationStationType::Bus, 1240.0, 515.0, CalibrationLabelPlacement::BelowRight},
    {43, "B3", CalibrationStationType::Bus, 1310.0, 560.0, CalibrationLabelPlacement::BelowLeft},
    {44, "B3", CalibrationStationType::Bus, 1380.0, 610.0, CalibrationLabelPlacement::BelowRight}
}};

struct CalibrationTransferSeed
{
    int firstStationId;
    int secondStationId;
};

constexpr std::array<CalibrationTransferSeed, 7> kCalibrationTransfers {{
    {9, 21},
    {12, 25},
    {1, 29},
    {3, 31},
    {5, 33},
    {7, 40},
    {16, 42}
}};

QString calibrationDisplayCode(int stationId)
{
    static constexpr std::array<const char *, 5> kLineIds {{"M1", "M2", "B1", "B2", "B3"}};
    const int lineIndex = stationId / 9;
    const int sequence = stationId % 9 + 1;
    return QStringLiteral("%1-%2")
        .arg(QString::fromLatin1(kLineIds.at(lineIndex)))
        .arg(sequence, 2, 10, QLatin1Char('0'));
}

QColor calibrationLineColor(const QString &lineId)
{
    if (lineId == QStringLiteral("M1")) {
        return QColor(QStringLiteral("#1A73E8"));
    }
    if (lineId == QStringLiteral("M2")) {
        return QColor(QStringLiteral("#D93025"));
    }
    if (lineId == QStringLiteral("B1")) {
        return QColor(QStringLiteral("#188038"));
    }
    if (lineId == QStringLiteral("B2")) {
        return QColor(QStringLiteral("#F29900"));
    }
    return QColor(QStringLiteral("#9334E6"));
}

struct CityLabelSeed
{
    const char *text;
    qreal x;
    qreal y;
};

constexpr std::array<CityLabelSeed, 8> kCityLabelSeeds {{
    {"大学城", 210.0, 760.0},
    {"科技园", 520.0, 260.0},
    {"五角场", 680.0, 430.0},
    {"市民广场", 710.0, 560.0},
    {"中心医院", 790.0, 690.0},
    {"滨江公园", 1130.0, 680.0},
    {"杨浦公园", 1010.0, 820.0},
    {"东部社区", 1430.0, 520.0}
}};
}

MapView::MapView(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene(this))
    , m_baseMapItem(nullptr)
    , m_logicalMapRect(0.0, 0.0, LOGICAL_MAP_WIDTH, LOGICAL_MAP_HEIGHT)
{
    setScene(m_scene);
    m_scene->setSceneRect(m_logicalMapRect);

    setRenderHints(
        QPainter::Antialiasing
        | QPainter::TextAntialiasing
        | QPainter::SmoothPixmapTransform);
    setBackgroundBrush(QColor(235, 239, 243));
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setAlignment(Qt::AlignCenter);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setDragMode(QGraphicsView::NoDrag);
    setInteractive(false);
    setFocusPolicy(Qt::StrongFocus);
    viewport()->setCursor(Qt::OpenHandCursor);

    if (!loadBaseMap()) {
        QGraphicsTextItem *errorText = m_scene->addText(
            QStringLiteral("本地地图资源加载失败"));
        errorText->setDefaultTextColor(Qt::red);
        errorText->setPos(650.0, 480.0);
        errorText->setZValue(100.0);
    }

    createDebugGrid();
    createCityLabels();
    createCalibrationPoints();
    createCalibrationPreview();

#ifdef QT_DEBUG
    m_developmentMode = true;
#else
    m_developmentMode = false;
#endif
    updateDevelopmentLayerVisibility();

    auto *developmentShortcut = new QShortcut(QKeySequence(Qt::Key_F2), this);
    developmentShortcut->setContext(Qt::WindowShortcut);
    connect(developmentShortcut, &QShortcut::activated, this, [this] {
        setDevelopmentMode(!m_developmentMode);
    });

    auto *exportShortcut = new QShortcut(QKeySequence(Qt::Key_F3), this);
    exportShortcut->setContext(Qt::WindowShortcut);
    connect(exportShortcut, &QShortcut::activated, this, &MapView::exportCalibrationCoordinates);

    QTimer::singleShot(0, this, &MapView::fitMapToViewCover);
}

bool MapView::loadBaseMap()
{
    const QPixmap mapPixmap(QStringLiteral(":/assets/city_base_map.png"));

    if (mapPixmap.isNull()) {
        qWarning() << "Unable to load offline base map:"
                   << ":/assets/city_base_map.png";
        return false;
    }

    const qreal imageRatio =
        static_cast<qreal>(mapPixmap.width()) / static_cast<qreal>(mapPixmap.height());
    const qreal logicalRatio = LOGICAL_MAP_WIDTH / LOGICAL_MAP_HEIGHT;

    if (qAbs(imageRatio - logicalRatio) > 0.02) {
        qWarning() << "Offline map is not 16:10:" << mapPixmap.size();
    }

    m_baseMapItem = m_scene->addPixmap(mapPixmap);
    m_baseMapItem->setZValue(-100.0);

    const qreal widthScale = LOGICAL_MAP_WIDTH / static_cast<qreal>(mapPixmap.width());
    const qreal heightScale = LOGICAL_MAP_HEIGHT / static_cast<qreal>(mapPixmap.height());
    const qreal scaleFactor = qMin(widthScale, heightScale);
    const qreal mappedWidth = mapPixmap.width() * scaleFactor;
    const qreal mappedHeight = mapPixmap.height() * scaleFactor;

    m_baseMapItem->setScale(scaleFactor);
    m_baseMapItem->setPos(
        (LOGICAL_MAP_WIDTH - mappedWidth) / 2.0,
        (LOGICAL_MAP_HEIGHT - mappedHeight) / 2.0);

    qInfo() << "Offline base map loaded:" << mapPixmap.size();
    return true;
}

void MapView::createDebugGrid()
{
    m_debugGridGroup = new QGraphicsItemGroup;
    m_debugGridGroup->setData(0, QStringLiteral("debugGridGroup"));
    m_debugGridGroup->setZValue(-20.0);
    m_scene->addItem(m_debugGridGroup);

    QPen gridPen(QColor(95, 105, 115, 95));
    gridPen.setWidthF(1.0);
    gridPen.setCosmetic(true);

    QFont tickFont(QStringLiteral("Microsoft YaHei UI"));
    tickFont.setPixelSize(9);
    const QBrush tickBrush(QColor(80, 90, 100, 190));

    for (int x = 0; x <= static_cast<int>(LOGICAL_MAP_WIDTH); x += 100) {
        auto *line = new QGraphicsLineItem(
            QLineF(x, 0.0, x, LOGICAL_MAP_HEIGHT),
            m_debugGridGroup);
        line->setPen(gridPen);

        auto *tick = new QGraphicsSimpleTextItem(
            QStringLiteral("x=%1").arg(x),
            m_debugGridGroup);
        tick->setFont(tickFont);
        tick->setBrush(tickBrush);
        tick->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        tick->setPos(x == static_cast<int>(LOGICAL_MAP_WIDTH) ? x - 38.0 : x + 3.0, 3.0);
    }

    for (int y = 0; y <= static_cast<int>(LOGICAL_MAP_HEIGHT); y += 100) {
        auto *line = new QGraphicsLineItem(
            QLineF(0.0, y, LOGICAL_MAP_WIDTH, y),
            m_debugGridGroup);
        line->setPen(gridPen);

        auto *tick = new QGraphicsSimpleTextItem(
            QStringLiteral("y=%1").arg(y),
            m_debugGridGroup);
        tick->setFont(tickFont);
        tick->setBrush(tickBrush);
        tick->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        tick->setPos(3.0, y == static_cast<int>(LOGICAL_MAP_HEIGHT) ? y - 17.0 : y + 3.0);
    }
}

void MapView::createCalibrationPoints()
{
    for (const CalibrationSeed &seed : kCalibrationSeeds) {
        const QString lineId = QString::fromLatin1(seed.lineId);
        auto *point = new CalibrationPointItem(
            seed.stationId,
            calibrationDisplayCode(seed.stationId),
            lineId,
            seed.stationType,
            calibrationLineColor(lineId),
            seed.labelPlacement);
        m_scene->addItem(point);
        point->setPos(seed.x, seed.y);
        m_calibrationPoints.append(point);

        connect(
            point,
            &CalibrationPointItem::positionCalibrationFinished,
            this,
            [this, point](int stationId, const QString &displayCode, const QPointF &scenePosition) {
                const int x = qRound(scenePosition.x());
                const int y = qRound(scenePosition.y());
                const QString stationType = point->stationType() == CalibrationStationType::Metro
                    ? QStringLiteral("地铁")
                    : QStringLiteral("公交");
                qInfo().noquote() << QStringLiteral(
                    "校准点 %1（内部ID=%2，%3 / %4）拖动结束：x=%5，y=%6")
                    .arg(displayCode)
                    .arg(stationId)
                    .arg(point->lineId())
                    .arg(stationType)
                    .arg(x)
                    .arg(y);
                QToolTip::showText(
                    viewport()->mapToGlobal(mapFromScene(scenePosition)),
                    QStringLiteral("%1（ID=%2）  x=%3，y=%4")
                        .arg(displayCode)
                        .arg(stationId)
                        .arg(x)
                        .arg(y),
                    viewport(),
                    QRect(),
                    1800);
            });

        connect(
            point,
            &CalibrationPointItem::calibrationPositionChanged,
            this,
            [this](int, const QPointF &) {
                updateCalibrationPreview();
            });
    }
}

void MapView::createCalibrationPreview()
{
    m_previewLineGroup = new QGraphicsItemGroup;
    m_previewLineGroup->setData(0, QStringLiteral("calibrationPreviewLineGroup"));
    m_previewLineGroup->setZValue(12.0);
    m_scene->addItem(m_previewLineGroup);

    static constexpr std::array<const char *, 5> kLineIds {{"M1", "M2", "B1", "B2", "B3"}};
    for (const char *lineId : kLineIds) {
        auto *preview = new QGraphicsPathItem(m_previewLineGroup);
        QPen pen(calibrationLineColor(QString::fromLatin1(lineId)));
        pen.setWidthF(1.25);
        pen.setCosmetic(true);
        pen.setStyle(Qt::DashLine);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        preview->setPen(pen);
        preview->setAcceptedMouseButtons(Qt::NoButton);
        m_previewLineItems.append(preview);
    }

    m_transferPreviewGroup = new QGraphicsItemGroup;
    m_transferPreviewGroup->setData(0, QStringLiteral("calibrationTransferPreviewGroup"));
    m_transferPreviewGroup->setZValue(16.0);
    m_scene->addItem(m_transferPreviewGroup);

    for (const CalibrationTransferSeed &transfer : kCalibrationTransfers) {
        Q_UNUSED(transfer);
        auto *preview = new QGraphicsLineItem(m_transferPreviewGroup);
        QPen pen(QColor(QStringLiteral("#F29900")));
        pen.setWidthF(1.4);
        pen.setCosmetic(true);
        pen.setStyle(Qt::DashLine);
        pen.setCapStyle(Qt::RoundCap);
        preview->setPen(pen);
        preview->setAcceptedMouseButtons(Qt::NoButton);
        m_transferPreviewItems.append(preview);
    }

    updateCalibrationPreview();
}

void MapView::updateCalibrationPreview()
{
    constexpr int kStationsPerLine = 9;
    if (m_calibrationPoints.size() != 45
        || m_previewLineItems.size() != 5
        || m_transferPreviewItems.size() != 7) {
        return;
    }

    for (int lineIndex = 0; lineIndex < m_previewLineItems.size(); ++lineIndex) {
        const int firstStationIndex = lineIndex * kStationsPerLine;
        QPainterPath path(m_calibrationPoints.at(firstStationIndex)->scenePos());
        for (int offset = 1; offset < kStationsPerLine; ++offset) {
            path.lineTo(m_calibrationPoints.at(firstStationIndex + offset)->scenePos());
        }
        m_previewLineItems.at(lineIndex)->setPath(path);
    }

    for (int index = 0; index < m_transferPreviewItems.size(); ++index) {
        const CalibrationTransferSeed &transfer = kCalibrationTransfers.at(index);
        m_transferPreviewItems.at(index)->setLine(QLineF(
            m_calibrationPoints.at(transfer.firstStationId)->scenePos(),
            m_calibrationPoints.at(transfer.secondStationId)->scenePos()));
    }
}

void MapView::exportCalibrationCoordinates()
{
    const QString outputPath = QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("calibration_points_export.csv"));
    QFile outputFile(outputPath);
    if (!outputFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        qWarning().noquote() << QStringLiteral("无法导出校准坐标：%1").arg(outputPath);
        return;
    }

    QTextStream stream(&outputFile);
    stream << "stationId,displayCode,line,type,x,y\n";
    qInfo().noquote() << QStringLiteral("第13-0步校准坐标表：");
    for (const CalibrationPointItem *point : m_calibrationPoints) {
        const QPointF position = point->sceneCoordinate();
        const QString stationType = point->stationType() == CalibrationStationType::Metro
            ? QStringLiteral("metro")
            : QStringLiteral("bus");
        const int x = qRound(position.x());
        const int y = qRound(position.y());
        stream << point->stationId() << ','
               << point->displayCode() << ','
               << point->lineId() << ','
               << stationType << ','
               << x << ',' << y << '\n';
        qInfo().noquote() << QStringLiteral("%1 | ID=%2 | %3 | x=%4, y=%5")
            .arg(point->displayCode())
            .arg(point->stationId())
            .arg(stationType)
            .arg(x)
            .arg(y);
    }
    outputFile.close();

    const QString message = QStringLiteral("已导出45个校准坐标（F3）：%1").arg(outputPath);
    qInfo().noquote() << message;
    QToolTip::showText(
        viewport()->mapToGlobal(QPoint(viewport()->width() / 2, 26)),
        message,
        viewport(),
        QRect(),
        2600);
}

void MapView::createCityLabels()
{
    m_cityLabelGroup = new QGraphicsItemGroup;
    m_cityLabelGroup->setData(0, QStringLiteral("cityLabelGroup"));
    m_cityLabelGroup->setZValue(5.0);
    m_scene->addItem(m_cityLabelGroup);

    QFont labelFont(QStringLiteral("Microsoft YaHei UI"));
    labelFont.setPixelSize(12);
    labelFont.setWeight(QFont::Medium);
    const QBrush labelBrush(QColor(QStringLiteral("#7A8592")));

    for (const CityLabelSeed &seed : kCityLabelSeeds) {
        auto *label = new QGraphicsSimpleTextItem(
            QString::fromUtf8(seed.text),
            m_cityLabelGroup);
        label->setFont(labelFont);
        label->setBrush(labelBrush);
        label->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        label->setPos(seed.x, seed.y);
    }
}

bool MapView::developmentMode() const
{
    return m_developmentMode;
}

void MapView::setDevelopmentMode(bool enabled)
{
    if (m_developmentMode == enabled) {
        return;
    }

    m_developmentMode = enabled;
    updateDevelopmentLayerVisibility();
    emit developmentModeChanged(m_developmentMode);
    const QString message = enabled
        ? QStringLiteral("开发校准模式已开启（F2关闭）")
        : QStringLiteral("开发校准模式已关闭（F2开启）");
    qInfo().noquote() << message;
    QToolTip::showText(
        viewport()->mapToGlobal(QPoint(viewport()->width() / 2, 24)),
        message,
        viewport(),
        QRect(),
        1800);
}

void MapView::updateDevelopmentLayerVisibility()
{
    if (m_debugGridGroup != nullptr) {
        m_debugGridGroup->setVisible(m_developmentMode);
    }
    if (m_previewLineGroup != nullptr) {
        m_previewLineGroup->setVisible(m_developmentMode);
    }
    if (m_transferPreviewGroup != nullptr) {
        m_transferPreviewGroup->setVisible(m_developmentMode);
    }
    for (CalibrationPointItem *point : m_calibrationPoints) {
        point->setVisible(m_developmentMode);
    }
    if (m_cityLabelGroup != nullptr) {
        m_cityLabelGroup->setVisible(m_developmentMode);
    }
    // Formal StationItem instances must receive their own hover and click events.
    // Development visibility still controls only the calibration layer itself.
    setInteractive(true);
}

void MapView::showCoordinateFeedback(
    const QPointF &scenePosition,
    const QPoint &viewportPosition)
{
    const int x = qRound(scenePosition.x());
    const int y = qRound(scenePosition.y());
    const QString text = QStringLiteral("x=%1，y=%2").arg(x).arg(y);
    qInfo().noquote() << QStringLiteral("地图场景坐标：") + text;
    QToolTip::showText(
        viewport()->mapToGlobal(viewportPosition),
        text,
        viewport(),
        QRect(),
        1600);
}

CalibrationPointItem *MapView::calibrationPointAt(const QPoint &viewportPosition) const
{
    QGraphicsItem *item = itemAt(viewportPosition);
    while (item != nullptr) {
        if (auto *point = dynamic_cast<CalibrationPointItem *>(item)) {
            return point;
        }
        item = item->parentItem();
    }
    return nullptr;
}

int MapView::stationIdAt(const QPoint &viewportPosition) const
{
    const QList<QGraphicsItem *> candidates = items(viewportPosition);

    // Icons have semantic priority over labels. A label from a nearby station
    // can overlap an icon at low zoom; clicking the icon must still choose that
    // icon's station rather than the higher-z label.
    StationItem *nearestStationItem = nullptr;
    qreal nearestDistanceSquared = std::numeric_limits<qreal>::max();
    for (QGraphicsItem *candidate : candidates) {
        QGraphicsItem *item = candidate;
        while (item != nullptr) {
            if (auto *stationItem = dynamic_cast<StationItem *>(item)) {
                const QPointF itemCenter = stationItem->deviceTransform(
                    viewportTransform()).map(QPointF(0.0, 0.0));
                const qreal dx = itemCenter.x() - viewportPosition.x();
                const qreal dy = itemCenter.y() - viewportPosition.y();
                const qreal distanceSquared = dx * dx + dy * dy;
                if (distanceSquared < nearestDistanceSquared) {
                    nearestDistanceSquared = distanceSquared;
                    nearestStationItem = stationItem;
                }
                break;
            }
            item = item->parentItem();
        }
    }
    if (nearestStationItem != nullptr) return nearestStationItem->stationId();

    for (QGraphicsItem *candidate : candidates) {
        QGraphicsItem *item = candidate;
        while (item != nullptr) {
            if (auto *labelItem = dynamic_cast<StationLabelItem *>(item)) {
                return labelItem->stationId();
            }
            item = item->parentItem();
        }
    }
    return -1;
}

void MapView::fitMapToViewCover()
{
    if (scene() == nullptr
        || viewport() == nullptr
        || viewport()->width() <= 1
        || viewport()->height() <= 1) {
        return;
    }

    const QSize viewportSize = viewport()->size();
    const qreal scaleX = static_cast<qreal>(viewportSize.width())
        / m_logicalMapRect.width();
    const qreal scaleY = static_cast<qreal>(viewportSize.height())
        / m_logicalMapRect.height();

    m_fitScale = qMax(scaleX, scaleY);
    resetTransform();
    setTransform(QTransform::fromScale(m_fitScale, m_fitScale));
    centerOn(m_logicalMapRect.center());
    m_currentScale = m_fitScale;
    m_maxScale = m_fitScale * 3.0;
    emit viewScaleChanged(1.0);
}

void MapView::resetMapView()
{
    m_hasUserInteracted = false;
    fitMapToViewCover();
}

void MapView::zoomIn()
{
    applyZoomFactor(1.15, viewport()->rect().center());
}

void MapView::zoomOut()
{
    applyZoomFactor(1.0 / 1.15, viewport()->rect().center());
}

void MapView::applyZoomFactor(const qreal factor, const QPoint &viewportAnchor)
{
    const qreal nextScale = qBound(
        m_fitScale,
        m_currentScale * factor,
        m_maxScale);
    if (!qFuzzyCompare(nextScale, m_currentScale)) {
        // Anchor the zoom to the exact scene point under the pointer.  Relying only
        // on AnchorUnderMouse is not sufficient here because the view intentionally
        // hides its scroll bars and uses a cover-fit transform.
        const QPointF scenePointBeforeZoom = mapToScene(viewportAnchor);
        scale(nextScale / m_currentScale, nextScale / m_currentScale);
        const QPointF scenePointAfterZoom = mapToScene(viewportAnchor);
        const QPointF sceneDelta = scenePointBeforeZoom - scenePointAfterZoom;
        const QPointF sceneCenterAfterZoom = mapToScene(viewport()->rect().center());
        // centerOn is deliberate here: unlike transform translation, it keeps the
        // anchor correct even while both scroll bars are hidden.
        centerOn(sceneCenterAfterZoom + sceneDelta);
        m_currentScale = nextScale;
        m_hasUserInteracted = true;
        emit viewScaleChanged(m_currentScale / m_fitScale);
    }
}

QRectF MapView::logicalMapRect() const
{
    return m_logicalMapRect;
}

void MapView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (!m_hasUserInteracted) {
        fitMapToViewCover();
    }
}

void MapView::wheelEvent(QWheelEvent *event)
{
    if (event->angleDelta().y() == 0) {
        event->ignore();
        return;
    }

    applyZoomFactor(
        event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15,
        event->position().toPoint());

    event->accept();
}

void MapView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_pressPosition = event->pos();
        m_panMoved = false;
        if (m_developmentMode && calibrationPointAt(event->pos()) != nullptr) {
            m_interactingWithCalibrationPoint = true;
            QGraphicsView::mousePressEvent(event);
            return;
        }
        const int stationId = !m_developmentMode ? stationIdAt(event->pos()) : -1;
        if (stationId >= 0) {
            m_interactingWithStationItem = true;
            m_pressedStationId = stationId;
            m_stationPressPosition = event->pos();
            event->accept();
            return;
        }

        m_panning = true;
        m_lastPanPosition = event->pos();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    QGraphicsView::mousePressEvent(event);
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_interactingWithCalibrationPoint) {
        QGraphicsView::mouseMoveEvent(event);
        return;
    }
    if (m_interactingWithStationItem) {
        event->accept();
        return;
    }

    if (m_panning) {
        const QPoint offset = event->pos() - m_lastPanPosition;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - offset.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - offset.y());
        if (!offset.isNull()) {
            m_hasUserInteracted = true;
        }
        if ((event->pos() - m_pressPosition).manhattanLength() > 4) {
            m_panMoved = true;
        }
        m_lastPanPosition = event->pos();
        event->accept();
        return;
    }

    QGraphicsView::mouseMoveEvent(event);
}

void MapView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_interactingWithCalibrationPoint && event->button() == Qt::LeftButton) {
        QGraphicsView::mouseReleaseEvent(event);
        m_interactingWithCalibrationPoint = false;
        viewport()->setCursor(Qt::OpenHandCursor);
        return;
    }
    if (m_interactingWithStationItem && event->button() == Qt::LeftButton) {
        const int releasedStationId = stationIdAt(event->pos());
        const bool isClick = m_pressedStationId >= 0
            && releasedStationId == m_pressedStationId
            && (event->pos() - m_stationPressPosition).manhattanLength() <= 5;
        const int clickedStationId = m_pressedStationId;
        m_interactingWithStationItem = false;
        m_pressedStationId = -1;
        viewport()->setCursor(Qt::OpenHandCursor);
        if (isClick) emit stationClicked(clickedStationId);
        event->accept();
        return;
    }

    if (m_panning && event->button() == Qt::LeftButton) {
        m_panning = false;
        viewport()->setCursor(Qt::OpenHandCursor);
        if (m_developmentMode && !m_panMoved) {
            const QPointF scenePosition = mapToScene(event->pos());
            if (m_logicalMapRect.contains(scenePosition)) {
                showCoordinateFeedback(scenePosition, event->pos());
            }
        }
        event->accept();
        return;
    }

    QGraphicsView::mouseReleaseEvent(event);
}

void MapView::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        resetMapView();
        event->accept();
        return;
    }

    QGraphicsView::mouseDoubleClickEvent(event);
}
