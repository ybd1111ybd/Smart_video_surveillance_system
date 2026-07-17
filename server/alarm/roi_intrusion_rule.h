#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "alarm/alarm_event.h"
#include "common/video_frame.h"
#include "inference/detection.h"

namespace svss {

struct NormalizedRoi {
    std::string name = "center_intrusion_zone";
    float left = 0.25F;
    float top = 0.20F;
    float right = 0.75F;
    float bottom = 0.90F;
    std::string class_name = "person";
    int missing_grace_frames = 15;
};

class RoiIntrusionRule {
public:
    explicit RoiIntrusionRule(NormalizedRoi roi = {});

    std::vector<AlarmEvent> evaluate(const VideoFrame& frame,
                                     const std::vector<Detection>& detections);
    void reset();

private:
    bool isInside(const VideoFrame& frame, const Detection& detection) const;

    NormalizedRoi roi_;
    std::unordered_set<int> active_track_ids_;
    std::unordered_map<int, int> missing_frames_;
    std::uint64_t next_alarm_id_ = 1;
};

}  // namespace svss
