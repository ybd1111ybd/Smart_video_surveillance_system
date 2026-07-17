#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "common/video_frame.h"
#include "alarm/alarm_event.h"
#include "inference/detection.h"

namespace svss {

class WebSocketServer;

class DetectionPublisher {
public:
    explicit DetectionPublisher(std::string endpoint = "ws://0.0.0.0:9000");
    explicit DetectionPublisher(std::shared_ptr<WebSocketServer> server,
                                std::string endpoint = "ws://0.0.0.0:9000");

    std::string buildDetectionMessage(const VideoFrame& frame,
                                      const std::vector<Detection>& detections);
    void publishDetection(const VideoFrame& frame,
                          const std::vector<Detection>& detections);
    std::string buildAlarmMessage(const VideoFrame& frame, const AlarmEvent& event);
    void publishAlarm(const VideoFrame& frame, const AlarmEvent& event);

private:
    std::string endpoint_;
    std::shared_ptr<WebSocketServer> server_;
    std::uint64_t sequence_ = 0;
};

}  // namespace svss
