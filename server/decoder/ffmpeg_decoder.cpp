#include "decoder/ffmpeg_decoder.h"

#include <cstdint>
#include <iostream>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libswscale/swscale.h>
}

namespace svss {

namespace {

std::string ffmpegErrorToString(int error_code) {
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(error_code, buffer, sizeof(buffer));
    return std::string(buffer);
}

int64_t framePtsMs(const AVFrame* av_frame, const AVStream* stream) {
    int64_t pts = av_frame->best_effort_timestamp;
    if (pts == AV_NOPTS_VALUE) {
        return 0;
    }
    return av_rescale_q(pts, stream->time_base, AVRational{1, 1000});
}

bool convertFrameToBgr24(AVFrame* av_frame, SwsContext*& sws_ctx, VideoFrame& frame) {
    const int width = av_frame->width;
    const int height = av_frame->height;
    const AVPixelFormat src_format = static_cast<AVPixelFormat>(av_frame->format);

    sws_ctx = sws_getCachedContext(
        sws_ctx,
        width,
        height,
        src_format,
        width,
        height,
        AV_PIX_FMT_BGR24,
        SWS_BILINEAR,
        nullptr,
        nullptr,
        nullptr);
    if (sws_ctx == nullptr) {
        std::cerr << "FFmpegDecoder convert failed: cannot create swscale context\n";
        return false;
    }

    frame.data.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3);
    std::uint8_t* dst_data[4] = {frame.data.data(), nullptr, nullptr, nullptr};
    int dst_linesize[4] = {width * 3, 0, 0, 0};

    int scaled_height = sws_scale(
        sws_ctx,
        av_frame->data,
        av_frame->linesize,
        0,
        height,
        dst_data,
        dst_linesize);
    if (scaled_height != height) {
        std::cerr << "FFmpegDecoder convert failed: expected height " << height
                  << ", got " << scaled_height << '\n';
        return false;
    }

    frame.pixel_format = PixelFormat::Bgr24;
    return true;
}

}  // namespace

FFmpegDecoder::~FFmpegDecoder() {
    close();
}

bool FFmpegDecoder::open(int camera_id, const std::string& rtsp_url) {
    close();

    if (rtsp_url.empty()) {
        std::cerr << "FFmpegDecoder open failed: empty RTSP URL\n";
        return false;
    }

    camera_id_ = camera_id;
    rtsp_url_ = rtsp_url;

    avformat_network_init();

    AVDictionary* options = nullptr;
    av_dict_set(&options, "rtsp_transport", "tcp", 0);
    av_dict_set(&options, "stimeout", "5000000", 0);
    av_dict_set(&options, "analyzeduration", "5000000", 0);
    av_dict_set(&options, "probesize", "10485760", 0);

    int ret = avformat_open_input(&format_ctx_, rtsp_url_.c_str(), nullptr, &options);
    av_dict_free(&options);
    if (ret < 0) {
        std::cerr << "FFmpegDecoder open failed: cannot open " << rtsp_url_
                  << ": " << ffmpegErrorToString(ret) << '\n';
        close();
        return false;
    }

    ret = avformat_find_stream_info(format_ctx_, nullptr);
    if (ret < 0) {
        std::cerr << "FFmpegDecoder open failed: cannot read stream info: "
                  << ffmpegErrorToString(ret) << '\n';
        close();
        return false;
    }

    ret = av_find_best_stream(format_ctx_, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (ret < 0) {
        std::cerr << "FFmpegDecoder open failed: no video stream found: "
                  << ffmpegErrorToString(ret) << '\n';
        close();
        return false;
    }
    video_stream_index_ = ret;

    AVStream* video_stream = format_ctx_->streams[video_stream_index_];
    const AVCodecParameters* codec_params = video_stream->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codec_params->codec_id);
    if (decoder == nullptr) {
        std::cerr << "FFmpegDecoder open failed: unsupported codec "
                  << avcodec_get_name(codec_params->codec_id) << '\n';
        close();
        return false;
    }

    codec_ctx_ = avcodec_alloc_context3(decoder);
    if (codec_ctx_ == nullptr) {
        std::cerr << "FFmpegDecoder open failed: cannot allocate codec context\n";
        close();
        return false;
    }

    ret = avcodec_parameters_to_context(codec_ctx_, codec_params);
    if (ret < 0) {
        std::cerr << "FFmpegDecoder open failed: cannot copy codec parameters: "
                  << ffmpegErrorToString(ret) << '\n';
        close();
        return false;
    }

    ret = avcodec_open2(codec_ctx_, decoder, nullptr);
    if (ret < 0) {
        std::cerr << "FFmpegDecoder open failed: cannot open codec: "
                  << ffmpegErrorToString(ret) << '\n';
        close();
        return false;
    }

    width_ = codec_ctx_->width;
    height_ = codec_ctx_->height;
    codec_name_ = avcodec_get_name(codec_params->codec_id);
    opened_ = true;

    std::cout << "FFmpegDecoder opened camera " << camera_id_
              << ": url=" << rtsp_url_
              << ", stream_index=" << video_stream_index_
              << ", codec=" << codec_name_
              << ", size=" << width_ << "x" << height_ << '\n';
    return true;
}

bool FFmpegDecoder::readFrame(VideoFrame& frame) {
    if (!opened_) {
        return false;
    }

    AVPacket* packet = av_packet_alloc();
    AVFrame* av_frame = av_frame_alloc();
    if (packet == nullptr || av_frame == nullptr) {
        std::cerr << "FFmpegDecoder read failed: cannot allocate packet/frame\n";
        av_packet_free(&packet);
        av_frame_free(&av_frame);
        return false;
    }

    bool decoded = false;
    while (!decoded) {
        int ret = av_read_frame(format_ctx_, packet);
        if (ret < 0) {
            std::cerr << "FFmpegDecoder read failed: cannot read packet: "
                      << ffmpegErrorToString(ret) << '\n';
            break;
        }

        if (packet->stream_index != video_stream_index_) {
            av_packet_unref(packet);
            continue;
        }

        ret = avcodec_send_packet(codec_ctx_, packet);
        av_packet_unref(packet);
        if (ret == AVERROR(EAGAIN)) {
            continue;
        }
        if (ret < 0) {
            std::cerr << "FFmpegDecoder read failed: cannot send packet: "
                      << ffmpegErrorToString(ret) << '\n';
            break;
        }

        ret = avcodec_receive_frame(codec_ctx_, av_frame);
        if (ret == AVERROR(EAGAIN)) {
            continue;
        }
        if (ret == AVERROR_EOF) {
            std::cerr << "FFmpegDecoder read stopped: decoder reached EOF\n";
            break;
        }
        if (ret < 0) {
            std::cerr << "FFmpegDecoder read failed: cannot receive frame: "
                      << ffmpegErrorToString(ret) << '\n';
            break;
        }

        AVStream* video_stream = format_ctx_->streams[video_stream_index_];
        frame.camera_id = camera_id_;
        frame.width = av_frame->width;
        frame.height = av_frame->height;
        frame.pts_ms = framePtsMs(av_frame, video_stream);
        if (!convertFrameToBgr24(av_frame, sws_ctx_, frame)) {
            break;
        }

        if (width_ == 0 || height_ == 0) {
            width_ = frame.width;
            height_ = frame.height;
            std::cout << "FFmpegDecoder resolved video size from first frame: "
                      << width_ << "x" << height_ << '\n';
        }

        decoded = true;
    }

    av_packet_free(&packet);
    av_frame_free(&av_frame);
    return decoded;
}

void FFmpegDecoder::close() {
    if (sws_ctx_ != nullptr) {
        sws_freeContext(sws_ctx_);
        sws_ctx_ = nullptr;
    }
    if (codec_ctx_ != nullptr) {
        avcodec_free_context(&codec_ctx_);
    }
    if (format_ctx_ != nullptr) {
        avformat_close_input(&format_ctx_);
    }
    opened_ = false;
    rtsp_url_.clear();
    video_stream_index_ = -1;
    width_ = 0;
    height_ = 0;
    codec_name_.clear();
}

}  // namespace svss
