#pragma once

#include <string>

#include "video/video_frame.h"

struct AVCodecContext;
struct AVFormatContext;
struct AVFrame;
struct SwsContext;

namespace svss::client {

class RtspFrameReader {
public:
    RtspFrameReader();
    ~RtspFrameReader();

    RtspFrameReader(const RtspFrameReader&) = delete;
    RtspFrameReader& operator=(const RtspFrameReader&) = delete;

    bool open(const std::string& rtsp_url, std::string& error);
    bool readFrame(RgbVideoFrame& frame, std::string& error);
    void close();

    bool isOpen() const;
    int streamIndex() const;
    int declaredWidth() const;
    int declaredHeight() const;
    std::string codecName() const;

private:
    bool convertFrame(const AVFrame* frame, RgbVideoFrame& output, std::string& error);

    AVFormatContext* format_ctx_ = nullptr;
    AVCodecContext* codec_ctx_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    int video_stream_index_ = -1;
    std::string codec_name_;
};

}  // namespace svss::client
