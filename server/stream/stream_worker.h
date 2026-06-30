#pragma once

#include <atomic>
#include <memory>
#include <thread>

#include "common/blocking_queue.h"
#include "common/video_frame.h"
#include "stream/rtsp_source.h"

namespace svss {

class StreamWorker {
public:
    using FrameQueue = BlockingQueue<VideoFrame>;

    StreamWorker(RtspSource source, std::shared_ptr<FrameQueue> frame_queue);
    ~StreamWorker();

    StreamWorker(const StreamWorker&) = delete;
    StreamWorker& operator=(const StreamWorker&) = delete;

    bool start();
    void stop();
    bool running() const;

private:
    void run();

    RtspSource source_;
    std::shared_ptr<FrameQueue> frame_queue_;
    std::thread worker_thread_;
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> running_{false};
};

}  // namespace svss
