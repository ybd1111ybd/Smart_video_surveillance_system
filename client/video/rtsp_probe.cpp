#include <iostream>
#include <string>

#include "video/rtsp_frame_reader.h"

int main(int argc, char** argv) {
    const std::string rtsp_url = argc > 1 ? argv[1] : "rtsp://127.0.0.1:8554/live";
    const int frame_limit = argc > 2 ? std::stoi(argv[2]) : 30;

    svss::client::RtspFrameReader reader;
    std::string error;
    if (!reader.open(rtsp_url, error)) {
        std::cerr << "RTSP probe failed: " << error << '\n';
        return 1;
    }

    std::cout << "RTSP probe opened: url=" << rtsp_url
              << ", stream_index=" << reader.streamIndex()
              << ", codec=" << reader.codecName()
              << ", declared_size=" << reader.declaredWidth() << "x" << reader.declaredHeight()
              << ", frame_limit=" << frame_limit << '\n';

    int decoded_count = 0;
    while (decoded_count < frame_limit) {
        svss::client::RgbVideoFrame frame;
        if (!reader.readFrame(frame, error)) {
            std::cerr << "RTSP probe stopped: " << error << '\n';
            break;
        }

        ++decoded_count;
        std::cout << "Frame " << decoded_count
                  << ": size=" << frame.width << "x" << frame.height
                  << ", pixel_format=rgb24"
                  << ", bytes=" << frame.rgb24.size()
                  << ", pts_ms=" << frame.pts_ms << '\n';
    }

    if (decoded_count <= 0) {
        return 9;
    }

    std::cout << "RTSP probe consumed " << decoded_count << " frames\n";
    return decoded_count == frame_limit ? 0 : 10;
}
