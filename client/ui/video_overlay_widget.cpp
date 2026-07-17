#include "ui/video_overlay_widget.h"

#include <QPainter>
#include <QPen>

#include <algorithm>
#include <iterator>

namespace svss::client {

namespace {

QColor colorForClass(const std::string& class_name) {
    if (class_name == "person") {
        return QColor(42, 178, 86);
    }
    if (class_name == "car") {
        return QColor(50, 116, 220);
    }
    if (class_name == "bicycle") {
        return QColor(26, 170, 180);
    }
    if (class_name == "motorcycle") {
        return QColor(226, 176, 40);
    }
    return QColor(235, 235, 235);
}

QString itemLabel(const OverlayItem& item) {
    QString label = QString::fromStdString(item.class_name);
    if (item.track_id >= 0) {
        label += QStringLiteral(" #") + QString::number(item.track_id);
    }
    label += QStringLiteral(" ") + QString::number(item.confidence, 'f', 2);
    return label;
}

void drawPlaceholderFrame(QPainter& painter, const QRectF& video_rect) {
    static const QColor bars[] = {
        QColor(42, 55, 70),
        QColor(52, 82, 95),
        QColor(58, 75, 56),
        QColor(83, 70, 48),
        QColor(76, 56, 72),
        QColor(48, 67, 92),
    };

    const double bar_width = video_rect.width() / static_cast<double>(std::size(bars));
    for (std::size_t i = 0; i < std::size(bars); ++i) {
        const QRectF bar(video_rect.x() + static_cast<double>(i) * bar_width,
                         video_rect.y(),
                         bar_width + 1.0,
                         video_rect.height());
        painter.fillRect(bar, bars[i]);
    }

    painter.setPen(QPen(QColor(210, 215, 220, 42), 1.0));
    constexpr int grid_columns = 8;
    constexpr int grid_rows = 6;
    for (int column = 1; column < grid_columns; ++column) {
        const double x = video_rect.x() + video_rect.width() * column / grid_columns;
        painter.drawLine(QPointF(x, video_rect.y()),
                         QPointF(x, video_rect.y() + video_rect.height()));
    }
    for (int row = 1; row < grid_rows; ++row) {
        const double y = video_rect.y() + video_rect.height() * row / grid_rows;
        painter.drawLine(QPointF(video_rect.x(), y),
                         QPointF(video_rect.x() + video_rect.width(), y));
    }
}

}  // namespace

VideoOverlayWidget::VideoOverlayWidget(QWidget* parent) : QWidget(parent) {
    setMinimumSize(240, 180);
    setAutoFillBackground(false);
}

void VideoOverlayWidget::setFrameSize(OverlaySize frame_size) {
    frame_size_ = frame_size;
    update();
}

void VideoOverlayWidget::setFrameImage(QImage image) {
    frame_image_ = std::move(image);
    if (!frame_image_.isNull()) {
        frame_size_ = {static_cast<double>(frame_image_.width()),
                       static_cast<double>(frame_image_.height())};
    }
    update();
}

void VideoOverlayWidget::setOverlayItems(std::vector<OverlayItem> items) {
    items_ = std::move(items);
    update();
}

void VideoOverlayWidget::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), QColor(25, 27, 31));

    const OverlaySize viewport_size{static_cast<double>(width()), static_cast<double>(height())};
    const OverlayRect video_rect = computeVideoPlacement(frame_size_, viewport_size);
    const QRectF video_qrect(video_rect.x, video_rect.y, video_rect.width, video_rect.height);

    if (frame_image_.isNull()) {
        drawPlaceholderFrame(painter, video_qrect);
    } else {
        painter.drawImage(video_qrect, frame_image_);
    }
    painter.setPen(QPen(QColor(63, 68, 76), 1.0));
    painter.drawRect(video_qrect);

    const QFontMetrics metrics(painter.font());
    for (const auto& item : items_) {
        const QColor color = colorForClass(item.class_name);
        const QRectF box(item.rect.x, item.rect.y, item.rect.width, item.rect.height);
        if (box.width() <= 0.0 || box.height() <= 0.0) {
            continue;
        }

        painter.setPen(QPen(color, 2.0));
        painter.drawRect(box);

        const QString label = itemLabel(item);
        const int label_width = std::min(metrics.horizontalAdvance(label) + 10,
                                         std::max(24, static_cast<int>(box.width())));
        const int label_height = metrics.height() + 6;
        const double label_y = std::max(video_rect.y, box.y() - label_height);
        const QRectF label_rect(box.x(), label_y, label_width, label_height);

        QColor label_bg = color;
        label_bg.setAlpha(220);
        painter.fillRect(label_rect, label_bg);
        painter.setPen(Qt::black);
        painter.drawText(label_rect.adjusted(5, 0, -5, 0),
                         Qt::AlignVCenter | Qt::AlignLeft,
                         label);
    }
}

}  // namespace svss::client
