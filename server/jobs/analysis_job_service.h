#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "jobs/analysis_job.h"
#include "product/mock_analysis_pipeline.h"

namespace svss {

class BehaviorEventService;
class SqliteJobRepository;

struct CreateAnalysisJobRequest {
    NewAnalysisJob metadata;
    std::vector<unsigned char> image;
};

struct SubmitAnalysisJobResult {
    AnalysisJob job;
    bool created = false;
};

class AnalysisJobService {
public:
    AnalysisJobService(std::shared_ptr<SqliteJobRepository> repository,
                       std::string image_directory,
                       std::shared_ptr<BehaviorEventService> behavior_service = nullptr);
    ~AnalysisJobService();

    AnalysisJobService(const AnalysisJobService&) = delete;
    AnalysisJobService& operator=(const AnalysisJobService&) = delete;

    bool start();
    void stop();
    std::optional<SubmitAnalysisJobResult> submit(const CreateAnalysisJobRequest& request);
    std::optional<AnalysisJob> findById(std::int64_t job_id);
    std::vector<AnalysisJob> listRecent(int limit, int offset);
    AnalysisJobDeleteResult deleteById(std::int64_t job_id);
    AnalysisJobsDeleteResult deleteUnprotectedTerminalJobs();
    std::int64_t countJobs();
    std::string lastError() const;

private:
    void workerLoop();
    bool storeImage(std::int64_t job_id, const std::vector<unsigned char>& image,
                    std::string& stored_path);
    void setLastError(const std::string& error);

    std::shared_ptr<SqliteJobRepository> repository_;
    std::string image_directory_;
    std::shared_ptr<BehaviorEventService> behavior_service_;
    MockAnalysisPipeline pipeline_;
    std::mutex queue_mutex_;
    std::condition_variable queue_condition_;
    std::deque<std::int64_t> queue_;
    bool running_ = false;
    std::thread worker_;
    mutable std::mutex error_mutex_;
    std::string last_error_;
};

}  // namespace svss
