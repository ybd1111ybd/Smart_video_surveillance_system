#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "jobs/analysis_job_service.h"
#include "persistence/sqlite_job_repository.h"

namespace {

bool waitForCompletion(svss::AnalysisJobService& service, std::int64_t job_id,
                       svss::AnalysisJob& completed) {
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto job = service.findById(job_id);
        if (job && (job->status == svss::AnalysisJobStatus::Completed ||
                    job->status == svss::AnalysisJobStatus::Failed)) {
            completed = *job;
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

svss::CreateAnalysisJobRequest requestFor(const std::string& request_id) {
    svss::CreateAnalysisJobRequest request;
    request.metadata.request_id = request_id;
    request.metadata.device_id = "probe-device";
    request.metadata.camera_id = 1;
    request.metadata.profile = "behavior_guard";
    request.metadata.captured_at = "2026-07-11 12:00:00.000";
    request.metadata.trigger = "periodic";
    request.image = {0xff, 0xd8, 0xff, 0xd9};
    return request;
}

}  // namespace

int main() {
    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto root = std::filesystem::temp_directory_path() /
                      ("svss-image-job-probe-" + unique);
    std::filesystem::create_directories(root);

    auto repository = std::make_shared<svss::SqliteJobRepository>((root / "jobs.db").string());
    if (!repository->open() || !repository->initializeSchema()) {
        std::cerr << "Repository setup failed: " << repository->lastError() << '\n';
        return 1;
    }
    svss::AnalysisJobService service(repository, (root / "images").string());
    if (!service.start()) {
        std::cerr << "Service start failed: " << service.lastError() << '\n';
        return 2;
    }

    const auto first = service.submit(requestFor("mock-smoking-request-1"));
    const auto duplicate = service.submit(requestFor("mock-smoking-request-1"));
    const auto clean = service.submit(requestFor("clean-request-1"));
    if (!first || !duplicate || !clean || !first->created || duplicate->created ||
        !clean->created || first->job.id != duplicate->job.id ||
        repository->countJobs() != 2) {
        std::cerr << "Idempotent submission check failed\n";
        return 3;
    }

    svss::AnalysisJob first_result;
    svss::AnalysisJob clean_result;
    if (!waitForCompletion(service, first->job.id, first_result) ||
        !waitForCompletion(service, clean->job.id, clean_result) ||
        first_result.status != svss::AnalysisJobStatus::Completed ||
        clean_result.status != svss::AnalysisJobStatus::Completed ||
        first_result.result_json.find("\"type\":\"smoking\"") == std::string::npos ||
        clean_result.result_json.find("\"behaviors\":[]") == std::string::npos) {
        std::cerr << "Mock analysis completion check failed\n";
        return 4;
    }

    service.stop();

    bool recovery_created = false;
    const auto recovery_request = requestFor("mock-phone-recovery");
    const auto pending = repository->createOrGet(recovery_request.metadata, recovery_created);
    const auto recovery_image = root / "images" / "recovery.jpg";
    std::ofstream(recovery_image, std::ios::binary).write("jpeg", 4);
    if (!pending || !recovery_created ||
        !repository->setImagePath(pending->id, recovery_image.string()) ||
        !repository->markRunning(pending->id)) return 5;

    svss::AnalysisJobService recovered_service(repository, (root / "images").string());
    if (!recovered_service.start()) return 6;
    svss::AnalysisJob recovered_result;
    if (!waitForCompletion(recovered_service, pending->id, recovered_result) ||
        recovered_result.result_json.find("\"type\":\"phone_call\"") == std::string::npos) {
        return 7;
    }
    recovered_service.stop();
    repository->close();
    std::filesystem::remove_all(root);
    std::cout << "Analysis job probe passed: idempotency, completion, restart recovery, job_id="
              << first->job.id << '\n';
    return 0;
}
