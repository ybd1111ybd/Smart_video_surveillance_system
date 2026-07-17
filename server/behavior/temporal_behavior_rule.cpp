#include "behavior/temporal_behavior_rule.h"

#include <algorithm>

namespace svss {
namespace {

std::string stateKey(const BehaviorAnalysis& analysis, const std::string& type) {
    return analysis.device_id + ":" + std::to_string(analysis.camera_id) + ":" + type;
}

}  // namespace

TemporalBehaviorRule::TemporalBehaviorRule(int required_hits, int window_size,
                                           int clear_misses)
    : required_hits_(std::max(1, required_hits)),
      window_size_(std::max(required_hits_, window_size)),
      clear_misses_(std::max(1, clear_misses)) {}

std::vector<BehaviorRuleResult> TemporalBehaviorRule::observe(
    const BehaviorAnalysis& analysis) {
    std::vector<BehaviorRuleResult> results;
    for (const std::string type : {"smoking", "phone_call"}) {
        double confidence = 0.0;
        for (const auto& candidate : analysis.candidates) {
            if (candidate.type == type) confidence = std::max(confidence, candidate.confidence);
        }
        const bool hit = confidence > 0.0;
        auto& state = states_[stateKey(analysis, type)];
        state.window.push_back(hit);
        while (static_cast<int>(state.window.size()) > window_size_) state.window.pop_front();

        if (hit) {
            state.latest_confidence = confidence;
            state.consecutive_misses = 0;
        } else {
            ++state.consecutive_misses;
        }
        const int hits = static_cast<int>(
            std::count(state.window.begin(), state.window.end(), true));
        if (!state.active && hit && hits >= required_hits_) {
            state.active = true;
            results.push_back({BehaviorTransition::Started, type, confidence});
        } else if (state.active && hit) {
            results.push_back({BehaviorTransition::Ongoing, type, confidence});
        } else if (state.active && state.consecutive_misses >= clear_misses_) {
            state.active = false;
            state.window.clear();
            results.push_back({BehaviorTransition::Recovered, type,
                               state.latest_confidence});
        }
    }
    return results;
}

}  // namespace svss
