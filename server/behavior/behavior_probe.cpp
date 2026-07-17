#include <filesystem>
#include <iostream>
#include <memory>

#include "behavior/behavior_event_service.h"
#include "persistence/sqlite_behavior_repository.h"
#include "persistence/sqlite_job_repository.h"

namespace {

svss::BehaviorAnalysis analysis(std::int64_t job, const std::string& request,
                                bool smoking, bool phone) {
    svss::BehaviorAnalysis value;
    value.job_id = job;
    value.request_id = request;
    value.device_id = "behavior-probe";
    value.camera_id = 1;
    value.captured_at = "2026-07-16 12:00:" + std::to_string(10 + job) + ".000";
    value.image_url = "/api/v1/analysis/jobs/" + std::to_string(job) + "/image";
    value.mock = true;
    if (smoking) value.candidates.push_back({"smoking", 0.91, 1, 2, 30, 40});
    if (phone) value.candidates.push_back({"phone_call", 0.89, 4, 5, 35, 45});
    return value;
}

}  // namespace

int main() {
    const auto database = std::filesystem::temp_directory_path() /
                          "svss-behavior-probe.db";
    std::filesystem::remove(database);
    auto repository = std::make_shared<svss::SqliteBehaviorRepository>(database.string());
    if (!repository->open() || !repository->initializeSchema()) return 1;
    auto job_repository = std::make_shared<svss::SqliteJobRepository>(database.string());
    if (!job_repository->open() || !job_repository->initializeSchema()) return 1;
    for (int index = 1; index <= 4; ++index) {
        svss::NewAnalysisJob input;
        input.request_id = "behavior-probe-" + std::to_string(index);
        input.device_id = "behavior-probe";
        input.camera_id = 1;
        input.profile = "behavior_guard";
        input.captured_at = "2026-07-16 12:00:" + std::to_string(10 + index) + ".000";
        input.trigger = "periodic";
        bool created = false;
        const auto job = job_repository->createOrGet(input, created);
        if (!job || !created || job->id != index) return 1;
    }
    int events = 0;
    svss::BehaviorEventService service(repository,
        [&events](const std::string&) { ++events; });

    if (!service.process(analysis(1, "s1", true, false)) ||
        !service.process(analysis(2, "s2", true, false))) return 2;
    const auto alarms = repository->listAlarmsJson("smoking", "active", 10, 0);
    if (alarms.find("\"behavior_type\":\"smoking\"") == std::string::npos) return 3;
    if (!service.process(analysis(3, "c1", false, false)) ||
        !service.process(analysis(4, "c2", false, false))) return 4;
    const auto recovered = repository->listAlarmsJson("smoking", "recovered", 10, 0);
    if (recovered.find("\"status\":\"recovered\"") == std::string::npos) return 5;
    const auto summary = repository->summaryJson();
    if (summary.find("\"smoking\":1") == std::string::npos || events < 6) return 6;
    const auto detail = repository->alarmJson(1);
    if (!detail || detail->find("\"detections\":[") == std::string::npos ||
        detail->find("\"event_type\":\"started\"") == std::string::npos ||
        detail->find("\"event_type\":\"recovered\"") == std::string::npos ||
        repository->devicesJson().find("\"device_id\":\"behavior-probe\"") ==
            std::string::npos) return 7;

    job_repository->close();
    repository->close();
    std::filesystem::remove(database);
    std::filesystem::remove(database.string() + "-wal");
    std::filesystem::remove(database.string() + "-shm");
    std::cout << "Behavior probe passed: rules, devices, detections, alarm event history\n";
    return 0;
}
