#include <csignal>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <map>
#include <string>
#include <thread>

#include "upload/image_upload_client.h"
#include "upload/upload_queue.h"

namespace {

volatile std::sig_atomic_t running = 1;

void stopHandler(int) {
    running = 0;
}

void usage() {
    std::cout << R"EOF(Usage:
  edge_image_uploader enqueue --image FILE --request-id ID --device-id ID
      --camera-id ID --profile PROFILE --captured-at TIME --trigger TRIGGER [queue options]
  edge_image_uploader drain --endpoint URL [upload and queue options]
  edge_image_uploader run --endpoint URL [upload and queue options]

Queue options:
  --queue-dir PATH       Default: /var/lib/smart_video/upload_queue
  --max-jobs COUNT       Default: 100
  --max-bytes BYTES      Default: 268435456
  --base-delay SECONDS   Default: 2
  --max-delay SECONDS    Default: 300

Upload options:
  --token TOKEN          Prefer EDGE_DEVICE_TOKEN instead of this option
  --connect-timeout SEC  Default: 5
  --io-timeout SEC       Default: 15
  --poll-seconds SEC     run mode default: 2
)EOF";
}

bool parseOptions(int argc, char** argv, int start,
                  std::map<std::string, std::string>& options) {
    for (int index = start; index < argc; index += 2) {
        if (index + 1 >= argc || std::string(argv[index]).rfind("--", 0) != 0) return false;
        options[argv[index]] = argv[index + 1];
    }
    return true;
}

std::string option(const std::map<std::string, std::string>& options,
                   const std::string& name, const std::string& fallback = {}) {
    const auto iterator = options.find(name);
    return iterator == options.end() ? fallback : iterator->second;
}

long long integerOption(const std::map<std::string, std::string>& options,
                        const std::string& name, long long fallback, bool& valid) {
    const auto value = option(options, name);
    if (value.empty()) return fallback;
    try {
        std::size_t consumed = 0;
        const auto parsed = std::stoll(value, &consumed);
        if (consumed != value.size() || parsed <= 0) valid = false;
        return parsed;
    } catch (...) {
        valid = false;
        return fallback;
    }
}

svss::edge::UploadQueueConfig queueConfig(
    const std::map<std::string, std::string>& options, bool& valid) {
    svss::edge::UploadQueueConfig config;
    config.directory = option(options, "--queue-dir", "/var/lib/smart_video/upload_queue");
    config.max_jobs = static_cast<std::size_t>(integerOption(options, "--max-jobs", 100, valid));
    config.max_bytes = static_cast<unsigned long long>(
        integerOption(options, "--max-bytes", 256LL * 1024LL * 1024LL, valid));
    config.base_retry_seconds = static_cast<int>(
        integerOption(options, "--base-delay", 2, valid));
    config.max_retry_seconds = static_cast<int>(
        integerOption(options, "--max-delay", 300, valid));
    if (config.base_retry_seconds > config.max_retry_seconds) valid = false;
    return config;
}

int printStats(const svss::edge::DrainStats& stats, std::size_t pending) {
    std::cout << "attempted=" << stats.attempted
              << " succeeded=" << stats.succeeded
              << " retry_scheduled=" << stats.retry_scheduled
              << " permanently_failed=" << stats.permanently_failed
              << " not_due=" << stats.not_due
              << " pending=" << pending << '\n';
    return stats.retry_scheduled > 0 ? 10 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h") {
        usage();
        return argc < 2 ? 2 : 0;
    }
    const std::string command = argv[1];
    std::map<std::string, std::string> options;
    if (!parseOptions(argc, argv, 2, options)) {
        std::cerr << "Options must be provided as --name value pairs\n";
        return 2;
    }
    bool valid = true;
    const auto config = queueConfig(options, valid);
    if (!valid) {
        std::cerr << "One or more numeric queue options are invalid\n";
        return 2;
    }
    svss::edge::UploadQueue queue(config);
    std::string error;
    if (!queue.initialize(error)) {
        std::cerr << error << '\n';
        return 3;
    }

    if (command == "enqueue") {
        svss::edge::UploadMetadata metadata;
        metadata.request_id = option(options, "--request-id");
        metadata.device_id = option(options, "--device-id");
        metadata.camera_id = static_cast<int>(integerOption(options, "--camera-id", 0, valid));
        metadata.profile = option(options, "--profile");
        metadata.captured_at = option(options, "--captured-at");
        metadata.trigger = option(options, "--trigger");
        const auto result = queue.enqueue(metadata, option(options, "--image"));
        if (!valid || !result.success) {
            std::cerr << (result.error.empty() ? "invalid enqueue arguments" : result.error) << '\n';
            return 4;
        }
        std::cout << (result.already_queued ? "Already queued: " : "Queued: ")
                  << result.job_directory << '\n';
        return 0;
    }

    if (command != "drain" && command != "run") {
        std::cerr << "Unknown command: " << command << '\n';
        usage();
        return 2;
    }
    const std::string endpoint = option(options, "--endpoint");
    const char* environment_token = std::getenv("EDGE_DEVICE_TOKEN");
    const std::string token = option(options, "--token",
                                     environment_token != nullptr ? environment_token : "");
    const int connect_timeout = static_cast<int>(
        integerOption(options, "--connect-timeout", 5, valid));
    const int io_timeout = static_cast<int>(integerOption(options, "--io-timeout", 15, valid));
    const int poll_seconds = static_cast<int>(integerOption(options, "--poll-seconds", 2, valid));
    if (!valid || endpoint.empty() || token.empty()) {
        std::cerr << "--endpoint and EDGE_DEVICE_TOKEN (or --token) are required\n";
        return 2;
    }
    svss::edge::ImageUploadClient client(connect_timeout, io_timeout);
    const auto upload = [&](const svss::edge::UploadMetadata& metadata,
                            const std::string& image_path) {
        const auto result = client.upload(endpoint, token, metadata, image_path);
        std::cout << "request_id=" << metadata.request_id
                  << " http_status=" << result.http_status
                  << " job_id=" << result.job_id
                  << " outcome=" << static_cast<int>(result.disposition);
        if (!result.error.empty()) std::cout << " error=" << result.error;
        std::cout << '\n';
        return result;
    };

    if (command == "drain") {
        const auto stats = queue.drain(upload, std::time(nullptr));
        return printStats(stats, queue.pendingCount());
    }

    std::signal(SIGINT, stopHandler);
    std::signal(SIGTERM, stopHandler);
    while (running) {
        const auto stats = queue.drain(upload, std::time(nullptr));
        if (stats.attempted > 0 || stats.permanently_failed > 0) {
            printStats(stats, queue.pendingCount());
        }
        for (int elapsed = 0; running && elapsed < poll_seconds; ++elapsed) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
    return 0;
}
