#include "stream/stream_worker.h"

#include <iostream>
#include <utility>

#include "decoder/ffmpeg_decoder.h"

namespace svss {

StreamWorker::StreamWorker(RtspSource source, std::shared_ptr<FrameQueue> frame_queue)
    : source_(std::move(source)), frame_queue_(std::move(frame_queue)) {}

StreamWorker::~StreamWorker() {
    stop();
}

bool StreamWorker::start() {
    if (running_ || frame_queue_ == nullptr || !source_.enabled || source_.url.empty()) {
        return false;
    }

    stop_requested_ = false;
    running_ = true;
    worker_thread_ = std::thread(&StreamWorker::run, this);
    return true;
}

void StreamWorker::stop() {
    stop_requested_ = true;
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

bool StreamWorker::running() const {
    return running_;
}

void StreamWorker::run() {
    FFmpegDecoder decoder;
    if (!decoder.open(source_.camera_id, source_.url)) {
        running_ = false;
        frame_queue_->close();
        return;
    }

    std::cout << "StreamWorker started: camera=" << source_.camera_id
              << ", name=" << source_.name
              << ", url=" << source_.url << '\n';

    std::int64_t frame_sequence = 0;
    while (!stop_requested_) {
        VideoFrame frame;
        if (!decoder.readFrame(frame)) {
            std::cerr << "StreamWorker stopped: failed to read frame, camera="
                      << source_.camera_id << '\n';
            break;
        }
        frame.sequence = ++frame_sequence;

        if (!frame_queue_->push(std::move(frame))) {
            break;
        }
    }

    decoder.close();
    running_ = false;
    frame_queue_->close();
    std::cout << "StreamWorker stopped: camera=" << source_.camera_id << '\n';
}

}  // namespace svss
