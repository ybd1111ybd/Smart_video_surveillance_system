#pragma once

#include <cstddef>
#include <memory>
#include <string>

#include <boost/beast/http.hpp>

namespace svss {

class AnalysisJobService;
class SqliteBehaviorRepository;

using ImageJobStringRequest = boost::beast::http::request<boost::beast::http::string_body>;
using ImageJobStringResponse = boost::beast::http::response<boost::beast::http::string_body>;

ImageJobStringResponse handleImageJobRequest(
    const ImageJobStringRequest& request,
    const std::shared_ptr<AnalysisJobService>& service,
    const std::string& device_token,
    std::size_t max_image_bytes,
    const std::shared_ptr<SqliteBehaviorRepository>& behavior_repository = nullptr,
    const std::string& web_root = "");

}  // namespace svss
