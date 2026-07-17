#include <iostream>
#include <memory>
#include <string>
#include <algorithm>

#include "common/blocking_queue.h"
#include "common/video_frame.h"
#include "alarm/roi_intrusion_rule.h"
#include "inference/preprocess.h"
#include "inference/tensorrt_detector.h"
#include "stream/rtsp_source.h"
#include "stream/stream_worker.h"
#include "tracking/byte_tracker.h"
#include "visualization/snapshot_writer.h"
#include "websocket/detection_publisher.h"
#include "websocket/websocket_server.h"

namespace {

const char* pixelFormatName(svss::PixelFormat format) {
    switch (format) {
        case svss::PixelFormat::Bgr24:
            return "bgr24";
        case svss::PixelFormat::Rgb24:
            return "rgb24";
        case svss::PixelFormat::Nv12:
            return "nv12";
        case svss::PixelFormat::Yuv420p:
            return "yuv420p";
        default:
            return "unknown";
    }
}

}  // namespace

int main(int argc, char** argv) {
    const char* config_path = argc > 1 ? argv[1] : "config/server.yaml";
    const char* rtsp_url = argc > 2 ? argv[2] : "rtsp://127.0.0.1:8554/live";
    const int frame_limit = argc > 3 ? std::stoi(argv[3]) : 30;
    const char* engine_path = argc > 4 ? argv[4] : "deploy/ai_server/models/engine/yolov8n_fp16.engine";
    const float confidence_threshold = argc > 5 ? std::stof(argv[5]) : 0.45F;
    const float nms_threshold = argc > 6 ? std::stof(argv[6]) : 0.35F;
    const int websocket_port = argc > 7 ? std::stoi(argv[7]) : 9000;

    std::cout << "Smart Video Surveillance AI Server scaffold\n";
    std::cout << "Config path: " << config_path << '\n';
    std::cout << "Phase 3 target: TensorRT inference pipeline\n";
    std::cout << "RTSP URL: " << rtsp_url << '\n';
    std::cout << "Frame limit: " << frame_limit << '\n';
    std::cout << "Engine path: " << engine_path << '\n';
    std::cout << "Confidence threshold: " << confidence_threshold << '\n';
    std::cout << "NMS threshold: " << nms_threshold << '\n';
    std::cout << "WebSocket port: " << websocket_port << '\n';
    std::cout.flush();

    svss::YoloPreprocessor preprocessor(640, 640);
    svss::YoloTensorRTDetector detector;
    detector.setThresholds(confidence_threshold, nms_threshold);
    if (!detector.loadEngine(engine_path)) {
        return 3;
    }
    svss::SnapshotWriter snapshot_writer("deploy/ai_server/snapshots");
    auto websocket_server =
        std::make_shared<svss::WebSocketServer>("0.0.0.0",
                                                static_cast<unsigned short>(websocket_port));
    if (!websocket_server->start()) {
        std::cerr << "Failed to start WebSocket server\n";
        return 6;
    }
    svss::DetectionPublisher detection_publisher(
        websocket_server, "ws://0.0.0.0:" + std::to_string(websocket_port));
    svss::ByteTracker tracker;
    svss::RoiIntrusionRule intrusion_rule;

    auto frame_queue = std::make_shared<svss::BlockingQueue<svss::VideoFrame>>(5);
    svss::RtspSource source{
        .camera_id = 1,
        .name = "simulated-camera",
        .url = rtsp_url,
        .enabled = true,
    };

    svss::StreamWorker stream_worker(source, frame_queue);
    if (!stream_worker.start()) {
        std::cerr << "Failed to start stream worker\n";
        return 1;
    }

    for (int frame_index = 1; frame_index <= frame_limit; ++frame_index) {
        auto frame = frame_queue->pop();
        if (!frame.has_value()) {
            std::cerr << "Failed to consume frame " << frame_index << '\n';
            stream_worker.stop();
            websocket_server->stop();
            return 2;
        }

        svss::TensorInput tensor_input;
        if (!preprocessor.preprocess(*frame, tensor_input)) {
            std::cerr << "Failed to preprocess frame " << frame_index << '\n';
            stream_worker.stop();
            websocket_server->stop();
            return 4;
        }

        std::vector<svss::Detection> detections;
        if (!detector.infer(tensor_input, detections)) {
            std::cerr << "Failed to run detector for frame " << frame_index << '\n';
            stream_worker.stop();
            websocket_server->stop();
            return 5;
        }
        detections = tracker.update(detections);
        const auto alarms = intrusion_rule.evaluate(*frame, detections);

        std::cout << "Consumed frame " << frame_index
                  << ": camera=" << frame->camera_id
                  << ", size=" << frame->width << "x" << frame->height
                  << ", format=" << pixelFormatName(frame->pixel_format)
                  << ", bytes=" << frame->data.size()
                  << ", pts_ms=" << frame->pts_ms
                  << ", queue_size=" << frame_queue->size()
                  << ", tensor=1x3x" << tensor_input.height << "x" << tensor_input.width
                  << ", elements=" << tensor_input.elementCount()
                  << ", scale=" << tensor_input.letterbox.scale
                  << ", pad_x=" << tensor_input.letterbox.pad_x
                  << ", pad_y=" << tensor_input.letterbox.pad_y
                  << ", detections=" << detections.size() << '\n';
        const std::size_t print_count = std::min<std::size_t>(detections.size(), 5);
        for (std::size_t i = 0; i < print_count; ++i) {
            const auto& det = detections[i];
            std::cout << "  Detection " << (i + 1)
                      << ": class=" << det.class_name
                      << ", id=" << det.class_id
                      << ", conf=" << det.confidence
                      << ", track_id=" << det.track_id
                      << ", box=(" << det.x1 << "," << det.y1
                      << ")-(" << det.x2 << "," << det.y2 << ")\n";
        }

        if (!detections.empty()) {
            std::string snapshot_path;
            if (snapshot_writer.writeDetections(*frame, detections, frame_index, snapshot_path)) {
                std::cout << "Snapshot saved: " << snapshot_path << '\n';
            }
        }
        detection_publisher.publishDetection(*frame, detections);
        for (const auto& alarm : alarms) {
            detection_publisher.publishAlarm(*frame, alarm);
        }
    }

    stream_worker.stop();
    websocket_server->stop();
    return 0;
}
