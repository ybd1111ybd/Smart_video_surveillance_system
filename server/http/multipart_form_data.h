#pragma once

#include <optional>
#include <string>
#include <vector>

namespace svss {

struct MultipartPart {
    std::string name;
    std::string filename;
    std::string content_type;
    std::string body;
};

std::optional<std::string> multipartBoundary(const std::string& content_type);
bool parseMultipartFormData(const std::string& body, const std::string& boundary,
                            std::vector<MultipartPart>& parts, std::string& error);

}  // namespace svss
