#include "alarm/roi_intrusion_rule.h"

#include <algorithm>

namespace svss {

RoiIntrusionRule::RoiIntrusionRule(NormalizedRoi roi) : roi_(std::move(roi)) {}

std::vector<AlarmEvent> RoiIntrusionRule::evaluate(
    const VideoFrame& frame,
    const std::vector<Detection>& detections) {
    std::unordered_set<int> currently_inside;
    std::unordered_set<int> currently_observed;
    std::vector<AlarmEvent> events;

    for (const auto& detection : detections) {
        if (detection.track_id < 0 || detection.class_name != roi_.class_name) {
            continue;
        }
        currently_observed.insert(detection.track_id);
        if (!isInside(frame, detection)) {
            continue;
        }

        currently_inside.insert(detection.track_id);
        missing_frames_[detection.track_id] = 0;
        if (active_track_ids_.find(detection.track_id) != active_track_ids_.end()) {
            continue;
        }
        active_track_ids_.insert(detection.track_id);

        AlarmEvent event;
        event.alarm_id = next_alarm_id_++;
        event.detection = detection;
        event.roi_name = roi_.name;
        events.push_back(std::move(event));
    }

    for (auto it = active_track_ids_.begin(); it != active_track_ids_.end();) {
        const int track_id = *it;
        if (currently_inside.find(track_id) != currently_inside.end()) {
            ++it;
            continue;
        }

        if (currently_observed.find(track_id) != currently_observed.end()) {
            missing_frames_.erase(track_id);
            it = active_track_ids_.erase(it);
            continue;
        }

        const int missing = ++missing_frames_[track_id];
        if (missing > roi_.missing_grace_frames) {
            missing_frames_.erase(track_id);
            it = active_track_ids_.erase(it);
            continue;
        }
        ++it;
    }
    return events;
}

void RoiIntrusionRule::reset() {
    active_track_ids_.clear();
    missing_frames_.clear();
    next_alarm_id_ = 1;
}

bool RoiIntrusionRule::isInside(const VideoFrame& frame,
                                const Detection& detection) const {
    if (frame.width <= 0 || frame.height <= 0) {
        return false;
    }

    const float anchor_x = (detection.x1 + detection.x2) * 0.5F /
                           static_cast<float>(frame.width);
    const float anchor_y = detection.y2 / static_cast<float>(frame.height);
    return anchor_x >= std::min(roi_.left, roi_.right) &&
           anchor_x <= std::max(roi_.left, roi_.right) &&
           anchor_y >= std::min(roi_.top, roi_.bottom) &&
           anchor_y <= std::max(roi_.top, roi_.bottom);
}

}  // namespace svss
