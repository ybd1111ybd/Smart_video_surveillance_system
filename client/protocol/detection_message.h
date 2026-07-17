#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace svss::client {

struct BoundingBox {
    double x = 0.0;
    double y = 0.0;
    double width = 0.0;
    double height = 0.0;
};

struct DetectedObject {
    int track_id = -1;
    int class_id = -1;
    std::string class_name;
    double confidence = 0.0;
    BoundingBox bbox;
};

struct FrameInfo {
    int width = 0;
    int height = 0;
    std::int64_t pts_ms = 0;
    std::int64_t sequence = 0;
};

struct DetectionMessage {
    std::string version;
    std::string type;
    int camera_id = -1;
    std::string timestamp;
    std::int64_t sequence = -1;
    FrameInfo frame;
    std::vector<DetectedObject> objects;
};

bool parseDetectionMessage(const std::string& json,
                           DetectionMessage& message,
                           std::string& error);

}  // namespace svss::client
