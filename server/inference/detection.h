#pragma once

#include <string>

namespace svss {

struct Detection {
    int class_id = -1;
    std::string class_name;
    float confidence = 0.0F;
    float x1 = 0.0F;
    float y1 = 0.0F;
    float x2 = 0.0F;
    float y2 = 0.0F;
    int track_id = -1;
};

}  // namespace svss
