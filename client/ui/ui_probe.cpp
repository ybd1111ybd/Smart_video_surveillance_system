#include <QApplication>
#include <QImage>
#include <QMainWindow>
#include <QThread>
#include <QTimer>

#include <chrono>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>

#include "net/detection_ws_client.h"
#include "overlay/overlay_mapper.h"
#include "protocol/detection_message.h"
#include "ui/video_frame_worker.h"
#include "ui/video_overlay_widget.h"

namespace {

const char* kSampleJson =
    R"({"version":"1.0","type":"detection","camera_id":1,"timestamp":"2026-07-02 03:01:28.933","sequence":1450,"payload":{"frame":{"width":1280,"height":720,"pts_ms":59320},"objects":[{"track_id":7,"class_id":0,"class_name":"person","confidence":0.91,"bbox":{"x":100.0,"y":50.0,"w":200.0,"h":300.0}},{"track_id":-1,"class_id":2,"class_name":"car","confidence":0.82,"bbox":{"x":840.0,"y":420.0,"w":260.0,"h":140.0}}]}})";

bool hasArgument(int argc, char** argv, const std::string& expected) {
    for (int i = 1; i < argc; ++i) {
        if (argv[i] == expected) {
            return true;
        }
    }
    return false;
}

std::string argumentValue(int argc,
                          char** argv,
                          const std::string& expected,
                          const std::string& fallback) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (argv[i] == expected) {
            return argv[i + 1];
        }
    }
    return fallback;
}

bool hasOverlayPixels(const QImage& image) {
    int colored_pixels = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel(row[x]);
            if ((pixel.green() > 120 && pixel.red() < 120) ||
                (pixel.blue() > 150 && pixel.red() < 120)) {
                ++colored_pixels;
                if (colored_pixels > 200) {
                    return true;
                }
            }
        }
    }
    return false;
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const std::string rtsp_url = argumentValue(argc, argv, "--rtsp", "");
    const std::string ws_url = argumentValue(argc, argv, "--ws", "");

    svss::client::DetectionMessage message;
    std::string error;
    if (!svss::client::parseDetectionMessage(kSampleJson, message, error)) {
        std::cerr << "Parse failed: " << error << '\n';
        return 1;
    }

    auto* widget = new svss::client::VideoOverlayWidget;
    widget->resize(1024, 768);
    widget->setFrameSize({static_cast<double>(message.frame.width),
                          static_cast<double>(message.frame.height)});
    if (ws_url.empty()) {
        widget->setOverlayItems(svss::client::buildOverlayItems(message, {1024.0, 768.0}));
    } else {
        widget->setOverlayItems({});
    }

    std::mutex detection_mutex;
    std::optional<svss::client::DetectionMessage> latest_detection;
    svss::client::DetectionWebSocketClient ws_client;
    if (!ws_url.empty()) {
        if (!ws_client.start(
                ws_url,
                [&detection_mutex, &latest_detection](
                    const svss::client::DetectionMessage& detection) {
                    std::lock_guard<std::mutex> lock(detection_mutex);
                    latest_detection = detection;
                },
                [](const std::string& ws_error) {
                    std::cerr << "UI probe WebSocket warning: " << ws_error << '\n';
                },
                error)) {
            std::cerr << "UI probe failed: cannot start WebSocket client: " << error << '\n';
            delete widget;
            return 4;
        }
        std::cout << "UI probe WebSocket connecting: url=" << ws_url << '\n';
    }

    if (hasArgument(argc, argv, "--self-test")) {
        QImage image(widget->size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        widget->render(&image);
        if (!hasOverlayPixels(image)) {
            std::cerr << "UI probe self-test failed: overlay pixels were not rendered\n";
            delete widget;
            return 2;
        }
        std::cout << "Qt UI overlay self-test passed: size=" << widget->width()
                  << "x" << widget->height()
                  << ", objects=" << message.objects.size() << '\n';
        delete widget;
        return 0;
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Smart Video Surveillance"));
    window.setCentralWidget(widget);
    window.resize(1024, 768);
    window.show();

    QThread video_thread;
    svss::client::VideoFrameWorker* video_worker = nullptr;
    if (!rtsp_url.empty()) {
        video_worker = new svss::client::VideoFrameWorker(rtsp_url);
        video_worker->moveToThread(&video_thread);
        QObject::connect(&video_thread, &QThread::started, video_worker,
                         &svss::client::VideoFrameWorker::run);
        QObject::connect(video_worker, &svss::client::VideoFrameWorker::frameReady, widget,
                         [widget](const QImage& image) {
                             widget->setFrameImage(image);
                         });
        QObject::connect(video_worker, &svss::client::VideoFrameWorker::statusChanged,
                         [](const QString& status) {
                             std::cout << "UI video status: " << status.toStdString() << '\n';
                         });
        QObject::connect(video_worker, &svss::client::VideoFrameWorker::errorOccurred,
                         [](const QString& message) {
                             std::cerr << "UI video warning: " << message.toStdString() << '\n';
                         });
        QObject::connect(video_worker, &svss::client::VideoFrameWorker::finished,
                         &video_thread, &QThread::quit);
        QObject::connect(&video_thread, &QThread::finished, video_worker,
                         &QObject::deleteLater);
        video_thread.start();
        std::cout << "UI probe RTSP worker starting: url=" << rtsp_url << '\n';
    }

    QTimer detection_timer;
    if (ws_client.isRunning()) {
        QObject::connect(&detection_timer, &QTimer::timeout, [&]() {
            std::optional<svss::client::DetectionMessage> detection;
            {
                std::lock_guard<std::mutex> lock(detection_mutex);
                detection = latest_detection;
                latest_detection.reset();
            }
            if (!detection.has_value()) {
                return;
            }

            const svss::client::OverlaySize viewport{
                static_cast<double>(widget->width()),
                static_cast<double>(widget->height())};
            widget->setOverlayItems(svss::client::buildOverlayItems(detection.value(), viewport));
            std::cout << "UI overlay updated: sequence=" << detection->sequence
                      << ", objects=" << detection->objects.size() << '\n';
        });
        detection_timer.start(std::chrono::milliseconds(50));
    }

    if (hasArgument(argc, argv, "--auto-close")) {
        QTimer::singleShot(1000, &app, &QApplication::quit);
    }

    const int exit_code = app.exec();
    if (video_worker != nullptr) {
        QMetaObject::invokeMethod(video_worker, "stop", Qt::QueuedConnection);
        video_thread.quit();
        video_thread.wait(3000);
    }
    ws_client.stop();
    return exit_code;
}
