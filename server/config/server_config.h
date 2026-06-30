#pragma once

#include <string>
#include <vector>

namespace svss {

struct CameraConfig {
    int id = 0;
    std::string name;
    std::string rtsp_url;
    bool enabled = true;
};

struct ServerConfig {
    std::string host = "0.0.0.0";
    int websocket_port = 9000;
    std::string snapshot_dir = "snapshots";
    std::vector<CameraConfig> cameras;
};

}  // namespace svss

