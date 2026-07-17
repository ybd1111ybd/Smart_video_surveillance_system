#pragma once

#include <functional>
#include <memory>
#include <string>

#include "behavior/behavior_types.h"
#include "behavior/temporal_behavior_rule.h"

namespace svss {

class SqliteBehaviorRepository;

class BehaviorEventService {
public:
    using Publisher = std::function<void(const std::string&)>;

    explicit BehaviorEventService(std::shared_ptr<SqliteBehaviorRepository> repository,
                                  Publisher publisher = {});
    bool process(const BehaviorAnalysis& analysis);
    std::string lastError() const;

private:
    std::shared_ptr<SqliteBehaviorRepository> repository_;
    Publisher publisher_;
    TemporalBehaviorRule rule_;
    std::string last_error_;
};

}  // namespace svss
