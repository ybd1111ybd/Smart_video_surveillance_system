#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>

#include <sqlite3.h>

#include "jobs/analysis_job.h"
#include "persistence/sqlite_job_repository.h"

namespace {

bool execute(sqlite3* database, const char* sql) {
    char* error = nullptr;
    const int result = sqlite3_exec(database, sql, nullptr, nullptr, &error);
    if (result == SQLITE_OK) return true;
    std::cerr << (error != nullptr ? error : sqlite3_errmsg(database)) << '\n';
    sqlite3_free(error);
    return false;
}

std::int64_t scalar(sqlite3* database, const char* sql) {
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK) return -1;
    const auto value = sqlite3_step(statement) == SQLITE_ROW
                           ? sqlite3_column_int64(statement, 0) : -1;
    sqlite3_finalize(statement);
    return value;
}

}  // namespace

int main() {
    const auto unique = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto path = std::filesystem::temp_directory_path() /
                      ("svss-schema-migration-" + unique + ".db");
    sqlite3* database = nullptr;
    if (sqlite3_open(path.c_str(), &database) != SQLITE_OK) return 1;
    if (!execute(database, R"SQL(
CREATE TABLE analysis_jobs (
 id INTEGER PRIMARY KEY AUTOINCREMENT,
 request_id TEXT NOT NULL, device_id TEXT NOT NULL, camera_id INTEGER NOT NULL,
 profile TEXT NOT NULL CHECK(profile IN ('face_access','compliance_audit')),
 captured_at TEXT NOT NULL, trigger TEXT NOT NULL, image_path TEXT NOT NULL DEFAULT '',
 status TEXT NOT NULL DEFAULT 'queued', result_json TEXT NOT NULL DEFAULT '',
 error_message TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL DEFAULT '',
 updated_at TEXT NOT NULL DEFAULT '', completed_at TEXT NOT NULL DEFAULT '',
 UNIQUE(device_id,request_id)
);
INSERT INTO analysis_jobs(request_id,device_id,camera_id,profile,captured_at,trigger)
VALUES('legacy-1','legacy-device',1,'compliance_audit','2026-07-01','periodic');
)SQL")) return 2;
    sqlite3_close(database);

    svss::SqliteJobRepository repository(path.string());
    if (!repository.open() || !repository.initializeSchema()) {
        std::cerr << repository.lastError() << '\n';
        return 3;
    }
    svss::NewAnalysisJob input;
    input.request_id = "behavior-1";
    input.device_id = "behavior-device";
    input.camera_id = 2;
    input.profile = "behavior_guard";
    input.captured_at = "2026-07-17 10:00:00.000";
    input.trigger = "periodic";
    bool created = false;
    if (!repository.createOrGet(input, created) || !created) return 4;
    repository.close();

    if (sqlite3_open(path.c_str(), &database) != SQLITE_OK) return 5;
    const bool valid =
        scalar(database, "SELECT COUNT(*) FROM analysis_jobs_legacy_dual_profile;") == 1 &&
        scalar(database, "SELECT COUNT(*) FROM analysis_jobs;") == 1 &&
        scalar(database, "SELECT COUNT(*) FROM schema_migrations;") == 3 &&
        scalar(database, "SELECT COUNT(*) FROM devices WHERE device_id='behavior-device';") == 1;
    sqlite3_close(database);
    std::filesystem::remove(path);
    std::filesystem::remove(path.string() + "-wal");
    std::filesystem::remove(path.string() + "-shm");
    if (!valid) return 6;
    std::cout << "Schema migration probe passed: legacy archive, versions, device registration\n";
    return 0;
}
