#include "http/image_job_http_server.h"

#include <chrono>
#include <charconv>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <thread>
#include <vector>

#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <opencv2/imgcodecs.hpp>

#include "common/json_utils.h"
#include "http/multipart_form_data.h"
#include "http/image_job_request_handler.h"
#include "jobs/analysis_job_service.h"
#include "persistence/sqlite_behavior_repository.h"

namespace svss {
namespace {

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = net::ip::tcp;

using StringRequest = ImageJobStringRequest;
using StringResponse = ImageJobStringResponse;

constexpr auto kConnectionTimeout = std::chrono::seconds(15);

StringResponse jsonResponse(http::status status, unsigned version, const std::string& body) {
    StringResponse response{status, version};
    response.set(http::field::server, "svss-image-job-server");
    response.set(http::field::content_type, "application/json");
    response.set(http::field::cache_control, "no-store");
    response.keep_alive(false);
    response.body() = body;
    response.prepare_payload();
    return response;
}

StringResponse successResponse(http::status status, unsigned version,
                               const std::string& data,
                               const std::string& message = "success") {
    return jsonResponse(status, version,
        "{\"version\":\"1.0\",\"code\":\"OK\",\"message\":\"" +
        jsonEscape(message) + "\",\"data\":" + data + "}");
}

StringResponse errorResponse(http::status status, unsigned version, const std::string& code,
                             const std::string& message) {
    return jsonResponse(status, version,
        "{\"version\":\"1.0\",\"code\":\"" + jsonEscape(code) +
        "\",\"message\":\"" + jsonEscape(message) + "\",\"data\":null}");
}

void serveConnection(tcp::socket socket,
                     std::shared_ptr<AnalysisJobService> service,
                     std::string device_token,
                     std::size_t max_image_bytes,
                     std::shared_ptr<SqliteBehaviorRepository> behavior_repository,
                     std::string web_root) {
    beast::tcp_stream stream(std::move(socket));
    beast::flat_buffer buffer;
    http::request_parser<http::string_body> parser;
    parser.body_limit(max_image_bytes + 64 * 1024);
    beast::error_code error;

    stream.expires_after(kConnectionTimeout);
    http::read(stream, buffer, parser, error);
    stream.expires_after(kConnectionTimeout);
    if (error) {
        auto response = errorResponse(
            error == http::error::body_limit ? http::status::payload_too_large
                                             : http::status::bad_request,
            11, "invalid_request", error.message());
        http::write(stream, response, error);
    } else {
        auto response = handleImageJobRequest(parser.get(), service, device_token,
                                              max_image_bytes, behavior_repository,
                                              web_root);
        http::write(stream, response, error);
    }
    stream.socket().shutdown(tcp::socket::shutdown_send, error);
}

StringResponse fileResponse(unsigned version, const std::string& path,
                            const std::string& content_type) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return errorResponse(http::status::not_found, version, "asset_not_found",
                                     "web asset is unavailable");
    StringResponse response{http::status::ok, version};
    response.set(http::field::server, "svss-image-job-server");
    response.set(http::field::content_type, content_type);
    response.set(http::field::cache_control, "no-store, max-age=0");
    response.set(http::field::pragma, "no-cache");
    response.set(http::field::expires, "0");
    response.body() = std::string(std::istreambuf_iterator<char>(input), {});
    response.prepare_payload();
    return response;
}

std::map<std::string, std::string> queryParameters(const std::string& target) {
    std::map<std::string, std::string> values;
    const auto question = target.find('?');
    if (question == std::string::npos) return values;
    std::size_t start = question + 1;
    while (start < target.size()) {
        const auto end = target.find('&', start);
        const auto equals = target.find('=', start);
        if (equals != std::string::npos && (end == std::string::npos || equals < end)) {
            values[target.substr(start, equals - start)] =
                target.substr(equals + 1, (end == std::string::npos ? target.size() : end) - equals - 1);
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return values;
}

std::string routePath(const std::string& target) {
    const auto question = target.find('?');
    return target.substr(0, question);
}

bool parseJsonNote(const std::string& body, std::string& note, std::string& error) {
    try {
        std::istringstream input(body);
        boost::property_tree::ptree tree;
        boost::property_tree::read_json(input, tree);
        note = tree.get<std::string>("note", "");
        if (note.size() > 500) {
            error = "note must not exceed 500 characters";
            return false;
        }
        return true;
    } catch (const std::exception&) {
        error = "request body must be a JSON object";
        return false;
    }
}

bool isSafeIdentifier(const std::string& value, std::size_t maximum_length) {
    if (value.empty() || value.size() > maximum_length) return false;
    for (const unsigned char character : value) {
        if (!(std::isalnum(character) || character == '-' || character == '_' ||
              character == '.' || character == ':')) return false;
    }
    return true;
}

std::optional<std::int64_t> parsePositiveInteger(const std::string& value) {
    std::int64_t number = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), number);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || number <= 0) {
        return std::nullopt;
    }
    return number;
}

std::string jobJson(const AnalysisJob& job) {
    std::ostringstream output;
    output << "{\"request_id\":\"" << jsonEscape(job.request_id)
           << "\",\"job_id\":" << job.id
           << ",\"device_id\":\"" << jsonEscape(job.device_id)
           << "\",\"camera_id\":" << job.camera_id
           << ",\"profile\":\"" << jsonEscape(job.profile)
           << "\",\"status\":\"" << analysisJobStatusName(job.status)
           << "\",\"captured_at\":\"" << jsonEscape(job.captured_at)
           << "\",\"trigger\":\"" << jsonEscape(job.trigger)
           << "\",\"created_at\":\"" << jsonEscape(job.created_at)
           << "\",\"updated_at\":\"" << jsonEscape(job.updated_at)
           << "\",\"completed_at\":";
    if (job.completed_at.empty()) output << "null";
    else output << '"' << jsonEscape(job.completed_at) << '"';
    output << ",\"image_url\":";
    if (job.image_path.empty()) output << "null";
    else output << "\"/api/v1/analysis/jobs/" << job.id << "/image\"";
    output << ",\"result\":" << (job.result_json.empty() ? "null" : job.result_json)
           << ",\"error_message\":";
    if (job.error_message.empty()) output << "null";
    else output << '"' << jsonEscape(job.error_message) << '"';
    output << '}';
    return output.str();
}

std::string jobPageJson(const std::vector<AnalysisJob>& jobs, int limit, int offset,
                        std::int64_t total) {
    std::ostringstream output;
    output << "{\"items\":[";
    for (std::size_t index = 0; index < jobs.size(); ++index) {
        if (index != 0) output << ',';
        output << jobJson(jobs[index]);
    }
    output << "],\"pagination\":{\"limit\":" << limit
           << ",\"offset\":" << offset
           << ",\"count\":" << jobs.size()
           << ",\"total\":" << total << "}}";
    return output.str();
}

bool authorized(const StringRequest& request, const std::string& token) {
    const auto iterator = request.find(http::field::authorization);
    if (iterator == request.end()) return false;
    return iterator->value() == "Bearer " + token;
}

std::map<std::string, MultipartPart> indexParts(const std::vector<MultipartPart>& parts,
                                                bool& duplicate) {
    std::map<std::string, MultipartPart> indexed;
    duplicate = false;
    for (const auto& part : parts) {
        if (!indexed.emplace(part.name, part).second) duplicate = true;
    }
    return indexed;
}

StringResponse handleCreate(const StringRequest& request,
                            const std::shared_ptr<AnalysisJobService>& service,
                            std::size_t max_image_bytes) {
    const auto boundary = multipartBoundary(std::string(request[http::field::content_type]));
    if (!boundary) {
        return errorResponse(http::status::unsupported_media_type, request.version(),
                             "invalid_content_type", "expected multipart/form-data");
    }
    std::vector<MultipartPart> parts;
    std::string parse_error;
    if (!parseMultipartFormData(request.body(), *boundary, parts, parse_error)) {
        return errorResponse(http::status::bad_request, request.version(), "invalid_multipart",
                             parse_error);
    }
    bool duplicate_field = false;
    auto fields = indexParts(parts, duplicate_field);
    if (duplicate_field) {
        return errorResponse(http::status::bad_request, request.version(), "duplicate_field",
                             "multipart fields must be unique");
    }
    static const std::vector<std::string> required{
        "image", "request_id", "device_id", "camera_id", "profile", "captured_at", "trigger"};
    for (const auto& name : required) {
        if (fields.find(name) == fields.end() || fields[name].body.empty()) {
            return errorResponse(http::status::bad_request, request.version(), "missing_field",
                                 "missing required field: " + name);
        }
    }

    const auto& image = fields["image"];
    if ((!image.content_type.empty() && image.content_type != "image/jpeg") ||
        image.body.size() < 4 || image.body.size() > max_image_bytes ||
        static_cast<unsigned char>(image.body[0]) != 0xff ||
        static_cast<unsigned char>(image.body[1]) != 0xd8 ||
        static_cast<unsigned char>(image.body[image.body.size() - 2]) != 0xff ||
        static_cast<unsigned char>(image.body.back()) != 0xd9) {
        return errorResponse(http::status::unprocessable_entity, request.version(),
                             "invalid_jpeg", "image must be a valid JPEG within the size limit");
    }
    const std::vector<unsigned char> encoded(image.body.begin(), image.body.end());
    const auto decoded = cv::imdecode(encoded, cv::IMREAD_UNCHANGED);
    if (decoded.empty() || decoded.cols <= 0 || decoded.rows <= 0 ||
        decoded.cols > 8192 || decoded.rows > 8192) {
        return errorResponse(http::status::unprocessable_entity, request.version(),
                             "invalid_jpeg", "JPEG decoding or dimensions are invalid");
    }

    const auto camera_id = parsePositiveInteger(fields["camera_id"].body);
    const auto& profile = fields["profile"].body;
    const auto& trigger = fields["trigger"].body;
    if (!camera_id || *camera_id > 2147483647 ||
        !isSafeIdentifier(fields["request_id"].body, 128) ||
        !isSafeIdentifier(fields["device_id"].body, 128) ||
        profile != "behavior_guard" ||
        (trigger != "periodic" && trigger != "manual") ||
        fields["captured_at"].body.size() > 40) {
        return errorResponse(http::status::bad_request, request.version(), "invalid_metadata",
                             "one or more metadata fields are invalid");
    }

    CreateAnalysisJobRequest create_request;
    create_request.metadata.request_id = fields["request_id"].body;
    create_request.metadata.device_id = fields["device_id"].body;
    create_request.metadata.camera_id = static_cast<int>(*camera_id);
    create_request.metadata.profile = profile;
    create_request.metadata.captured_at = fields["captured_at"].body;
    create_request.metadata.trigger = trigger;
    create_request.image = encoded;
    const auto submitted = service->submit(create_request);
    if (!submitted) {
        return errorResponse(http::status::internal_server_error, request.version(),
                             "job_create_failed", service->lastError());
    }

    const auto status = submitted->created ? http::status::accepted : http::status::ok;
    std::ostringstream output;
    output << "{\"request_id\":\"" << jsonEscape(submitted->job.request_id)
           << "\",\"job_id\":" << submitted->job.id
           << ",\"profile\":\"" << jsonEscape(submitted->job.profile)
           << "\",\"status\":\"" << analysisJobStatusName(submitted->job.status)
           << "\",\"created\":" << (submitted->created ? "true" : "false") << '}';
    return successResponse(status, request.version(), output.str(),
                           submitted->created ? "analysis job accepted" :
                                                "analysis job already exists");
}

}  // namespace

ImageJobStringResponse handleImageJobRequest(
    const ImageJobStringRequest& request,
    const std::shared_ptr<AnalysisJobService>& service,
    const std::string& token,
    std::size_t max_image_bytes,
    const std::shared_ptr<SqliteBehaviorRepository>& behavior_repository,
    const std::string& web_root) {
    const std::string target(request.target());
    const std::string path = routePath(target);
    if (request.method() == http::verb::get && target == "/health") {
        return successResponse(http::status::ok, request.version(),
                               "{\"status\":\"ok\",\"service\":\"image_job_server\"}");
    }
    if (request.method() == http::verb::get && !web_root.empty()) {
        if (path == "/" || path == "/index.html") {
            return fileResponse(request.version(), web_root + "/index.html", "text/html; charset=utf-8");
        }
        if (path == "/app.js") {
            return fileResponse(request.version(), web_root + "/app.js", "text/javascript; charset=utf-8");
        }
        if (path == "/api_contract.js") {
            return fileResponse(request.version(), web_root + "/api_contract.js", "text/javascript; charset=utf-8");
        }
        if (path == "/preview.html") {
            return fileResponse(request.version(), web_root + "/preview.html", "text/html; charset=utf-8");
        }
        if (path == "/styles.css") {
            return fileResponse(request.version(), web_root + "/styles.css", "text/css; charset=utf-8");
        }
    }
    if (!authorized(request, token)) {
        return errorResponse(http::status::unauthorized, request.version(), "unauthorized",
                             "a valid bearer token is required");
    }
    if (request.method() == http::verb::post && target == "/api/v1/analysis/jobs") {
        return handleCreate(request, service, max_image_bytes);
    }
    if (request.method() == http::verb::delete_ && path == "/api/v1/analysis/jobs") {
        const auto result = service->deleteUnprotectedTerminalJobs();
        if (!result.ok) {
            return errorResponse(http::status::internal_server_error, request.version(),
                                 "job_delete_failed", service->lastError());
        }
        std::ostringstream output;
        output << "{\"deleted\":" << result.deleted
               << ",\"protected\":" << result.protected_count
               << ",\"file_cleanup_failed\":" << result.file_cleanup_failed << '}';
        return successResponse(http::status::ok, request.version(), output.str(),
                               "terminal captures cleared");
    }
    if (request.method() == http::verb::get && path == "/api/v1/analysis/jobs") {
        const auto query = queryParameters(target);
        int limit = 8;
        int offset = 0;
        try {
            if (query.count("limit")) limit = std::stoi(query.at("limit"));
            if (query.count("offset")) offset = std::stoi(query.at("offset"));
        } catch (const std::exception&) {
            return errorResponse(http::status::bad_request, request.version(), "invalid_query",
                                 "limit and offset must be integers");
        }
        if (limit < 1 || limit > 100 || offset < 0) {
            return errorResponse(http::status::bad_request, request.version(), "invalid_query",
                                 "limit must be 1-100 and offset must be non-negative");
        }
        const auto total = service->countJobs();
        if (total < 0) {
            return errorResponse(http::status::internal_server_error, request.version(),
                                 "job_list_failed", service->lastError());
        }
        return successResponse(http::status::ok, request.version(),
                               jobPageJson(service->listRecent(limit, offset), limit, offset,
                                           total));
    }

    if (behavior_repository) {
        if (request.method() == http::verb::get && path == "/api/v1/dashboard/summary") {
            return successResponse(http::status::ok, request.version(), behavior_repository->summaryJson());
        }
        if (request.method() == http::verb::get && path == "/api/v1/devices") {
            return successResponse(http::status::ok, request.version(), behavior_repository->devicesJson());
        }
        if (request.method() == http::verb::delete_ && path == "/api/v1/alarms") {
            const auto deleted = behavior_repository->deleteAllAlarms();
            if (!deleted) {
                return errorResponse(http::status::internal_server_error, request.version(),
                                     "alarm_delete_failed", behavior_repository->lastError());
            }
            return successResponse(http::status::ok, request.version(),
                                   "{\"deleted\":" + std::to_string(*deleted) + "}",
                                   "all alarms deleted");
        }
        if (request.method() == http::verb::get && path == "/api/v1/alarms") {
            const auto query = queryParameters(target);
            const auto type = query.count("type") ? query.at("type") : "";
            const auto status = query.count("status") ? query.at("status") : "";
            int limit = 50;
            int offset = 0;
            try {
                if (query.count("limit")) limit = std::stoi(query.at("limit"));
                if (query.count("offset")) offset = std::stoi(query.at("offset"));
            } catch (const std::exception&) {
                return errorResponse(http::status::bad_request, request.version(), "invalid_query",
                                     "limit and offset must be integers");
            }
            if ((!type.empty() && type != "smoking" && type != "phone_call") ||
                (!status.empty() && status != "active" && status != "acknowledged" &&
                 status != "recovered" && status != "ignored")) {
                return errorResponse(http::status::bad_request, request.version(), "invalid_query",
                                     "alarm filters are invalid");
            }
            return successResponse(http::status::ok, request.version(),
                behavior_repository->listAlarmsJson(type, status, limit, offset));
        }
        static const std::string alarm_prefix = "/api/v1/alarms/";
        if (path.rfind(alarm_prefix, 0) == 0) {
            std::string suffix = path.substr(alarm_prefix.size());
            bool acknowledge = false;
            static const std::string action = "/acknowledge";
            if (suffix.size() > action.size() &&
                suffix.compare(suffix.size() - action.size(), action.size(), action) == 0) {
                acknowledge = true;
                suffix.resize(suffix.size() - action.size());
            }
            const auto alarm_id = parsePositiveInteger(suffix);
            if (!alarm_id) return errorResponse(http::status::bad_request, request.version(),
                                                "invalid_alarm_id", "alarm ID is invalid");
            if (request.method() == http::verb::delete_ && !acknowledge) {
                const auto deleted = behavior_repository->deleteAlarm(*alarm_id);
                if (!deleted) {
                    return errorResponse(http::status::internal_server_error, request.version(),
                                         "alarm_delete_failed", behavior_repository->lastError());
                }
                if (*deleted == 0) {
                    return errorResponse(http::status::not_found, request.version(),
                                         "alarm_not_found", "alarm does not exist");
                }
                return successResponse(http::status::ok, request.version(),
                                       "{\"deleted\":1}", "alarm deleted");
            }
            if (request.method() == http::verb::post && acknowledge) {
                std::string note;
                std::string parse_error;
                if (!parseJsonNote(request.body(), note, parse_error)) {
                    return errorResponse(http::status::bad_request, request.version(),
                                         "invalid_json", parse_error);
                }
                if (!behavior_repository->acknowledgeAlarm(*alarm_id, note)) {
                    return errorResponse(http::status::conflict, request.version(),
                                         "alarm_not_active", "only active alarms can be acknowledged");
                }
            } else if (request.method() != http::verb::get || acknowledge) {
                return errorResponse(http::status::method_not_allowed, request.version(),
                                     "method_not_allowed", "route does not accept this method");
            }
            const auto alarm = behavior_repository->alarmJson(*alarm_id);
            if (!alarm) return errorResponse(http::status::not_found, request.version(),
                                             "alarm_not_found", "alarm does not exist");
            return successResponse(http::status::ok, request.version(), *alarm);
        }
    }

    static const std::string prefix = "/api/v1/analysis/jobs/";
    if ((request.method() == http::verb::get || request.method() == http::verb::delete_) &&
        path.rfind(prefix, 0) == 0) {
        std::string suffix = path.substr(prefix.size());
        bool image_request = false;
        if (suffix.size() > 6 && suffix.compare(suffix.size() - 6, 6, "/image") == 0) {
            image_request = true;
            suffix.resize(suffix.size() - 6);
        }
        const auto job_id = parsePositiveInteger(suffix);
        if (!job_id) {
            return errorResponse(http::status::bad_request, request.version(), "invalid_job_id",
                                 "job ID must be a positive integer");
        }
        if (request.method() == http::verb::delete_) {
            if (image_request) {
                return errorResponse(http::status::method_not_allowed, request.version(),
                                     "method_not_allowed", "image route cannot be deleted directly");
            }
            const auto result = service->deleteById(*job_id);
            switch (result.status) {
                case AnalysisJobDeleteStatus::Deleted:
                    return successResponse(
                        http::status::ok, request.version(),
                        "{\"deleted\":1,\"file_cleanup_failed\":" +
                            std::string(result.file_cleanup_failed ? "1" : "0") + "}",
                        "capture deleted");
                case AnalysisJobDeleteStatus::NotFound:
                    return errorResponse(http::status::not_found, request.version(),
                                         "job_not_found", "analysis job does not exist");
                case AnalysisJobDeleteStatus::Protected:
                    return errorResponse(http::status::conflict, request.version(),
                                         "job_in_use",
                                         "capture is retained as alarm evidence");
                case AnalysisJobDeleteStatus::NotTerminal:
                    return errorResponse(http::status::conflict, request.version(),
                                         "job_not_terminal",
                                         "queued or running capture cannot be deleted");
                case AnalysisJobDeleteStatus::Failed:
                    return errorResponse(http::status::internal_server_error,
                                         request.version(), "job_delete_failed",
                                         service->lastError());
            }
        }
        const auto job = service->findById(*job_id);
        if (!job) {
            return errorResponse(http::status::not_found, request.version(), "job_not_found",
                                 "analysis job does not exist");
        }
        if (!image_request) return successResponse(http::status::ok, request.version(), jobJson(*job));
        if (job->image_path.empty()) {
            return errorResponse(http::status::not_found, request.version(), "image_not_found",
                                 "analysis image is unavailable");
        }
        std::ifstream input(job->image_path, std::ios::binary);
        if (!input) {
            return errorResponse(http::status::not_found, request.version(), "image_not_found",
                                 "analysis image is unavailable");
        }
        std::string image((std::istreambuf_iterator<char>(input)),
                          std::istreambuf_iterator<char>());
        StringResponse response{http::status::ok, request.version()};
        response.set(http::field::server, "svss-image-job-server");
        response.set(http::field::content_type, "image/jpeg");
        response.set(http::field::cache_control, "private, no-store");
        response.keep_alive(false);
        response.body() = std::move(image);
        response.prepare_payload();
        return response;
    }
    return errorResponse(http::status::not_found, request.version(), "not_found",
                         "route does not exist");
}

ImageJobHttpServer::ImageJobHttpServer(std::shared_ptr<AnalysisJobService> service,
                                       std::string host, unsigned short port,
                                       std::string device_token,
                                       std::size_t max_image_bytes,
                                       std::shared_ptr<SqliteBehaviorRepository> behavior_repository,
                                       std::string web_root)
    : service_(std::move(service)), host_(std::move(host)), port_(port),
      device_token_(std::move(device_token)), max_image_bytes_(max_image_bytes),
      behavior_repository_(std::move(behavior_repository)), web_root_(std::move(web_root)) {}

bool ImageJobHttpServer::run() {
    try {
        net::io_context io_context;
        tcp::acceptor acceptor(io_context,
                               tcp::endpoint(net::ip::make_address(host_), port_));
        std::cout << "Image job HTTP server listening on http://" << host_ << ':' << port_ << '\n';
        while (true) {
            tcp::socket socket(io_context);
            acceptor.accept(socket);
            std::thread(serveConnection, std::move(socket), service_, device_token_,
                        max_image_bytes_, behavior_repository_, web_root_).detach();
        }
    } catch (const std::exception& error) {
        last_error_ = error.what();
        return false;
    }
}

const std::string& ImageJobHttpServer::lastError() const {
    return last_error_;
}

}  // namespace svss
