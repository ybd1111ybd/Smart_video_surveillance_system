#include "ui/video_frame_worker.h"

#include <chrono>
#include <thread>

namespace svss::client {

VideoFrameWorker::VideoFrameWorker(std::string rtsp_url, QObject* parent)
    : QObject(parent), rtsp_url_(std::move(rtsp_url)) {}

void VideoFrameWorker::run() {
    stop_requested_ = false;

    RtspFrameReader reader;
    std::string error;
    if (!reader.open(rtsp_url_, error)) {
        emit errorOccurred(QString::fromStdString("RTSP open failed: " + error));
        emit finished();
        return;
    }

    emit statusChanged(QStringLiteral("RTSP connected"));
    while (!stop_requested_) {
        RgbVideoFrame frame;
        if (!reader.readFrame(frame, error)) {
            emit errorOccurred(QString::fromStdString("RTSP read failed: " + error));
            break;
        }

        QImage image(frame.rgb24.data(),
                     frame.width,
                     frame.height,
                     frame.width * 3,
                     QImage::Format_RGB888);
        emit frameReady(image.copy());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    reader.close();
    emit statusChanged(QStringLiteral("RTSP stopped"));
    emit finished();
}

void VideoFrameWorker::stop() {
    stop_requested_ = true;
}

}  // namespace svss::client
