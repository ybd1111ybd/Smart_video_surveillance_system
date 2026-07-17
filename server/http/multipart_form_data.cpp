#include "http/multipart_form_data.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace svss {
namespace {

std::string trim(std::string value) {
    const auto not_space = [](unsigned char character) { return !std::isspace(character); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char character) { return std::tolower(character); });
    return value;
}

std::string unquote(std::string value) {
    value = trim(std::move(value));
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

std::map<std::string, std::string> parseHeaders(const std::string& block) {
    std::map<std::string, std::string> headers;
    std::size_t cursor = 0;
    while (cursor < block.size()) {
        const auto end = block.find("\r\n", cursor);
        const auto line = block.substr(cursor, end == std::string::npos ? end : end - cursor);
        const auto separator = line.find(':');
        if (separator != std::string::npos) {
            headers[lower(trim(line.substr(0, separator)))] = trim(line.substr(separator + 1));
        }
        if (end == std::string::npos) break;
        cursor = end + 2;
    }
    return headers;
}

void parseDisposition(const std::string& value, MultipartPart& part) {
    std::size_t cursor = 0;
    while (cursor < value.size()) {
        const auto end = value.find(';', cursor);
        const auto token = trim(value.substr(cursor, end == std::string::npos ? end : end - cursor));
        const auto equal = token.find('=');
        if (equal != std::string::npos) {
            const auto key = lower(trim(token.substr(0, equal)));
            const auto parameter = unquote(token.substr(equal + 1));
            if (key == "name") part.name = parameter;
            if (key == "filename") part.filename = parameter;
        }
        if (end == std::string::npos) break;
        cursor = end + 1;
    }
}

}  // namespace

std::optional<std::string> multipartBoundary(const std::string& content_type) {
    std::istringstream stream(content_type);
    std::string token;
    bool multipart = false;
    while (std::getline(stream, token, ';')) {
        token = trim(std::move(token));
        if (!multipart) {
            multipart = lower(token) == "multipart/form-data";
            continue;
        }
        const auto equal = token.find('=');
        if (equal != std::string::npos && lower(trim(token.substr(0, equal))) == "boundary") {
            auto boundary = unquote(token.substr(equal + 1));
            if (!boundary.empty() && boundary.size() <= 70) return boundary;
        }
    }
    return std::nullopt;
}

bool parseMultipartFormData(const std::string& body, const std::string& boundary,
                            std::vector<MultipartPart>& parts, std::string& error) {
    parts.clear();
    const std::string delimiter = "--" + boundary;
    if (body.compare(0, delimiter.size(), delimiter) != 0) {
        error = "multipart body does not start with its boundary";
        return false;
    }

    std::size_t cursor = 0;
    while (cursor < body.size()) {
        if (body.compare(cursor, delimiter.size(), delimiter) != 0) {
            error = "malformed multipart boundary";
            return false;
        }
        cursor += delimiter.size();
        if (body.compare(cursor, 2, "--") == 0) return true;
        if (body.compare(cursor, 2, "\r\n") != 0) {
            error = "multipart boundary is not followed by CRLF";
            return false;
        }
        cursor += 2;

        const auto header_end = body.find("\r\n\r\n", cursor);
        if (header_end == std::string::npos) {
            error = "multipart part has no header terminator";
            return false;
        }
        const auto headers = parseHeaders(body.substr(cursor, header_end - cursor));
        const auto disposition = headers.find("content-disposition");
        if (disposition == headers.end()) {
            error = "multipart part has no content-disposition";
            return false;
        }

        MultipartPart part;
        parseDisposition(disposition->second, part);
        if (part.name.empty()) {
            error = "multipart part has no field name";
            return false;
        }
        const auto type = headers.find("content-type");
        if (type != headers.end()) part.content_type = lower(type->second);

        const auto data_start = header_end + 4;
        const auto next_boundary = body.find("\r\n" + delimiter, data_start);
        if (next_boundary == std::string::npos) {
            error = "multipart part has no closing boundary";
            return false;
        }
        part.body = body.substr(data_start, next_boundary - data_start);
        parts.push_back(std::move(part));
        cursor = next_boundary + 2;
    }

    error = "multipart body ended unexpectedly";
    return false;
}

}  // namespace svss
