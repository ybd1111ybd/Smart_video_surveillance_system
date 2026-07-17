#include "websocket/detection_publisher.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "websocket/websocket_server.h"

namespace svss {

namespace {

std::string escapeJson(const std::string& value) {
    std::ostringstream escaped;
    for (const char c : value) {
        switch (c) {
            case '\\':
                escaped << "\\\\";
                break;
            case '"':
                escaped << "\\\"";
                break;
            case '\n':
                escaped << "\\n";
                break;
            case '\r':
                escaped << "\\r";
                break;
            case '\t':
                escaped << "\\t";
                break;
            default:
                escaped << c;
                break;
        }
    }
    return escaped.str();
}

std::string localTimestamp() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto millis = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t time = system_clock::to_time_t(now);

    std::tm local_time{};
#if defined(_WIN32)
    localtime_s(&local_time, &time);
#else
    localtime_r(&time, &local_time);
#endif

    std::ostringstream oss;
    oss << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S")
        << '.' << std::setw(3) << std::setfill('0') << millis.count();
    return oss.str();
}

}  // namespace

DetectionPublisher::DetectionPublisher(std::string endpoint)
    : endpoint_(std::move(endpoint)) {}

DetectionPublisher::DetectionPublisher(std::shared_ptr<WebSocketServer> server,
                                       std::string endpoint)
    : endpoint_(std::move(endpoint)), server_(std::move(server)) {}

std::string DetectionPublisher::buildDetectionMessage(
    const VideoFrame& frame,
    const std::vector<Detection>& detections) {
    ++sequence_;

    std::ostringstream json;
    json.setf(std::ios::fixed);
    json.precision(4);

    json << "{"
         << "\"version\":\"1.0\","
         << "\"type\":\"detection\","
         << "\"camera_id\":" << frame.camera_id << ','
         << "\"timestamp\":\"" << localTimestamp() << "\","
         << "\"sequence\":" << sequence_ << ','
         << "\"payload\":{"
         << "\"frame\":{"
         << "\"width\":" << frame.width << ','
         << "\"height\":" << frame.height << ','
         << "\"pts_ms\":" << frame.pts_ms << ','
         << "\"sequence\":" << frame.sequence
         << "},"
         << "\"objects\":[";

    for (std::size_t i = 0; i < detections.size(); ++i) {
        const Detection& detection = detections[i];
        if (i > 0) {
            json << ',';
        }
        json << "{"
             << "\"track_id\":" << detection.track_id << ','
             << "\"class_id\":" << detection.class_id << ','
             << "\"class_name\":\"" << escapeJson(detection.class_name) << "\","
             << "\"confidence\":" << detection.confidence << ','
             << "\"bbox\":{"
             << "\"x\":" << detection.x1 << ','
             << "\"y\":" << detection.y1 << ','
             << "\"w\":" << detection.x2 - detection.x1 << ','
             << "\"h\":" << detection.y2 - detection.y1
             << "}"
             << "}";
    }

    json << "]}}";
    return json.str();
}

void DetectionPublisher::publishDetection(const VideoFrame& frame,
                                          const std::vector<Detection>& detections) {
    const std::string message = buildDetectionMessage(frame, detections);
    if (server_) {
        server_->broadcast(message);
        std::cout << "WebSocket broadcast to " << server_->clientCount()
                  << " clients: " << message << '\n';
        return;
    }
    std::cout << "WebSocket mock publish to " << endpoint_ << ": " << message << '\n';
}

std::string DetectionPublisher::buildAlarmMessage(const VideoFrame& frame,
                                                   const AlarmEvent& event) {
    ++sequence_;

    const Detection& detection = event.detection;
    std::ostringstream json;
    json.setf(std::ios::fixed);
    json.precision(4);
    json << "{"
         << "\"version\":\"1.0\","
         << "\"type\":\"alarm\","
         << "\"camera_id\":" << frame.camera_id << ','
         << "\"timestamp\":\"" << localTimestamp() << "\","
         << "\"sequence\":" << sequence_ << ','
         << "\"payload\":{"
         << "\"alarm_id\":" << event.alarm_id << ','
         << "\"alarm_type\":\"" << escapeJson(event.alarm_type) << "\","
         << "\"alarm_level\":\"" << escapeJson(event.alarm_level) << "\","
         << "\"track_id\":" << detection.track_id << ','
         << "\"class_name\":\"" << escapeJson(detection.class_name) << "\","
         << "\"confidence\":" << detection.confidence << ','
         << "\"bbox\":{"
         << "\"x\":" << detection.x1 << ','
         << "\"y\":" << detection.y1 << ','
         << "\"w\":" << detection.x2 - detection.x1 << ','
         << "\"h\":" << detection.y2 - detection.y1 << "},"
         << "\"roi_name\":\"" << escapeJson(event.roi_name) << "\","
         << "\"image_path\":\"" << escapeJson(event.image_path) << "\","
         << "\"status\":\"" << escapeJson(event.status) << "\""
         << "}}";
    return json.str();
}

void DetectionPublisher::publishAlarm(const VideoFrame& frame, const AlarmEvent& event) {
    const std::string message = buildAlarmMessage(frame, event);
    if (server_) {
        server_->broadcast(message);
        std::cout << "WebSocket alarm broadcast to " << server_->clientCount()
                  << " clients: " << message << '\n';
        return;
    }
    std::cout << "WebSocket alarm mock publish to " << endpoint_ << ": " << message << '\n';
}

}  // namespace svss
