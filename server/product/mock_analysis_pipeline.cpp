#include "product/mock_analysis_pipeline.h"

namespace svss {

BehaviorAnalysis MockAnalysisPipeline::analyze(const AnalysisJob& job) const {
    BehaviorAnalysis result;
    result.job_id = job.id;
    result.request_id = job.request_id;
    result.device_id = job.device_id;
    result.camera_id = job.camera_id;
    result.captured_at = job.captured_at;
    result.image_url = "/api/v1/analysis/jobs/" + std::to_string(job.id) + "/image";
    result.mock = true;

    // Request IDs make the host-only probe deterministic until the real model adapter is added.
    if (job.request_id.find("mock-smoking") != std::string::npos ||
        job.request_id.find("mock-both") != std::string::npos) {
        result.candidates.push_back({"smoking", 0.91, 12, 18, 90, 120});
    }
    if (job.request_id.find("mock-phone") != std::string::npos ||
        job.request_id.find("mock-both") != std::string::npos) {
        result.candidates.push_back({"phone_call", 0.88, 96, 20, 84, 126});
    }
    return result;
}

}  // namespace svss
