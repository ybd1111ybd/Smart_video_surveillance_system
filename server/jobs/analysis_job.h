#pragma once

#include <cstdint>
#include <string>

namespace svss {

enum class AnalysisJobStatus {
    Queued,
    Running,
    Completed,
    Failed,
    Expired,
};

inline const char* analysisJobStatusName(AnalysisJobStatus status) {
    switch (status) {
        case AnalysisJobStatus::Queued:
            return "queued";
        case AnalysisJobStatus::Running:
            return "running";
        case AnalysisJobStatus::Completed:
            return "completed";
        case AnalysisJobStatus::Failed:
            return "failed";
        case AnalysisJobStatus::Expired:
            return "expired";
    }
    return "failed";
}

struct AnalysisJob {
    std::int64_t id = 0;
    std::string request_id;
    std::string device_id;
    int camera_id = 0;
    std::string profile;
    std::string captured_at;
    std::string trigger;
    std::string image_path;
    AnalysisJobStatus status = AnalysisJobStatus::Queued;
    std::string result_json;
    std::string error_message;
    std::string created_at;
    std::string updated_at;
    std::string completed_at;
};

struct NewAnalysisJob {
    std::string request_id;
    std::string device_id;
    int camera_id = 0;
    std::string profile;
    std::string captured_at;
    std::string trigger;
};

}  // namespace svss
