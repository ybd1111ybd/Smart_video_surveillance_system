#include "websocket/websocket_server.h"

#include <atomic>
#include <iostream>

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include "websocket/websocket_auth.h"

namespace svss {

namespace beast = boost::beast;
namespace http = beast::http;
namespace websocket = beast::websocket;
namespace net = boost::asio;
using tcp = net::ip::tcp;

class WebSocketSession {
public:
    WebSocketSession(tcp::socket socket, std::string auth_token)
        : socket_(std::move(socket)), ws_(socket_), auth_token_(std::move(auth_token)) {}

    bool accept() {
        beast::error_code ec;
        beast::flat_buffer buffer;
        http::request<http::string_body> request;
        http::read(socket_, buffer, request, ec);
        if (ec) {
            closed_ = true;
            return false;
        }
        const auto authorization = request[http::field::authorization].to_string();
        if (!websocketRequestAuthorized(request.target().to_string(), authorization, auth_token_)) {
            http::response<http::string_body> response{http::status::unauthorized, request.version()};
            response.set(http::field::server, "svss-ai-server");
            response.set(http::field::content_type, "application/json");
            response.body() = "{\"version\":\"1.0\",\"code\":\"unauthorized\","
                              "\"message\":\"invalid WebSocket token\",\"data\":null}";
            response.prepare_payload();
            http::write(socket_, response, ec);
            closed_ = true;
            return false;
        }
        ws_.set_option(websocket::stream_base::timeout::suggested(beast::role_type::server));
        ws_.set_option(websocket::stream_base::decorator(
            [](websocket::response_type& response) {
                response.set(http::field::server, "svss-ai-server");
            }));
        ws_.accept(request, ec);
        if (ec) {
            std::cerr << "WebSocket accept failed: " << ec.message() << '\n';
            closed_ = true;
            return false;
        }
        return true;
    }

    bool send(const std::string& message) {
        if (closed_) {
            return false;
        }
        std::lock_guard<std::mutex> lock(write_mutex_);
        beast::error_code ec;
        ws_.text(true);
        ws_.write(net::buffer(message), ec);
        if (ec) {
            std::cerr << "WebSocket send failed: " << ec.message() << '\n';
            closed_ = true;
            return false;
        }
        return true;
    }

    void close() {
        if (closed_.exchange(true)) {
            return;
        }
        beast::error_code ec;
        ws_.close(websocket::close_code::normal, ec);
        socket_.close(ec);
    }

    bool closed() const {
        return closed_;
    }

private:
    tcp::socket socket_;
    websocket::stream<tcp::socket&> ws_;
    std::mutex write_mutex_;
    std::atomic_bool closed_{false};
    std::string auth_token_;
};

WebSocketServer::WebSocketServer(std::string host, unsigned short port, std::string auth_token)
    : host_(std::move(host)), port_(port), auth_token_(std::move(auth_token)) {}

WebSocketServer::~WebSocketServer() {
    stop();
}

bool WebSocketServer::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (running_) {
        return true;
    }
    running_ = true;
    thread_ = std::thread(&WebSocketServer::run, this);
    return true;
}

void WebSocketServer::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_) {
            return;
        }
        running_ = false;
        for (const auto& session : sessions_) {
            session->close();
        }
        sessions_.clear();
    }

    wakeupAccept();
    if (thread_.joinable()) {
        thread_.join();
    }
}

void WebSocketServer::broadcast(const std::string& message) {
    std::vector<std::shared_ptr<WebSocketSession>> sessions;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions = sessions_;
    }

    for (const auto& session : sessions) {
        session->send(message);
    }
    removeClosedSessions();
}

std::size_t WebSocketServer::clientCount() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return sessions_.size();
}

void WebSocketServer::run() {
    try {
        net::io_context io_context;
        const auto address = net::ip::make_address(host_);
        tcp::acceptor acceptor(io_context, tcp::endpoint(address, port_));
        std::cout << "WebSocket server listening on ws://" << host_ << ':' << port_ << '\n';

        while (true) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (!running_) {
                    break;
                }
            }

            beast::error_code ec;
            tcp::socket socket(io_context);
            acceptor.accept(socket, ec);
            if (ec) {
                std::cerr << "WebSocket acceptor failed: " << ec.message() << '\n';
                continue;
            }

            auto session = std::make_shared<WebSocketSession>(std::move(socket), auth_token_);
            if (!session->accept()) {
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(mutex_);
                if (!running_) {
                    session->close();
                    break;
                }
                sessions_.push_back(session);
            }
            std::cout << "WebSocket client connected, clients=" << clientCount() << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr << "WebSocket server stopped with error: " << e.what() << '\n';
    }
}

void WebSocketServer::wakeupAccept() {
    try {
        net::io_context io_context;
        tcp::socket socket(io_context);
        socket.connect(tcp::endpoint(net::ip::make_address("127.0.0.1"), port_));
        beast::error_code ec;
        socket.close(ec);
    } catch (const std::exception&) {
    }
}

void WebSocketServer::removeClosedSessions() {
    std::lock_guard<std::mutex> lock(mutex_);
    sessions_.erase(
        std::remove_if(sessions_.begin(),
                       sessions_.end(),
                       [](const std::shared_ptr<WebSocketSession>& session) {
                           return session->closed();
                       }),
        sessions_.end());
}

}  // namespace svss
