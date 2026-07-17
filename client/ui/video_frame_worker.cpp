#include "ui/video_frame_worker.h"

#include <chrono>
#include <thread>

namespace svss::client {

VideoFrameWorker::VideoFrameWorker(std::unique_ptr<VideoFrameSource> source,
                                   QObject* parent)
    : QObject(parent), source_(std::move(source)) {}

void VideoFrameWorker::run() {
    stop_requested_ = false;

    std::string error;
    if (!source_ || !source_->open(error)) {
        emit errorOccurred(QString::fromStdString("Video source open failed: " + error));
        emit finished();
        return;
    }

    emit statusChanged(QString::fromStdString("Connected: " + source_->description()));
    qint64 sequence = 0;
    while (!stop_requested_) {
        RgbVideoFrame frame;
        if (!source_->readFrame(frame, error)) {
            emit errorOccurred(QString::fromStdString("Video source read failed: " + error));
            break;
        }

        QImage image(frame.rgb24.data(),
                     frame.width,
                     frame.height,
                     frame.width * 3,
                     QImage::Format_RGB888);
        emit frameReady(image.copy(), frame.pts_ms, ++sequence);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    source_->close();
    emit statusChanged(QStringLiteral("Video source stopped"));
    emit finished();
}

void VideoFrameWorker::stop() {
    stop_requested_ = true;
}

}  // namespace svss::client
