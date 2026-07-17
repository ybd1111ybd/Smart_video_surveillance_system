#pragma once

#include <memory>
#include <string>

#include "video/video_frame.h"

namespace svss::client {

class VideoFrameSource {
public:
    virtual ~VideoFrameSource() = default;

    virtual bool open(std::string& error) = 0;
    virtual bool readFrame(RgbVideoFrame& frame, std::string& error) = 0;
    virtual void close() = 0;
    virtual std::string description() const = 0;
};

std::unique_ptr<VideoFrameSource> createHostRtspFrameSource(std::string rtsp_url);
std::unique_ptr<VideoFrameSource> createBoardLocalFrameSource(
    std::string device = "/dev/video1");

}  // namespace svss::client
