#pragma once

#include <cstddef>
#include <vector>

#include "common/video_frame.h"

namespace svss {

struct LetterboxInfo {
    float scale = 1.0F;
    int pad_x = 0;
    int pad_y = 0;
    int resized_width = 0;
    int resized_height = 0;
};

struct TensorInput {
    int batch = 1;
    int channels = 3;
    int height = 0;
    int width = 0;
    int source_width = 0;
    int source_height = 0;
    LetterboxInfo letterbox;
    std::vector<float> data;

    std::size_t elementCount() const {
        return data.size();
    }
};

class YoloPreprocessor {
public:
    explicit YoloPreprocessor(int input_width = 640, int input_height = 640);

    bool preprocess(const VideoFrame& frame, TensorInput& output) const;

private:
    int input_width_ = 640;
    int input_height_ = 640;
};

}  // namespace svss
