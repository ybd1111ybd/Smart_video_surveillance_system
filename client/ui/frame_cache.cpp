#include "ui/frame_cache.h"

#include <cstdlib>
#include <limits>

namespace svss::client {

FrameCache::FrameCache(std::int64_t retention_ms, std::size_t max_frames)
    : retention_ms_(retention_ms), max_frames_(max_frames) {}

void FrameCache::push(CachedVideoFrame frame) {
    if (frame.image.isNull()) {
        return;
    }
    frames_.push_back(std::move(frame));
    prune();
}

std::optional<CachedVideoFrame> FrameCache::match(std::int64_t pts_ms,
                                                   std::int64_t sequence) const {
    if (frames_.empty()) {
        return std::nullopt;
    }

    const CachedVideoFrame* best = nullptr;
    std::int64_t best_distance = std::numeric_limits<std::int64_t>::max();
    if (pts_ms > 0) {
        for (const auto& frame : frames_) {
            if (frame.pts_ms <= 0) {
                continue;
            }
            const std::int64_t distance = std::llabs(frame.pts_ms - pts_ms);
            if (distance < best_distance) {
                best = &frame;
                best_distance = distance;
            }
        }
    }

    if (best == nullptr && sequence > 0) {
        for (const auto& frame : frames_) {
            const std::int64_t distance = std::llabs(frame.sequence - sequence);
            if (distance < best_distance) {
                best = &frame;
                best_distance = distance;
            }
        }
    }

    return best == nullptr ? std::optional<CachedVideoFrame>(frames_.back())
                           : std::optional<CachedVideoFrame>(*best);
}

void FrameCache::clear() {
    frames_.clear();
}

std::size_t FrameCache::size() const {
    return frames_.size();
}

void FrameCache::prune() {
    while (frames_.size() > max_frames_) {
        frames_.pop_front();
    }
    if (retention_ms_ <= 0 || frames_.empty() || frames_.back().pts_ms <= 0) {
        return;
    }
    const std::int64_t newest_pts = frames_.back().pts_ms;
    while (frames_.size() > 1 && frames_.front().pts_ms > 0 &&
           newest_pts >= frames_.front().pts_ms &&
           newest_pts - frames_.front().pts_ms > retention_ms_) {
        frames_.pop_front();
    }
}

}  // namespace svss::client
