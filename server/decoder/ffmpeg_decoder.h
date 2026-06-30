#pragma once

#include <string>

#include "common/video_frame.h"

struct AVCodecContext;
struct AVFormatContext;
struct SwsContext;

namespace svss {

class FFmpegDecoder {
public:
    FFmpegDecoder() = default;
    ~FFmpegDecoder();

    FFmpegDecoder(const FFmpegDecoder&) = delete;
    FFmpegDecoder& operator=(const FFmpegDecoder&) = delete;

    bool open(int camera_id, const std::string& rtsp_url);
    bool readFrame(VideoFrame& frame);
    void close();

private:
    int camera_id_ = 0;
    std::string rtsp_url_;
    bool opened_ = false;
    AVFormatContext* format_ctx_ = nullptr;
    AVCodecContext* codec_ctx_ = nullptr;
    SwsContext* sws_ctx_ = nullptr;
    int video_stream_index_ = -1;
    int width_ = 0;
    int height_ = 0;
    std::string codec_name_;
};

}  // namespace svss
