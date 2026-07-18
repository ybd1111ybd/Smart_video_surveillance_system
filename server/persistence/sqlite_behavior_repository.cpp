#include "persistence/sqlite_behavior_repository.h"

#include <algorithm>
#include <filesystem>
#include <sstream>

#include <sqlite3.h>

#include "common/json_utils.h"
#include "persistence/sqlite_schema_migrator.h"

namespace svss {
namespace {

std::string text(sqlite3_stmt* statement, int column) {
    const auto* value = sqlite3_column_text(statement, column);
    return value ? reinterpret_cast<const char*>(value) : "";
}

std::string alarmRowJson(sqlite3_stmt* statement) {
    std::ostringstream output;
    output << "{\"id\":" << sqlite3_column_int64(statement, 0)
           << ",\"device_id\":\"" << jsonEscape(text(statement, 1))
           << "\",\"camera_id\":" << sqlite3_column_int(statement, 2)
           << ",\"behavior_type\":\"" << jsonEscape(text(statement, 3))
           << "\",\"status\":\"" << jsonEscape(text(statement, 4))
           << "\",\"started_at\":\"" << jsonEscape(text(statement, 5))
           << "\",\"last_seen_at\":\"" << jsonEscape(text(statement, 6))
           << "\",\"recovered_at\":";
    const auto recovered = text(statement, 7);
    if (recovered.empty()) output << "null"; else output << '"' << jsonEscape(recovered) << '"';
    output << ",\"max_confidence\":" << sqlite3_column_double(statement, 8)
           << ",\"first_job_id\":" << sqlite3_column_int64(statement, 9)
           << ",\"latest_job_id\":" << sqlite3_column_int64(statement, 10)
           << ",\"occurrence_count\":" << sqlite3_column_int(statement, 11)
           << ",\"acknowledged_at\":";
    const auto acknowledged = text(statement, 12);
    if (acknowledged.empty()) output << "null"; else output << '"' << jsonEscape(acknowledged) << '"';
    output << ",\"note\":\"" << jsonEscape(text(statement, 13))
           << "\",\"image_url\":\"/api/v1/analysis/jobs/"
           << sqlite3_column_int64(statement, 10) << "/image\"}";
    return output.str();
}

constexpr const char* kAlarmColumns =
    "SELECT id, device_id, camera_id, behavior_type, status, started_at, "
    "last_seen_at, recovered_at, max_confidence, first_job_id, latest_job_id, "
    "occurrence_count, acknowledged_at, note FROM behavior_alarms ";

}  // namespace

SqliteBehaviorRepository::SqliteBehaviorRepository(std::string path)
    : database_path_(std::move(path)) {}

SqliteBehaviorRepository::~SqliteBehaviorRepository() { close(); }

bool SqliteBehaviorRepository::open() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (database_) return true;
    const auto parent = std::filesystem::path(database_path_).parent_path();
    std::error_code ec;
    if (!parent.empty()) std::filesystem::create_directories(parent, ec);
    if (ec) { setErrorLocked(ec.message()); return false; }
    if (sqlite3_open_v2(database_path_.c_str(), &database_, SQLITE_OPEN_READWRITE |
                        SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        setErrorLocked(database_ ? sqlite3_errmsg(database_) : "cannot open database");
        if (database_) sqlite3_close(database_);
        database_ = nullptr;
        return false;
    }
    sqlite3_busy_timeout(database_, 3000);
    return executeLocked("PRAGMA foreign_keys = ON;") &&
           executeLocked("PRAGMA journal_mode = WAL;");
}

void SqliteBehaviorRepository::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (database_) sqlite3_close(database_);
    database_ = nullptr;
}

bool SqliteBehaviorRepository::initializeSchema() {
    std::lock_guard<std::mutex> lock(mutex_);
    return migrateBehaviorGuardSchema(database_, last_error_);
}

bool SqliteBehaviorRepository::insertObservation(const BehaviorAnalysis& analysis,
                                                 const BehaviorCandidate& candidate) {
    std::lock_guard<std::mutex> lock(mutex_);
    const char* sql = "INSERT OR REPLACE INTO behavior_observations "
        "(job_id,device_id,camera_id,behavior_type,confidence,bbox_x,bbox_y,bbox_w,bbox_h,captured_at) "
        "VALUES(?,?,?,?,?,?,?,?,?,?);";
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(database_, sql, -1, &s, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int64(s,1,analysis.job_id); sqlite3_bind_text(s,2,analysis.device_id.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_int(s,3,analysis.camera_id); sqlite3_bind_text(s,4,candidate.type.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_double(s,5,candidate.confidence); sqlite3_bind_int(s,6,candidate.x);
    sqlite3_bind_int(s,7,candidate.y); sqlite3_bind_int(s,8,candidate.width); sqlite3_bind_int(s,9,candidate.height);
    sqlite3_bind_text(s,10,analysis.captured_at.c_str(),-1,SQLITE_TRANSIENT);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) setErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(s); return ok;
}

std::optional<std::int64_t> SqliteBehaviorRepository::activeAlarmId(
    const std::string& device_id, int camera_id, const std::string& type) {
    std::lock_guard<std::mutex> lock(mutex_);
    sqlite3_stmt* s = nullptr;
    const char* sql = "SELECT id FROM behavior_alarms WHERE device_id=? AND camera_id=? "
                      "AND behavior_type=? AND status IN ('active','acknowledged') "
                      "ORDER BY id DESC LIMIT 1;";
    if (sqlite3_prepare_v2(database_, sql, -1, &s, nullptr) != SQLITE_OK) return std::nullopt;
    sqlite3_bind_text(s,1,device_id.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int(s,2,camera_id);
    sqlite3_bind_text(s,3,type.c_str(),-1,SQLITE_TRANSIENT);
    std::optional<std::int64_t> id;
    if (sqlite3_step(s) == SQLITE_ROW) id = sqlite3_column_int64(s,0);
    sqlite3_finalize(s); return id;
}

std::optional<std::int64_t> SqliteBehaviorRepository::createAlarm(
    const BehaviorAnalysis& analysis, const BehaviorRuleResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!executeLocked("BEGIN IMMEDIATE;")) return std::nullopt;
    const char* sql = "INSERT INTO behavior_alarms(device_id,camera_id,behavior_type,started_at,"
        "last_seen_at,max_confidence,first_job_id,latest_job_id) VALUES(?,?,?,?,?,?,?,?);";
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        executeLocked("ROLLBACK;");
        return std::nullopt;
    }
    sqlite3_bind_text(s,1,analysis.device_id.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int(s,2,analysis.camera_id);
    sqlite3_bind_text(s,3,result.behavior_type.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,4,analysis.captured_at.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,5,analysis.captured_at.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_double(s,6,result.confidence); sqlite3_bind_int64(s,7,analysis.job_id); sqlite3_bind_int64(s,8,analysis.job_id);
    const bool ok=sqlite3_step(s)==SQLITE_DONE; sqlite3_finalize(s);
    if (!ok) {
        setErrorLocked(sqlite3_errmsg(database_));
        executeLocked("ROLLBACK;");
        return std::nullopt;
    }
    const auto alarm_id = sqlite3_last_insert_rowid(database_);
    if (!insertAlarmEventLocked(alarm_id, "started", analysis.captured_at,
                                analysis.job_id, "") ||
        !executeLocked("COMMIT;")) {
        executeLocked("ROLLBACK;");
        return std::nullopt;
    }
    return alarm_id;
}

bool SqliteBehaviorRepository::updateActiveAlarm(std::int64_t id,
    const BehaviorAnalysis& analysis, double confidence) {
    std::lock_guard<std::mutex> lock(mutex_);
    const char* sql="UPDATE behavior_alarms SET last_seen_at=?,latest_job_id=?,"
      "max_confidence=MAX(max_confidence,?),occurrence_count=occurrence_count+1,updated_at=CURRENT_TIMESTAMP WHERE id=?;";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK)return false;
    sqlite3_bind_text(s,1,analysis.captured_at.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int64(s,2,analysis.job_id);
    sqlite3_bind_double(s,3,confidence); sqlite3_bind_int64(s,4,id);
    const bool ok=sqlite3_step(s)==SQLITE_DONE&&sqlite3_changes(database_)==1; sqlite3_finalize(s); return ok;
}

bool SqliteBehaviorRepository::recoverAlarm(std::int64_t id, const BehaviorAnalysis& analysis) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!executeLocked("BEGIN IMMEDIATE;")) return false;
    const char* sql="UPDATE behavior_alarms SET status='recovered',recovered_at=?,latest_job_id=?,updated_at=CURRENT_TIMESTAMP WHERE id=?;";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK){setErrorLocked(sqlite3_errmsg(database_));executeLocked("ROLLBACK;");return false;}
    sqlite3_bind_text(s,1,analysis.captured_at.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int64(s,2,analysis.job_id); sqlite3_bind_int64(s,3,id);
    const bool ok=sqlite3_step(s)==SQLITE_DONE&&sqlite3_changes(database_)==1; sqlite3_finalize(s);
    if (!ok || !insertAlarmEventLocked(id, "recovered", analysis.captured_at,
                                       analysis.job_id, "") ||
        !executeLocked("COMMIT;")) {
        if (!ok) setErrorLocked(sqlite3_errmsg(database_));
        executeLocked("ROLLBACK;");
        return false;
    }
    return true;
}

bool SqliteBehaviorRepository::acknowledgeAlarm(std::int64_t id, const std::string& note) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!executeLocked("BEGIN IMMEDIATE;")) return false;
    const char* sql="UPDATE behavior_alarms SET status='acknowledged',acknowledged_at=CURRENT_TIMESTAMP,note=?,updated_at=CURRENT_TIMESTAMP WHERE id=? AND status='active';";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK){setErrorLocked(sqlite3_errmsg(database_));executeLocked("ROLLBACK;");return false;}
    sqlite3_bind_text(s,1,note.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_int64(s,2,id);
    const bool ok=sqlite3_step(s)==SQLITE_DONE&&sqlite3_changes(database_)==1; sqlite3_finalize(s);
    if (!ok || !insertAlarmEventLocked(id, "acknowledged", "", std::nullopt, note) ||
        !executeLocked("COMMIT;")) {
        if (!ok) setErrorLocked("only active alarms can be acknowledged");
        executeLocked("ROLLBACK;");
        return false;
    }
    return true;
}

std::optional<std::int64_t> SqliteBehaviorRepository::deleteAlarm(std::int64_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, "DELETE FROM behavior_alarms WHERE id=?;", -1,
                           &statement, nullptr) != SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_int64(statement, 1, id);
    if (sqlite3_step(statement) != SQLITE_DONE) {
        setErrorLocked(sqlite3_errmsg(database_));
        sqlite3_finalize(statement);
        return std::nullopt;
    }
    const auto deleted = static_cast<std::int64_t>(sqlite3_changes(database_));
    sqlite3_finalize(statement);
    return deleted;
}

std::optional<std::int64_t> SqliteBehaviorRepository::deleteAllAlarms() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!executeLocked("DELETE FROM behavior_alarms;")) return std::nullopt;
    return static_cast<std::int64_t>(sqlite3_changes(database_));
}

std::string SqliteBehaviorRepository::listAlarmsJson(const std::string& type,
    const std::string& status, int limit, int offset) {
    std::lock_guard<std::mutex> lock(mutex_);
    limit = std::clamp(limit, 1, 200);
    offset = std::max(0, offset);
    std::string sql=std::string(kAlarmColumns)+"WHERE (?='' OR behavior_type=?) AND (?='' OR status=?) ORDER BY id DESC LIMIT ? OFFSET ?;";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql.c_str(),-1,&s,nullptr)!=SQLITE_OK)return "[]";
    sqlite3_bind_text(s,1,type.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(s,2,type.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,3,status.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(s,4,status.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_int(s,5,limit); sqlite3_bind_int(s,6,offset);
    std::string items="["; bool first=true; int count=0;
    while(sqlite3_step(s)==SQLITE_ROW){if(!first)items+=',';first=false;items+=alarmRowJson(s);++count;}
    sqlite3_finalize(s); items += "]";

    const char* count_sql = "SELECT COUNT(*) FROM behavior_alarms "
        "WHERE (?='' OR behavior_type=?) AND (?='' OR status=?);";
    if (sqlite3_prepare_v2(database_, count_sql, -1, &s, nullptr) != SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        return "{\"items\":[],\"pagination\":{\"limit\":0,\"offset\":0,\"count\":0,\"total\":0}}";
    }
    sqlite3_bind_text(s,1,type.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(s,2,type.c_str(),-1,SQLITE_TRANSIENT);
    sqlite3_bind_text(s,3,status.c_str(),-1,SQLITE_TRANSIENT); sqlite3_bind_text(s,4,status.c_str(),-1,SQLITE_TRANSIENT);
    std::int64_t total = 0;
    if (sqlite3_step(s) == SQLITE_ROW) total = sqlite3_column_int64(s, 0);
    sqlite3_finalize(s);
    return "{\"items\":" + items + ",\"pagination\":{\"limit\":" +
        std::to_string(limit) + ",\"offset\":" + std::to_string(offset) +
        ",\"count\":" + std::to_string(count) + ",\"total\":" +
        std::to_string(total) + "}}";
}

std::optional<std::string> SqliteBehaviorRepository::alarmJson(std::int64_t id) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::string sql=std::string(kAlarmColumns)+"WHERE id=?;"; sqlite3_stmt* s=nullptr;
    if(sqlite3_prepare_v2(database_,sql.c_str(),-1,&s,nullptr)!=SQLITE_OK)return std::nullopt;
    sqlite3_bind_int64(s,1,id); std::optional<std::string> result;
    std::int64_t latest_job_id = 0;
    if(sqlite3_step(s)==SQLITE_ROW){result=alarmRowJson(s); latest_job_id=sqlite3_column_int64(s,10);}
    sqlite3_finalize(s);
    if (!result) return std::nullopt;
    result->pop_back();

    const char* detection_sql =
        "SELECT behavior_type,confidence,bbox_x,bbox_y,bbox_w,bbox_h "
        "FROM behavior_observations WHERE job_id=? ORDER BY id;";
    if (sqlite3_prepare_v2(database_, detection_sql, -1, &s, nullptr) != SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_int64(s, 1, latest_job_id);
    *result += ",\"detections\":[";
    bool first = true;
    while (sqlite3_step(s) == SQLITE_ROW) {
        if (!first) *result += ',';
        first = false;
        *result += "{\"type\":\"" + jsonEscape(text(s,0)) +
            "\",\"confidence\":" + std::to_string(sqlite3_column_double(s,1)) +
            ",\"bbox\":[" + std::to_string(sqlite3_column_int(s,2)) + ',' +
            std::to_string(sqlite3_column_int(s,3)) + ',' +
            std::to_string(sqlite3_column_int(s,4)) + ',' +
            std::to_string(sqlite3_column_int(s,5)) + "]}";
    }
    sqlite3_finalize(s);
    *result += "],\"events\":[";

    const char* event_sql =
        "SELECT id,event_type,occurred_at,job_id,note FROM alarm_events "
        "WHERE alarm_id=? ORDER BY occurred_at,id;";
    if (sqlite3_prepare_v2(database_, event_sql, -1, &s, nullptr) != SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        return std::nullopt;
    }
    sqlite3_bind_int64(s, 1, id);
    first = true;
    while (sqlite3_step(s) == SQLITE_ROW) {
        if (!first) *result += ',';
        first = false;
        *result += "{\"id\":" + std::to_string(sqlite3_column_int64(s,0)) +
            ",\"event_type\":\"" + jsonEscape(text(s,1)) +
            "\",\"occurred_at\":\"" + jsonEscape(text(s,2)) + "\",\"job_id\":";
        if (sqlite3_column_type(s,3) == SQLITE_NULL) *result += "null";
        else *result += std::to_string(sqlite3_column_int64(s,3));
        *result += ",\"note\":\"" + jsonEscape(text(s,4)) + "\"}";
    }
    sqlite3_finalize(s);
    *result += "]}";
    return result;
}

std::string SqliteBehaviorRepository::summaryJson() {
    std::lock_guard<std::mutex> lock(mutex_);
    const char* sql="SELECT COUNT(*),SUM(status IN ('active','acknowledged'))," 
        "SUM(status='active'),SUM(status='acknowledged'),SUM(status='recovered'),"
        "SUM(behavior_type='smoking'),SUM(behavior_type='phone_call'),"
        "(SELECT COUNT(*) FROM devices) FROM behavior_alarms;";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK)return "{}";
    std::ostringstream out; if(sqlite3_step(s)==SQLITE_ROW) out<<"{\"total\":"<<sqlite3_column_int64(s,0)<<",\"open\":"<<sqlite3_column_int64(s,1)<<",\"active\":"<<sqlite3_column_int64(s,2)<<",\"acknowledged\":"<<sqlite3_column_int64(s,3)<<",\"recovered\":"<<sqlite3_column_int64(s,4)<<",\"smoking\":"<<sqlite3_column_int64(s,5)<<",\"phone_call\":"<<sqlite3_column_int64(s,6)<<",\"devices\":"<<sqlite3_column_int64(s,7)<<'}';
    sqlite3_finalize(s); return out.str();
}

std::string SqliteBehaviorRepository::devicesJson() {
    std::lock_guard<std::mutex> lock(mutex_);
    const char* sql="SELECT d.device_id,d.display_name,d.location,d.status,d.last_camera_id,"
        "d.last_seen_at,COUNT(o.id) FROM devices d LEFT JOIN behavior_observations o "
        "ON o.device_id=d.device_id GROUP BY d.device_id ORDER BY d.device_id;";
    sqlite3_stmt* s=nullptr; if(sqlite3_prepare_v2(database_,sql,-1,&s,nullptr)!=SQLITE_OK)return "{\"items\":[]}";
    std::string json="{\"items\":[";bool first=true;while(sqlite3_step(s)==SQLITE_ROW){if(!first)json+=',';first=false;json+="{\"device_id\":\""+jsonEscape(text(s,0))+"\",\"display_name\":\""+jsonEscape(text(s,1))+"\",\"location\":\""+jsonEscape(text(s,2))+"\",\"status\":\""+jsonEscape(text(s,3))+"\",\"camera_id\":"+std::to_string(sqlite3_column_int(s,4))+",\"last_seen_at\":\""+jsonEscape(text(s,5))+"\",\"observation_count\":"+std::to_string(sqlite3_column_int64(s,6))+"}";}sqlite3_finalize(s);return json+"]}";
}

std::string SqliteBehaviorRepository::lastError() const { std::lock_guard<std::mutex> lock(mutex_); return last_error_; }
bool SqliteBehaviorRepository::insertAlarmEventLocked(
    std::int64_t alarm_id, const std::string& event_type,
    const std::string& occurred_at, std::optional<std::int64_t> job_id,
    const std::string& note) {
    const char* sql =
        "INSERT INTO alarm_events(alarm_id,event_type,occurred_at,job_id,note) "
        "VALUES(?,?,COALESCE(NULLIF(?,''),strftime('%Y-%m-%d %H:%M:%f','now')),?,?);";
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database_, sql, -1, &statement, nullptr) != SQLITE_OK) {
        setErrorLocked(sqlite3_errmsg(database_));
        return false;
    }
    sqlite3_bind_int64(statement, 1, alarm_id);
    sqlite3_bind_text(statement, 2, event_type.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(statement, 3, occurred_at.c_str(), -1, SQLITE_TRANSIENT);
    if (job_id) sqlite3_bind_int64(statement, 4, *job_id);
    else sqlite3_bind_null(statement, 4);
    sqlite3_bind_text(statement, 5, note.c_str(), -1, SQLITE_TRANSIENT);
    const bool ok = sqlite3_step(statement) == SQLITE_DONE;
    if (!ok) setErrorLocked(sqlite3_errmsg(database_));
    sqlite3_finalize(statement);
    return ok;
}
bool SqliteBehaviorRepository::executeLocked(const char* sql){char* e=nullptr;int r=sqlite3_exec(database_,sql,nullptr,nullptr,&e);if(r==SQLITE_OK)return true;setErrorLocked(e?e:sqlite3_errmsg(database_));sqlite3_free(e);return false;}
void SqliteBehaviorRepository::setErrorLocked(const std::string& message){last_error_=message;}

}  // namespace svss
