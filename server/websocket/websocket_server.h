#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace svss {

class WebSocketSession;

class WebSocketServer {
public:
    WebSocketServer(std::string host, unsigned short port, std::string auth_token = {});
    ~WebSocketServer();

    WebSocketServer(const WebSocketServer&) = delete;
    WebSocketServer& operator=(const WebSocketServer&) = delete;

    bool start();
    void stop();
    void broadcast(const std::string& message);
    std::size_t clientCount() const;

private:
    void run();
    void wakeupAccept();
    void removeClosedSessions();

    std::string host_;
    unsigned short port_ = 9000;
    std::string auth_token_;
    bool running_ = false;
    mutable std::mutex mutex_;
    std::thread thread_;
    std::vector<std::shared_ptr<WebSocketSession>> sessions_;
};

}  // namespace svss
