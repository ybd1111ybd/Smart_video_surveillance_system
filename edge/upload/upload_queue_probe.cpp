#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "upload/image_upload_client.h"
#include "upload/upload_queue.h"

namespace {

svss::edge::UploadMetadata metadata(const std::string& request_id) {
    return {request_id, "probe-device", 1, "behavior_guard",
            "2026-07-11 12:00:00.000", "periodic"};
}

}  // namespace

int main() {
    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::temp_directory_path() /
                      ("svss-upload-queue-probe-" + unique);
    std::filesystem::create_directories(root);
    const auto image = root / "capture.jpg";
    {
        std::ofstream output(image, std::ios::binary);
        const unsigned char jpeg[] = {0xff, 0xd8, 0xff, 0xd9};
        output.write(reinterpret_cast<const char*>(jpeg), sizeof(jpeg));
    }

    svss::edge::UploadQueueConfig config;
    config.directory = (root / "queue").string();
    config.max_jobs = 2;
    config.max_bytes = 1024;
    config.base_retry_seconds = 2;
    config.max_retry_seconds = 8;
    svss::edge::UploadQueue queue(config);

    const auto first = queue.enqueue(metadata("request-1"), image.string());
    const auto duplicate = queue.enqueue(metadata("request-1"), image.string());
    if (!first.success || first.already_queued || !duplicate.success ||
        !duplicate.already_queued || queue.pendingCount() != 1) return 1;

    int calls = 0;
    std::string observed_request_id;
    const auto recover = [&](const svss::edge::UploadMetadata& item, const std::string&) {
        ++calls;
        observed_request_id = item.request_id;
        if (calls == 1) {
            return svss::edge::UploadResult{svss::edge::UploadDisposition::RetryableFailure,
                                            503, 0, {}, "server offline"};
        }
        return svss::edge::UploadResult{svss::edge::UploadDisposition::Success,
                                        200, 42, "{\"job_id\":42}", {}};
    };
    const auto failed = queue.drain(recover, 100);
    const auto too_early = queue.drain(recover, 101);
    const auto recovered = queue.drain(recover, 102);
    if (failed.retry_scheduled != 1 || too_early.not_due != 1 ||
        recovered.succeeded != 1 || calls != 2 || observed_request_id != "request-1" ||
        queue.pendingCount() != 0) return 2;

    queue.enqueue(metadata("request-permanent"), image.string());
    const auto permanent = queue.drain(
        [](const svss::edge::UploadMetadata&, const std::string&) {
            return svss::edge::UploadResult{svss::edge::UploadDisposition::PermanentFailure,
                                            401, 0, {}, "bad token"};
        }, 200);
    if (permanent.permanently_failed != 1 || queue.pendingCount() != 0 ||
        !std::filesystem::is_directory(root / "queue/failed/request-permanent.job")) return 3;

    std::string host;
    std::string request;
    std::string error;
    int port = 0;
    if (!svss::edge::ImageUploadClient::buildMultipartRequest(
            "http://127.0.0.1:8080/api/v1/analysis/jobs", "token", metadata("request-http"),
            image.string(), 1024, host, port, request, error) || host != "127.0.0.1" ||
        port != 8080 || request.find("name=\"request_id\"\r\n\r\nrequest-http") ==
                            std::string::npos) return 4;
    const auto accepted = svss::edge::ImageUploadClient::parseHttpResponse(
        "HTTP/1.1 202 Accepted\r\nContent-Length: 12\r\n\r\n{\"job_id\":9}");
    const auto retry = svss::edge::ImageUploadClient::parseHttpResponse(
        "HTTP/1.1 503 Unavailable\r\n\r\n{}");
    const auto rejected = svss::edge::ImageUploadClient::parseHttpResponse(
        "HTTP/1.1 401 Unauthorized\r\n\r\n{}");
    if (accepted.disposition != svss::edge::UploadDisposition::Success ||
        accepted.job_id != 9 || retry.disposition !=
            svss::edge::UploadDisposition::RetryableFailure ||
        rejected.disposition != svss::edge::UploadDisposition::PermanentFailure) return 5;

    std::filesystem::remove_all(root);
    std::cout << "Upload queue probe passed: atomic enqueue, idempotent queueing, retry, "
                 "recovery, permanent failure, HTTP parsing\n";
    return 0;
}
