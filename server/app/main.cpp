#include <iostream>
#include <memory>
#include <string>

#include "common/blocking_queue.h"
#include "common/video_frame.h"
#include "stream/rtsp_source.h"
#include "stream/stream_worker.h"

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

    std::cout << "Smart Video Surveillance AI Server scaffold\n";
    std::cout << "Config path: " << config_path << '\n';
    std::cout << "Phase 2 target: RTSP simulation ingest and decode\n";
    std::cout << "RTSP URL: " << rtsp_url << '\n';
    std::cout << "Frame limit: " << frame_limit << '\n';
    std::cout.flush();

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
            return 2;
        }

        std::cout << "Consumed frame " << frame_index
                  << ": camera=" << frame->camera_id
                  << ", size=" << frame->width << "x" << frame->height
                  << ", format=" << pixelFormatName(frame->pixel_format)
                  << ", bytes=" << frame->data.size()
                  << ", pts_ms=" << frame->pts_ms
                  << ", queue_size=" << frame_queue->size() << '\n';
    }

    stream_worker.stop();
    return 0;
}
