#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QPointer>
#include <QSplitter>
#include <QStatusBar>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <chrono>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>

#include "net/detection_ws_client.h"
#include "overlay/overlay_mapper.h"
#include "protocol/detection_message.h"
#include "ui/frame_cache.h"
#include "ui/video_frame_worker.h"
#include "ui/video_overlay_widget.h"
#include "video/video_frame_source.h"

namespace {

const char* kSampleJson =
    R"({"version":"1.0","type":"detection","camera_id":1,"timestamp":"2026-07-02 03:01:28.933","sequence":1450,"payload":{"frame":{"width":320,"height":240,"pts_ms":59320,"sequence":875},"objects":[{"track_id":7,"class_id":0,"class_name":"person","confidence":0.91,"bbox":{"x":25.0,"y":16.0,"w":50.0,"h":100.0}},{"track_id":12,"class_id":2,"class_name":"car","confidence":0.82,"bbox":{"x":210.0,"y":140.0,"w":70.0,"h":48.0}}]}})";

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

QWidget* createVideoPane(const QString& title,
                         svss::client::VideoOverlayWidget* video_widget) {
    auto* pane = new QWidget;
    auto* layout = new QVBoxLayout(pane);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    auto* label = new QLabel(title);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setStyleSheet(QStringLiteral(
        "QLabel { background: #20242a; color: #d8dde3; padding: 6px 8px; "
        "font-weight: 600; }"));
    layout->addWidget(label);
    layout->addWidget(video_widget, 1);
    return pane;
}

}  // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    const std::string rtsp_url = argumentValue(argc, argv, "--rtsp", "");
    const std::string ws_url = argumentValue(argc, argv, "--ws", "");

    svss::client::DetectionMessage sample_detection;
    std::string error;
    if (!svss::client::parseDetectionMessage(kSampleJson, sample_detection, error)) {
        std::cerr << "Parse failed: " << error << '\n';
        return 1;
    }

    auto* live_widget = new svss::client::VideoOverlayWidget;
    auto* detection_widget = new svss::client::VideoOverlayWidget;
    live_widget->setFrameSize({640.0, 480.0});
    detection_widget->setFrameSize({640.0, 480.0});
    if (ws_url.empty()) {
        detection_widget->setOverlayItems(svss::client::buildOverlayItemsForDisplay(
            sample_detection,
            {640.0, 480.0},
            {640.0, 480.0}));
    }

    if (hasArgument(argc, argv, "--self-test")) {
        detection_widget->resize(640, 480);
        QImage image(detection_widget->size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        detection_widget->render(&image);
        if (!hasOverlayPixels(image)) {
            std::cerr << "UI probe self-test failed: overlay pixels were not rendered\n";
            delete live_widget;
            delete detection_widget;
            return 2;
        }
        std::cout << "Qt dual-view self-test passed: live=640x480, detection=640x480"
                  << ", objects=" << sample_detection.objects.size() << '\n';
        delete live_widget;
        delete detection_widget;
        return 0;
    }

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(createVideoPane(QStringLiteral("Live Preview"), live_widget));
    splitter->addWidget(createVideoPane(QStringLiteral("AI Detection"), detection_widget));
    splitter->setSizes({640, 640});

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("Smart Video Surveillance"));
    window.setCentralWidget(splitter);
    window.resize(1280, 720);

    auto* video_status = new QLabel(QStringLiteral("Video: idle"));
    auto* ai_status = new QLabel(QStringLiteral("AI: offline"));
    auto* cache_status = new QLabel(QStringLiteral("Cache: 0"));
    window.statusBar()->addWidget(video_status, 1);
    window.statusBar()->addPermanentWidget(ai_status);
    window.statusBar()->addPermanentWidget(cache_status);
    window.show();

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
            return 4;
        }
        ai_status->setText(QStringLiteral("AI: connecting"));
        std::cout << "UI probe WebSocket connecting: url=" << ws_url << '\n';
    }

    svss::client::FrameCache frame_cache(3000, 90);
    QThread video_thread;
    QPointer<svss::client::VideoFrameWorker> video_worker;
    if (!rtsp_url.empty()) {
        video_worker = new svss::client::VideoFrameWorker(
            svss::client::createHostRtspFrameSource(rtsp_url));
        video_worker->moveToThread(&video_thread);
        QObject::connect(&video_thread,
                         &QThread::started,
                         video_worker,
                         &svss::client::VideoFrameWorker::run);
        QObject::connect(
            video_worker,
            &svss::client::VideoFrameWorker::frameReady,
            live_widget,
            [&](const QImage& image, qint64 pts_ms, qint64 sequence) {
                live_widget->setFrameImage(image);
                frame_cache.push({image, pts_ms, sequence});
                cache_status->setText(
                    QStringLiteral("Cache: %1").arg(frame_cache.size()));

                if (ws_url.empty()) {
                    detection_widget->setFrameImage(image);
                    detection_widget->setOverlayItems(
                        svss::client::buildOverlayItemsForDisplay(
                            sample_detection,
                            {static_cast<double>(image.width()),
                             static_cast<double>(image.height())},
                            {static_cast<double>(detection_widget->width()),
                             static_cast<double>(detection_widget->height())}));
                }
            });
        QObject::connect(video_worker,
                         &svss::client::VideoFrameWorker::statusChanged,
                         video_status,
                         [video_status](const QString& status) {
                             video_status->setText(QStringLiteral("Video: ") + status);
                             std::cout << "UI video status: " << status.toStdString() << '\n';
                         });
        QObject::connect(video_worker,
                         &svss::client::VideoFrameWorker::errorOccurred,
                         video_status,
                         [video_status](const QString& message) {
                             video_status->setText(QStringLiteral("Video: error"));
                             std::cerr << "UI video warning: " << message.toStdString() << '\n';
                         });
        QObject::connect(video_worker,
                         &svss::client::VideoFrameWorker::finished,
                         &video_thread,
                         &QThread::quit);
        QObject::connect(&video_thread,
                         &QThread::finished,
                         video_worker,
                         &QObject::deleteLater);
        video_thread.start();
        std::cout << "UI probe video source starting: rtsp=" << rtsp_url << '\n';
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

            const auto matched = frame_cache.match(detection->frame.pts_ms,
                                                   detection->frame.sequence);
            svss::client::OverlaySize display_frame_size{
                static_cast<double>(detection->frame.width),
                static_cast<double>(detection->frame.height)};
            if (matched.has_value()) {
                detection_widget->setFrameImage(matched->image);
                display_frame_size = {static_cast<double>(matched->image.width()),
                                      static_cast<double>(matched->image.height())};
            }

            detection_widget->setOverlayItems(
                svss::client::buildOverlayItemsForDisplay(
                    detection.value(),
                    display_frame_size,
                    {static_cast<double>(detection_widget->width()),
                     static_cast<double>(detection_widget->height())}));
            ai_status->setText(QStringLiteral("AI: online, seq %1")
                                   .arg(detection->sequence));
            std::cout << "UI detection view updated: sequence=" << detection->sequence
                      << ", pts_ms=" << detection->frame.pts_ms
                      << ", matched=" << (matched.has_value() ? "yes" : "no")
                      << ", objects=" << detection->objects.size() << '\n';
        });
        detection_timer.start(std::chrono::milliseconds(50));
    }

    if (hasArgument(argc, argv, "--auto-close")) {
        QTimer::singleShot(1000, &app, &QApplication::quit);
    }

    const int exit_code = app.exec();
    if (!video_worker.isNull()) {
        video_worker->stop();
        video_thread.quit();
        video_thread.wait();
    }
    ws_client.stop();
    return exit_code;
}
