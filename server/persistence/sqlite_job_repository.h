#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "jobs/analysis_job.h"

struct sqlite3;

namespace svss {

class SqliteJobRepository {
public:
    explicit SqliteJobRepository(std::string database_path);
    ~SqliteJobRepository();

    SqliteJobRepository(const SqliteJobRepository&) = delete;
    SqliteJobRepository& operator=(const SqliteJobRepository&) = delete;

    bool open();
    void close();
    bool initializeSchema();

    std::optional<AnalysisJob> createOrGet(const NewAnalysisJob& input, bool& created);
    std::optional<AnalysisJob> findById(std::int64_t job_id);
    std::optional<AnalysisJob> findByRequest(const std::string& device_id,
                                             const std::string& request_id);
    std::vector<AnalysisJob> listRecent(int limit, int offset);
    AnalysisJobDeleteResult deleteById(std::int64_t job_id);
    AnalysisJobsDeleteResult deleteUnprotectedTerminalJobs();
    bool setImagePath(std::int64_t job_id, const std::string& image_path);
    bool markRunning(std::int64_t job_id);
    bool markCompleted(std::int64_t job_id, const std::string& result_json);
    bool markFailed(std::int64_t job_id, const std::string& error_message);
    std::int64_t countJobs();
    std::vector<std::int64_t> recoverPendingJobIds();

    std::string lastError() const;

private:
    std::optional<AnalysisJob> findByIdLocked(std::int64_t job_id);
    std::optional<AnalysisJob> findByRequestLocked(const std::string& device_id,
                                                   const std::string& request_id);
    bool executeLocked(const char* sql);
    void setLastErrorLocked(const std::string& message);

    std::string database_path_;
    sqlite3* database_ = nullptr;
    mutable std::mutex mutex_;
    std::string last_error_;
};

}  // namespace svss
