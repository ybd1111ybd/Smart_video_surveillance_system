#include "persistence/sqlite_job_repository.h"

#include <filesystem>
#include <utility>

#include <sqlite3.h>

#include "persistence/sqlite_schema_migrator.h"

namespace svss {
namespace {

AnalysisJobStatus parseStatus(const char* value) {
    const std::string status = value != nullptr ? value : "failed";
    if (status == "queued") return AnalysisJobStatus::Queued;
    if (status == "running") return AnalysisJobStatus::Running;
    if (status == "completed") return AnalysisJobStatus::Completed;
    if (status == "expired") return AnalysisJobStatus::Expired;
    return AnalysisJobStatus::Failed;
}

std::string columnText(sqlite3_stmt* statement, int column) {
    const auto* value = sqlite3_column_text(statement, column);
    return value != nullptr ? reinterpret_cast<const char*>(value) : "";
}

AnalysisJob readJob(sqlite3_stmt* statement) {
    AnalysisJob job;
    job.id = sqlite3_column_int64(statement, 0);
    job.request_id = columnText(statement, 1);
    job.device_id = columnText(statement, 2);
    job.camera_id = sqlite3_column_int(statement, 3);
    job.profile = columnText(statement, 4);
    job.captured_at = columnText(statement, 5);
    job.trigger = columnText(statement, 6);
    job.image_path = columnText(statement, 7);
    job.status = parseStatus(reinterpret_cast<const char*>(sqlite3_column_text(statement, 8)));
    job.result_json = columnText(statement, 9);
    job.error_message = columnText(statement, 10);
    job.created_at = columnText(statement, 11);
    job.updated_at = columnText(statement, 12);
    job.completed_at = columnText(statement, 13);
    return job;
}

constexpr const char* kSelectColumns =
    "SELECT id, request_id, device_id, camera_id, profile, captured_at, trigger, "
    "image_path, status, result_json, error_message, created_at, updated_at, completed_at "
    "FROM analysis_jobs ";

}  // namespace

SqliteJobRepository::SqliteJobRepository(std::string database_path)
    : database_path_(std::move(database_path)) {}

SqliteJobRepository::~SqliteJobRepository() {
    close();
}

bool SqliteJobRepository::open() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (database_ != nullptr) return true;

    const auto parent = std::filesystem::path(database_path_).parent_path();
    std::error_code ec;
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (ec) {
        setLastErrorLocked("cannot create database directory: " + ec.message());
        return false;
    }

    const int result = sqlite3_open_v2(database_path_.c_str(), &database_,
                                       SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
                                           SQLITE_OPEN_FULLMUTEX,
                                       nullptr);
    if (result != SQLITE_OK) {
        setLastErrorLocked(database_ != nullptr ? sqlite3_errmsg(database_)
                                                : "cannot open SQLite database");
        if (database_ != nullptr) sqlite3_close(database_);
        database_ = nullptr;
        return false;
    }
    sqlite3_busy_timeout(database_, 3000);
    return executeLocked("PRAGMA foreign_keys = ON;") &&
           executeLocked("PRAGMA journal_mode = WAL;");
}

void SqliteJobRepository::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (database_ != nullptr) {
        sqlite3_close(database_);
        database_ = nullptr;
    }
}

bool SqliteJobRepository::initializeSchema() {
    std::lock_guard<std::mutex> lock(mutex_);
    return migrateBehaviorGuardSchema(database_, last_error_);
}

std::optional<AnalysisJob> SqliteJobRepository::createOrGet(const NewAnalysisJob& input,
                                                             bool& created) {
    std::lock_guard<std::mutex> lock(mutex_);
    created = false;
    static constexpr const char* kInsert =
        "INSERT OR IGNORE INTO analysis_jobs "
        "(request_id, device_id, camera_id, profile, captured_at, trigger) "
        "VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kInsert, -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_text(statement, 1, input.request_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 2, input.device_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(statement, 3, input.camera_id);
    sqlite3_bind_text(statement, 4, input.profile.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 5, input.captured_at.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 6, input.trigger.c_str(), -1, SQLITE_TRANSIENT);
    const int result = sqlite3_step(statement);
    sqlite3_finalize(statement);
    if (result != SQLITE_DONE) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    created = sqlite3_changes(database_) == 1;

    static constexpr const char* kInsertDevice =
        "INSERT OR IGNORE INTO devices(device_id, status, last_camera_id, last_seen_at) "
        "VALUES(?, 'online', ?, ?);";
    sqlite3_stmt* device_statement = nullptr;
    if (sqlite3_prepare_v2(database_, kInsertDevice, -1, &device_statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_text(device_statement, 1, input.device_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(device_statement, 2, input.camera_id);
    sqlite3_bind_text(device_statement, 3, input.captured_at.c_str(), -1, SQLITE_TRANSIENT);
    const bool device_inserted = sqlite3_step(device_statement) == SQLITE_DONE;
    sqlite3_finalize(device_statement);
    if (!device_inserted) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }

    static constexpr const char* kUpdateDevice =
        "UPDATE devices SET status='online', last_camera_id=?, last_seen_at=?, "
        "updated_at=CURRENT_TIMESTAMP WHERE device_id=?;";
    if (sqlite3_prepare_v2(database_, kUpdateDevice, -1, &device_statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_int(device_statement, 1, input.camera_id);
    sqlite3_bind_text(device_statement, 2, input.captured_at.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(device_statement, 3, input.device_id.c_str(), -1, SQLITE_TRANSIENT);
    const bool device_updated = sqlite3_step(device_statement) == SQLITE_DONE;
    sqlite3_finalize(device_statement);
    if (!device_updated) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    return findByRequestLocked(input.device_id, input.request_id);
}

std::optional<AnalysisJob> SqliteJobRepository::findById(std::int64_t job_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return findByIdLocked(job_id);
}

std::optional<AnalysisJob> SqliteJobRepository::findByRequest(
    const std::string& device_id, const std::string& request_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return findByRequestLocked(device_id, request_id);
}

std::vector<AnalysisJob> SqliteJobRepository::listRecent(int limit, int offset) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<AnalysisJob> jobs;
    const std::string sql = std::string(kSelectColumns) +
                            "ORDER BY id DESC LIMIT ? OFFSET ?;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return jobs;
    }
    sqlite3_bind_int(statement, 1, limit);
    sqlite3_bind_int(statement, 2, offset);
    while (sqlite3_step(statement) == SQLITE_ROW) jobs.push_back(readJob(statement));
    sqlite3_finalize(statement);
    return jobs;
}

AnalysisJobDeleteResult SqliteJobRepository::deleteById(std::int64_t job_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    AnalysisJobDeleteResult result;
    static constexpr const char* kInspect =
        "SELECT image_path, status, "
        "EXISTS(SELECT 1 FROM behavior_alarms "
        "       WHERE first_job_id = analysis_jobs.id OR latest_job_id = analysis_jobs.id), "
        "EXISTS(SELECT 1 FROM alarm_events WHERE job_id = analysis_jobs.id) "
        "FROM analysis_jobs WHERE id = ?;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kInspect, -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return result;
    }
    sqlite3_bind_int64(statement, 1, job_id);
    const int inspect_result = sqlite3_step(statement);
    if (inspect_result == SQLITE_DONE) {
        sqlite3_finalize(statement);
        result.status = AnalysisJobDeleteStatus::NotFound;
        return result;
    }
    if (inspect_result != SQLITE_ROW) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        sqlite3_finalize(statement);
        return result;
    }
    result.image_path = columnText(statement, 0);
    const auto status = parseStatus(reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)));
    const bool protected_job = sqlite3_column_int(statement, 2) != 0 ||
                               sqlite3_column_int(statement, 3) != 0;
    sqlite3_finalize(statement);
    if (status == AnalysisJobStatus::Queued || status == AnalysisJobStatus::Running) {
        result.status = AnalysisJobDeleteStatus::NotTerminal;
        return result;
    }
    if (protected_job) {
        result.status = AnalysisJobDeleteStatus::Protected;
        return result;
    }

    if (sqlite3_prepare_v2(database_, "DELETE FROM analysis_jobs WHERE id = ?;", -1,
                           &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return result;
    }
    sqlite3_bind_int64(statement, 1, job_id);
    const bool deleted = sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database_) == 1;
    if (!deleted) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    result.status = deleted ? AnalysisJobDeleteStatus::Deleted : AnalysisJobDeleteStatus::Failed;
    return result;
}

AnalysisJobsDeleteResult SqliteJobRepository::deleteUnprotectedTerminalJobs() {
    std::lock_guard<std::mutex> lock(mutex_);
    AnalysisJobsDeleteResult result;
    static constexpr const char* kTerminal = "status IN ('completed','failed','expired')";
    static constexpr const char* kProtected =
        "(EXISTS(SELECT 1 FROM behavior_alarms "
        "         WHERE first_job_id = analysis_jobs.id OR latest_job_id = analysis_jobs.id) "
        " OR EXISTS(SELECT 1 FROM alarm_events WHERE job_id = analysis_jobs.id))";
    if (!executeLocked("BEGIN IMMEDIATE;")) return result;

    const std::string count_sql = std::string("SELECT COUNT(*) FROM analysis_jobs WHERE ") +
                                  kTerminal + " AND " + kProtected + ";";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, count_sql.c_str(), -1, &statement, nullptr) != SQLITE_OK ||
        sqlite3_step(statement) != SQLITE_ROW) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        if (statement != nullptr) sqlite3_finalize(statement);
        executeLocked("ROLLBACK;");
        return result;
    }
    result.protected_count = sqlite3_column_int64(statement, 0);
    sqlite3_finalize(statement);

    const std::string select_sql = std::string("SELECT image_path FROM analysis_jobs WHERE ") +
                                   kTerminal + " AND NOT " + kProtected + ";";
    if (sqlite3_prepare_v2(database_, select_sql.c_str(), -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        executeLocked("ROLLBACK;");
        return result;
    }
    while (sqlite3_step(statement) == SQLITE_ROW) {
        result.image_paths.push_back(columnText(statement, 0));
    }
    sqlite3_finalize(statement);

    const std::string delete_sql = std::string("DELETE FROM analysis_jobs WHERE ") +
                                   kTerminal + " AND NOT " + kProtected + ";";
    if (!executeLocked(delete_sql.c_str())) {
        executeLocked("ROLLBACK;");
        result.image_paths.clear();
        return result;
    }
    result.deleted = sqlite3_changes(database_);
    if (!executeLocked("COMMIT;")) {
        executeLocked("ROLLBACK;");
        result.deleted = 0;
        result.image_paths.clear();
        return result;
    }
    result.ok = true;
    return result;
}

bool SqliteJobRepository::setImagePath(std::int64_t job_id, const std::string& image_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    static constexpr const char* kSql =
        "UPDATE analysis_jobs SET image_path = ?, updated_at = "
        "strftime('%Y-%m-%d %H:%M:%f', 'now') WHERE id = ?;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kSql, -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return false;
    }
    sqlite3_bind_text(statement, 1, image_path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(statement, 2, job_id);
    const bool ok = sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database_) == 1;
    if (!ok) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return ok;
}

bool SqliteJobRepository::markRunning(std::int64_t job_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    static constexpr const char* kSql =
        "UPDATE analysis_jobs SET status = 'running', updated_at = "
        "strftime('%Y-%m-%d %H:%M:%f', 'now') WHERE id = ? AND status = 'queued';";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kSql, -1, &statement, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int64(statement, 1, job_id);
    const bool ok = sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database_) == 1;
    if (!ok) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return ok;
}

bool SqliteJobRepository::markCompleted(std::int64_t job_id,
                                        const std::string& result_json) {
    std::lock_guard<std::mutex> lock(mutex_);
    static constexpr const char* kSql =
        "UPDATE analysis_jobs SET status = 'completed', result_json = ?, error_message = '', "
        "updated_at = strftime('%Y-%m-%d %H:%M:%f', 'now'), "
        "completed_at = strftime('%Y-%m-%d %H:%M:%f', 'now') "
        "WHERE id = ? AND status = 'running';";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kSql, -1, &statement, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(statement, 1, result_json.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(statement, 2, job_id);
    const bool ok = sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database_) == 1;
    if (!ok) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return ok;
}

bool SqliteJobRepository::markFailed(std::int64_t job_id,
                                     const std::string& error_message) {
    std::lock_guard<std::mutex> lock(mutex_);
    static constexpr const char* kSql =
        "UPDATE analysis_jobs SET status = 'failed', error_message = ?, "
        "updated_at = strftime('%Y-%m-%d %H:%M:%f', 'now'), "
        "completed_at = strftime('%Y-%m-%d %H:%M:%f', 'now') "
        "WHERE id = ? AND status IN ('queued', 'running');";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, kSql, -1, &statement, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(statement, 1, error_message.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(statement, 2, job_id);
    const bool ok = sqlite3_step(statement) == SQLITE_DONE && sqlite3_changes(database_) == 1;
    if (!ok) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return ok;
}

std::int64_t SqliteJobRepository::countJobs() {
    std::lock_guard<std::mutex> lock(mutex_);
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, "SELECT COUNT(*) FROM analysis_jobs;", -1,
                           &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return -1;
    }
    const std::int64_t count = sqlite3_step(statement) == SQLITE_ROW
                                   ? sqlite3_column_int64(statement, 0)
                                   : -1;
    if (count < 0) setLastErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return count;
}

std::vector<std::int64_t> SqliteJobRepository::recoverPendingJobIds() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::int64_t> ids;
    if (!executeLocked(
            "UPDATE analysis_jobs SET status='queued', error_message='', "
            "updated_at=strftime('%Y-%m-%d %H:%M:%f','now') "
            "WHERE status='running' AND image_path<>'';")) {
        return ids;
    }
    if (!executeLocked(
            "UPDATE analysis_jobs SET status='failed', "
            "error_message='image was not persisted before restart', "
            "updated_at=strftime('%Y-%m-%d %H:%M:%f','now'), "
            "completed_at=strftime('%Y-%m-%d %H:%M:%f','now') "
            "WHERE status IN ('queued','running') AND image_path='';")) {
        return ids;
    }
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_,
            "SELECT id FROM analysis_jobs WHERE status='queued' AND image_path<>'' ORDER BY id;",
            -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return ids;
    }
    while (sqlite3_step(statement) == SQLITE_ROW) {
        ids.push_back(sqlite3_column_int64(statement, 0));
    }
    sqlite3_finalize(statement);
    return ids;
}

std::string SqliteJobRepository::lastError() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_error_;
}

std::optional<AnalysisJob> SqliteJobRepository::findByIdLocked(std::int64_t job_id) {
    const std::string sql = std::string(kSelectColumns) + "WHERE id = ?;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_int64(statement, 1, job_id);
    std::optional<AnalysisJob> job;
    if (sqlite3_step(statement) == SQLITE_ROW) job = readJob(statement);
    sqlite3_finalize(statement);
    return job;
}

std::optional<AnalysisJob> SqliteJobRepository::findByRequestLocked(
    const std::string& device_id, const std::string& request_id) {
    const std::string sql = std::string(kSelectColumns) +
                            "WHERE device_id = ? AND request_id = ?;";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK) {
        setLastErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_text(statement, 1, device_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 2, request_id.c_str(), -1, SQLITE_TRANSIENT);
    std::optional<AnalysisJob> job;
    if (sqlite3_step(statement) == SQLITE_ROW) job = readJob(statement);
    sqlite3_finalize(statement);
    return job;
}

bool SqliteJobRepository::executeLocked(const char* sql) {
    char* error = nullptr;
    const int result = sqlite3_exec(database_, sql, nullptr, nullptr, &error);
    if (result == SQLITE_OK) return true;
    setLastErrorLocked(error != nullptr ? error : sqlite3_errmsg(database_));
    sqlite3_free(error);
    return false;
}

void SqliteJobRepository::setLastErrorLocked(const std::string& message) {
    last_error_ = message;
}

}  // namespace svss
