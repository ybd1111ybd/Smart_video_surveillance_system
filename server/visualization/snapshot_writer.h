#pragma once

#include <string>
#include <vector>

#include "common/video_frame.h"
#include "inference/detection.h"

namespace svss {

class SnapshotWriter {
public:
    explicit SnapshotWriter(std::string output_dir);

    bool writeDetections(const VideoFrame& frame,
                         const std::vector<Detection>& detections,
                         int frame_index,
                         std::string& output_path) const;

private:
    std::string output_dir_;
};

}  // namespace svss
