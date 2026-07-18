#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <boost/beast/http.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/core.hpp>

#include "http/image_job_request_handler.h"
#include "behavior/behavior_event_service.h"
#include "jobs/analysis_job_service.h"
#include "persistence/sqlite_behavior_repository.h"
#include "persistence/sqlite_job_repository.h"

namespace {

namespace http = boost::beast::http;

std::string multipartBody(const std::vector<unsigned char>& jpeg,
                          const std::string& request_id) {
    const std::string boundary = "svss-probe-boundary";
    std::string body;
    const auto field = [&](const std::string& name, const std::string& value) {
        body += "--" + boundary + "\r\nContent-Disposition: form-data; name=\"" +
                name + "\"\r\n\r\n" + value + "\r\n";
    };
    field("request_id", request_id);
    field("device_id", "probe-device");
    field("camera_id", "1");
    field("profile", "behavior_guard");
    field("captured_at", "2026-07-11 12:00:00.000");
    field("trigger", "periodic");
    body += "--" + boundary +
            "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"capture.jpg\""
            "\r\nContent-Type: image/jpeg\r\n\r\n";
    body.append(reinterpret_cast<const char*>(jpeg.data()), jpeg.size());
    body += "\r\n--" + boundary + "--\r\n";
    return body;
}

svss::ImageJobStringRequest postRequest(const std::vector<unsigned char>& jpeg,
                                        const std::string& request_id,
                                        bool authorized) {
    svss::ImageJobStringRequest request{http::verb::post, "/api/v1/analysis/jobs", 11};
    request.set(http::field::content_type,
                "multipart/form-data; boundary=svss-probe-boundary");
    if (authorized) request.set(http::field::authorization, "Bearer probe-token");
    request.body() = multipartBody(jpeg, request_id);
    request.prepare_payload();
    return request;
}

svss::ImageJobStringRequest getRequest(const std::string& target) {
    svss::ImageJobStringRequest request{http::verb::get, target, 11};
    request.set(http::field::authorization, "Bearer probe-token");
    return request;
}

svss::ImageJobStringRequest deleteRequest(const std::string& target) {
    svss::ImageJobStringRequest request{http::verb::delete_, target, 11};
    request.set(http::field::authorization, "Bearer probe-token");
    return request;
}

}  // namespace

int main() {
    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::temp_directory_path() /
                      ("svss-image-http-probe-" + unique);
    std::filesystem::create_directories(root);

    auto repository = std::make_shared<svss::SqliteJobRepository>((root / "jobs.db").string());
    if (!repository->open() || !repository->initializeSchema()) return 1;
    auto behavior_repository = std::make_shared<svss::SqliteBehaviorRepository>(
        (root / "jobs.db").string());
    if (!behavior_repository->open() || !behavior_repository->initializeSchema()) return 1;
    auto behavior_service = std::make_shared<svss::BehaviorEventService>(behavior_repository);
    auto service = std::make_shared<svss::AnalysisJobService>(repository,
                                                              (root / "images").string(),
                                                              behavior_service);
    if (!service->start()) return 2;

    cv::Mat image(48, 64, CV_8UC3, cv::Scalar(30, 90, 180));
    std::vector<unsigned char> jpeg;
    if (!cv::imencode(".jpg", image, jpeg)) return 3;

    const auto unauthorized = svss::handleImageJobRequest(
        postRequest(jpeg, "request-1", false), service, "probe-token", 1024 * 1024);
    if (unauthorized.result() != http::status::unauthorized ||
        unauthorized.body().find("\"version\":\"1.0\"") == std::string::npos ||
        unauthorized.body().find("\"code\":\"unauthorized\"") == std::string::npos) return 4;

    const auto created = svss::handleImageJobRequest(
        postRequest(jpeg, "request-1", true), service, "probe-token", 1024 * 1024);
    const auto duplicate = svss::handleImageJobRequest(
        postRequest(jpeg, "request-1", true), service, "probe-token", 1024 * 1024);
    if (created.result() != http::status::accepted ||
        duplicate.result() != http::status::ok || repository->countJobs() != 1 ||
        created.body().find("\"code\":\"OK\"") == std::string::npos ||
        created.body().find("\"data\":{") == std::string::npos ||
        created.body().find("\"created\":true") == std::string::npos ||
        duplicate.body().find("\"created\":false") == std::string::npos) return 5;

    const auto job = repository->findByRequest("probe-device", "request-1");
    if (!job) return 6;
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto current = repository->findById(job->id);
        if (current && current->status == svss::AnalysisJobStatus::Completed) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const auto query = svss::handleImageJobRequest(
        getRequest("/api/v1/analysis/jobs/" + std::to_string(job->id)),
        service, "probe-token", 1024 * 1024);
    if (query.result() != http::status::ok ||
        query.body().find("\"status\":\"completed\"") == std::string::npos ||
        query.body().find("\"behaviors\":[]") == std::string::npos ||
        query.body().find("\"image_url\":\"/api/v1/analysis/jobs/") == std::string::npos) return 7;

    const auto job_list = svss::handleImageJobRequest(
        getRequest("/api/v1/analysis/jobs?limit=1&offset=0"), service,
        "probe-token", 1024 * 1024);
    if (job_list.result() != http::status::ok ||
        job_list.body().find("\"request_id\":\"request-1\"") == std::string::npos ||
        job_list.body().find("\"pagination\":{\"limit\":1,\"offset\":0,\"count\":1,\"total\":1}") == std::string::npos) return 19;
    const auto invalid_job_list = svss::handleImageJobRequest(
        getRequest("/api/v1/analysis/jobs?limit=0"), service,
        "probe-token", 1024 * 1024);
    if (invalid_job_list.result() != http::status::bad_request ||
        invalid_job_list.body().find("\"code\":\"invalid_query\"") == std::string::npos) return 20;

    const auto image_response = svss::handleImageJobRequest(
        getRequest("/api/v1/analysis/jobs/" + std::to_string(job->id) + "/image"),
        service, "probe-token", 1024 * 1024);
    if (image_response.result() != http::status::ok ||
        image_response.body().size() != jpeg.size()) return 8;

    auto invalid = jpeg;
    invalid[0] = 0;
    const auto invalid_response = svss::handleImageJobRequest(
        postRequest(invalid, "request-invalid", true), service, "probe-token", 1024 * 1024);
    if (invalid_response.result() != http::status::unprocessable_entity ||
        repository->countJobs() != 1) return 9;

    const auto completed_job = repository->findById(job->id);
    if (!completed_job || completed_job->image_path.empty()) return 21;
    const auto deleted_capture = svss::handleImageJobRequest(
        deleteRequest("/api/v1/analysis/jobs/" + std::to_string(job->id)),
        service, "probe-token", 1024 * 1024, behavior_repository);
    if (deleted_capture.result() != http::status::ok ||
        deleted_capture.body().find("\"deleted\":1") == std::string::npos ||
        repository->findById(job->id) || std::filesystem::exists(completed_job->image_path)) return 22;
    const auto missing_capture = svss::handleImageJobRequest(
        deleteRequest("/api/v1/analysis/jobs/" + std::to_string(job->id)),
        service, "probe-token", 1024 * 1024, behavior_repository);
    if (missing_capture.result() != http::status::not_found) return 23;

    const auto smoking_one = svss::handleImageJobRequest(
        postRequest(jpeg, "mock-smoking-http-1", true), service, "probe-token", 1024 * 1024,
        behavior_repository);
    const auto smoking_two = svss::handleImageJobRequest(
        postRequest(jpeg, "mock-smoking-http-2", true), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (smoking_one.result() != http::status::accepted ||
        smoking_two.result() != http::status::accepted) return 10;
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto alarms = behavior_repository->listAlarmsJson("smoking", "active", 10, 0);
        if (alarms.find("\"id\":1") != std::string::npos) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    const auto alarm_list = svss::handleImageJobRequest(
        getRequest("/api/v1/alarms?type=smoking&status=active"), service,
        "probe-token", 1024 * 1024, behavior_repository);
    if (alarm_list.result() != http::status::ok ||
        alarm_list.body().find("\"behavior_type\":\"smoking\"") == std::string::npos ||
        alarm_list.body().find("\"pagination\":{") == std::string::npos) return 11;
    const auto alarm_detail = svss::handleImageJobRequest(
        getRequest("/api/v1/alarms/1"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (alarm_detail.result() != http::status::ok ||
        alarm_detail.body().find("\"detections\":[{") == std::string::npos ||
        alarm_detail.body().find("\"event_type\":\"started\"") == std::string::npos) return 12;
    const auto smoking_job_two = repository->findByRequest("probe-device", "mock-smoking-http-2");
    if (!smoking_job_two) return 24;
    const auto protected_capture = svss::handleImageJobRequest(
        deleteRequest("/api/v1/analysis/jobs/" + std::to_string(smoking_job_two->id)),
        service, "probe-token", 1024 * 1024, behavior_repository);
    if (protected_capture.result() != http::status::conflict ||
        protected_capture.body().find("\"code\":\"job_in_use\"") == std::string::npos) return 25;
    const auto partially_cleared = svss::handleImageJobRequest(
        deleteRequest("/api/v1/analysis/jobs"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (partially_cleared.result() != http::status::ok ||
        partially_cleared.body().find("\"deleted\":1") == std::string::npos ||
        partially_cleared.body().find("\"protected\":1") == std::string::npos ||
        repository->countJobs() != 1) return 26;
    const auto devices = svss::handleImageJobRequest(
        getRequest("/api/v1/devices"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (devices.result() != http::status::ok ||
        devices.body().find("\"device_id\":\"probe-device\"") == std::string::npos) return 13;
    svss::ImageJobStringRequest acknowledge{http::verb::post,
        "/api/v1/alarms/1/acknowledge", 11};
    acknowledge.set(http::field::authorization, "Bearer probe-token");
    acknowledge.set(http::field::content_type, "application/json");
    acknowledge.body() = "{\"note\":\"verified by probe\"}";
    acknowledge.prepare_payload();
    const auto acknowledged = svss::handleImageJobRequest(
        acknowledge, service, "probe-token", 1024 * 1024, behavior_repository);
    if (acknowledged.result() != http::status::ok ||
        acknowledged.body().find("\"status\":\"acknowledged\"") == std::string::npos ||
        acknowledged.body().find("\"event_type\":\"acknowledged\"") == std::string::npos) return 14;

    svss::ImageJobStringRequest invalid_json{http::verb::post,
        "/api/v1/alarms/1/acknowledge", 11};
    invalid_json.set(http::field::authorization, "Bearer probe-token");
    invalid_json.set(http::field::content_type, "application/json");
    invalid_json.body() = "not-json";
    invalid_json.prepare_payload();
    const auto invalid_json_response = svss::handleImageJobRequest(
        invalid_json, service, "probe-token", 1024 * 1024, behavior_repository);
    if (invalid_json_response.result() != http::status::bad_request ||
        invalid_json_response.body().find("\"code\":\"invalid_json\"") == std::string::npos) return 15;

    const auto deleted = svss::handleImageJobRequest(
        deleteRequest("/api/v1/alarms/1"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (deleted.result() != http::status::ok ||
        deleted.body().find("\"deleted\":1") == std::string::npos ||
        behavior_repository->alarmJson(1)) return 16;
    const auto missing = svss::handleImageJobRequest(
        deleteRequest("/api/v1/alarms/1"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (missing.result() != http::status::not_found) return 17;
    const auto deleted_all = svss::handleImageJobRequest(
        deleteRequest("/api/v1/alarms"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (deleted_all.result() != http::status::ok ||
        deleted_all.body().find("\"deleted\":0") == std::string::npos) return 18;

    const auto cleared_captures = svss::handleImageJobRequest(
        deleteRequest("/api/v1/analysis/jobs"), service, "probe-token", 1024 * 1024,
        behavior_repository);
    if (cleared_captures.result() != http::status::ok ||
        cleared_captures.body().find("\"deleted\":1") == std::string::npos ||
        cleared_captures.body().find("\"protected\":0") == std::string::npos ||
        repository->countJobs() != 0 || std::filesystem::exists(smoking_job_two->image_path)) return 27;

    const auto web_root = root / "web";
    std::filesystem::create_directories(web_root);
    {
        std::ofstream index(web_root / "index.html");
        index << "<!doctype html><title>probe dashboard</title>";
    }
    const auto root_page = svss::handleImageJobRequest(
        getRequest("/"), service, "probe-token", 1024 * 1024,
        behavior_repository, web_root.string());
    const auto cache_busted_page = svss::handleImageJobRequest(
        getRequest("/?ui=probe"), service, "probe-token", 1024 * 1024,
        behavior_repository, web_root.string());
    if (root_page.result() != http::status::ok ||
        cache_busted_page.result() != http::status::ok ||
        root_page.body() != cache_busted_page.body() ||
        root_page[http::field::cache_control] != "no-store, max-age=0") return 28;

    service->stop();
    repository->close();
    behavior_repository->close();
    std::filesystem::remove_all(root);
    std::cout << "Image job HTTP probe passed: jobs, alarms, cleanup, uncached dashboard root\n";
    return 0;
}
