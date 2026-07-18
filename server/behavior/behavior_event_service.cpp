#include "behavior/behavior_event_service.h"

#include "common/json_utils.h"
#include "persistence/sqlite_behavior_repository.h"

namespace svss {

BehaviorEventService::BehaviorEventService(
    std::shared_ptr<SqliteBehaviorRepository> repository, Publisher publisher)
    : repository_(std::move(repository)), publisher_(std::move(publisher)) {}

bool BehaviorEventService::process(const BehaviorAnalysis& analysis) {
    if (!repository_) { last_error_ = "behavior repository is not configured"; return false; }
    for (const auto& candidate : analysis.candidates) {
        if (!repository_->insertObservation(analysis, candidate)) {
            last_error_ = repository_->lastError();
            return false;
        }
    }
    if (publisher_) {
        publisher_("{\"version\":\"1.0\",\"event_id\":\"job-" +
                   std::to_string(analysis.job_id) +
                   "-result\",\"event_type\":\"behavior.result\",\"occurred_at\":\"" +
                   jsonEscape(analysis.captured_at) + "\",\"data\":" +
                   behaviorAnalysisJson(analysis) + "}");
    }
    for (const auto& transition : rule_.observe(analysis)) {
        auto alarm_id = repository_->activeAlarmId(analysis.device_id, analysis.camera_id,
                                                   transition.behavior_type);
        bool started = false;
        if (transition.transition == BehaviorTransition::Started) {
            if (alarm_id) repository_->updateActiveAlarm(*alarm_id, analysis, transition.confidence);
            else { alarm_id = repository_->createAlarm(analysis, transition); started = true; }
        } else if (transition.transition == BehaviorTransition::Ongoing) {
            if (alarm_id) repository_->updateActiveAlarm(*alarm_id, analysis, transition.confidence);
            else { alarm_id = repository_->createAlarm(analysis, transition); started = true; }
        } else if (transition.transition == BehaviorTransition::Recovered && alarm_id) {
            repository_->recoverAlarm(*alarm_id, analysis);
        }
        if (publisher_ && alarm_id &&
            (started || transition.transition == BehaviorTransition::Recovered)) {
            const char* lifecycle = started ? "started" : "recovered";
            publisher_("{\"version\":\"1.0\",\"event_id\":\"alarm-" +
                       std::to_string(*alarm_id) + '-' + lifecycle +
                       "\",\"event_type\":\"alarm." + lifecycle +
                       "\",\"occurred_at\":\"" + jsonEscape(analysis.captured_at) +
                       "\",\"data\":{\"alarm_id\":" + std::to_string(*alarm_id) +
                       ",\"behavior_type\":\"" + jsonEscape(transition.behavior_type) +
                       "\",\"device_id\":\"" + jsonEscape(analysis.device_id) +
                       "\",\"camera_id\":" + std::to_string(analysis.camera_id) + "}}" );
        }
    }
    return true;
}

std::string BehaviorEventService::lastError() const { return last_error_; }

}  // namespace svss
