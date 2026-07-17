#include "upload/image_upload_client.h"

#include <cerrno>
#include <chrono>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

#include <fcntl.h>
#include <netdb.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

namespace svss {
namespace edge {
namespace {

struct ParsedUrl {
    std::string host;
    int port = 80;
    std::string target;
};

bool parseUrl(const std::string& endpoint, ParsedUrl& parsed, std::string& error) {
    static const std::string prefix = "http://";
    if (endpoint.rfind(prefix, 0) != 0) {
        error = "only http:// endpoints are supported by the embedded client";
        return false;
    }
    const auto path_position = endpoint.find('/', prefix.size());
    const std::string authority = endpoint.substr(
        prefix.size(), path_position == std::string::npos ? std::string::npos
                                                          : path_position - prefix.size());
    parsed.target = path_position == std::string::npos ? "/" : endpoint.substr(path_position);
    const auto colon = authority.rfind(':');
    parsed.host = colon == std::string::npos ? authority : authority.substr(0, colon);
    if (colon != std::string::npos) {
        try {
            parsed.port = std::stoi(authority.substr(colon + 1));
        } catch (...) {
            error = "endpoint port is invalid";
            return false;
        }
    }
    if (parsed.host.empty() || parsed.port <= 0 || parsed.port > 65535 ||
        parsed.target.empty() || parsed.target[0] != '/') {
        error = "endpoint URL is invalid";
        return false;
    }
    if (parsed.host.find('\r') != std::string::npos ||
        parsed.host.find('\n') != std::string::npos ||
        parsed.target.find('\r') != std::string::npos ||
        parsed.target.find('\n') != std::string::npos) {
        error = "endpoint contains invalid control characters";
        return false;
    }
    return true;
}

bool readImage(const std::string& path, std::size_t maximum, std::string& image,
               std::string& error) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "cannot open JPEG: " + path;
        return false;
    }
    input.seekg(0, std::ios::end);
    const auto size = input.tellg();
    input.seekg(0, std::ios::beg);
    if (size < 4 || static_cast<unsigned long long>(size) > maximum) {
        error = "JPEG size is outside the configured limit";
        return false;
    }
    image.resize(static_cast<std::size_t>(size));
    input.read(&image[0], static_cast<std::streamsize>(image.size()));
    if (!input || static_cast<unsigned char>(image[0]) != 0xff ||
        static_cast<unsigned char>(image[1]) != 0xd8 ||
        static_cast<unsigned char>(image[image.size() - 2]) != 0xff ||
        static_cast<unsigned char>(image.back()) != 0xd9) {
        error = "file is not a complete JPEG";
        return false;
    }
    return true;
}

void appendField(std::string& body, const std::string& boundary,
                 const std::string& name, const std::string& value) {
    body += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"" + name +
            "\"\r\n\r\n" + value + "\r\n";
}

bool validMetadata(const UploadMetadata& metadata) {
    const auto safe_identifier = [](const std::string& value, std::size_t maximum) {
        if (value.empty() || value.size() > maximum) return false;
        for (const unsigned char character : value) {
            if (!(std::isalnum(character) || character == '-' || character == '_' ||
                  character == '.' || character == ':')) return false;
        }
        return true;
    };
    return safe_identifier(metadata.request_id, 128) &&
           safe_identifier(metadata.device_id, 128) && metadata.camera_id > 0 &&
           metadata.profile == "behavior_guard" &&
           (metadata.trigger == "periodic" || metadata.trigger == "manual") &&
           !metadata.captured_at.empty() &&
           metadata.captured_at.size() <= 40 &&
           metadata.captured_at.find('\r') == std::string::npos &&
           metadata.captured_at.find('\n') == std::string::npos;
}

long long extractJobId(const std::string& body) {
    const auto key = body.find("\"job_id\"");
    if (key == std::string::npos) return 0;
    const auto colon = body.find(':', key + 8);
    if (colon == std::string::npos) return 0;
    std::size_t cursor = colon + 1;
    while (cursor < body.size() && (body[cursor] == ' ' || body[cursor] == '\t')) ++cursor;
    long long value = 0;
    bool found = false;
    while (cursor < body.size() && body[cursor] >= '0' && body[cursor] <= '9') {
        found = true;
        value = value * 10 + (body[cursor] - '0');
        ++cursor;
    }
    return found ? value : 0;
}

bool connectWithTimeout(int socket_fd, const sockaddr* address, socklen_t length,
                        int timeout_seconds) {
    const int original_flags = fcntl(socket_fd, F_GETFL, 0);
    if (original_flags < 0 || fcntl(socket_fd, F_SETFL, original_flags | O_NONBLOCK) < 0) {
        return false;
    }
    const int result = connect(socket_fd, address, length);
    if (result < 0 && errno != EINPROGRESS) return false;
    if (result < 0) {
        fd_set writes;
        FD_ZERO(&writes);
        FD_SET(socket_fd, &writes);
        timeval timeout{timeout_seconds, 0};
        const int selected = select(socket_fd + 1, nullptr, &writes, nullptr, &timeout);
        if (selected <= 0) return false;
        int socket_error = 0;
        socklen_t error_length = sizeof(socket_error);
        if (getsockopt(socket_fd, SOL_SOCKET, SO_ERROR, &socket_error, &error_length) < 0 ||
            socket_error != 0) return false;
    }
    return fcntl(socket_fd, F_SETFL, original_flags) == 0;
}

bool sendAll(int socket_fd, const std::string& request) {
    std::size_t sent = 0;
    while (sent < request.size()) {
        const auto result = send(socket_fd, request.data() + sent, request.size() - sent,
                                 MSG_NOSIGNAL);
        if (result <= 0) return false;
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

}  // namespace

ImageUploadClient::ImageUploadClient(int connect_timeout_seconds, int io_timeout_seconds,
                                     std::size_t max_image_bytes)
    : connect_timeout_seconds_(connect_timeout_seconds),
      io_timeout_seconds_(io_timeout_seconds), max_image_bytes_(max_image_bytes) {}

UploadResult ImageUploadClient::upload(const std::string& endpoint,
                                       const std::string& bearer_token,
                                       const UploadMetadata& metadata,
                                       const std::string& image_path) const {
    std::string host;
    std::string request;
    std::string error;
    int port = 0;
    if (!buildMultipartRequest(endpoint, bearer_token, metadata, image_path,
                               max_image_bytes_, host, port, request, error)) {
        return {UploadDisposition::PermanentFailure, 0, 0, {}, error};
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* addresses = nullptr;
    const std::string port_text = std::to_string(port);
    const int lookup = getaddrinfo(host.c_str(), port_text.c_str(), &hints, &addresses);
    if (lookup != 0) {
        return {UploadDisposition::RetryableFailure, 0, 0, {},
                "DNS lookup failed: " + std::string(gai_strerror(lookup))};
    }

    int socket_fd = -1;
    for (auto* address = addresses; address != nullptr; address = address->ai_next) {
        socket_fd = socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (socket_fd < 0) continue;
        if (connectWithTimeout(socket_fd, address->ai_addr,
                               static_cast<socklen_t>(address->ai_addrlen),
                               connect_timeout_seconds_)) break;
        close(socket_fd);
        socket_fd = -1;
    }
    freeaddrinfo(addresses);
    if (socket_fd < 0) {
        return {UploadDisposition::RetryableFailure, 0, 0, {},
                "cannot connect to image job server"};
    }

    timeval timeout{io_timeout_seconds_, 0};
    setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(socket_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    if (!sendAll(socket_fd, request)) {
        close(socket_fd);
        return {UploadDisposition::RetryableFailure, 0, 0, {}, "HTTP send failed"};
    }

    std::string response;
    char buffer[4096];
    while (response.size() < 256 * 1024) {
        const auto received = recv(socket_fd, buffer, sizeof(buffer), 0);
        if (received == 0) break;
        if (received < 0) {
            close(socket_fd);
            return {UploadDisposition::RetryableFailure, 0, 0, {}, "HTTP receive failed"};
        }
        response.append(buffer, static_cast<std::size_t>(received));
    }
    close(socket_fd);
    return parseHttpResponse(response);
}

bool ImageUploadClient::buildMultipartRequest(const std::string& endpoint,
                                              const std::string& bearer_token,
                                              const UploadMetadata& metadata,
                                              const std::string& image_path,
                                              std::size_t max_image_bytes,
                                              std::string& host, int& port,
                                              std::string& request,
                                              std::string& error) {
    ParsedUrl url;
    if (!parseUrl(endpoint, url, error) || bearer_token.empty() ||
        bearer_token.find('\r') != std::string::npos ||
        bearer_token.find('\n') != std::string::npos || !validMetadata(metadata)) {
        if (error.empty()) error = "bearer token is empty or invalid";
        if (!validMetadata(metadata)) error = "upload metadata is invalid";
        return false;
    }
    std::string image;
    if (!readImage(image_path, max_image_bytes, image, error)) return false;
    const std::string boundary = "svss-edge-" + std::to_string(getpid()) + "-" +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::string body;
    appendField(body, boundary, "request_id", metadata.request_id);
    appendField(body, boundary, "device_id", metadata.device_id);
    appendField(body, boundary, "camera_id", std::to_string(metadata.camera_id));
    appendField(body, boundary, "profile", metadata.profile);
    appendField(body, boundary, "captured_at", metadata.captured_at);
    appendField(body, boundary, "trigger", metadata.trigger);
    body += "--" + boundary +
            "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"capture.jpg\""
            "\r\nContent-Type: image/jpeg\r\n\r\n";
    body += image;
    body += "\r\n--" + boundary + "--\r\n";

    std::ostringstream output;
    output << "POST " << url.target << " HTTP/1.1\r\n"
           << "Host: " << url.host << ':' << url.port << "\r\n"
           << "Authorization: Bearer " << bearer_token << "\r\n"
           << "Content-Type: multipart/form-data; boundary=" << boundary << "\r\n"
           << "Content-Length: " << body.size() << "\r\n"
           << "Connection: close\r\n\r\n";
    request = output.str() + body;
    host = url.host;
    port = url.port;
    return true;
}

UploadResult ImageUploadClient::parseHttpResponse(const std::string& response) {
    const auto first_space = response.find(' ');
    if (response.rfind("HTTP/1.", 0) != 0 || first_space == std::string::npos ||
        first_space + 4 > response.size()) {
        return {UploadDisposition::RetryableFailure, 0, 0, {}, "malformed HTTP response"};
    }
    int status = 0;
    try {
        status = std::stoi(response.substr(first_space + 1, 3));
    } catch (...) {
        return {UploadDisposition::RetryableFailure, 0, 0, {}, "malformed HTTP status"};
    }
    const auto body_position = response.find("\r\n\r\n");
    const std::string body = body_position == std::string::npos
                                 ? std::string{}
                                 : response.substr(body_position + 4);
    const long long job_id = extractJobId(body);
    if ((status == 200 || status == 202) && job_id > 0) {
        return {UploadDisposition::Success, status, job_id, body, {}};
    }
    if (status == 408 || status == 425 || status == 429 || status >= 500 || status == 0) {
        return {UploadDisposition::RetryableFailure, status, 0, body,
                "server returned a retryable response"};
    }
    return {UploadDisposition::PermanentFailure, status, 0, body,
            "server rejected the upload"};
}

}  // namespace edge
}  // namespace svss
