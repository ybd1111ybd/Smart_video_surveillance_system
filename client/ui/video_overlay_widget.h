#pragma once

#include <QImage>
#include <QWidget>

#include "overlay/overlay_mapper.h"

namespace svss::client {

class VideoOverlayWidget : public QWidget {
public:
    explicit VideoOverlayWidget(QWidget* parent = nullptr);

    void setFrameSize(OverlaySize frame_size);
    void setFrameImage(QImage image);
    void setOverlayItems(std::vector<OverlayItem> items);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    OverlaySize frame_size_{1280.0, 720.0};
    QImage frame_image_;
    std::vector<OverlayItem> items_;
};

}  // namespace svss::client
