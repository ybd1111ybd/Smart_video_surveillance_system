#include "overlay/overlay_mapper.h"

#include <algorithm>

namespace svss::client {

namespace {

bool hasPositiveArea(double width, double height) {
    return width > 0.0 && height > 0.0;
}

OverlayRect clampToFrame(const BoundingBox& bbox, OverlaySize frame_size) {
    const double left = std::clamp(bbox.x, 0.0, frame_size.width);
    const double top = std::clamp(bbox.y, 0.0, frame_size.height);
    const double right = std::clamp(bbox.x + bbox.width, 0.0, frame_size.width);
    const double bottom = std::clamp(bbox.y + bbox.height, 0.0, frame_size.height);

    OverlayRect rect;
    rect.x = left;
    rect.y = top;
    rect.width = std::max(0.0, right - left);
    rect.height = std::max(0.0, bottom - top);
    return rect;
}

OverlayRect mapToViewport(const OverlayRect& frame_rect,
                          OverlaySize frame_size,
                          const OverlayRect& video_rect) {
    const double scale_x = video_rect.width / frame_size.width;
    const double scale_y = video_rect.height / frame_size.height;

    OverlayRect rect;
    rect.x = video_rect.x + frame_rect.x * scale_x;
    rect.y = video_rect.y + frame_rect.y * scale_y;
    rect.width = frame_rect.width * scale_x;
    rect.height = frame_rect.height * scale_y;
    return rect;
}

}  // namespace

OverlayRect computeVideoPlacement(OverlaySize frame_size, OverlaySize viewport_size) {
    OverlayRect video_rect;
    if (!hasPositiveArea(frame_size.width, frame_size.height) ||
        !hasPositiveArea(viewport_size.width, viewport_size.height)) {
        return video_rect;
    }

    const double scale = std::min(viewport_size.width / frame_size.width,
                                  viewport_size.height / frame_size.height);
    video_rect.width = frame_size.width * scale;
    video_rect.height = frame_size.height * scale;
    video_rect.x = (viewport_size.width - video_rect.width) * 0.5;
    video_rect.y = (viewport_size.height - video_rect.height) * 0.5;
    return video_rect;
}

std::vector<OverlayItem> buildOverlayItems(const DetectionMessage& message,
                                           OverlaySize viewport_size) {
    const OverlaySize frame_size{static_cast<double>(message.frame.width),
                                 static_cast<double>(message.frame.height)};
    return buildOverlayItemsForDisplay(message, frame_size, viewport_size);
}

std::vector<OverlayItem> buildOverlayItemsForDisplay(
    const DetectionMessage& message,
    OverlaySize display_frame_size,
    OverlaySize viewport_size) {
    const OverlaySize analysis_frame_size{static_cast<double>(message.frame.width),
                                          static_cast<double>(message.frame.height)};
    const OverlayRect video_rect = computeVideoPlacement(display_frame_size, viewport_size);
    if (!hasPositiveArea(video_rect.width, video_rect.height)) {
        return {};
    }

    std::vector<OverlayItem> items;
    items.reserve(message.objects.size());
    for (const auto& object : message.objects) {
        const OverlayRect frame_rect = clampToFrame(object.bbox, analysis_frame_size);
        if (!hasPositiveArea(frame_rect.width, frame_rect.height)) {
            continue;
        }

        OverlayItem item;
        item.track_id = object.track_id;
        item.class_id = object.class_id;
        item.class_name = object.class_name;
        item.confidence = object.confidence;
        item.rect = mapToViewport(frame_rect, analysis_frame_size, video_rect);
        items.push_back(item);
    }
    return items;
}

}  // namespace svss::client
