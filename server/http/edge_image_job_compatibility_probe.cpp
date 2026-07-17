#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

#include "http/image_job_request_handler.h"
#include "jobs/analysis_job_service.h"
#include "persistence/sqlite_job_repository.h"
#include "upload/image_upload_client.h"

int main() {
    namespace http = boost::beast::http;
    namespace net = boost::asio;
    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::temp_directory_path() /
                      ("svss-edge-server-compatibility-" + unique);
    std::filesystem::create_directories(root);
    const auto image_path = root / "capture.jpg";
    cv::Mat image(48, 64, CV_8UC3, cv::Scalar(10, 80, 150));
    if (!cv::imwrite(image_path.string(), image)) return 1;

    svss::edge::UploadMetadata metadata{
        "compatibility-request-1", "compatibility-device", 1,
        "behavior_guard", "2026-07-11 12:00:00.000", "periodic"};
    std::string host;
    std::string raw_request;
    std::string error;
    int port = 0;
    if (!svss::edge::ImageUploadClient::buildMultipartRequest(
            "http://127.0.0.1:8080/api/v1/analysis/jobs", "compatibility-token",
            metadata, image_path.string(), 1024 * 1024, host, port, raw_request, error)) return 2;

    http::request_parser<http::string_body> parser;
    parser.body_limit(2 * 1024 * 1024);
    boost::beast::flat_buffer request_buffer;
    const auto prepared = request_buffer.prepare(raw_request.size());
    net::buffer_copy(prepared, net::buffer(raw_request));
    request_buffer.commit(raw_request.size());
    boost::system::error_code parse_error;
    while (request_buffer.size() > 0 && !parser.is_done()) {
        parse_error.clear();
        const auto consumed = parser.put(request_buffer.data(), parse_error);
        request_buffer.consume(consumed);
        if (parse_error && parse_error != http::error::need_more) return 3;
        if (consumed == 0) return 3;
    }
    if (!parser.is_done()) {
        parse_error.clear();
        parser.put_eof(parse_error);
        if (parse_error) return 4;
    }
    if (!parser.is_done()) return 4;

    auto repository = std::make_shared<svss::SqliteJobRepository>((root / "jobs.db").string());
    if (!repository->open() || !repository->initializeSchema()) return 5;
    auto service = std::make_shared<svss::AnalysisJobService>(repository,
                                                              (root / "images").string());
    if (!service->start()) return 6;
    const auto response = svss::handleImageJobRequest(
        parser.get(), service, "compatibility-token", 1024 * 1024);
    if (response.result() != http::status::accepted || repository->countJobs() != 1) return 7;

    const std::string raw_response = "HTTP/1.1 " +
        std::to_string(response.result_int()) + " Accepted\r\nContent-Type: application/json\r\n\r\n" +
        response.body();
    const auto parsed_response = svss::edge::ImageUploadClient::parseHttpResponse(raw_response);
    if (parsed_response.disposition != svss::edge::UploadDisposition::Success ||
        parsed_response.job_id <= 0) return 8;

    service->stop();
    repository->close();
    std::filesystem::remove_all(root);
    std::cout << "Edge/server image job compatibility probe passed: multipart and response\n";
    return 0;
}
