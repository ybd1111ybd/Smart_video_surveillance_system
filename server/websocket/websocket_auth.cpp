#include "websocket/websocket_auth.h"

#include <cctype>
#include <optional>

namespace svss {
namespace {

bool constantTimeEquals(const std::string& left, const std::string& right) {
    const std::size_t size = left.size() > right.size() ? left.size() : right.size();
    unsigned int difference = static_cast<unsigned int>(left.size() ^ right.size());
    for (std::size_t index = 0; index < size; ++index) {
        const unsigned char left_value = index < left.size() ? left[index] : 0;
        const unsigned char right_value = index < right.size() ? right[index] : 0;
        difference |= static_cast<unsigned int>(left_value ^ right_value);
    }
    return difference == 0;
}

int hexValue(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    value = static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    return -1;
}

std::optional<std::string> percentDecode(const std::string& value) {
    std::string decoded;
    decoded.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] != '%') {
            decoded.push_back(value[index] == '+' ? ' ' : value[index]);
            continue;
        }
        if (index + 2 >= value.size()) return std::nullopt;
        const int high = hexValue(value[index + 1]);
        const int low = hexValue(value[index + 2]);
        if (high < 0 || low < 0) return std::nullopt;
        decoded.push_back(static_cast<char>((high << 4) | low));
        index += 2;
    }
    return decoded;
}

std::optional<std::string> queryToken(const std::string& target) {
    const auto question = target.find('?');
    if (question == std::string::npos) return std::nullopt;
    std::size_t start = question + 1;
    while (start <= target.size()) {
        const auto end = target.find('&', start);
        const auto length = (end == std::string::npos ? target.size() : end) - start;
        const auto field = target.substr(start, length);
        const auto equals = field.find('=');
        if (equals != std::string::npos && field.substr(0, equals) == "access_token") {
            return percentDecode(field.substr(equals + 1));
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return std::nullopt;
}

}  // namespace

bool websocketRequestAuthorized(const std::string& target,
                                const std::string& authorization_header,
                                const std::string& expected_token) {
    if (expected_token.empty()) return true;
    constexpr const char* prefix = "Bearer ";
    if (authorization_header.rfind(prefix, 0) == 0 &&
        constantTimeEquals(authorization_header.substr(7), expected_token)) {
        return true;
    }
    const auto token = queryToken(target);
    return token && constantTimeEquals(*token, expected_token);
}

}  // namespace svss
