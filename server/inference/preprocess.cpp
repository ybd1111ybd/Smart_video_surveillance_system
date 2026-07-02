#include "inference/preprocess.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>

namespace svss {

namespace {

constexpr std::uint8_t kLetterboxFill = 114;

int chwIndex(int channel, int y, int x, int height, int width) {
    return channel * height * width + y * width + x;
}

}  // namespace

YoloPreprocessor::YoloPreprocessor(int input_width, int input_height)
    : input_width_(input_width), input_height_(input_height) {}

bool YoloPreprocessor::preprocess(const VideoFrame& frame, TensorInput& output) const {
    if (frame.pixel_format != PixelFormat::Bgr24) {
        std::cerr << "YoloPreprocessor failed: expected BGR24 input frame\n";
        return false;
    }
    if (frame.width <= 0 || frame.height <= 0 || input_width_ <= 0 || input_height_ <= 0) {
        std::cerr << "YoloPreprocessor failed: invalid input or output dimensions\n";
        return false;
    }

    const std::size_t expected_size =
        static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 3;
    if (frame.data.size() != expected_size) {
        std::cerr << "YoloPreprocessor failed: expected " << expected_size
                  << " bytes, got " << frame.data.size() << '\n';
        return false;
    }

    const float scale = std::min(
        static_cast<float>(input_width_) / static_cast<float>(frame.width),
        static_cast<float>(input_height_) / static_cast<float>(frame.height));
    const int resized_width = std::max(1, static_cast<int>(std::round(frame.width * scale)));
    const int resized_height = std::max(1, static_cast<int>(std::round(frame.height * scale)));
    const int pad_x = (input_width_ - resized_width) / 2;
    const int pad_y = (input_height_ - resized_height) / 2;

    output.batch = 1;
    output.channels = 3;
    output.width = input_width_;
    output.height = input_height_;
    output.source_width = frame.width;
    output.source_height = frame.height;
    output.letterbox = LetterboxInfo{
        .scale = scale,
        .pad_x = pad_x,
        .pad_y = pad_y,
        .resized_width = resized_width,
        .resized_height = resized_height,
    };
    output.data.assign(static_cast<std::size_t>(3) * input_width_ * input_height_,
                       static_cast<float>(kLetterboxFill) / 255.0F);

    for (int y = 0; y < input_height_; ++y) {
        const int src_y_unclamped = static_cast<int>(std::floor((y - pad_y) / scale));
        if (y < pad_y || y >= pad_y + resized_height ||
            src_y_unclamped < 0 || src_y_unclamped >= frame.height) {
            continue;
        }

        for (int x = 0; x < input_width_; ++x) {
            const int src_x_unclamped = static_cast<int>(std::floor((x - pad_x) / scale));
            if (x < pad_x || x >= pad_x + resized_width ||
                src_x_unclamped < 0 || src_x_unclamped >= frame.width) {
                continue;
            }

            const std::size_t src_index =
                (static_cast<std::size_t>(src_y_unclamped) * frame.width + src_x_unclamped) * 3;
            const float b = static_cast<float>(frame.data[src_index]) / 255.0F;
            const float g = static_cast<float>(frame.data[src_index + 1]) / 255.0F;
            const float r = static_cast<float>(frame.data[src_index + 2]) / 255.0F;

            output.data[chwIndex(0, y, x, input_height_, input_width_)] = r;
            output.data[chwIndex(1, y, x, input_height_, input_width_)] = g;
            output.data[chwIndex(2, y, x, input_height_, input_width_)] = b;
        }
    }

    return true;
}

}  // namespace svss
