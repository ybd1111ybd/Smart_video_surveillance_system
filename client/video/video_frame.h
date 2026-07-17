#pragma once

#include <cstdint>
#include <vector>

namespace svss::client {

struct RgbVideoFrame {
    int width = 0;
    int height = 0;
    std::int64_t pts_ms = 0;
    std::vector<std::uint8_t> rgb24;
};

}  // namespace svss::client
