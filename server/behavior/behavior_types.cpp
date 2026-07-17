#include "behavior/behavior_types.h"

#include <sstream>

#include "common/json_utils.h"

namespace svss {

std::string behaviorAnalysisJson(const BehaviorAnalysis& analysis) {
    std::ostringstream output;
    output << "{\"request_id\":\"" << jsonEscape(analysis.request_id)
           << "\",\"job_id\":" << analysis.job_id
           << ",\"device_id\":\"" << jsonEscape(analysis.device_id)
           << "\",\"camera_id\":" << analysis.camera_id
           << ",\"captured_at\":\"" << jsonEscape(analysis.captured_at)
           << "\",\"image_url\":\"" << jsonEscape(analysis.image_url)
           << "\",\"behaviors\":[";
    for (std::size_t index = 0; index < analysis.candidates.size(); ++index) {
        const auto& candidate = analysis.candidates[index];
        if (index != 0) output << ',';
        output << "{\"type\":\"" << jsonEscape(candidate.type)
               << "\",\"confidence\":" << candidate.confidence
               << ",\"bbox\":[" << candidate.x << ',' << candidate.y << ','
               << candidate.width << ',' << candidate.height << "]}";
    }
    output << "],\"mock\":" << (analysis.mock ? "true" : "false") << '}';
    return output.str();
}

}  // namespace svss
