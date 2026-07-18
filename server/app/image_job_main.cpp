#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#include "http/image_job_http_server.h"
#include "behavior/behavior_event_service.h"
#include "jobs/analysis_job_service.h"
#include "persistence/sqlite_behavior_repository.h"
#include "persistence/sqlite_job_repository.h"
#include "websocket/websocket_server.h"

int main(int argc, char** argv) {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    const std::string host = argc > 1 ? argv[1] : "127.0.0.1";
    const int port = argc > 2 ? std::stoi(argv[2]) : 8080;
    const std::string database_path =
        argc > 3 ? argv[3] : "deploy/ai_server/data/svss.db";
    const std::string image_directory =
        argc > 4 ? argv[4] : "deploy/ai_server/data/images";
    const char* environment_token = std::getenv("SVSS_DEVICE_TOKEN");
    const std::string device_token = argc > 5 ? argv[5]
                                               : (environment_token != nullptr
                                                      ? environment_token
                                                      : "development-device-token");
    const std::string web_root = argc > 6 ? argv[6] : "deploy/ai_server/web";
    const int websocket_port = std::getenv("SVSS_WEBSOCKET_PORT")
                                   ? std::stoi(std::getenv("SVSS_WEBSOCKET_PORT")) : 9000;

    if (port <= 0 || port > 65535 || device_token.empty()) {
        std::cerr << "Invalid HTTP port or empty device token\n";
        return 2;
    }
    auto repository = std::make_shared<svss::SqliteJobRepository>(database_path);
    if (!repository->open() || !repository->initializeSchema()) {
        std::cerr << "Cannot initialize analysis job database: "
                  << repository->lastError() << '\n';
        return 3;
    }
    auto behavior_repository = std::make_shared<svss::SqliteBehaviorRepository>(database_path);
    if (!behavior_repository->open() || !behavior_repository->initializeSchema()) {
        std::cerr << "Cannot initialize behavior database: "
                  << behavior_repository->lastError() << '\n';
        return 3;
    }
    auto websocket = std::make_shared<svss::WebSocketServer>(host,
        static_cast<unsigned short>(websocket_port), device_token);
    websocket->start();
    auto behavior_service = std::make_shared<svss::BehaviorEventService>(
        behavior_repository, [websocket](const std::string& message) {
            websocket->broadcast(message);
        });
    auto service = std::make_shared<svss::AnalysisJobService>(
        repository, image_directory, behavior_service);
    if (!service->start()) {
        std::cerr << "Cannot start analysis job worker: " << service->lastError() << '\n';
        return 4;
    }

    std::cout << "Database: " << database_path << '\n'
              << "Image directory: " << image_directory << '\n';
    if (device_token == "development-device-token") {
        std::cout << "WARNING: using development device token; set SVSS_DEVICE_TOKEN in deployment\n";
    }
    svss::ImageJobHttpServer server(service, host, static_cast<unsigned short>(port),
                                    device_token, 8 * 1024 * 1024,
                                    behavior_repository, web_root);
    if (!server.run()) {
        std::cerr << "Image job HTTP server stopped: " << server.lastError() << '\n';
        return 5;
    }
    return 0;
}
