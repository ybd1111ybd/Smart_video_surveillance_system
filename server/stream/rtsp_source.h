#pragma once

#include <string>

namespace svss {

struct RtspSource {
    int camera_id = 0;
    std::string name;
    std::string url;
    bool enabled = true;
};

}  // namespace svss

