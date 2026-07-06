#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "protocol/detection_message.h"

namespace svss::client {

class DetectionWebSocketClient {
public:
    using MessageCallback = std::function<void(const DetectionMessage&)>;
    using ErrorCallback = std::function<void(const std::string&)>;

    DetectionWebSocketClient();
    ~DetectionWebSocketClient();

    DetectionWebSocketClient(const DetectionWebSocketClient&) = delete;
    DetectionWebSocketClient& operator=(const DetectionWebSocketClient&) = delete;

    bool start(const std::string& url,
               MessageCallback on_message,
               ErrorCallback on_error,
               std::string& error);
    void stop();
    bool isRunning() const;

private:
    struct Impl;

    std::unique_ptr<Impl> impl_;
    std::thread worker_;
    std::atomic<bool> running_{false};
};

}  // namespace svss::client
