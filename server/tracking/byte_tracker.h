#pragma once

#include <vector>

#include "inference/detection.h"

namespace svss {

struct ByteTrackerConfig {
    float high_confidence_threshold = 0.5F;
    float low_confidence_threshold = 0.1F;
    float high_match_iou_threshold = 0.3F;
    float low_match_iou_threshold = 0.2F;
    int max_lost_frames = 30;
};

// A lightweight ByteTrack-style two-stage association boundary. It assigns
// stable IDs now and can be replaced by the full Kalman/Hungarian backend
// without changing inference, alarm, or protocol code.
class ByteTracker {
public:
    explicit ByteTracker(ByteTrackerConfig config = {});

    std::vector<Detection> update(const std::vector<Detection>& detections);
    void reset();

private:
    struct Track {
        int id = -1;
        Detection last_detection;
        int lost_frames = 0;
    };

    void associate(std::vector<Detection>& output,
                   const std::vector<std::size_t>& detection_indices,
                   float iou_threshold,
                   std::vector<bool>& track_matched,
                   std::vector<bool>& detection_matched);

    ByteTrackerConfig config_;
    std::vector<Track> tracks_;
    int next_track_id_ = 1;
};

}  // namespace svss
