#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>

#include <QImage>

namespace svss::client {

struct CachedVideoFrame {
    QImage image;
    std::int64_t pts_ms = 0;
    std::int64_t sequence = 0;
};

class FrameCache {
public:
    explicit FrameCache(std::int64_t retention_ms = 3000,
                        std::size_t max_frames = 90);

    void push(CachedVideoFrame frame);
    std::optional<CachedVideoFrame> match(std::int64_t pts_ms,
                                          std::int64_t sequence) const;
    void clear();
    std::size_t size() const;

private:
    void prune();

    std::int64_t retention_ms_;
    std::size_t max_frames_;
    std::deque<CachedVideoFrame> frames_;
};

}  // namespace svss::client
