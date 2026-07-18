#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

#include "behavior/behavior_types.h"

struct sqlite3;

namespace svss {

class SqliteBehaviorRepository {
public:
    explicit SqliteBehaviorRepository(std::string database_path);
    ~SqliteBehaviorRepository();

    bool open();
    void close();
    bool initializeSchema();
    bool insertObservation(const BehaviorAnalysis& analysis,
                           const BehaviorCandidate& candidate);
    std::optional<std::int64_t> activeAlarmId(const std::string& device_id,
                                               int camera_id,
                                               const std::string& behavior_type);
    std::optional<std::int64_t> createAlarm(const BehaviorAnalysis& analysis,
                                             const BehaviorRuleResult& result);
    bool updateActiveAlarm(std::int64_t alarm_id, const BehaviorAnalysis& analysis,
                           double confidence);
    bool recoverAlarm(std::int64_t alarm_id, const BehaviorAnalysis& analysis);
    bool acknowledgeAlarm(std::int64_t alarm_id, const std::string& note);
    std::optional<std::int64_t> deleteAlarm(std::int64_t alarm_id);
    std::optional<std::int64_t> deleteAllAlarms();

    std::string listAlarmsJson(const std::string& type, const std::string& status,
                               int limit, int offset);
    std::optional<std::string> alarmJson(std::int64_t alarm_id);
    std::string summaryJson();
    std::string devicesJson();
    std::string lastError() const;

private:
    bool insertAlarmEventLocked(std::int64_t alarm_id, const std::string& event_type,
                                const std::string& occurred_at,
                                std::optional<std::int64_t> job_id,
                                const std::string& note);
    bool executeLocked(const char* sql);
    void setErrorLocked(const std::string& message);

    std::string database_path_;
    sqlite3* database_ = nullptr;
    mutable std::mutex mutex_;
    std::string last_error_;
};

}  // namespace svss
