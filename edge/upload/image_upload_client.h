#pragma once

#include <cstddef>
#include <string>

namespace svss {
namespace edge {

struct UploadMetadata {
    std::string request_id;
    std::string device_id;
    int camera_id = 0;
    std::string profile;
    std::string captured_at;
    std::string trigger;
};

enum class UploadDisposition {
    Success,
    RetryableFailure,
    PermanentFailure,
};

struct UploadResult {
    UploadDisposition disposition = UploadDisposition::RetryableFailure;
    int http_status = 0;
    long long job_id = 0;
    std::string response_body;
    std::string error;
};

class ImageUploadClient {
public:
    ImageUploadClient(int connect_timeout_seconds = 5, int io_timeout_seconds = 15,
                      std::size_t max_image_bytes = 8 * 1024 * 1024);

    UploadResult upload(const std::string& endpoint, const std::string& bearer_token,
                        const UploadMetadata& metadata, const std::string& image_path) const;

    static bool buildMultipartRequest(const std::string& endpoint,
                                      const std::string& bearer_token,
                                      const UploadMetadata& metadata,
                                      const std::string& image_path,
                                      std::size_t max_image_bytes,
                                      std::string& host, int& port,
                                      std::string& request, std::string& error);
    static UploadResult parseHttpResponse(const std::string& response);

private:
    int connect_timeout_seconds_ = 5;
    int io_timeout_seconds_ = 15;
    std::size_t max_image_bytes_ = 0;
};

}  // namespace edge
}  // namespace svss
