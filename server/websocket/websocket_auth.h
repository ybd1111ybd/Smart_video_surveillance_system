#pragma once

#include <string>

namespace svss {

bool websocketRequestAuthorized(const std::string& target,
                                const std::string& authorization_header,
                                const std::string& expected_token);

}  // namespace svss
