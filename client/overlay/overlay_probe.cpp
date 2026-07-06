#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "overlay/overlay_mapper.h"
#include "protocol/detection_message.h"

namespace {

bool closeEnough(double actual, double expected) {
    return std::fabs(actual - expected) < 0.001;
}

bool checkRect(const svss::client::OverlayRect& rect,
               double x,
               double y,
               double width,
               double height) {
    return closeEnough(rect.x, x) && closeEnough(rect.y, y) &&
           closeEnough(rect.width, width) && closeEnough(rect.height, height);
}

void printItems(const std::vector<svss::client::OverlayItem>& items) {
    for (const auto& item : items) {
        std::cout << "Overlay item: class=" << item.class_name
                  << ", confidence=" << item.confidence
                  << ", rect=(" << item.rect.x << "," << item.rect.y
                  << "," << item.rect.width << "," << item.rect.height << ")\n";
    }
}

}  // namespace

int main() {
    const std::string sample =
        R"({"version":"1.0","type":"detection","camera_id":1,"timestamp":"2026-07-02 03:01:28.933","sequence":1450,"payload":{"frame":{"width":1280,"height":720,"pts_ms":59320},"objects":[{"track_id":7,"class_id":0,"class_name":"person","confidence":0.91,"bbox":{"x":100.0,"y":50.0,"w":200.0,"h":300.0}},{"track_id":-1,"class_id":2,"class_name":"car","confidence":0.82,"bbox":{"x":1200.0,"y":650.0,"w":200.0,"h":200.0}},{"track_id":-1,"class_id":0,"class_name":"person","confidence":0.12,"bbox":{"x":-20.0,"y":-10.0,"w":10.0,"h":10.0}}]}})";

    svss::client::DetectionMessage message;
    std::string error;
    if (!svss::client::parseDetectionMessage(sample, message, error)) {
        std::cerr << "Parse failed: " << error << '\n';
        return 1;
    }

    const svss::client::OverlaySize exact_viewport{960.0, 540.0};
    const auto exact_items = svss::client::buildOverlayItems(message, exact_viewport);
    if (exact_items.size() != 2) {
        std::cerr << "Expected 2 valid overlay items, got " << exact_items.size() << '\n';
        return 2;
    }
    if (!checkRect(exact_items[0].rect, 75.0, 37.5, 150.0, 225.0)) {
        std::cerr << "Unexpected exact viewport person rect\n";
        return 3;
    }
    if (!checkRect(exact_items[1].rect, 900.0, 487.5, 60.0, 52.5)) {
        std::cerr << "Unexpected exact viewport clipped car rect\n";
        return 4;
    }

    const svss::client::OverlaySize letterbox_viewport{1024.0, 768.0};
    const auto video_rect =
        svss::client::computeVideoPlacement({1280.0, 720.0}, letterbox_viewport);
    if (!checkRect(video_rect, 0.0, 96.0, 1024.0, 576.0)) {
        std::cerr << "Unexpected letterbox video placement\n";
        return 5;
    }

    const auto letterbox_items = svss::client::buildOverlayItems(message, letterbox_viewport);
    if (letterbox_items.size() != 2 ||
        !checkRect(letterbox_items[0].rect, 80.0, 136.0, 160.0, 240.0)) {
        std::cerr << "Unexpected letterbox overlay mapping\n";
        return 6;
    }

    std::cout << "Overlay mapping probe passed: frame=" << message.frame.width
              << "x" << message.frame.height
              << ", exact_items=" << exact_items.size()
              << ", letterbox_video=(" << video_rect.x << "," << video_rect.y
              << "," << video_rect.width << "," << video_rect.height << ")\n";
    printItems(letterbox_items);
    return 0;
}
