#include <iostream>
#include <string>

#include "protocol/detection_message.h"

int main() {
    const std::string sample =
        R"({"version":"1.0","type":"detection","camera_id":1,"timestamp":"2026-07-02 03:01:28.933","sequence":1450,"payload":{"frame":{"width":1280,"height":720,"pts_ms":59320,"sequence":875},"objects":[{"track_id":-1,"class_id":0,"class_name":"person","confidence":0.9123,"bbox":{"x":10.0,"y":20.0,"w":30.0,"h":40.0}}]}})";

    svss::client::DetectionMessage message;
    std::string error;
    if (!svss::client::parseDetectionMessage(sample, message, error)) {
        std::cerr << "Parse failed: " << error << '\n';
        return 1;
    }

    if (message.type != "detection" || message.camera_id != 1 || message.sequence != 1450 ||
        message.frame.width != 1280 || message.frame.height != 720 ||
        message.frame.pts_ms != 59320 || message.frame.sequence != 875 ||
        message.objects.size() != 1 ||
        message.objects[0].class_name != "person" || message.objects[0].class_id != 0) {
        std::cerr << "Parsed message does not match expected values\n";
        return 2;
    }

    std::cout << "Parsed sample detection: camera=" << message.camera_id
              << ", sequence=" << message.sequence
              << ", objects=" << message.objects.size()
              << ", first_class=" << message.objects[0].class_name << '\n';
    return 0;
}
