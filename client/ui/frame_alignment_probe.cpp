#include <iostream>
#include <string>

#include <QImage>

#include "overlay/overlay_mapper.h"
#include "protocol/detection_message.h"
#include "ui/frame_cache.h"

int main() {
    svss::client::FrameCache cache(3000, 3);
    for (int i = 1; i <= 4; ++i) {
        QImage image(640, 480, QImage::Format_RGB888);
        image.fill(QColor(i * 20, 0, 0));
        cache.push({image, 1000 + i * 100, i});
    }
    if (cache.size() != 3) {
        std::cerr << "Frame cache did not enforce max_frames\n";
        return 1;
    }

    const auto pts_match = cache.match(1290, 0);
    const auto sequence_match = cache.match(0, 2);
    if (!pts_match.has_value() || pts_match->pts_ms != 1300 ||
        !sequence_match.has_value() || sequence_match->sequence != 2) {
        std::cerr << "Frame cache did not select the nearest frame\n";
        return 2;
    }

    const std::string sample =
        R"({"version":"1.0","type":"detection","camera_id":1,"timestamp":"2026-07-11 10:00:00.000","sequence":20,"payload":{"frame":{"width":320,"height":240,"pts_ms":1290,"sequence":3},"objects":[{"track_id":5,"class_id":0,"class_name":"person","confidence":0.90,"bbox":{"x":80,"y":60,"w":80,"h":120}}]}})";
    svss::client::DetectionMessage detection;
    std::string error;
    if (!svss::client::parseDetectionMessage(sample, detection, error)) {
        std::cerr << "Detection parse failed: " << error << '\n';
        return 3;
    }

    const auto overlays = svss::client::buildOverlayItemsForDisplay(
        detection, {640.0, 480.0}, {800.0, 600.0});
    if (overlays.size() != 1 || overlays[0].track_id != 5 ||
        overlays[0].rect.width != 200.0 || overlays[0].rect.height != 300.0) {
        std::cerr << "Analysis-to-display coordinate mapping failed\n";
        return 4;
    }

    std::cout << "Frame alignment probe passed: cached=" << cache.size()
              << ", matched_pts=" << pts_match->pts_ms
              << ", track_id=" << overlays[0].track_id << '\n';
    return 0;
}
