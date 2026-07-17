#pragma once

#include <cstddef>
#include <memory>
#include <string>

namespace svss {

class AnalysisJobService;
class SqliteBehaviorRepository;

class ImageJobHttpServer {
public:
    ImageJobHttpServer(std::shared_ptr<AnalysisJobService> service, std::string host,
                       unsigned short port, std::string device_token,
                       std::size_t max_image_bytes = 8 * 1024 * 1024,
                       std::shared_ptr<SqliteBehaviorRepository> behavior_repository = nullptr,
                       std::string web_root = "");

    bool run();
    const std::string& lastError() const;

private:
    std::shared_ptr<AnalysisJobService> service_;
    std::string host_;
    unsigned short port_ = 8080;
    std::string device_token_;
    std::size_t max_image_bytes_ = 0;
    std::shared_ptr<SqliteBehaviorRepository> behavior_repository_;
    std::string web_root_;
    std::string last_error_;
};

}  // namespace svss
