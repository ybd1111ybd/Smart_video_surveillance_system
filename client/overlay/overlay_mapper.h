#pragma once

#include <string>
#include <vector>

#include "protocol/detection_message.h"

namespace svss::client {

struct OverlaySize {
    double width = 0.0;
    double height = 0.0;
};

struct OverlayRect {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

struct OverlayItem {
    int track_id = -1;
    int class_id = -1;
    std::string class_name;
    double confidence = 0.0;
    OverlayRect rect;
};

OverlayRect computeVideoPlacement(OverlaySize frame_size, OverlaySize viewport_size);

std::vector<OverlayItem> buildOverlayItems(const DetectionMessage& message,
                                           OverlaySize viewport_size);

std::vector<OverlayItem> buildOverlayItemsForDisplay(
    const DetectionMessage& message,
    OverlaySize display_frame_size,
    OverlaySize viewport_size);

}  // namespace svss::client
