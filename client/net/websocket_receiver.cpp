#include <cstdlib>
#include <iostream>
#include <regex>
#include <string>

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include "protocol/detection_message.h"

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

std::string extractJsonString(const std::string& json, const std::string& key) {
    const std::regex pattern("\"" + key + "\"\\s*:\\s*\"([^\"]*)\"");
    std::smatch match;
    if (std::regex_search(json, match, pattern)) {
        return match[1].str();
    }
    return {};
}

void printSummary(const std::string& message, int index) {
    svss::client::DetectionMessage detection;
    std::string error;
    if (!svss::client::parseDetectionMessage(message, detection, error)) {
        const std::string type = extractJsonString(message, "type");
        std::cout << "Message " << index
                  << ": parse_failed"
                  << ", type=" << (type.empty() ? "unknown" : type)
                  << ", error=" << error << '\n';
        std::cout << message << '\n';
        return;
    }

    std::cout << "Message " << index
              << ": type=" << detection.type
              << ", camera=" << detection.camera_id
              << ", sequence=" << detection.sequence
              << ", frame=" << detection.frame.width << "x" << detection.frame.height
              << ", pts_ms=" << detection.frame.pts_ms
              << ", objects=" << detection.objects.size()
              << '\n';
    for (std::size_t i = 0; i < detection.objects.size(); ++i) {
        const auto& object = detection.objects[i];
        std::cout << "  Object " << (i + 1)
                  << ": class=" << object.class_name
                  << ", id=" << object.class_id
                  << ", track_id=" << object.track_id
                  << ", conf=" << object.confidence
                  << ", bbox=(" << object.bbox.x << "," << object.bbox.y
                  << "," << object.bbox.width << "," << object.bbox.height << ")\n";
    }
    std::cout << message << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    const std::string url = argc > 1 ? argv[1] : "ws://127.0.0.1:9000";
    const int message_limit = argc > 2 ? std::stoi(argv[2]) : 5;

    WebSocketEndpoint endpoint;
    if (!parseWebSocketUrl(url, endpoint)) {
        std::cerr << "Invalid WebSocket URL: " << url << '\n';
        return 1;
    }

    try {
        net::io_context io_context;
        tcp::resolver resolver(io_context);
        websocket::stream<tcp::socket> ws(io_context);

        const auto results = resolver.resolve(endpoint.host, endpoint.port);
        net::connect(ws.next_layer(), results.begin(), results.end());
        ws.set_option(websocket::stream_base::decorator(
            [](websocket::request_type& request) {
                request.set(http::field::user_agent, "svss-qt-client-ws-probe");
            }));
        ws.handshake(endpoint.host + ":" + endpoint.port, endpoint.target);

        std::cout << "Connected to " << url << ", waiting for "
                  << message_limit << " messages\n";

        for (int i = 1; i <= message_limit; ++i) {
            beast::flat_buffer buffer;
            ws.read(buffer);
            printSummary(beast::buffers_to_string(buffer.data()), i);
        }

        beast::error_code ec;
        ws.close(websocket::close_code::normal, ec);
        if (ec) {
            std::cerr << "WebSocket close warning: " << ec.message() << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << "WebSocket receive failed: " << e.what() << '\n';
        return 2;
    }

    return 0;
}
