#include "video/video_frame_source.h"

#include <utility>

#include "video/rtsp_frame_reader.h"

namespace svss::client {

namespace {

class HostRtspFrameSource final : public VideoFrameSource {
public:
    explicit HostRtspFrameSource(std::string url) : url_(std::move(url)) {}

    bool open(std::string& error) override {
        return reader_.open(url_, error);
    }

    bool readFrame(RgbVideoFrame& frame, std::string& error) override {
        return reader_.readFrame(frame, error);
    }

    void close() override {
        reader_.close();
    }

    std::string description() const override {
        return "host-rtsp:" + url_;
    }

private:
    std::string url_;
    RtspFrameReader reader_;
};

class BoardLocalFrameSource final : public VideoFrameSource {
public:
    explicit BoardLocalFrameSource(std::string device) : device_(std::move(device)) {}

    bool open(std::string& error) override {
        error = "board-local V4L2 source is not implemented in the host build: " + device_;
        return false;
    }

    bool readFrame(RgbVideoFrame&, std::string& error) override {
        error = "board-local V4L2 source is not open";
        return false;
    }

    void close() override {}

    std::string description() const override {
        return "board-v4l2:" + device_;
    }

private:
    std::string device_;
};

}  // namespace

std::unique_ptr<VideoFrameSource> createHostRtspFrameSource(std::string rtsp_url) {
    return std::make_unique<HostRtspFrameSource>(std::move(rtsp_url));
}

std::unique_ptr<VideoFrameSource> createBoardLocalFrameSource(std::string device) {
    return std::make_unique<BoardLocalFrameSource>(std::move(device));
}

}  // namespace svss::client
