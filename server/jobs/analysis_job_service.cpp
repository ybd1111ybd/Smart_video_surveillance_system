#include "jobs/analysis_job_service.h"

#include <filesystem>
#include <fstream>
#include <utility>

#include "behavior/behavior_event_service.h"
#include "persistence/sqlite_job_repository.h"

namespace svss {

AnalysisJobService::AnalysisJobService(std::shared_ptr<SqliteJobRepository> repository,
                                       std::string image_directory,
                                       std::shared_ptr<BehaviorEventService> behavior_service)
    : repository_(std::move(repository)), image_directory_(std::move(image_directory)),
      behavior_service_(std::move(behavior_service)) {}

AnalysisJobService::~AnalysisJobService() {
    stop();
}

bool AnalysisJobService::start() {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (running_) return true;
    if (!repository_) {
        setLastError("job repository is not configured");
        return false;
    }
    std::error_code ec;
    std::filesystem::create_directories(image_directory_, ec);
    if (ec) {
        setLastError("cannot create image directory: " + ec.message());
        return false;
    }
    for (const auto job_id : repository_->recoverPendingJobIds()) {
        queue_.push_back(job_id);
    }
    running_ = true;
    worker_ = std::thread(&AnalysisJobService::workerLoop, this);
    return true;
}

void AnalysisJobService::stop() {
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (!running_) return;
        running_ = false;
    }
    queue_condition_.notify_all();
    if (worker_.joinable()) worker_.join();
}

std::optional<SubmitAnalysisJobResult> AnalysisJobService::submit(
    const CreateAnalysisJobRequest& request) {
    bool created = false;
    auto job = repository_->createOrGet(request.metadata, created);
    if (!job) {
        setLastError(repository_->lastError());
        return std::nullopt;
    }
    if (!created) return SubmitAnalysisJobResult{*job, false};

    std::string stored_path;
    if (!storeImage(job->id, request.image, stored_path) ||
        !repository_->setImagePath(job->id, stored_path)) {
        const std::string error = lastError().empty() ? repository_->lastError() : lastError();
        repository_->markFailed(job->id, error);
        setLastError(error);
        return std::nullopt;
    }
    job->image_path = stored_path;

    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (!running_) {
            repository_->markFailed(job->id, "analysis worker is not running");
            setLastError("analysis worker is not running");
            return std::nullopt;
        }
        queue_.push_back(job->id);
    }
    queue_condition_.notify_one();
    return SubmitAnalysisJobResult{*job, true};
}

std::optional<AnalysisJob> AnalysisJobService::findById(std::int64_t job_id) {
    return repository_->findById(job_id);
}

std::vector<AnalysisJob> AnalysisJobService::listRecent(int limit, int offset) {
    return repository_->listRecent(limit, offset);
}

AnalysisJobDeleteResult AnalysisJobService::deleteById(std::int64_t job_id) {
    auto result = repository_->deleteById(job_id);
    if (result.status != AnalysisJobDeleteStatus::Deleted || result.image_path.empty()) {
        if (result.status == AnalysisJobDeleteStatus::Failed) setLastError(repository_->lastError());
        return result;
    }
    std::error_code ec;
    std::filesystem::remove(result.image_path, ec);
    result.file_cleanup_failed = static_cast<bool>(ec);
    if (ec) setLastError("cannot remove deleted job image: " + ec.message());
    return result;
}

AnalysisJobsDeleteResult AnalysisJobService::deleteUnprotectedTerminalJobs() {
    auto result = repository_->deleteUnprotectedTerminalJobs();
    if (!result.ok) {
        setLastError(repository_->lastError());
        return result;
    }
    for (const auto& image_path : result.image_paths) {
        if (image_path.empty()) continue;
        std::error_code ec;
        std::filesystem::remove(image_path, ec);
        if (ec) ++result.file_cleanup_failed;
    }
    if (result.file_cleanup_failed > 0) {
        setLastError("one or more deleted job images could not be removed");
    }
    return result;
}

std::int64_t AnalysisJobService::countJobs() {
    const auto count = repository_->countJobs();
    if (count < 0) setLastError(repository_->lastError());
    return count;
}

std::string AnalysisJobService::lastError() const {
    std::lock_guard<std::mutex> lock(error_mutex_);
    return last_error_;
}

void AnalysisJobService::workerLoop() {
    while (true) {
        std::int64_t job_id = 0;
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_condition_.wait(lock, [this] { return !running_ || !queue_.empty(); });
            if (!running_ && queue_.empty()) return;
            job_id = queue_.front();
            queue_.pop_front();
        }

        if (!repository_->markRunning(job_id)) continue;
        const auto job = repository_->findById(job_id);
        if (!job) {
            repository_->markFailed(job_id, "job disappeared before analysis");
            continue;
        }
        try {
            const auto result = pipeline_.analyze(*job);
            const auto result_json = behaviorAnalysisJson(result);
            if (!repository_->markCompleted(job_id, result_json)) {
                continue;
            }
            if (behavior_service_ && !behavior_service_->process(result)) {
                setLastError(behavior_service_->lastError());
            }
        } catch (const std::exception& error) {
            repository_->markFailed(job_id, error.what());
        }
    }
}

bool AnalysisJobService::storeImage(std::int64_t job_id,
                                    const std::vector<unsigned char>& image,
                                    std::string& stored_path) {
    const auto final_path = std::filesystem::path(image_directory_) /
                            (std::to_string(job_id) + ".jpg");
    const auto temporary_path = final_path.string() + ".tmp";
    {
        std::ofstream output(temporary_path, std::ios::binary | std::ios::trunc);
        if (!output) {
            setLastError("cannot open temporary image file");
            return false;
        }
        output.write(reinterpret_cast<const char*>(image.data()),
                     static_cast<std::streamsize>(image.size()));
        if (!output) {
            setLastError("cannot write image file");
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary_path, final_path, ec);
    if (ec) {
        std::filesystem::remove(temporary_path);
        setLastError("cannot publish image file: " + ec.message());
        return false;
    }
    stored_path = final_path.string();
    return true;
}

void AnalysisJobService::setLastError(const std::string& error) {
    std::lock_guard<std::mutex> lock(error_mutex_);
    last_error_ = error;
}

}  // namespace svss
