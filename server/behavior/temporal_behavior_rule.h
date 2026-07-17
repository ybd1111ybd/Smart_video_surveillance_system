#pragma once

#include <deque>
#include <map>
#include <string>
#include <vector>

#include "behavior/behavior_types.h"

namespace svss {

class TemporalBehaviorRule {
public:
    TemporalBehaviorRule(int required_hits = 2, int window_size = 3,
                         int clear_misses = 2);

    std::vector<BehaviorRuleResult> observe(const BehaviorAnalysis& analysis);

private:
    struct State {
        std::deque<bool> window;
        bool active = false;
        int consecutive_misses = 0;
        double latest_confidence = 0.0;
    };

    int required_hits_;
    int window_size_;
    int clear_misses_;
    std::map<std::string, State> states_;
};

}  // namespace svss
