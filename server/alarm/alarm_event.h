#pragma once

#include <cstdint>
#include <string>

#include "inference/detection.h"

namespace svss {

struct AlarmEvent {
    std::uint64_t alarm_id = 0;
    std::string alarm_type = "intrusion";
    std::string alarm_level = "high";
    Detection detection;
    std::string roi_name;
    std::string image_path;
    std::string status = "unhandled";
};

}  // namespace svss
