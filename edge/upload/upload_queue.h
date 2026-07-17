#pragma once

#include <cstddef>
#include <ctime>
#include <functional>
#include <string>

#include "upload/image_upload_client.h"

namespace svss {
namespace edge {

struct UploadQueueConfig {
    std::string directory;
    std::size_t max_jobs = 100;
    unsigned long long max_bytes = 256ULL * 1024ULL * 1024ULL;
    int base_retry_seconds = 2;
    int max_retry_seconds = 300;
};

struct EnqueueResult {
    bool success = false;
    bool already_queued = false;
    std::string job_directory;
    std::string error;
};

struct DrainStats {
    int attempted = 0;
    int succeeded = 0;
    int retry_scheduled = 0;
    int permanently_failed = 0;
    int not_due = 0;
};

using UploadFunction = std::function<UploadResult(const UploadMetadata&, const std::string&)>;

class UploadQueue {
public:
    explicit UploadQueue(UploadQueueConfig config);

    bool initialize(std::string& error);
    EnqueueResult enqueue(const UploadMetadata& metadata, const std::string& image_path);
    DrainStats drain(const UploadFunction& upload, std::time_t now);
    std::size_t pendingCount() const;

private:
    struct JobRecord {
        UploadMetadata metadata;
        int attempts = 0;
        std::time_t next_attempt_at = 0;
        std::string directory;
    };

    bool loadJob(const std::string& directory, JobRecord& job, std::string& error) const;
    bool saveJob(const JobRecord& job, std::string& error) const;
    bool moveToFailed(const JobRecord& job, const UploadResult& result,
                      std::string& error) const;
    std::size_t queuedBytes() const;
    std::size_t totalJobCount() const;
    std::string jobsDirectory() const;
    std::string failedDirectory() const;

    UploadQueueConfig config_;
};

}  // namespace edge
}  // namespace svss
