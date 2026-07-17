#include <iostream>
#include <string>
#include <vector>

#include "alarm/roi_intrusion_rule.h"
#include "tracking/byte_tracker.h"
#include "websocket/detection_publisher.h"

namespace {

svss::Detection person(float x1, float y1, float x2, float y2, float confidence) {
    svss::Detection detection;
    detection.class_id = 0;
    detection.class_name = "person";
    detection.confidence = confidence;
    detection.x1 = x1;
    detection.y1 = y1;
    detection.x2 = x2;
    detection.y2 = y2;
    return detection;
}

}  // namespace

int main() {
    svss::ByteTracker tracker;
    svss::RoiIntrusionRule rule;
    svss::DetectionPublisher publisher;
    svss::VideoFrame frame;
    frame.camera_id = 1;
    frame.width = 320;
    frame.height = 240;
    frame.pts_ms = 1000;

    auto first = tracker.update({person(120, 60, 180, 180, 0.90F)});
    if (first.size() != 1 || first[0].track_id < 0) {
        std::cerr << "Tracker failed to create a track\n";
        return 1;
    }
    const int track_id = first[0].track_id;
    const auto first_alarms = rule.evaluate(frame, first);
    if (first_alarms.size() != 1 || first_alarms[0].detection.track_id != track_id) {
        std::cerr << "ROI rule failed to emit the initial intrusion alarm\n";
        return 2;
    }

    frame.pts_ms = 1066;
    auto second = tracker.update({person(124, 62, 184, 182, 0.88F)});
    if (second.size() != 1 || second[0].track_id != track_id) {
        std::cerr << "Tracker failed to preserve the track ID\n";
        return 3;
    }
    if (!rule.evaluate(frame, second).empty()) {
        std::cerr << "ROI rule emitted a duplicate alarm while the track remained inside\n";
        return 4;
    }

    rule.evaluate(frame, {});
    if (!rule.evaluate(frame, second).empty()) {
        std::cerr << "ROI rule retriggered after a temporary missed frame\n";
        return 5;
    }

    svss::Detection outside = second.front();
    outside.x1 = 0;
    outside.x2 = 30;
    outside.y1 = 20;
    outside.y2 = 80;
    rule.evaluate(frame, {outside});
    const auto reentry = rule.evaluate(frame, second);
    if (reentry.size() != 1) {
        std::cerr << "ROI rule failed to emit an alarm after re-entry\n";
        return 6;
    }

    const std::string detection_json = publisher.buildDetectionMessage(frame, second);
    const std::string alarm_json = publisher.buildAlarmMessage(frame, reentry.front());
    if (detection_json.find("\"track_id\":" + std::to_string(track_id)) ==
            std::string::npos ||
        alarm_json.find("\"type\":\"alarm\"") == std::string::npos ||
        alarm_json.find("\"alarm_type\":\"intrusion\"") == std::string::npos) {
        std::cerr << "Published JSON did not contain tracking/alarm fields\n";
        return 7;
    }

    std::cout << "Tracking/alarm probe passed: track_id=" << track_id
              << ", alarm_id=" << reentry.front().alarm_id << '\n';
    return 0;
}
