#include "video/rtsp_frame_reader.h"

#include <cstring>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libswscale/swscale.h>
}

namespace svss::client {

namespace {

std::string ffmpegErrorToString(int error_code) {
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(error_code, buffer, sizeof(buffer));
    return std::string(buffer);
}

std::int64_t framePtsMs(const AVFrame* frame, const AVStream* stream) {
    const std::int64_t pts = frame->best_effort_timestamp;
    if (pts == AV_NOPTS_VALUE) {
        return 0;
    }
    return av_rescale_q(pts, stream->time_base, AVRational{1, 1000});
}

}  // namespace

RtspFrameReader::RtspFrameReader() {
    avformat_network_init();
}

RtspFrameReader::~RtspFrameReader() {
    close();
}

bool RtspFrameReader::open(const std::string& rtsp_url, std::string& error) {
    close();
    error.clear();

    AVDictionary* options = nullptr;
    av_dict_set(&options, "rtsp_transport", "tcp", 0);
    av_dict_set(&options, "stimeout", "5000000", 0);
    av_dict_set(&options, "analyzeduration", "5000000", 0);
    av_dict_set(&options, "probesize", "10485760", 0);

    int ret = avformat_open_input(&format_ctx_, rtsp_url.c_str(), nullptr, &options);
    av_dict_free(&options);
    if (ret < 0) {
        error = "cannot open " + rtsp_url + ": " + ffmpegErrorToString(ret);
        close();
        return false;
    }

    ret = avformat_find_stream_info(format_ctx_, nullptr);
    if (ret < 0) {
        error = "cannot read stream info: " + ffmpegErrorToString(ret);
        close();
        return false;
    }

    ret = av_find_best_stream(format_ctx_, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (ret < 0) {
        error = "no video stream found: " + ffmpegErrorToString(ret);
        close();
        return false;
    }
    video_stream_index_ = ret;

    AVStream* video_stream = format_ctx_->streams[video_stream_index_];
    const AVCodecParameters* codec_params = video_stream->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(codec_params->codec_id);
    if (decoder == nullptr) {
        error = "unsupported codec " + std::string(avcodec_get_name(codec_params->codec_id));
        close();
        return false;
    }

    codec_ctx_ = avcodec_alloc_context3(decoder);
    if (codec_ctx_ == nullptr) {
        error = "cannot allocate codec context";
        close();
        return false;
    }

    ret = avcodec_parameters_to_context(codec_ctx_, codec_params);
    if (ret < 0) {
        error = "cannot copy codec parameters: " + ffmpegErrorToString(ret);
        close();
        return false;
    }

    ret = avcodec_open2(codec_ctx_, decoder, nullptr);
    if (ret < 0) {
        error = "cannot open codec: " + ffmpegErrorToString(ret);
        close();
        return false;
    }

    codec_name_ = avcodec_get_name(codec_params->codec_id);
    return true;
}

bool RtspFrameReader::readFrame(RgbVideoFrame& frame, std::string& error) {
    frame = RgbVideoFrame{};
    error.clear();

    if (!isOpen()) {
        error = "reader is not open";
        return false;
    }

    AVPacket* packet = av_packet_alloc();
    AVFrame* decoded = av_frame_alloc();
    if (packet == nullptr || decoded == nullptr) {
        av_packet_free(&packet);
        av_frame_free(&decoded);
        error = "cannot allocate packet/frame";
        return false;
    }

    while (true) {
        int ret = av_read_frame(format_ctx_, packet);
        if (ret < 0) {
            error = "cannot read packet: " + ffmpegErrorToString(ret);
            av_packet_free(&packet);
            av_frame_free(&decoded);
            return false;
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
            error = "cannot send packet: " + ffmpegErrorToString(ret);
            av_packet_free(&packet);
            av_frame_free(&decoded);
            return false;
        }

        while (true) {
            ret = avcodec_receive_frame(codec_ctx_, decoded);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            if (ret < 0) {
                error = "cannot receive frame: " + ffmpegErrorToString(ret);
                av_packet_free(&packet);
                av_frame_free(&decoded);
                return false;
            }

            const bool converted = convertFrame(decoded, frame, error);
            av_frame_unref(decoded);
            av_packet_free(&packet);
            av_frame_free(&decoded);
            return converted;
        }
    }
}

void RtspFrameReader::close() {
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
    video_stream_index_ = -1;
    codec_name_.clear();
}

bool RtspFrameReader::isOpen() const {
    return format_ctx_ != nullptr && codec_ctx_ != nullptr && video_stream_index_ >= 0;
}

int RtspFrameReader::streamIndex() const {
    return video_stream_index_;
}

int RtspFrameReader::declaredWidth() const {
    return codec_ctx_ == nullptr ? 0 : codec_ctx_->width;
}

int RtspFrameReader::declaredHeight() const {
    return codec_ctx_ == nullptr ? 0 : codec_ctx_->height;
}

std::string RtspFrameReader::codecName() const {
    return codec_name_;
}

bool RtspFrameReader::convertFrame(const AVFrame* frame,
                                   RgbVideoFrame& output,
                                   std::string& error) {
    AVStream* stream = format_ctx_->streams[video_stream_index_];
    const auto source_format = static_cast<AVPixelFormat>(frame->format);
    sws_ctx_ = sws_getCachedContext(sws_ctx_,
                                    frame->width,
                                    frame->height,
                                    source_format,
                                    frame->width,
                                    frame->height,
                                    AV_PIX_FMT_RGB24,
                                    SWS_BILINEAR,
                                    nullptr,
                                    nullptr,
                                    nullptr);
    if (sws_ctx_ == nullptr) {
        error = "cannot create swscale context";
        return false;
    }

    output.width = frame->width;
    output.height = frame->height;
    output.pts_ms = framePtsMs(frame, stream);
    output.rgb24.assign(static_cast<std::size_t>(frame->width) *
                            static_cast<std::size_t>(frame->height) * 3U,
                        0);

    std::uint8_t* dst_data[] = {output.rgb24.data(), nullptr, nullptr, nullptr};
    const int dst_linesize[] = {frame->width * 3, 0, 0, 0};
    const int converted_height = sws_scale(sws_ctx_,
                                           frame->data,
                                           frame->linesize,
                                           0,
                                           frame->height,
                                           dst_data,
                                           dst_linesize);
    if (converted_height != frame->height) {
        error = "incomplete frame conversion";
        output = RgbVideoFrame{};
        return false;
    }

    return true;
}

}  // namespace svss::client
