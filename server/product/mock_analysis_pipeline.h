#pragma once

#include "behavior/behavior_types.h"
#include "jobs/analysis_job.h"

namespace svss {

class MockAnalysisPipeline {
public:
    BehaviorAnalysis analyze(const AnalysisJob& job) const;
};

}  // namespace svss
