#include "visualization/snapshot_writer.h"

#include <filesystem>
#include <iostream>
#include <sstream>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

namespace svss {

namespace {

cv::Scalar colorForClass(int class_id) {
    static const cv::Scalar colors[] = {
        {0, 255, 0},
        {255, 128, 0},
        {0, 128, 255},
        {255, 0, 255},
        {0, 255, 255},
        {255, 255, 0},
    };
    const int index = class_id >= 0 ? class_id % static_cast<int>(std::size(colors)) : 0;
    return colors[index];
}

std::string formatLabel(const Detection& detection) {
    std::ostringstream oss;
    oss.setf(std::ios::fixed);
    oss.precision(2);
    oss << detection.class_name << ' ' << detection.confidence;
    return oss.str();
}

}  // namespace

SnapshotWriter::SnapshotWriter(std::string output_dir)
    : output_dir_(std::move(output_dir)) {}

bool SnapshotWriter::writeDetections(const VideoFrame& frame,
                                     const std::vector<Detection>& detections,
                                     int frame_index,
                                     std::string& output_path) const {
    output_path.clear();
    if (frame.pixel_format != PixelFormat::Bgr24 || frame.width <= 0 || frame.height <= 0) {
        std::cerr << "SnapshotWriter failed: expected BGR24 frame\n";
        return false;
    }

    const std::size_t expected_bytes =
        static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height) * 3;
    if (frame.data.size() != expected_bytes) {
        std::cerr << "SnapshotWriter failed: frame byte size mismatch\n";
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(output_dir_, ec);
    if (ec) {
        std::cerr << "SnapshotWriter failed: cannot create " << output_dir_
                  << ": " << ec.message() << '\n';
        return false;
    }

    cv::Mat view(frame.height, frame.width, CV_8UC3,
                 const_cast<unsigned char*>(frame.data.data()));
    cv::Mat image = view.clone();

    for (const Detection& detection : detections) {
        const cv::Scalar color = colorForClass(detection.class_id);
        const cv::Point top_left(static_cast<int>(std::round(detection.x1)),
                                 static_cast<int>(std::round(detection.y1)));
        const cv::Point bottom_right(static_cast<int>(std::round(detection.x2)),
                                     static_cast<int>(std::round(detection.y2)));
        cv::rectangle(image, top_left, bottom_right, color, 2);

        const std::string label = formatLabel(detection);
        int baseline = 0;
        const cv::Size label_size =
            cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, 0.55, 1, &baseline);
        const int label_x = std::max(0, top_left.x);
        const int label_y = std::max(label_size.height + baseline + 2, top_left.y);
        const cv::Rect background(label_x,
                                  label_y - label_size.height - baseline - 2,
                                  label_size.width + 6,
                                  label_size.height + baseline + 4);
        cv::rectangle(image, background, color, cv::FILLED);
        cv::putText(image,
                    label,
                    cv::Point(label_x + 3, label_y - baseline - 2),
                    cv::FONT_HERSHEY_SIMPLEX,
                    0.55,
                    cv::Scalar(0, 0, 0),
                    1,
                    cv::LINE_AA);
    }

    std::ostringstream filename;
    filename << "camera_" << frame.camera_id
             << "_frame_" << frame_index
             << "_pts_" << frame.pts_ms
             << "_detections.jpg";
    const std::filesystem::path path = std::filesystem::path(output_dir_) / filename.str();

    if (!cv::imwrite(path.string(), image)) {
        std::cerr << "SnapshotWriter failed: cannot write " << path.string() << '\n';
        return false;
    }

    output_path = path.string();
    return true;
}

}  // namespace svss
