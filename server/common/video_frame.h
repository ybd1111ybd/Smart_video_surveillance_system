#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace svss {

enum class PixelFormat {
    Unknown,
    Bgr24,
    Rgb24,
    Nv12,
    Yuv420p
};

struct VideoFrame {
    int camera_id = 0;
    int width = 0;
    int height = 0;
    int64_t pts_ms = 0;
    int64_t sequence = 0;
    PixelFormat pixel_format = PixelFormat::Unknown;
    std::vector<std::uint8_t> data;
};

}  // namespace svss
