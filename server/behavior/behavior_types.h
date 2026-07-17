#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace svss {

struct BehaviorCandidate {
    std::string type;
    double confidence = 0.0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

struct BehaviorAnalysis {
    std::int64_t job_id = 0;
    std::string request_id;
    std::string device_id;
    int camera_id = 0;
    std::string captured_at;
    std::string image_url;
    std::vector<BehaviorCandidate> candidates;
    bool mock = false;
};

enum class BehaviorTransition {
    None,
    Started,
    Ongoing,
    Recovered,
};

struct BehaviorRuleResult {
    BehaviorTransition transition = BehaviorTransition::None;
    std::string behavior_type;
    double confidence = 0.0;
};

std::string behaviorAnalysisJson(const BehaviorAnalysis& analysis);

}  // namespace svss
