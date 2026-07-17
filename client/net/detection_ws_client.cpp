#include "net/detection_ws_client.h"

#include <iostream>
#include <mutex>
#include <regex>

#include <boost/asio.hpp>
#include <boost/beast.hpp>

namespace svss::client {

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
namespace websocket = beast::websocket;
using tcp = net::ip::tcp;

namespace {

struct WebSocketEndpoint {
    std::string host = "127.0.0.1";
    std::string port = "9000";
    std::string target = "/";
};

bool parseWebSocketUrl(const std::string& url, WebSocketEndpoint& endpoint) {
    static const std::regex pattern(R"(^(ws)://([^/:]+)(:([0-9]+))?(/.*)?$)");
    std::smatch match;
    if (!std::regex_match(url, match, pattern)) {
        return false;
    }

    endpoint.host = match[2].str();
    endpoint.port = match[4].matched ? match[4].str() : "9000";
    endpoint.target = match[5].matched ? match[5].str() : "/";
    return true;
}

}  // namespace

struct DetectionWebSocketClient::Impl {
    std::mutex mutex;
    websocket::stream<tcp::socket>* ws = nullptr;
};

DetectionWebSocketClient::DetectionWebSocketClient() : impl_(std::make_unique<Impl>()) {}

DetectionWebSocketClient::~DetectionWebSocketClient() {
    stop();
}

bool DetectionWebSocketClient::start(const std::string& url,
                                     MessageCallback on_message,
                                     ErrorCallback on_error,
                                     std::string& error) {
    if (running_) {
        error = "WebSocket client is already running";
        return false;
    }

    WebSocketEndpoint endpoint;
    if (!parseWebSocketUrl(url, endpoint)) {
        error = "invalid WebSocket URL: " + url;
        return false;
    }

    running_ = true;
    worker_ = std::thread([this, endpoint, url, on_message = std::move(on_message),
                           on_error = std::move(on_error)]() {
        try {
            net::io_context io_context;
            tcp::resolver resolver(io_context);
            websocket::stream<tcp::socket> ws(io_context);
            {
                std::lock_guard<std::mutex> lock(impl_->mutex);
                impl_->ws = &ws;
            }

            const auto results = resolver.resolve(endpoint.host, endpoint.port);
            net::connect(ws.next_layer(), results.begin(), results.end());
            ws.set_option(websocket::stream_base::decorator(
                [](websocket::request_type& request) {
                    request.set(http::field::user_agent, "svss-qt-client-ui");
                }));
            ws.handshake(endpoint.host + ":" + endpoint.port, endpoint.target);

            while (running_) {
                beast::flat_buffer buffer;
                ws.read(buffer);
                DetectionMessage message;
                std::string parse_error;
                if (!parseDetectionMessage(beast::buffers_to_string(buffer.data()),
                                           message,
                                           parse_error)) {
                    if (parse_error.rfind("unsupported message type:", 0) == 0) {
                        continue;
                    }
                    if (on_error) {
                        on_error("failed to parse detection JSON: " + parse_error);
                    }
                    continue;
                }
                if (on_message) {
                    on_message(message);
                }
            }

            beast::error_code ec;
            ws.close(websocket::close_code::normal, ec);
        } catch (const std::exception& e) {
            if (running_ && on_error) {
                on_error("WebSocket receive failed from " + url + ": " + e.what());
            }
        }

        {
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->ws = nullptr;
        }
        running_ = false;
    });

    return true;
}

void DetectionWebSocketClient::stop() {
    if (!running_ && !worker_.joinable()) {
        return;
    }

    running_ = false;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->ws != nullptr) {
            beast::error_code ec;
            impl_->ws->next_layer().shutdown(tcp::socket::shutdown_both, ec);
            impl_->ws->next_layer().close(ec);
        }
    }
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool DetectionWebSocketClient::isRunning() const {
    return running_;
}

}  // namespace svss::client
