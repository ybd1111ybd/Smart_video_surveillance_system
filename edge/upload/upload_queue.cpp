#include "upload/upload_queue.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <map>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace svss {
namespace edge {
namespace {

bool isSafeIdentifier(const std::string& value, std::size_t maximum) {
    if (value.empty() || value.size() > maximum) return false;
    for (const unsigned char character : value) {
        if (!(std::isalnum(character) || character == '-' || character == '_' ||
              character == '.' || character == ':')) return false;
    }
    return true;
}

bool isSingleLine(const std::string& value, std::size_t maximum) {
    return !value.empty() && value.size() <= maximum &&
           value.find('\n') == std::string::npos && value.find('\r') == std::string::npos;
}

bool makeDirectory(const std::string& path, std::string& error) {
    if (mkdir(path.c_str(), 0750) == 0 || errno == EEXIST) return true;
    error = "cannot create directory " + path + ": " + std::strerror(errno);
    return false;
}

bool makeDirectories(const std::string& path, std::string& error) {
    if (path.empty()) return false;
    std::string current;
    if (path[0] == '/') current = "/";
    std::size_t cursor = path[0] == '/' ? 1 : 0;
    while (cursor <= path.size()) {
        const auto slash = path.find('/', cursor);
        const auto part = path.substr(cursor, slash == std::string::npos ? slash
                                                                        : slash - cursor);
        if (!part.empty()) {
            if (!current.empty() && current.back() != '/') current += '/';
            current += part;
            if (!makeDirectory(current, error)) return false;
        }
        if (slash == std::string::npos) break;
        cursor = slash + 1;
    }
    return true;
}

bool isDirectory(const std::string& path) {
    struct stat status{};
    return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}

unsigned long long fileSize(const std::string& path) {
    struct stat status{};
    return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode)
               ? static_cast<unsigned long long>(status.st_size)
               : 0;
}

bool copyFile(const std::string& source, const std::string& destination,
              std::string& error) {
    std::ifstream input(source, std::ios::binary);
    std::ofstream output(destination, std::ios::binary | std::ios::trunc);
    if (!input || !output) {
        error = "cannot open image while copying into queue";
        return false;
    }
    output << input.rdbuf();
    if (!output) {
        error = "cannot copy image into queue";
        return false;
    }
    return true;
}

std::vector<std::string> listJobDirectories(const std::string& root) {
    std::vector<std::string> jobs;
    DIR* directory = opendir(root.c_str());
    if (directory == nullptr) return jobs;
    while (const auto* entry = readdir(directory)) {
        const std::string name = entry->d_name;
        if (name.size() <= 4 || name.compare(name.size() - 4, 4, ".job") != 0) continue;
        const std::string path = root + "/" + name;
        if (isDirectory(path)) jobs.push_back(path);
    }
    closedir(directory);
    std::sort(jobs.begin(), jobs.end());
    return jobs;
}

std::string baseName(const std::string& path) {
    const auto slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

void removeJobDirectory(const std::string& path) {
    unlink((path + "/image.jpg").c_str());
    unlink((path + "/metadata").c_str());
    unlink((path + "/metadata.tmp").c_str());
    unlink((path + "/failure.txt").c_str());
    rmdir(path.c_str());
}

bool validateMetadata(const UploadMetadata& metadata, std::string& error) {
    if (!isSafeIdentifier(metadata.request_id, 128) ||
        !isSafeIdentifier(metadata.device_id, 128) || metadata.camera_id <= 0 ||
        metadata.profile != "behavior_guard" ||
        (metadata.trigger != "periodic" && metadata.trigger != "manual") ||
        !isSingleLine(metadata.captured_at, 40)) {
        error = "upload metadata is invalid";
        return false;
    }
    return true;
}

}  // namespace

UploadQueue::UploadQueue(UploadQueueConfig config) : config_(std::move(config)) {}

bool UploadQueue::initialize(std::string& error) {
    if (config_.directory.empty() || config_.max_jobs == 0 || config_.max_bytes == 0 ||
        config_.base_retry_seconds <= 0 ||
        config_.base_retry_seconds > config_.max_retry_seconds) {
        error = "upload queue configuration is invalid";
        return false;
    }
    return makeDirectories(jobsDirectory(), error) &&
           makeDirectories(failedDirectory(), error);
}

EnqueueResult UploadQueue::enqueue(const UploadMetadata& metadata,
                                   const std::string& image_path) {
    std::string error;
    if (!initialize(error) || !validateMetadata(metadata, error)) {
        return {false, false, {}, error};
    }
    const std::string final_directory = jobsDirectory() + "/" + metadata.request_id + ".job";
    if (isDirectory(final_directory)) return {true, true, final_directory, {}};
    if (isDirectory(failedDirectory() + "/" + metadata.request_id + ".job")) {
        return {false, false, {}, "request_id already exists in permanent failure queue"};
    }

    const auto image_bytes = fileSize(image_path);
    if (image_bytes < 4) return {false, false, {}, "source JPEG is missing or empty"};
    if (totalJobCount() >= config_.max_jobs || queuedBytes() + image_bytes > config_.max_bytes) {
        return {false, false, {}, "upload queue capacity limit reached"};
    }

    const std::string temporary_directory = final_directory + ".tmp." +
                                            std::to_string(getpid());
    removeJobDirectory(temporary_directory);
    if (mkdir(temporary_directory.c_str(), 0750) != 0) {
        return {false, false, {}, "cannot create temporary queue job"};
    }
    if (!copyFile(image_path, temporary_directory + "/image.jpg", error)) {
        removeJobDirectory(temporary_directory);
        return {false, false, {}, error};
    }
    JobRecord job;
    job.metadata = metadata;
    job.directory = temporary_directory;
    if (!saveJob(job, error) || rename(temporary_directory.c_str(), final_directory.c_str()) != 0) {
        if (error.empty()) error = "cannot atomically publish queued job";
        removeJobDirectory(temporary_directory);
        return {false, false, {}, error};
    }
    return {true, false, final_directory, {}};
}

DrainStats UploadQueue::drain(const UploadFunction& upload, std::time_t now) {
    DrainStats stats;
    for (const auto& directory : listJobDirectories(jobsDirectory())) {
        JobRecord job;
        std::string error;
        if (!loadJob(directory, job, error)) {
            UploadResult invalid{UploadDisposition::PermanentFailure, 0, 0, {}, error};
            moveToFailed(job, invalid, error);
            ++stats.permanently_failed;
            continue;
        }
        if (job.next_attempt_at > now) {
            ++stats.not_due;
            continue;
        }
        ++stats.attempted;
        const auto result = upload(job.metadata, directory + "/image.jpg");
        if (result.disposition == UploadDisposition::Success) {
            removeJobDirectory(directory);
            ++stats.succeeded;
            continue;
        }
        if (result.disposition == UploadDisposition::PermanentFailure) {
            if (moveToFailed(job, result, error)) ++stats.permanently_failed;
            else ++stats.retry_scheduled;
            continue;
        }
        ++job.attempts;
        long long delay = config_.base_retry_seconds;
        for (int i = 1; i < job.attempts && delay < config_.max_retry_seconds; ++i) {
            delay = std::min<long long>(delay * 2, config_.max_retry_seconds);
        }
        job.next_attempt_at = now + delay;
        if (saveJob(job, error)) ++stats.retry_scheduled;
        else if (moveToFailed(job, result, error)) ++stats.permanently_failed;
    }
    return stats;
}

std::size_t UploadQueue::pendingCount() const {
    return listJobDirectories(jobsDirectory()).size();
}

bool UploadQueue::loadJob(const std::string& directory, JobRecord& job,
                          std::string& error) const {
    job.directory = directory;
    std::ifstream input(directory + "/metadata");
    if (!input) {
        error = "queued job metadata is unreadable";
        return false;
    }
    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        const auto equal = line.find('=');
        if (equal != std::string::npos) values[line.substr(0, equal)] = line.substr(equal + 1);
    }
    try {
        job.metadata.request_id = values.at("request_id");
        job.metadata.device_id = values.at("device_id");
        job.metadata.camera_id = std::stoi(values.at("camera_id"));
        job.metadata.profile = values.at("profile");
        job.metadata.captured_at = values.at("captured_at");
        job.metadata.trigger = values.at("trigger");
        job.attempts = std::stoi(values.at("attempts"));
        job.next_attempt_at = static_cast<std::time_t>(std::stoll(values.at("next_attempt_at")));
    } catch (...) {
        error = "queued job metadata is malformed";
        return false;
    }
    return validateMetadata(job.metadata, error) && job.attempts >= 0;
}

bool UploadQueue::saveJob(const JobRecord& job, std::string& error) const {
    const std::string temporary = job.directory + "/metadata.tmp";
    const std::string final = job.directory + "/metadata";
    std::ofstream output(temporary, std::ios::trunc);
    if (!output) {
        error = "cannot write queued job metadata";
        return false;
    }
    output << "request_id=" << job.metadata.request_id << '\n'
           << "device_id=" << job.metadata.device_id << '\n'
           << "camera_id=" << job.metadata.camera_id << '\n'
           << "profile=" << job.metadata.profile << '\n'
           << "captured_at=" << job.metadata.captured_at << '\n'
           << "trigger=" << job.metadata.trigger << '\n'
           << "attempts=" << job.attempts << '\n'
           << "next_attempt_at=" << static_cast<long long>(job.next_attempt_at) << '\n';
    output.close();
    if (!output || rename(temporary.c_str(), final.c_str()) != 0) {
        unlink(temporary.c_str());
        error = "cannot atomically update queued job metadata";
        return false;
    }
    return true;
}

bool UploadQueue::moveToFailed(const JobRecord& job, const UploadResult& result,
                               std::string& error) const {
    if (job.directory.empty() || !isDirectory(job.directory)) return false;
    std::ofstream failure(job.directory + "/failure.txt", std::ios::trunc);
    failure << "http_status=" << result.http_status << '\n'
            << "error=" << result.error << '\n';
    failure.close();
    const std::string destination = failedDirectory() + "/" + baseName(job.directory);
    removeJobDirectory(destination);
    if (rename(job.directory.c_str(), destination.c_str()) != 0) {
        error = "cannot move permanently failed job";
        return false;
    }
    return true;
}

std::size_t UploadQueue::queuedBytes() const {
    unsigned long long bytes = 0;
    for (const auto& directory : listJobDirectories(jobsDirectory())) {
        bytes += fileSize(directory + "/image.jpg");
    }
    for (const auto& directory : listJobDirectories(failedDirectory())) {
        bytes += fileSize(directory + "/image.jpg");
    }
    return static_cast<std::size_t>(bytes);
}

std::size_t UploadQueue::totalJobCount() const {
    return listJobDirectories(jobsDirectory()).size() +
           listJobDirectories(failedDirectory()).size();
}

std::string UploadQueue::jobsDirectory() const {
    return config_.directory + "/pending";
}

std::string UploadQueue::failedDirectory() const {
    return config_.directory + "/failed";
}

}  // namespace edge
}  // namespace svss
