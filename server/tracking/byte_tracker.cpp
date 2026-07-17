#include "tracking/byte_tracker.h"

#include <algorithm>
#include <limits>

namespace svss {

namespace {

float intersectionOverUnion(const Detection& left, const Detection& right) {
    const float x1 = std::max(left.x1, right.x1);
    const float y1 = std::max(left.y1, right.y1);
    const float x2 = std::min(left.x2, right.x2);
    const float y2 = std::min(left.y2, right.y2);
    const float intersection = std::max(0.0F, x2 - x1) * std::max(0.0F, y2 - y1);
    const float left_area = std::max(0.0F, left.x2 - left.x1) *
                            std::max(0.0F, left.y2 - left.y1);
    const float right_area = std::max(0.0F, right.x2 - right.x1) *
                             std::max(0.0F, right.y2 - right.y1);
    const float union_area = left_area + right_area - intersection;
    return union_area > 0.0F ? intersection / union_area : 0.0F;
}

}  // namespace

ByteTracker::ByteTracker(ByteTrackerConfig config) : config_(config) {}

std::vector<Detection> ByteTracker::update(const std::vector<Detection>& detections) {
    std::vector<Detection> output = detections;
    std::vector<std::size_t> high_indices;
    std::vector<std::size_t> low_indices;
    for (std::size_t i = 0; i < output.size(); ++i) {
        output[i].track_id = -1;
        if (output[i].confidence >= config_.high_confidence_threshold) {
            high_indices.push_back(i);
        } else if (output[i].confidence >= config_.low_confidence_threshold) {
            low_indices.push_back(i);
        }
    }

    for (auto& track : tracks_) {
        ++track.lost_frames;
    }

    std::vector<bool> track_matched(tracks_.size(), false);
    std::vector<bool> detection_matched(output.size(), false);
    associate(output,
              high_indices,
              config_.high_match_iou_threshold,
              track_matched,
              detection_matched);
    associate(output,
              low_indices,
              config_.low_match_iou_threshold,
              track_matched,
              detection_matched);

    for (const std::size_t index : high_indices) {
        if (detection_matched[index]) {
            continue;
        }
        output[index].track_id = next_track_id_++;
        tracks_.push_back(Track{output[index].track_id, output[index], 0});
    }

    tracks_.erase(
        std::remove_if(tracks_.begin(),
                       tracks_.end(),
                       [this](const Track& track) {
                           return track.lost_frames > config_.max_lost_frames;
                       }),
        tracks_.end());
    return output;
}

void ByteTracker::reset() {
    tracks_.clear();
    next_track_id_ = 1;
}

void ByteTracker::associate(std::vector<Detection>& output,
                            const std::vector<std::size_t>& detection_indices,
                            float iou_threshold,
                            std::vector<bool>& track_matched,
                            std::vector<bool>& detection_matched) {
    while (true) {
        float best_iou = iou_threshold;
        std::size_t best_track = tracks_.size();
        std::size_t best_detection = output.size();

        for (std::size_t track_index = 0; track_index < tracks_.size(); ++track_index) {
            if (track_matched[track_index]) {
                continue;
            }
            for (const std::size_t detection_index : detection_indices) {
                if (detection_matched[detection_index] ||
                    tracks_[track_index].last_detection.class_id !=
                        output[detection_index].class_id) {
                    continue;
                }
                const float iou = intersectionOverUnion(
                    tracks_[track_index].last_detection, output[detection_index]);
                if (iou > best_iou) {
                    best_iou = iou;
                    best_track = track_index;
                    best_detection = detection_index;
                }
            }
        }

        if (best_track == tracks_.size()) {
            break;
        }

        output[best_detection].track_id = tracks_[best_track].id;
        tracks_[best_track].last_detection = output[best_detection];
        tracks_[best_track].lost_frames = 0;
        track_matched[best_track] = true;
        detection_matched[best_detection] = true;
    }
}

}  // namespace svss
